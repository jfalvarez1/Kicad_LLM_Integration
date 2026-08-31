# Validating the offline model against a known circuit

End-to-end test of the KiCad 10 fork: the `pic_programmer` demo shipped with KiCad, the
AI Assistant dialog, and `qwen3-vl:8b` running locally through Ollama. No network.

**Circuit under test:** `demos/pic_programmer` — *"JDM — COM84 PIC Programmer with 13V
DC/DC converter"*. Ground truth was established independently by parsing the schematic
(66 components) and reading the boost stage off the canvas before any question was asked.

Relevant hardware: U3 7805 linear regulator (8–15 V in → 5 V VCC), U4 LT1373 boost
(VCC → 13 V VPP) with L1 22 µH, D10 Schottky, C3 22 µF/25 V, feedback divider R16 62 k /
RV1 1 k / R15 6.2 k, U2 74HC125 tri-state buffer, J1 DB9 to the PC.

---

## Test 1 — "What is U4 and why does this circuit generate 13V? Could I use this
## programmer for an Arduino ATmega328P?"

### Correct

| Claim | Verdict |
| --- | --- |
| U4 is the LT1373, a step-up (boost) regulator | ✅ correct |
| It generates the 13 V VPP rail | ✅ correct |
| Its input is the 5 V rail from the 7805 | ✅ verified — U4 pin 5 (Vin) is tied to VCC |
| R15/R16 set the output via feedback | ✅ verified — see the arithmetic below |
| VPP/MCLR are PIC-specific programming pins | ✅ correct |
| Not usable for an ATmega328P | ✅ correct conclusion |
| Suggests Arduino ISP instead | ✅ correct and practical |

The boost topology it identified checks out on the canvas: L1 from VCC to Vsw, D10 from
Vsw to VPP, C3 on the output. Textbook boost.

The feedback claim also survives arithmetic. The LT1373 reference is 1.245 V, and the
divider is VPP → R16 → FB tap → RV1 → R15 → GND:

```
pot at 0 Ω    Vout = 13.70 V
pot at 500 Ω  Vout = 12.77 V
pot at 1 kΩ   Vout = 11.97 V
```

The adjustment range brackets 13 V exactly, matching the schematic's own
*"ADJUST for VPP = 13V"* note. The model identified the right resistors.

### Wrong

1. **"The ATmega328P … does not need 13V for programming."** Misleading. The ATmega328P
   *does* have high-voltage programming modes — HVPP and HVSP — which require **11.5–12.5 V
   on RESET**. That is precisely how a chip bricked by `RSTDISBL` or wrong clock fuses is
   recovered. The correct reason this programmer will not work is different and sharper:
   13 V is *above* the AVR's 12.5 V maximum, and the protocol, pinout and 74HC125 buffering
   are ICSP-specific. Right conclusion, wrong reasoning.

2. **"The ATmega328P uses UART (RS-232/USB) for communication (via the DB9 connector)."**
   Confused. The DB9 on this board is the link to the host PC for the JDM programmer; it has
   nothing to do with an ATmega. The sentence conflates three unrelated things.

3. Minor: it placed C5 (10 nF) "in the feedback loop". C5 sits with R10 (5.1 k) on the Vc
   pin — that is the control-loop *compensation* network, not the voltage divider.

---

## Test 2 — "LDO or buck for a 3.3 V / 200 mA rail off the 8–15 V input? Show numbers."

### Correct

Its headline arithmetic was exact:

| Quantity | Model | Independently computed |
| --- | --- | --- |
| LDO dissipation, 12 V → 3.3 V @ 200 mA | 1.74 W | **1.74 W** ✅ |
| Buck input power at 90 % efficiency | 0.733 W | **0.733 W** ✅ |
| Buck dissipation | 0.073 W | **0.073 W** ✅ |
| LDO junction temp, θJA 60 °C/W | 129.4 °C | **129.4 °C** ✅ |

It recommended the buck, which is the right call. I checked the obvious alternative it did
not mention — cascading a 3.3 V LDO off the existing 5 V rail. That looks attractive
(only 0.34 W in the LDO) but simply relocates the heat: the 7805 then carries the extra
200 mA and dissipates 1.4 W more at 12 V input, for the same 1.74 W system total. So the
buck-from-raw-input recommendation stands on its own merits.

Parts named (LM1117-3.3, TPS5430, LM2596) are all real and appropriate.

### Wrong

1. **Inductor sizing is off by roughly 36×.** It suggested "1.5–2.2 µH". For 12 V → 3.3 V
   at 200 mA and 500 kHz:

   ```
   L =  2.2 µH  ->  ripple 2.17 A  (1087 % of the 0.2 A load)
   L = 15   µH  ->  ripple 0.32 A  ( 159 %)
   L = 47   µH  ->  ripple 0.10 A  (  51 %)
   ```

   A sane 30 % ripple needs **≈ 80 µH**. At 2.2 µH the converter is in deep discontinuous
   conduction and the design is unusable. This is the kind of number that looks plausible
   in prose and fails on the bench.

2. **"LDOs waste ~90 % of input power as heat at 12 V input."** It is 72.5 % — the
   efficiency is 3.3/12 = 27.5 %. Directionally right, numerically wrong.

3. **"LDOs fail below Vin ≈ 4.8 V … making them unusable for 8 V input."** Self-
   contradictory: 8 V is well above 4.8 V. An LDO regulates 3.3 V from 8 V without trouble;
   the objection at 8 V is dissipation (0.94 W), not dropout.

4. Minor: it suggests adding an external current-sense resistor for overcurrent protection.
   Every buck IC it named has that built in.

---

## Verdict

The model is **reliable at reading the schematic and at simple algebra**, and unreliable at
**component sizing**.

It correctly identified an LT1373 boost converter, traced where its input came from, named
the right feedback resistors, and reproduced four power/thermal calculations exactly. That
is genuinely useful for "explain this circuit to me" and for triage.

But in the same two answers it produced an inductor value wrong by more than an order of
magnitude, one plainly self-contradictory sentence, and a confident factual error about AVR
high-voltage programming. Treat its explanations as a good starting point and its **numbers
for parts you are about to buy as unverified**.

For design decisions where the cost of being wrong is real, use the Claude provider — or
check the arithmetic yourself, which is quick once the model has told you which components
matter.

---

*Reproduce:* set `CurrentProvider=ollama` and `Model=qwen3-vl:8b` in
`%APPDATA%\kicad\ai_providers.ini`, open `demos/pic_programmer/pic_programmer.kicad_sch`,
then **Tools ▸ AI Assistant…**. Context was ~7.8 k tokens of schematic per query.
