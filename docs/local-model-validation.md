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
