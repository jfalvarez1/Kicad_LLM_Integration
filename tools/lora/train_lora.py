"""Train the EE method LoRA on the dataset produced by make_dataset.py.

Run this in your own terminal, not through an automation harness - it is a multi-hour GPU
job and this machine terminates long-lived python launched from tooling (see
docs/local-model-validation.md, and the same behaviour forced the indexer into a
pass-based loop).

    pip install -r tools/lora/requirements.txt
    python tools/lora/train_lora.py --check          # environment only, no training
    python tools/lora/train_lora.py                  # train
    python tools/lora/train_lora.py --resume         # continue from the last checkpoint

What this trains, and what it deliberately does not:

  IN  - answer method. Show the governing equation, substitute, sanity-check, state units,
        and say plainly when the question cannot be answered from what was provided.
  OUT - facts. Component values, pinouts and datasheet numbers stay in the retrieval path
        (tools/ee_kb), because a fine-tune recalls numbers from memory and states them
        with unwarranted confidence. That failure is already documented: the base model
        proposed a buck inductor roughly 36x too small.

Checkpoints land in tools/lora/out/ every --save-steps, so an interrupted run resumes.
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DATASET = os.path.join(HERE, "dataset.jsonl")
OUTDIR = os.path.join(HERE, "out")

# Swap for any instruct model you can also run in Ollama afterwards. Keep the base and the
# eventual GGUF the same family, or the adapter will not apply cleanly.
DEFAULT_BASE = "Qwen/Qwen2.5-7B-Instruct"


def check_env(args):
    print("=== environment ===")
    ok = True

    try:
        import torch
        print("  torch          %s" % torch.__version__)
        print("  cuda available %s" % torch.cuda.is_available())
        if torch.cuda.is_available():
            p = torch.cuda.get_device_properties(0)
            print("  gpu            %s, %.1f GB, sm_%d%d"
                  % (p.name, p.total_memory / 1e9, p.major, p.minor))
            free, total = torch.cuda.mem_get_info()
            print("  vram free      %.1f GB of %.1f GB" % (free / 1e9, total / 1e9))
            if free / 1e9 < 12:
                print("  ! less than 12 GB free - close browsers and Electron apps, or")
                print("    training will spill to system RAM and crawl.")
        else:
            print("  ! no CUDA device visible; a 5090 needs a CUDA 12.8+ build of torch")
            ok = False
    except ImportError:
        print("  torch          NOT INSTALLED")
        ok = False

    for mod in ("transformers", "peft", "trl", "datasets", "accelerate"):
        try:
            m = __import__(mod)
            print("  %-14s %s" % (mod, getattr(m, "__version__", "ok")))
        except ImportError:
            print("  %-14s NOT INSTALLED" % mod)
            ok = False

    if not args.no_4bit:
        try:
            import bitsandbytes
            print("  bitsandbytes   %s" % getattr(bitsandbytes, "__version__", "ok"))
        except ImportError:
            print("  bitsandbytes   NOT INSTALLED (needed unless you pass --no-4bit)")
            ok = False

    print()
    print("=== dataset ===")
    if os.path.exists(DATASET):
        n = sum(1 for line in open(DATASET, encoding="utf-8") if line.strip())
        print("  %s: %d example(s)" % (os.path.relpath(DATASET, HERE), n))
        if n < 200:
            print("  ! thin. Run make_dataset.py for more passes before training;")
            print("    a few hundred examples is the minimum worth a training run.")
    else:
        print("  no dataset yet - run tools/lora/make_dataset.py first")
        ok = False

    print()
    print("ready" if ok else "not ready - resolve the items marked above")
    return 0 if ok else 1


def train(args):
    import torch
    from datasets import Dataset
    from peft import LoraConfig
    from transformers import AutoModelForCausalLM, AutoTokenizer
    from trl import SFTConfig, SFTTrainer

    rows = []
    with open(DATASET, encoding="utf-8") as fh:
        for line in fh:
            if line.strip():
                rows.append({"messages": json.loads(line)["messages"]})

    if not rows:
        raise SystemExit("dataset is empty")

    print("loaded %d example(s)" % len(rows))
    ds = Dataset.from_list(rows).train_test_split(test_size=0.05, seed=7)

    tok = AutoTokenizer.from_pretrained(args.base, trust_remote_code=True)
    if tok.pad_token is None:
        tok.pad_token = tok.eos_token

    load_kwargs = {
        "dtype": torch.bfloat16,
        "device_map": "auto",
        "trust_remote_code": True,
    }

    if not args.no_4bit:
        from transformers import BitsAndBytesConfig
        load_kwargs["quantization_config"] = BitsAndBytesConfig(
            load_in_4bit=True,
            bnb_4bit_quant_type="nf4",
            bnb_4bit_compute_dtype=torch.bfloat16,
            bnb_4bit_use_double_quant=True,
        )

    print("loading %s ..." % args.base)
    model = AutoModelForCausalLM.from_pretrained(args.base, **load_kwargs)
    model.config.use_cache = False

    peft_cfg = LoraConfig(
        r=args.rank,
        lora_alpha=args.rank * 2,
        lora_dropout=0.05,
        bias="none",
        task_type="CAUSAL_LM",
        # Attention plus MLP: method and phrasing live in both.
        target_modules=["q_proj", "k_proj", "v_proj", "o_proj",
                        "gate_proj", "up_proj", "down_proj"],
    )

    cfg = SFTConfig(
        output_dir=OUTDIR,
        num_train_epochs=args.epochs,
        per_device_train_batch_size=args.batch,
        gradient_accumulation_steps=args.accum,
        learning_rate=args.lr,
        lr_scheduler_type="cosine",
        warmup_ratio=0.03,
        logging_steps=10,
        save_steps=args.save_steps,
        save_total_limit=3,
        eval_strategy="steps",
        eval_steps=args.save_steps,
        bf16=True,
        gradient_checkpointing=True,
        max_length=args.max_len,
        report_to=[],
        seed=7,
    )

    trainer = SFTTrainer(
        model=model,
        args=cfg,
        train_dataset=ds["train"],
        eval_dataset=ds["test"],
        peft_config=peft_cfg,
        processing_class=tok,
    )

    ckpt = None
    if args.resume:
        cks = [d for d in os.listdir(OUTDIR) if d.startswith("checkpoint-")] \
            if os.path.isdir(OUTDIR) else []
        if cks:
            ckpt = os.path.join(OUTDIR, sorted(cks, key=lambda x: int(x.split("-")[1]))[-1])
            print("resuming from %s" % ckpt)

    trainer.train(resume_from_checkpoint=ckpt)
    trainer.save_model(os.path.join(OUTDIR, "final"))
    tok.save_pretrained(os.path.join(OUTDIR, "final"))

    print()
    print("adapter written to %s" % os.path.join(OUTDIR, "final"))
    print("next: see tools/lora/README.md for merging and converting to GGUF for Ollama")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--base", default=DEFAULT_BASE)
    ap.add_argument("--rank", type=int, default=16)
    ap.add_argument("--epochs", type=float, default=3.0)
    ap.add_argument("--batch", type=int, default=2)
    ap.add_argument("--accum", type=int, default=8)
    ap.add_argument("--lr", type=float, default=1e-4)
    ap.add_argument("--max-len", type=int, default=2048)
    ap.add_argument("--save-steps", type=int, default=50)
    ap.add_argument("--no-4bit", action="store_true",
                    help="full bf16 LoRA; needs roughly 20 GB free VRAM for an 8B")
    ap.add_argument("--resume", action="store_true")
    ap.add_argument("--check", action="store_true", help="verify the environment only")
    args = ap.parse_args()

    if args.check:
        return check_env(args)

    if check_env(args) != 0:
        return 1

    return train(args)


if __name__ == "__main__":
    sys.exit(main())
