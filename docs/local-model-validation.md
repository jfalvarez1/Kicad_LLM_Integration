# How much can you trust the local model?

Short version: **trust it to read your schematic, check its numbers before you buy parts.**

This is a real measurement, not a guess. The offline model (`qwen3-vl:8b` through Ollama)
was asked questions about KiCad's own `pic_programmer` demo — *"JDM — COM84 PIC Programmer
with 13V DC/DC converter"* — and every answer was checked against the schematic and against
the arithmetic.

---

## What it gets right

**Reading the circuit.** It correctly identified U4 as an **LT1373 boost regulator**,
traced its input to the **5 V rail from the 7805**, and named **R15/R16** as the feedback
divider. All three check out on the canvas.

It even survives arithmetic. With the LT1373's 1.245 V reference, that divider plus the
1 kΩ trimmer spans:

```
pot at 0 Ω     13.70 V
pot at 500 Ω   12.77 V
pot at 1 kΩ    11.97 V
```

which brackets 13 V — matching the schematic's own *"ADJUST for VPP = 13V"* note.

**Straightforward calculations.** Asked to compare an LDO against a buck converter for a
3.3 V / 200 mA rail, its numbers were exact:

| | Model said | Correct |
| --- | --- | --- |
| LDO dissipation at 12 V in | 1.74 W | **1.74 W** |
| Buck input power at 90 % | 0.733 W | **0.733 W** |
| Buck dissipation | 0.073 W | **0.073 W** |
| LDO junction temp, θJA 60 °C/W | 129.4 °C | **129.4 °C** |

It recommended the buck, which is right.

---

## Where it fails

**Component values.** This is the one that matters. For that same 12 V → 3.3 V, 200 mA
buck it suggested a **1.5–2.2 µH** inductor. That is roughly **36× too small**:

```
L =  2.2 µH  ->  ripple 2.17 A   (1087 % of the 0.2 A load)
L = 47   µH  ->  ripple 0.10 A   (  51 %)
```

A sane 30 % ripple needs about **80 µH**. At 2.2 µH the converter is in deep discontinuous
conduction and the design does not work. The value reads perfectly plausible in prose and
fails on the bench.

**Confident wrong facts.** It stated the ATmega328P "does not need 13 V for programming".
The part has high-voltage programming modes needing **11.5–12.5 V on RESET** — exactly how
you recover a chip bricked by `RSTDISBL`. Its conclusion (this programmer won't work for an
AVR) was right; its reason was wrong.

It also produced a self-contradiction in the same answer — *"LDOs fail below Vin ≈ 4.8 V,
making them unusable for 8 V input"* — and said LDOs waste "~90 %" of input power when the
real figure is 72.5 %.

---

## The failure that looked like a bug in the dialog

The BOM Optimizer reported `FAILED` on every run, with `No JSON object found in response`.
The response was not malformed — it was **empty**. Zero characters, HTTP 200.

`qwen3-vl` is a *thinking* model: it reasons at length before answering, and Ollama
returns that reasoning in a separate `thinking` field. Asked for a reply whose correct
form is `{"ok":true}`, it produced **23 KB of internal monologue — 5,340 tokens** — before
emitting the eleven characters of answer. On a real BOM prompt it never got that far: the
entire 8,192-token budget went on reasoning, generation stopped at the limit
(`done_reason: length`), and the answer field stayed empty.

Two things that look like they should fix it do not. The `think: false` request parameter
and Qwen's in-prompt `/no_think` switch are both **silently ignored** by this model on
Ollama 0.24.0 — the reasoning still runs, and the answer is still empty.

What works is constraining the decoder. With `format: "json"` the grammar leaves no room
to think out loud, and the same request finishes in **9 tokens** with `done_reason: stop`:

| request | outcome | tokens |
|---|---|---|
| default | empty, hit the token limit | 8192 |
| `think: false` or `/no_think` | ignored — empty, hit the limit | 8192 |
| large token budget | correct, after 23 KB of reasoning | 5340 |
| `format: "json"` | correct, immediately | **9** |

Two wrinkles worth knowing if you script against Ollama yourself.

**The answer can arrive in the wrong field.** Under `format: "json"` the model never
closes its reasoning block, so Ollama files the **answer** under `thinking` and leaves
`response` empty. The provider reads `thinking` as a fallback, but only when generation
completed — on a truncated reply that field holds an unfinished monologue, not an answer.

**`format: "json"` does not stop the reasoning.** It constrains the *answer* channel only;
Ollama keeps reasoning in a separate `thinking` field that no grammar restricts. Usually
the constraint makes the model get to the point, which is why these requests normally
finish in tens of tokens — but not always. Power Analysis was caught spending an entire
8,192-token budget inside `thinking` before reaching its first brace, on a request that
had succeeded in four seconds a few minutes earlier.

So the token budget matters for every request, not just the prose ones. The provider adds
16,384 tokens of reasoning headroom on top of whatever Max Tokens you set, because that
setting reads like an answer-length limit and is in fact shared with the reasoning. If a
request still runs out, the error says so plainly and names both numbers.

All of this is handled for you. Nothing needs configuring.

---

## What to do about it

**Turn on retrieval.** `run_eeschema.bat` does this for you. It puts the relevant pages
from your own library in front of the model and cites them, so the buck-converter formula
comes from your books rather than the model's memory — and you get a page number to check.

**Use Claude for decisions that cost money.** The provider dropdown is right there in the
dialog. The local model is excellent for "explain this circuit to me" and for triage; it is
not who you want choosing an inductor unsupervised.

**Sanity-check anything with units.** The built-in prompt now asks the model to show the
governing equation and check its own result, which makes errors much easier to spot — a
ripple current larger than the load current is obvious once the working is shown.

---

*Reproduce it yourself: open `demos/pic_programmer/pic_programmer.kicad_sch` and ask the
same questions. Roughly 7.8 k tokens of schematic context go with each query.*
