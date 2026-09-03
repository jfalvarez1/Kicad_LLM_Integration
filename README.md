# KiCad LLM Assistant — Synthwave Edition

An AI assistant built **into** KiCad's schematic editor, for **KiCad 10.0.6**. Not a
Python plugin — the dialogs are C++ compiled into `eeschema`, so they read the live
schematic, screenshot the canvas, and restyle KiCad's own UI.

Works with **Claude**, **Gemini**, **OpenAI**, or a **fully offline local model** via
Ollama. It can also answer against your own datasheets and textbooks, with citations.

<h2 align="center">
  <a href="https://github.com/jfalvarez1/Kicad_LLM_Integration/archive/refs/heads/main.zip">DOWNLOAD LATEST VERSION HERE</a>
</h2>

<p align="center">
  Source only — there is no prebuilt binary, because the result has to match your own
  KiCad build.<br>
  <code>python tools/bootstrap.py</code> then <code>tools/build_kicad.sh</code>. Full
  steps in <a href="#getting-started">Getting started</a>.
</p>

> **This is a patch for KiCad, not a fork of it.** KiCad's source is **not** in this
> repository and never will be. What lives here is 12 small patches against upstream
> KiCad 10.0.6 — 231 added lines in total — plus the standalone sources they pull in.
> `tools/bootstrap.py` fetches KiCad itself from upstream at the exact commit the
> patches were made against, so you always build a stock KiCad with these tools added,
> never a stale copy of somebody else's editor.

![The schematic editor](docs/images/editor.png)

---

## What it does

Five tools, all under the **Tools** menu:

| Tool | What it's for |
| --- | --- |
| **AI Assistant…** | Ask anything about the open schematic. Sees the drawing and the netlist. |
| **AI Documentation Generator…** | Turns a schematic into written docs and block diagrams |
| **AI BOM Optimizer…** | Reduces the number of distinct line items, and says where merging would be wrong |
| **AI Power Analysis…** | Rails, what drives each one, and missing decoupling — computed from the netlist, no AI required |
| **AI Design Review…** | Automated checklist for common circuit mistakes |

![The AI assistant](docs/images/assistant.png)

Ask in plain English and the answer arrives below, with the schematic sent along as
context. **Ctrl+Enter** sends. Asked to list the power rails on KiCad's own
`pic_programmer` demo, the local model — offline, no key — answered:

```
GND: Common ground reference.
VCC: Output of 7805 voltage regulator (U3) from 8-15V input.
VPP: Output of LT1373 switching regulator (U4) from VCC.
```

All three are correct against the schematic.

### What "computed, not guessed" looks like

**AI Power Analysis** reads the connection graph and shows what it finds before any model
is consulted — so it works with no provider configured at all, and a model failure costs
you the commentary and nothing else.

![Power analysis](docs/images/power-analysis.png)

On the `pic_programmer` demo that is four rails and 133 pins: `VCC` driven by **U3 pin 3**
(the 7805), `VCC_PIC` and `VPP` carrying a PWR_FLAG and no on-board source, `GND` as the
reference. Every column comes from the netlist.

What it deliberately does **not** print is a current or a wattage. Those need datasheets
and an operating point, and a schematic has neither — so the tool says so instead of
producing a confident number derived from nothing.

---

## Getting started

### 1. Run it

Double-click **`run_eeschema.bat`**, or drag a `.kicad_sch` file onto it.

That's it — it starts everything it needs and opens the editor. Add `/plain` if you want
to skip the retrieval layer.

### 2. Pick a model

**Tools ▸ AI Assistant…**, then choose from the **PROVIDER** dropdown. Your choice is
remembered.

- **Ollama (Local)** — no key, no internet, nothing leaves the machine. Works out of the box.
- **Claude / Gemini / OpenAI** — press **CONFIG** and paste an API key.

Keys are stored in `%APPDATA%\kicad\ai_providers.ini`, outside this repository. They are
never committed, and a pre-commit hook blocks credentials from being added by accident.

