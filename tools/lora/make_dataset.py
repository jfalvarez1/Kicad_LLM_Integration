"""Generate a grounded SFT dataset for the EE LoRA, from the local knowledge base.

The LoRA's job is METHOD, not facts. Retrieval already handles facts, and it handles them
better: a fine-tune paraphrases numbers from memory, which is exactly how the base model
produced a buck inductor value 36x too small (docs/local-model-validation.md). What a
fine-tune *can* fix is the shape of the answer - always show the governing equation,
substitute the numbers, sanity-check the result, and say plainly when the question cannot
be answered from what was provided.

So every training example is built from a passage in your own library, and the answer is
required to follow that discipline. Nothing is invented from the model's own memory: the
generator is shown the passage and told to answer only from it.

Resumable by design. It records which chunks are done, so an interrupted run continues
where it stopped - which matters, because this box terminates long-lived python.

    python tools/lora/make_dataset.py --limit 40        # one pass
    python tools/lora/make_dataset.py --stats
"""
import argparse
import json
import os
import random
import re
import sqlite3
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(REPO, "tools", "ee_kb"))

import ee_kb  # noqa: E402

DB = os.path.join(REPO, "tools", "ee_kb", "ee_kb.sqlite")
OUT = os.path.join(HERE, "dataset.jsonl")
DONE = os.path.join(HERE, ".done_chunks")

# Must be a NON-thinking model. qwen3-vl reasons instead of answering on this prompt and
# returns an empty response even given 5000 output tokens (done_reason "length", zero
# characters), so it produced nothing at all. qwen2.5:7b-instruct answers the same prompt
# in about 6 s. Set LORA_GEN_MODEL to a larger non-thinking model for better data -
# qwen2.5:32b if the VRAM is free.
GEN_MODEL = os.environ.get("LORA_GEN_MODEL", "qwen2.5:7b-instruct")

# The behaviour we are training in. Kept close to AI_CONTEXT::EngineeringPreamble so the
# LoRA reinforces the same contract the app asks for at inference time.
SYSTEM = (
    "You are an electronics engineering assistant working inside KiCad's schematic "
    "editor. Ground every statement in the data you are given and never invent a "
    "reference designator or a value. For any quantitative answer show the governing "
    "equation, substitute the numbers, and give the result with units. Sanity-check what "
    "you compute: inductor ripple current is a fraction of load current, never a multiple "
    "of it, and a linear regulator's efficiency is Vout/Vin. If something cannot be "
    "determined from what you were shown, say so plainly."
)

INSTRUCTION = """/no_think
You are creating training data for an electronics assistant.

Below is a passage from an engineering reference. Write {n} question/answer pairs that
teach ANSWERING METHOD, using only what this passage supports.

Rules for the answers you write:
- Show the governing equation, then substitute numbers, then state the result with units.
- Add a one-line sanity check of the result where a quantity is computed.
- Never cite a component reference designator; this passage is general reference.
- If the passage does not support a number, say what additional information is needed
  instead of inventing one.
- Two to six sentences. No preamble, no restating the question.

Return STRICT JSON only, no markdown fence:
{{"pairs":[{{"q":"...","a":"..."}}]}}

PASSAGE:
{passage}
"""


def load_done():
    if not os.path.exists(DONE):
        return set()
    with open(DONE, encoding="utf-8") as fh:
        return {int(x) for x in fh.read().split() if x.strip().isdigit()}


def mark_done(chunk_id):
    with open(DONE, "a", encoding="utf-8") as fh:
        fh.write("%d\n" % chunk_id)


def pick_chunks(conn, done, limit, seed):
    """Substantive passages, at most a few per document so the set stays varied."""
    rows = conn.execute(
        "SELECT c.id, c.text, d.title, d.kind FROM chunks c "
        "JOIN documents d ON d.id = c.doc_id "
        "WHERE LENGTH(c.text) BETWEEN 700 AND 1400").fetchall()

    rows = [r for r in rows if r[0] not in done]
    random.Random(seed).shuffle(rows)

    per_doc = {}
    picked = []
    for cid, text, title, kind in rows:
        if per_doc.get(title, 0) >= 3:
            continue
        # Skip passages that are mostly figure captions or navigation furniture.
        if len(re.findall(r"[A-Za-z]{4,}", text)) < 60:
            continue
        per_doc[title] = per_doc.get(title, 0) + 1
        picked.append((cid, text, title, kind))
        if len(picked) >= limit:
            break
    return picked


