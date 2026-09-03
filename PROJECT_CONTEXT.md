# Architecture and maintenance notes

Developer-facing detail. For using the thing, see [README.md](README.md).

**Targets:** KiCad **10.0.6**
**Status:** builds, links and runs; all five AI dialogs live in the Tools menu

---

## 1. Why a patch set

This began as a fork, and kept whole-file copies of KiCad 9 sources to paste over the
tree. Measured against 10.0.6, doing that would have silently reverted **+2,917 / −1,126
lines** of upstream KiCad work — the copies were nine months stale. That is the argument
against hosting somebody else's editor in your own repository: you are not storing their
code, you are freezing it.

The actual change is tiny. Diffed against the exact KiCad commit it was built from, it is
**+231 / −6 lines**. So it is now stored as additive files plus a patch series, and KiCad
is fetched from upstream rather than vendored:

```
integration/
  KICAD_VERSION      KiCad tag this targets (10.0.6)
  files/             31 sources that do not exist upstream - copied verbatim
  patches/           12 patches, +231/-6 lines - everything changed inside KiCad
    BASE             the KiCad commit the patches were generated against
tools/
  bootstrap.py            clone KiCad at KICAD_VERSION, then apply
  apply_integration.py    files/ + patches/ -> kicad-source/   (--check for a dry run)
  make_patches.py         the reverse: capture kicad-source/ edits back
  verify_integration.py   static consistency checks, no compiler needed
  build_kicad.sh          configure + build (MSYS2 UCRT64)
  install_msys2_deps.sh   the dependency list KiCad 10 actually needs
kicad-source/        NOT in git - a build input, cloned on demand
```

## 2. Workflow

```powershell
python tools\bootstrap.py            # first time
# ... edit inside kicad-source/ ...
python tools\make_patches.py         # capture edits back into integration/
python tools\verify_integration.py
```

`bootstrap.py --reset` discards local KiCad edits and re-applies from scratch.

### Rebasing onto a newer KiCad

Bump `integration/KICAD_VERSION`, delete `kicad-source/`, run `bootstrap.py`. Patches that
no longer apply are reported by name; fix those by hand, then `make_patches.py`.

---

## 3. What the patches touch

| File | Lines | Purpose |
| --- | --- | --- |
| `eeschema/tools/sch_actions.{h,cpp}` | +45 | five `TOOL_ACTION`s |
| `eeschema/tools/sch_editor_control.{h,cpp}` | +63 | dialog handlers + `Go()` registration |
| `eeschema/menubar.cpp` | +8 | Tools-menu entries |
| `eeschema/CMakeLists.txt` | +19 | compile `ai/` and the AI dialogs |
| `common/CMakeLists.txt` | +2 | compile the synthwave widgets |
| `eeschema/navlib/CMakeLists.txt` | +1 | link `kicommon` (see below) |
| `common/properties/pg_cell_renderer.{h,cpp}` | +77 | dark property-grid cells on Windows |
| `eeschema/sch_edit_frame.cpp` | +12 | one call into the theme module, plus the title |
| `eeschema/widgets/panel_sch_selection_filter.cpp` | +6 | tint the filter panel |

The ~107-line synthwave block that used to be inlined in `sch_edit_frame.cpp` now lives in
`common/widgets/synthwave_theme.cpp`, cutting that file's patch to a single call.

---

## 4. KiCad 9 → 10 changes that had to be handled

| KiCad 9 | KiCad 10 |
| --- | --- |
| `m_mainToolBar` / `m_optionsToolBar` / `m_drawToolBar` | `m_tbTopMain` / `m_tbLeft` / `m_tbRight` |
| `m_selectionFilterPanel` on `SCH_EDIT_FRAME` | moved to `SCH_BASE_FRAME` |
| `SCH_EDIT_FRAME::PrintPage( cfg )` | removed — use `SCH_PRINTOUT::PrintPage( screen, dc, false )` |
| `SCH_SYMBOL::GetValue( bool, path, bool )` | gained a defaulted `aVariantName` argument |
| `PG_CELL_RENDERER::Render` swatch block | restructured under `if( !color.m_text )` |

Two link-level issues are worth knowing about:

- **`SYNTHWAVE::` must be exported.** The implementation compiles into the `kicommon`
  shared library while `pg_cell_renderer.cpp` lives in the static `libcommon`, so every
  declaration carries `KICOMMON_API`, matching how KiCad exports its own free functions in
  `include/widgets/ui_common.h`. Without it the module does not link.
- **`eeschema_navlib` has a missing dependency in stock KiCad 10.0.6.** It calls
  `SafeNavlibInit()` and `NavlibDriverCrashed()` but does not link `kicommon`, where
  `common/navlib_safe_init.cpp` defines them. Patch 0005 adds it. Not something these
  patches introduced — the header already declares both `KICOMMON_API`.