> **A Claude Pro or Max subscription is not an API key.** That subscription covers
> claude.ai and Claude Code; these tools call the Anthropic API directly, which is metered
> separately and needs a key from [console.anthropic.com](https://console.anthropic.com)
> with credits on it. Same for ChatGPT Plus and the OpenAI API. Nothing here can bill
> against a subscription you already pay for.

#### Setting a key without pasting it anywhere it could leak

Put it straight into the file — you never have to type it into a chat window, a terminal
or a browser form:

1. Open `%APPDATA%\kicad\ai_providers.ini` in a text editor.
2. Under `[Claude]`, set `ApiKey=` to your key.
3. Save. Restart eeschema if it is open.

```ini
[Claude]
ApiKey=sk-ant-...
Model=claude-opus-5
MaxTokens=16000
```

Then confirm it works, without spending anything:

```
python tools/check_claude.py            # is the key valid, which models can it reach
python tools/check_claude.py --ask      # send one tiny real request (costs a fraction of a cent)
```

The file lives outside this repository, is never committed, and a pre-commit hook blocks
keys from being added by accident. `check_claude.py` never prints the key.

| Model | When |
| --- | --- |
| `claude-haiku-4-5` | quick questions, cheapest |
| `claude-sonnet-5` | everyday default, good value |
| `claude-opus-5` | a design review you are going to act on |
| `claude-opus-4-8` | previous generation, if you want it |

### Which local model?

**Check your free VRAM first.** A desktop with several browsers open can hold 15–18 GB on
its own, and Ollama will quietly split a model it can't fit across CPU and GPU — roughly
ten times slower, with no error. `nvidia-smi --query-gpu=memory.free --format=csv` with no
model loaded tells you the real budget.

| Free VRAM | Model | Notes |
| --- | --- | --- |
| ~30 GB | `qwen3-vl:32b` | best quality, 21 GB, sees the schematic image |
| ~14 GB | `qwen3-vl:8b` | 6 GB, still vision-capable, ~140 tok/s |
| tight | `qwen3-vl:4b` | 3 GB |

A `-vl` model can look at the drawing, not just the netlist.

---

## Answering from your own library

Point it at your datasheets, reference books and notes, and answers come back **cited**.

```powershell
python tools\ee_kb\ee_kb.py build      # index (see tools/ee_kb/sources.example.json)
```

`run_eeschema.bat` then uses it automatically. You can also query it directly:

```powershell
python tools\ee_kb\ee_kb.py search "ground plane split"
python tools\ee_kb\ee_kb.py ask "why is my ADC losing ENOB?"
```

Your documents are read **in place** and never copied anywhere. The index holds extracts
for retrieval only, is gitignored, and stays on your machine.

**This matters more than it sounds.** Small local models state component values with
total confidence and are often wrong — one proposed a buck inductor about 36× too small.
Retrieval puts the actual formula from your own library in front of the model and gives
you a page number to check it against. Details in
[`docs/local-model-validation.md`](docs/local-model-validation.md).

---

## Building from source

`kicad-source/` is **not** stored in this repository — it is fetched and patched on demand,
so this repo stays small.

```powershell
python tools\bootstrap.py    # clone KiCad 10.0.6 and apply the integration
```

Then, from an MSYS2 UCRT64 shell:

```bash
bash tools/install_msys2_deps.sh    # one time
bash tools/build_kicad.sh --target eeschema --jobs 6
```

The whole patch is **231 added lines across 12 KiCad files**, plus the standalone sources
it pulls in. Everything else is upstream KiCad, untouched and unmodified.

### Changing it

Edit inside `kicad-source/` as normal, then capture your work back:

```powershell
python tools\make_patches.py         # kicad-source/ -> integration/
python tools\verify_integration.py   # consistency checks, no compiler needed
```

### Moving to a newer KiCad

Bump `integration/KICAD_VERSION`, delete `kicad-source/`, re-run `bootstrap.py`. Any patch
that no longer applies is reported by name. Architecture and the KiCad 9→10 API changes
already handled are in [`PROJECT_CONTEXT.md`](PROJECT_CONTEXT.md).

---

## Optional: a fine-tuned local model

`tools/lora/` builds a training set from your library and trains a LoRA that teaches
**answer method** — show the equation, substitute the numbers, sanity-check the result,
and say so when the answer isn't determinable.

Deliberately *not* facts: retrieval already handles those, and better.

```powershell
python tools\lora\make_dataset.py --limit 25 --pairs 2   # repeat until a few hundred
python tools\lora\train_lora.py --check
```

Training is a multi-hour GPU job — see [`tools/lora/README.md`](tools/lora/README.md).
It's genuinely optional; retrieval does most of the work.

---

## Also here

[`kicad_llm_assistant/`](kicad_llm_assistant/) is an older, standalone Python plugin for
the **PCB** editor — component analysis via OpenAI, written against KiCad 9. It is
unrelated to the schematic tools above and is not needed to use them. A "Behave Dark"
colour scheme ships alongside it and is usable on its own.

## Requirements

Windows 10/11, KiCad 10.0.6, and MSYS2 to build. [Ollama](https://ollama.com) for offline
use. KiCad itself is downloaded by `tools/bootstrap.py`, not shipped here.

## License

MIT for this project's own code. KiCad is GPL, so a built binary linking KiCad is GPL.

## Credits

Dark theme based on [kicad-color-schemes](https://github.com/pointhi/kicad-color-schemes).
Built against [KiCad](https://www.kicad.org/) 10.0.6.
