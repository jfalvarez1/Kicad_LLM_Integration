# KiCad LLM Integration — Project Context

**Last updated:** 2026-08-31 (Session 7: KiCad 10 rebase, patch-set architecture, Claude + local models)
**Repository:** [jfalvarez1/Kicad_LLM_Integration](https://github.com/jfalvarez1/Kicad_LLM_Integration)
**Targets:** KiCad **10.0.6** (was 9.0)
**Status:** Rebased onto KiCad 10; not yet compiled (no toolchain installed on the dev box — see §6)

---

## 1. What this is

A native C++ fork of KiCad's schematic editor (Eeschema) with an LLM assistant built into
the binary — not a Python plugin. Five AI dialogs plus a "synthwave" neon theme.

| Feature | Menu entry |
| --- | --- |
| Context-aware chat about the schematic | Tools ▸ AI Assistant… |
| Documentation / block-diagram generation | Tools ▸ AI Documentation Generator… |
| BOM consolidation, cost and availability | Tools ▸ AI BOM Optimizer… |
| Power rail and thermal estimates | Tools ▸ AI Power Analysis… |
| Automated design-review checklist | Tools ▸ AI Design Review… |

Providers: **Claude** (Anthropic), Gemini, OpenAI, and **Ollama** for fully offline use.

---

## 2. Architecture — patch set, not overlay

The old `src_overlay/` held whole-file copies of KiCad 9 sources. Restoring them over a
newer KiCad silently reverted upstream work — measured at **+2,917 / −1,126 lines** of
KiCad 9→10 changes that a blind copy would have destroyed. The actual fork is far smaller,
so it is now stored as additive files plus a patch series:

```
integration/
  KICAD_VERSION      the KiCad tag this fork targets (currently 10.0.6)
  files/             31 additive sources that do not exist upstream — copied verbatim
  patches/           11 patches, +232/−6 lines total — everything we change in KiCad itself
    BASE             the KiCad commit the patches were generated against
tools/
  bootstrap.py       clone KiCad at KICAD_VERSION, then apply the integration
  apply_integration.py   files/ + patches/ -> kicad-source/   (--check for a dry run)
  make_patches.py    the reverse: capture kicad-source/ edits back into integration/
  verify_integration.py  static consistency checks (see §5)
kicad-source/        NOT in git — a build input, cloned by bootstrap.py
legacy/              one-shot patch scripts from the KiCad 9 era, kept for reference only
```

**The entire fork is 232 added lines across 11 KiCad files.** Everything else is additive.

### Workflow

```powershell
python tools\bootstrap.py            # first time: clone KiCad 10.0.6 + apply
# ... edit inside kicad-source/ ...
python tools\make_patches.py         # capture your edits back into integration/
python tools\verify_integration.py   # sanity check
git add integration && git commit
```

`bootstrap.py --reset` discards local KiCad edits and re-applies from scratch.

### Rebasing onto a newer KiCad

1. Bump `integration/KICAD_VERSION`, delete `kicad-source/`, run `tools\bootstrap.py`.
2. Whatever fails to apply is reported per patch; fix those files by hand in
   `kicad-source/`, then `make_patches.py` to re-capture.

---

## 3. What the patches touch

| File | Lines | Purpose |
| --- | --- | --- |
| `eeschema/tools/sch_actions.{h,cpp}` | +45 | five `TOOL_ACTION`s |
| `eeschema/tools/sch_editor_control.{h,cpp}` | +63 | dialog handlers + `Go()` registration |
| `eeschema/menubar.cpp` | +8 | Tools-menu entries |
| `eeschema/CMakeLists.txt` | +19 | compile `ai/` and the AI dialogs |
| `common/CMakeLists.txt` | +2 | compile the synthwave widgets |
| `common/properties/pg_cell_renderer.{h,cpp}` | +77 | dark property-grid cells on Windows |
| `eeschema/sch_edit_frame.cpp` | +12 | one call into the theme module, plus the title |
| `eeschema/widgets/panel_sch_selection_filter.cpp` | +6 | tint the filter panel |

> **The CMake wiring was missing entirely from the old `src_overlay/`.** `backup_changes.py`
> listed both CMakeLists files but neither was ever copied, so a fresh clone could not build:
> none of the AI sources were registered. That is fixed and now covered by
> `verify_integration.py`.

### KiCad 9 → 10 API drift that had to be handled

| KiCad 9 | KiCad 10 |
| --- | --- |
| `m_mainToolBar` | `m_tbTopMain` |
| `m_optionsToolBar` | `m_tbLeft` |
| `m_drawToolBar` | `m_tbRight` |
| — | `m_tbTopAux` (new) |
| `m_selectionFilterPanel` on `SCH_EDIT_FRAME` | moved to `SCH_BASE_FRAME` |
| `GetValue( bool, path, bool )` | gained a 4th `aVariantName` arg (defaulted — calls still compile) |
| `PG_CELL_RENDERER::Render` colour-swatch block | restructured under `if( !color.m_text )` |

The ~107-line inline synthwave block that used to live in `sch_edit_frame.cpp` was
extracted into `common/widgets/synthwave_theme.cpp`, reducing that file's patch to a
single call. `PG_CELL_RENDERER`'s palette accessors are now thin forwarders to
`SYNTHWAVE::` so existing call sites keep working.

---

## 4. AI providers

`eeschema/ai/` — `AI_PROVIDER` interface, `AI_PROVIDER_MANAGER` singleton, four backends.
Settings persist to `ai_providers.ini` in the user config dir.

### Claude (`ai_provider_claude.cpp`)

- Models: `claude-opus-5` (default), `claude-sonnet-5`, `claude-opus-4-8`,
  `claude-haiku-4-5`, `claude-fable-5`.
- Sends `thinking: {type: "adaptive"}` and `output_config: {effort: "high"}` for
  current-generation models.
- **Never sends `temperature` or `budget_tokens`** — both were removed and now return
  HTTP 400 on these models. `m_config.temperature` is retained only for the settings UI.
- Handles `stop_reason: "refusal"` (arrives as HTTP 200) and `max_tokens` truncation.
- API key falls back to the `ANTHROPIC_API_KEY` environment variable.
- `AI_PROVIDER_MANAGER::LoadSettings` rewrites retired model IDs (e.g. the old
  `claude-sonnet-4-20250514` this fork used to ship) to the current default, so an
  existing `ai_providers.ini` does not 404 every request.

### Ollama — offline (`ai_provider_ollama.cpp`)

- Default model `qwen3-vl:32b`: vision + step-by-step STEM reasoning, ~21 GB, fits a
  32 GB card entirely in VRAM. Verified running under Ollama 0.24.0.
- Installed models are read live from `/api/tags`; the hardcoded list is only a fallback
  for when the daemon is down.
- Vision detection now recognises `-vl`, `gemma3` and `minicpm-v` alongside llava.

---

## 5. Verification

`tools/verify_integration.py` runs without a compiler and checks:

1. every `.cpp` named in a CMakeLists exists on disk;
2. every additive `.cpp` we ship is compiled by some CMakeLists;
3. each `SCH_ACTIONS` member is declared, defined, and reachable from a menu;
4. each `SCH_EDITOR_CONTROL` handler is declared, defined and registered via `Go()`;
5. every `SYNTHWAVE::` symbol used is declared and defined;
6. each `DIALOG_*` used has its header included at the call site.

Currently reports **no problems**.

---

## 6. Known gaps / next steps

1. **Not yet compiled.** The dev box has Visual Studio 2022, CMake and Ninja, but MSYS2 is
   a bare install (zero packages in `ucrt64`), so there is no wxWidgets/OCC/ngspice yet.
   A full KiCad build needs that dependency set installed first. The patches apply cleanly
   and pass static verification; actual compilation is unproven.
2. The five dialogs (~300 KB of C++) were written against KiCad 9. The symbol/context APIs
   they use were checked against KiCad 10 and survive, but only a real build will confirm
   the rest.
3. `DIALOG_ASK_GEMINI` still carries its Gemini-era class and file name even though it is
   provider-neutral. The user-facing action was renamed to `aiAssistant`; the class rename
   is deferred to avoid churn in a 45 KB file.
4. EE domain knowledge (local RAG over datasheets / textbooks, plus an optional LoRA for
   style) is planned but not started — see the separate plan.

---

## 7. Dev machine

RTX 5090 (32 GB VRAM), Ryzen 9800X3D (8c/16t), **31 GB system RAM**, Windows 11.
KiCad 10.0 and 9.0 both installed. The 31 GB of system RAM is the binding constraint:
keep local models fully in VRAM and cap build parallelism around `-j6`.
