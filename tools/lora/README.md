# EE method LoRA

A LoRA that teaches the local model **how to answer**, trained on Q&A generated from your
own library.

## Why this, and not a LoRA on the books themselves

Fine-tuning is bad at facts and good at form. The base model already demonstrated the
failure mode: asked for a buck inductor for 12 V → 3.3 V at 200 mA it confidently proposed
**1.5–2.2 µH**, roughly **36×** too small — at 2.2 µH the ripple is 2.17 A on a 0.2 A load
(`docs/local-model-validation.md`). Training it on more text would not fix that; it would
make it fluent while still recalling numbers from memory.

So the split is:

| Concern | Handled by |
| --- | --- |
| Facts — values, pinouts, curves, datasheet numbers | **retrieval** (`tools/ee_kb`, and `rag_proxy.py` at query time) |
| Method — show the equation, substitute, sanity-check, admit ignorance | **this LoRA** |

Every training answer is generated *from a passage in your library while the generator is
looking at it*, so the dataset inherits your corpus's content but teaches the discipline
the app's `AI_CONTEXT::EngineeringPreamble()` asks for at inference time. The LoRA and the
prompt then pull in the same direction.

---

## 1. Build the dataset

Uses the local model through Ollama — no training stack needed yet.

```powershell
python tools\lora\make_dataset.py --limit 25 --pairs 3
python tools\lora\make_dataset.py --stats
```

Resumable: it records consumed chunks in `.done_chunks` and appends to `dataset.jsonl`, so
re-running continues rather than repeating. Run it until you have **several hundred**
examples; below ~200 a training run is not worth the electricity.

> On this machine, long-lived `python.exe` launched from tooling is terminated after
> roughly 30 s. Drive it from a shell loop with a small `--limit` so each pass is short —
> the same workaround the indexer uses.

## 2. Install the training stack

```powershell
pip install torch --index-url https://download.pytorch.org/whl/cu128
pip install -r tools\lora\requirements.txt
python tools\lora\train_lora.py --check
```

`--check` reports torch/CUDA, the GPU, **free** VRAM, and the dataset size, and refuses to
proceed if something is missing. Worth running before a multi-hour job.

## 3. Train

**Run this from your own terminal, not through an automation harness** — it is hours long
and would be killed.

```powershell
python tools\lora\train_lora.py                 # 4-bit QLoRA, rank 16, 3 epochs
python tools\lora\train_lora.py --no-4bit       # bf16 if bitsandbytes lacks a Blackwell wheel
python tools\lora\train_lora.py --resume        # continue from the last checkpoint
```

Close browsers and Electron apps first. A normal desktop session on this box holds
**15–18 GB of VRAM**, which is what pushed `qwen3-vl:32b` into a CPU split earlier;
training will do the same thing and crawl.

Checkpoints land in `out/` every 50 steps, so an interruption costs minutes, not the run.

## 4. Use it from Ollama

Merge the adapter, convert to GGUF, and register a model:

```powershell
# merge LoRA into the base
python -c "from peft import AutoPeftModelForCausalLM; m=AutoPeftModelForCausalLM.from_pretrained(r'tools\lora\out\final'); m.merge_and_unload().save_pretrained(r'tools\lora\out\merged')"

# convert (needs a llama.cpp checkout)
python llama.cpp\convert_hf_to_gguf.py tools\lora\out\merged --outfile ee-method.gguf --outtype q8_0
llama.cpp\llama-quantize.exe ee-method.gguf ee-method-q4km.gguf Q4_K_M

ollama create ee-method -f tools\lora\Modelfile
```

Then set `Model=ee-method` under `[Ollama]` in `%APPDATA%\kicad\ai_providers.ini`.

**Note on vision.** A text-only base loses the schematic *image*; the dialogs fall back to
text context automatically, because `OLLAMA_PROVIDER::SupportsVision()` keys off the model
name and a name without `-vl` reports no vision support. Keep `qwen3-vl:8b` selected when
you want the model to actually look at the drawing.

---

## Evaluating whether it helped

Do not trust a training loss. Re-run the two questions from
`docs/local-model-validation.md` against `demos/pic_programmer` and check whether the
answers now show the governing equation and sanity-check themselves — and specifically
whether the inductor answer stops being nonsense. If it does not beat the base model plus
retrieval, the honest conclusion is that retrieval was doing the work all along, and the
LoRA is not worth carrying.