def parse_pairs(raw):
    """Extract Q/A pairs from a small model's idea of 'STRICT JSON only'.

    Handles the shapes actually observed: a code fence, trailing prose, and - the one
    that silently cost pairs - several separate {"pairs":[...]} objects emitted one after
    another instead of a single object containing them all. Every balanced top-level
    object is scanned, not just the first.
    """
    raw = re.sub(r"```(?:json)?", "", raw or "").strip()

    out = []
    i = 0
    while i < len(raw):
        start = raw.find("{", i)
        if start == -1:
            break

        depth = 0
        end = -1
        for j in range(start, len(raw)):
            if raw[j] == "{":
                depth += 1
            elif raw[j] == "}":
                depth -= 1
                if depth == 0:
                    end = j
                    break

        if end == -1:                       # truncated tail; nothing more to salvage
            break

        try:
            obj = json.loads(raw[start:end + 1])
        except ValueError:
            i = start + 1
            continue

        pairs = obj.get("pairs") if isinstance(obj, dict) else None
        if isinstance(pairs, list):
            for p in pairs:
                if not isinstance(p, dict):
                    continue
                q = (p.get("q") or "").strip()
                a = (p.get("a") or "").strip()
                if len(q) > 15 and len(a) > 60:
                    out.append((q, a))

        i = end + 1

    return out


def generate(args):
    conn = sqlite3.connect(DB)
    done = load_done()
    chunks = pick_chunks(conn, done, args.limit, args.seed)

    if not chunks:
        print("nothing new to process - every eligible chunk is done")
        return 0

    print("generating from %d passage(s) with %s" % (len(chunks), GEN_MODEL))
    written = 0

    with open(OUT, "a", encoding="utf-8") as out:
        for cid, text, title, kind in chunks:
            prompt = INSTRUCTION.format(n=args.pairs, passage=text[:1400])
            try:
                res = ee_kb.ollama_post("/api/generate", {
                    "model": GEN_MODEL, "prompt": prompt, "stream": False,
                    # Turning reasoning off is essential here, not a tuning knob. qwen3-vl
                    # is a thinking model, and with reasoning on it spent the whole
                    # num_predict budget thinking and returned an EMPTY response
                    # (done_reason "length", 940 tokens evaluated, 0 characters out), so
                    # every passage silently produced zero pairs.
                    #
                    # The "think" field below is ignored by Ollama 0.24 on /api/generate
                    # (and on /api/chat it yields an empty response), so the actual switch
                    # is the "/no_think" token at the head of INSTRUCTION, which Qwen3
                    # honours. Both are sent so this keeps working on newer Ollama.
                    "think": False,
                    # keep_alive stops Ollama evicting the model between passes; a reload
                    # costs ~13 s and dwarfs the generation itself.
                    "keep_alive": "30m",
                    "options": {"temperature": 0.7, "num_ctx": 8192,
                                "num_predict": 500 * args.pairs + 400},
                })
            except BaseException as exc:  # noqa: BLE001
                print("  ! %s: %r" % (title, exc))
                break

            pairs = parse_pairs(res.get("response", ""))

            for q, a in pairs:
                out.write(json.dumps({
                    "messages": [
                        {"role": "system", "content": SYSTEM},
                        {"role": "user", "content": q},
                        {"role": "assistant", "content": a},
                    ],
                    "source": {"title": title, "kind": kind, "chunk": cid},
                }, ensure_ascii=False) + "\n")
                written += 1

            out.flush()

            # Only retire a chunk that actually yielded something. Marking it done on an
            # empty result burns the corpus: an earlier run consumed 115 passages and
            # produced 3 examples, because each failure was recorded as if it had
            # succeeded and could never be retried.
            if pairs:
                mark_done(cid)

            print("  %-46s %d pair(s)%s" % (title[:46], len(pairs),
                                            "" if pairs else "  (will retry)"), flush=True)

    print()
    print("wrote %d example(s) to %s" % (written, os.path.relpath(OUT, REPO)))
    return 0


def stats(_args):
    if not os.path.exists(OUT):
        print("no dataset yet")
        return 0

    kinds = {}
    n = 0
    alen = 0
    with open(OUT, encoding="utf-8") as fh:
        for line in fh:
            if not line.strip():
                continue
            row = json.loads(line)
            n += 1
            alen += len(row["messages"][-1]["content"])
            k = row.get("source", {}).get("kind", "?")
            kinds[k] = kinds.get(k, 0) + 1

    print("examples        : %d" % n)
    print("mean answer len : %d chars" % (alen // max(n, 1)))
    print("chunks consumed : %d" % len(load_done()))
    for k, v in sorted(kinds.items(), key=lambda x: -x[1]):
        print("  %-14s %d" % (k, v))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--limit", type=int, default=25, help="passages per run")
    ap.add_argument("--pairs", type=int, default=3, help="Q/A pairs per passage")
    ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--stats", action="store_true")
    args = ap.parse_args()

    return stats(args) if args.stats else generate(args)


if __name__ == "__main__":
    sys.exit(main())