---

## 5. AI providers

`eeschema/ai/` — an `AI_PROVIDER` interface, an `AI_PROVIDER_MANAGER` singleton, four
backends. Settings persist to `ai_providers.ini` in the user config directory; the
provider and model dropdowns write to it, so it should not need hand-editing.

### Claude

Defaults to `claude-opus-5`; `claude-sonnet-5`, `claude-opus-4-8`, `claude-haiku-4-5` and
`claude-fable-5` are selectable. Sends adaptive thinking and an effort setting, and
**never sends `temperature` or `budget_tokens`** — both were removed on current models and
now return HTTP 400. Handles `stop_reason: "refusal"`, which arrives as HTTP 200. Reads
`ANTHROPIC_API_KEY` when no key is configured. `LoadSettings` rewrites retired model IDs,
so an old `ai_providers.ini` does not 404 every request.

### Ollama

Installed models are read live from `/api/tags`. Vision is inferred from the model name
(`-vl`, `llava`, `gemma3`, `minicpm-v`), which also means selecting a text-only model makes
the dialogs fall back to text context automatically.

Default is `qwen3-vl:8b` rather than the 32b deliberately: a desktop session commonly holds
15–18 GB of VRAM, and Ollama responds to a model that does not fit by silently splitting it
across CPU and GPU rather than failing — measured at 143 tok/s resident versus minutes per
answer once split.

### Prompting

`AI_CONTEXT::EngineeringPreamble()` is shared by all five dialogs. It requires the
governing equation, substituted numbers with units, a sanity check, and an explicit "cannot
be determined from what you were shown" instead of a guess. Written against measured
failures — see [docs/local-model-validation.md](docs/local-model-validation.md).

---

## 5a. Dialog UI

All five dialogs share `AI_GLOW_PANEL` from `ai_ui_components.h`. It paints the synthwave
scene into a band across the top and leaves everything below it a single flat colour, and
`AI_GLOW_PANEL::SceneBandHeight()` is the height each dialog reserves before laying
anything out. Two rules follow from that, and both were learned the hard way:

- **Do not lay controls over the band.** Scenery behind opaque widgets half-hides the art
  and drops labels onto grid lines. Reserve the band, then start the layout.
- **Labels paint their own background.** The synth labels used to be
  `wxTRANSPARENT_WINDOW` drawing no background, which only composites if the parent
  repaints underneath first. That is timing-dependent: the same label rendered in the Ask
  dialog and was invisible in the BOM Optimizer, taking the title and the
  PROVIDER/MODEL captions with it. They fill `AI_COLORS::BG_DARK` now, which is exactly
  the panel's flat colour.

There used to be five near-identical copies of that panel, one per dialog. If a sixth
dialog is added, use the shared one.

Layout follows one principle: the AI's output is the primary artefact, so it gets the
space. Every read-only output box has a non-zero sizer proportion and every dialog is
resizable — `m_issuesOutput` in the design review was pinned at 150px with proportion 0,
so enlarging the window grew the checklist above it and did nothing for the findings.

---

## 6. Verification

`tools/verify_integration.py` runs without a compiler and checks that every `.cpp` named in
a CMakeLists exists, that every source shipped is compiled by some CMakeLists, that each
`SCH_ACTIONS` member is declared, defined and reachable from a menu, that each handler is
registered via `Go()`, that every `SYNTHWAVE::`-style symbol resolves, and that each
`DIALOG_*` used has its header included at the call site.

`tools/check_secrets.py` runs as a pre-commit hook and blocks API keys and private keys.
Install it in a fresh clone with `python tools/install_hooks.py`.

---

## 7. Known gaps

1. **Only `eeschema` is built.** `tools/build_kicad.sh --target eeschema` is what is
   exercised; a full KiCad build and `cmake --install` have not been run. Running from the
   build tree needs `libkigal.dll` and `libkiapi.dll` on PATH, which `run_eeschema.bat`
   handles.
2. **`DIALOG_ASK_GEMINI` still carries its Gemini-era class and file name** even though it
   is provider-neutral. The user-facing action was renamed to `aiAssistant`; the class
   rename is deferred to avoid churn across a 45 KB file.
3. **The LoRA is unproven.** The pipeline works and the dataset builds, but no training run
   has been done, so whether it beats retrieval alone is an open question — see
   `tools/lora/README.md`.

---

## 8. Development machine notes

RTX 5090 (32 GB VRAM), Ryzen 9800X3D, 31 GB system RAM, Windows 11, MSYS2 UCRT64 with
GCC 16.1. The 31 GB of system RAM is the binding constraint on build parallelism — `-j6`
rather than `-j16`, or KiCad's translation units drive the machine into swap.
