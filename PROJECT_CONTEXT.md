# KiCad 9.0 Gemini AI Integration - Project Context

**Last Updated:** 2025-12-14 (Session 6: Git Submodule & Stability)
**Repository:** [jfalvarez1/kicad_LLM_fork](https://github.com/jfalvarez1/kicad_LLM_fork)
**Status:** Alpha / v1.0.1 (Portable Release Candidate)

## 1. Project Overview

This project integrates **Google Gemini LLM** (and other providers like OpenAI, Claude, Ollama) directly into a custom fork of **KiCad 9.0 Eeschema** (Schematic Editor).

Unlike Python plugins for Pcbnew, this is a **native C++ integration** built into the core `eeschema.exe` binary. It features a custom "Synthwave" UI theme for AI dialogs and provides real-time circuit analysis, documentation generation, and BOM optimization.

### Key Features
*   **Ask Assistant:** Chat with context-aware AI about your schematic.
*   **BOM Optimizer:** AI-driven analysis for component consolidation, cost reduction, and availability.
*   **Design Review:** Automated checklist for common circuit errors (unconnected pins, power rail mismatches, etc.).
*   **Doc Generator:** Auto-generates technical documentation and functional block diagrams.
*   **Power Analysis:** Estimates power consumption per rail.
*   **Synthwave UI:** Custom dark/neon theme for all AI dialogs with flicker-free rendering.

---

## 2. Architecture & File Structure

The project uses a **Git Submodule + Overlay** pattern to keep the repository clean and manageable.

### Directory Structure
```
root/
├── kicad-source/          # [Submodule] Official KiCad 9.0 source code (GitLab)
├── src_overlay/           # [Source of Truth] Custom C++ files and modified headers
├── kicad-custom/          # [Build Output] Where the compiled binaries are installed
├── installer_package/     # [Release] Portable distribution folder (bin/lib/share)
├── build-scripts/         # Legacy build helper scripts
├── restore_changes.py     # Script to copy src_overlay -> kicad-source
├── backup_changes.py      # Script to copy kicad-source -> src_overlay
├── build_eeschema.bat     # Primary build script for incremental changes
└── copy_eeschema.bat      # Helper to update binaries in kicad-custom/bin
```

### Workflow
1.  **Code:** You modify files in `kicad-source/`.
2.  **Build:** Run `build_eeschema.bat` to compile and install to `kicad-custom/`.
3.  **Persist:** Run `python backup_changes.py` to save your changes to `src_overlay/`.
4.  **Commit:** Commit `src_overlay/` and the `kicad-source` submodule pointer.

**Why?** This avoids forking the entire massive KiCad repo and makes it easy to rebase on newer KiCad versions.

---

## 3. Implementation Details

### AI Provider System (`eeschema/ai/`)
*   **`AI_PROVIDER_MANAGER`:** Central singleton managing the active provider.
*   **`AI_PROVIDER` Interface:** Abstract base class for all LLMs.
*   **Implementations:** `AI_PROVIDER_GEMINI`, `_OPENAI`, `_CLAUDE`, `_OLLAMA`.
*   **Config Persistence:** Settings (API keys, models, timeouts) are saved in `ai_providers.ini` via `PANEL_AI_PROVIDER`.

### UI Integration (`eeschema/dialogs/`)
*   **`SCH_EDIT_FRAME`:** Modified to include "AI Assistant" menu and toolbar actions.
*   **Dialogs:** `DIALOG_ASK_GEMINI`, `DIALOG_BOM_OPTIMIZER`, `DIALOG_DOC_GENERATOR`, etc.
*   **`SYNTHWAVE_CHECKBOX`:** Custom widget for the neon UI theme.
*   **Threading:** AI requests run in `std::thread` to keep the UI responsive.
*   **Safety:** `RequestGuard` prevents "double-click" API spam.

---

## 4. Current Status (Session 6 Achievements)

### Git & Stability
*   **Fixed `nul` issue:** Resolved Windows device name conflict preventing git operations.
*   **Submodule Setup:** Converted `kicad-source` to a proper Git submodule pointing to `https://gitlab.com/kicad/code/kicad.git`.
*   **CLI Crash Fix:** Diagnosed `node-pty` issue with Node v24 (CLI side).
*   **Backup/Restore:** Created robust python scripts to manage the overlay workflow.

### Codebase
*   **Release v1.0.1:** Binaries are stable.
*   **Async/Cancel:** All dialogs support asynchronous cancellation.
*   **Rate Limiting:** Gemini provider respects 15 RPM limit with exponential backoff.

---

## 5. How to Resume Development

### Prerequisites
*   Windows 10/11
*   MSYS2 (UCRT64 environment) installed at `C:\msys64` (or configured in `build_eeschema.bat`).
*   Python 3.10+ (for helper scripts).

### Steps
1.  **Restore Source:** If `kicad-source` is empty or fresh:
    ```powershell
    git submodule update --init --recursive
    python restore_changes.py
    ```
2.  **Build:**
    ```powershell
    .\build_eeschema.bat
    ```
    *This script sets up the MSYS2 environment, runs `ninja` in `kicad-source/build/release`, and installs to `kicad-custom`.*
3.  **Run:**
    ```powershell
    kicad-custom\bin\eeschema.exe
    ```
4.  **Save Changes:**
    If you edit any C++ files, run:
    ```powershell
    python backup_changes.py
    git add src_overlay
    git commit -m "Update AI features..."
    ```

---

## 6. Known Issues & Pending Tasks

1.  **Zip Creation Timeout:** The automated zip creation script timed out previously. Needs optimization or manual zipping of `installer_package`.
2.  **Git Description Warning:** Build log shows `git describe` warning. Cosmetic only.
3.  **Documentation:** `docs/index.html` exists but needs content expansion for end-users.
4.  **Testing:** Portable release needs validation on a clean machine (VM or Sandbox).

---

## 7. Helpful Commands

*   **Rebuild & Launch:** `build_eeschema.bat` (automatically copies and updates).
*   **Just Copy:** `copy_eeschema.bat` (if you manually built in IDE).
*   **Backup Code:** `python backup_changes.py`
*   **Restore Code:** `python restore_changes.py`