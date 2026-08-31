# KiCad LLM Assistant — Synthwave Edition

An LLM assistant built natively into KiCad's schematic editor, targeting **KiCad 10.0.6**.
Not a Python plugin: the dialogs are C++ compiled into `eeschema.exe`, so they can read the
live schematic, screenshot the canvas, and restyle KiCad's own UI.

| Tools menu | What it does |
| --- | --- |
| **AI Assistant…** | Context-aware chat about the open schematic, with vision |
| **AI Documentation Generator…** | Technical docs, block diagrams, functional descriptions |
| **AI BOM Optimizer…** | Consolidation, cost and availability analysis |
| **AI Power Analysis…** | Per-rail consumption and thermal estimates |
| **AI Design Review…** | Automated checklist for common circuit errors |

Providers: **Claude**, Gemini, OpenAI, and **Ollama** for fully offline use.

---

## Building

`kicad-source/` is not stored in this repo — it is fetched on demand and patched.

```powershell
python tools\bootstrap.py     # clone KiCad 10.0.6, apply integration/
```

Then configure and build KiCad as usual (MSYS2/UCRT64 or MSVC + vcpkg). With 32 GB of
system RAM, cap parallelism around `-j6`; KiCad's C++ is memory-hungry per translation unit.

### Changing the integration

The fork is **231 added lines across 11 KiCad files**, plus 31 additive sources. Edit inside
`kicad-source/` as normal, then capture your work back:

```powershell
python tools\make_patches.py        # kicad-source/ -> integration/
python tools\verify_integration.py  # static checks, no compiler needed
```

### Moving to a newer KiCad

Bump `integration/KICAD_VERSION`, delete `kicad-source/`, re-run `bootstrap.py`. Any patch
that no longer applies is reported by name; fix those files by hand and re-run
`make_patches.py`. See `PROJECT_CONTEXT.md` for the architecture and the KiCad 9→10 API
drift that was already handled.

---

## Providers

Configured under **Tools ▸ AI Assistant ▸ Config**; persisted to `ai_providers.ini` in your
KiCad config directory.

### Claude

Defaults to `claude-opus-5`, with `claude-sonnet-5`, `claude-opus-4-8`, `claude-haiku-4-5`
and `claude-fable-5` selectable. Sends adaptive thinking and a high effort setting. The API
key can come from the config dialog or the `ANTHROPIC_API_KEY` environment variable.

### Ollama — fully offline

Point it at a local Ollama daemon; installed models are discovered from `/api/tags`.

> **Check your free VRAM before picking a model.** A desktop session with several Chrome or
> Electron apps open can hold well over 15 GB of VRAM on its own, and Ollama will silently
> split a model it cannot fit across CPU and GPU — which is roughly an order of magnitude
> slower rather than an error. `nvidia-smi --query-gpu=memory.free --format=csv` with no
> model loaded tells you the real budget; `ollama ps` shows the split it actually chose.

| Free VRAM | Suggested model | Notes |
| --- | --- | --- |
| ~30 GB (browsers closed) | `qwen3-vl:32b` | best quality, 21 GB, vision + STEM reasoning |
| ~14 GB (normal desktop) | `qwen3-vl:8b` | 6.1 GB, comfortable headroom, still vision-capable |
| tight | `qwen3-vl:4b` | 3.3 GB |

Vision matters here: the assistant can send the schematic canvas as an image, so a `-vl`
model sees the circuit rather than only its netlist text.

---

## Local EE knowledge base (`tools/ee_kb/`)

Retrieval over your own datasheets, reference works and study notes — entirely offline,
answers cited back to the page they came from.

```powershell
python tools\ee_kb\ee_kb.py build                      # index the sources
python tools\ee_kb\ee_kb.py search "ground plane split"
python tools\ee_kb\ee_kb.py ask "why is my ADC losing ENOB?"
python tools\ee_kb\ee_kb.py stats
```

Sources are declared in `tools/ee_kb/sources.json`; drop new PDFs into a listed folder and
re-run `build` (unchanged files are skipped by hash). The index references your files in
place and stores extracts for retrieval only — nothing is uploaded and nothing is
redistributed.

Retrieval rather than fine-tuning is deliberate for this job: recalling an exact spec,
pinout or curve is what retrieval is good at, while a fine-tune paraphrases numbers from
memory and states them confidently. A fine-tune is still worth adding later for *style* —
how a design review should be structured — trained on synthetic Q&A rather than raw book
text.

---

## Also in this repo

- `kicad_llm_assistant/` — the older Python action plugin for Pcbnew (OpenAI, component
  analysis). Independent of the C++ fork.
- `dark_theme/behave-dark.json` — "Behave Dark" colour scheme; copy to
  `%APPDATA%\kicad\<ver>\colors\` and pick it under Preferences ▸ Colors.
- `legacy/` — one-shot patch scripts from the KiCad 9 era, kept for reference. They contain
  hardcoded paths from a previous machine and are not part of the current workflow.

## License

MIT for this project's own code. KiCad itself is GPL — a built binary that links KiCad is
subject to the GPL.

## Credits

- Dark theme based on [kicad-color-schemes](https://github.com/pointhi/kicad-color-schemes)
- [KiCad Developer Documentation](https://dev-docs.kicad.org/)
