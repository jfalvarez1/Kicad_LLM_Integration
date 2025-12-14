# KiCad 9 AI Tools Installer

```
   _  ___  ____        __   ___    ___    ___  _____           __
  | |/ (_)/ ___|__ _  / /  / _ \  / _ \  / _ \|_   _|__   ___ | |___
  | ' /| | |   / _` |/ /_ | (_) || (_) || | | | | |/ _ \ / _ \| / __|
  | . \| | |__| (_| | '_ \ \__, | \__, || |_| | | | (_) | (_) | \__ \
  |_|\_\_|\____\__,_|_| |_|  /_/    /_/  \___/  |_|\___/ \___/|_|___/

           AI-Powered Schematic Analysis for KiCad 9
```

## What's Included

### AI-Powered Eeschema
A custom-built eeschema (schematic editor) with integrated AI features:

- **Ask AI Dialog** - Chat with AI about your schematic using vision + context
- **Documentation Generator** - Auto-generate technical documentation
- **BOM Optimizer** - Find alternatives, consolidate values
- **Power Analysis** - Estimate power consumption per rail
- **Design Review Checklist** - AI-generated design review items

### Multi-Provider LLM Support
- Google Gemini (default)
- OpenAI GPT-4
- Anthropic Claude
- Ollama (local models)

### Optional Synthwave Theme
A beautiful neon retrowave color scheme for all KiCad applications:
- Deep purple backgrounds
- Neon pink wires
- Cyan references and junctions
- Purple component outlines

---

## Quick Start (Windows)

### GUI Installation
1. Extract the zip file
2. Double-click **`Install_KiCad_AI.bat`**
3. Select your installation options
4. Click **INSTALL**
5. Restart KiCad

### CLI Installation
```batch
Install_KiCad_AI_CLI.bat
```

Or with options:
```batch
Install_KiCad_AI_CLI.bat --no-theme
Install_KiCad_AI_CLI.bat --theme-only
```

---

## Installation Options

| Option | Description |
|--------|-------------|
| Install AI-powered eeschema | Replaces stock eeschema.exe with AI-enabled version |
| Install Synthwave theme | Adds neon color scheme to KiCad config |
| Enable Synthwave theme | Activates the theme (can disable later in KiCad) |
| Create backup | Saves original files before modification |

---

## Requirements

- **KiCad 9.0** installed (standard installation)
- **Python 3.8+** (for running the installer)
- **Windows 10/11** (macOS/Linux support coming)

---

## AI Features Usage

After installation, access AI features in eeschema via:

**Tools > AI Assistant**

Or use the quick access toolbar buttons.

### Setting Up API Keys

1. Open eeschema
2. Go to **Tools > AI Assistant > Settings**
3. Enter your API key for your preferred provider:
   - **Gemini**: Get key from [Google AI Studio](https://aistudio.google.com/)
   - **OpenAI**: Get key from [OpenAI Platform](https://platform.openai.com/)
   - **Claude**: Get key from [Anthropic Console](https://console.anthropic.com/)
   - **Ollama**: Run locally, no key needed

### Quick Actions

| Button | Function |
|--------|----------|
| ANALYZE | Full circuit analysis |
| SUGGEST | Improvement suggestions |
| EXPLAIN | Step-by-step explanation |
| DOCS | Generate documentation |
| BOM | Optimize bill of materials |
| POWER | Power consumption analysis |
| REVIEW | Design review checklist |

---

## Synthwave Theme

### Enable/Disable

You can toggle the theme anytime:

**In KiCad:**
1. Open any KiCad application
2. **Preferences > Preferences > Colors**
3. Select "synthwave" or "user" from the dropdown

**Using Theme Patcher:**
```batch
cd theme_patcher
python kicad9_synthwave_patcher.py --disable
```

### Color Palette

| Element | Color | Hex |
|---------|-------|-----|
| Background | Deep Purple | `#0d0221` |
| Wires | Neon Pink | `#ff2975` |
| Junctions | Neon Cyan | `#00ffff` |
| References | Neon Cyan | `#00ffff` |
| Values | Mint Green | `#00ffc8` |
| Component Outline | Purple | `#9d4edd` |
| Bus | Magenta | `#ff66ff` |

---

## Package Contents

```
KiCad9_AI_Installer/
├── Install_KiCad_AI.bat        # GUI installer launcher
├── Install_KiCad_AI_CLI.bat    # CLI installer launcher
├── install_kicad_ai.py         # Main installer script
├── README.md                   # This file
├── ai_binaries/
│   ├── eeschema.exe            # AI-enabled schematic editor
│   └── _eeschema.dll           # AI features library
└── theme_patcher/
    ├── kicad9_synthwave_patcher.py   # Theme patcher script
    └── THEME_README.md               # Theme documentation
```

---

## CLI Reference

```
usage: install_kicad_ai.py [-h] [--cli] [--kicad-path PATH] [--no-backup]
                           [--no-theme] [--no-enable-theme] [--theme-only]

Options:
  --cli              Run in CLI mode (no GUI)
  --kicad-path PATH  KiCad 9 bin folder path
  --no-backup        Skip creating backup
  --no-theme         Skip theme installation
  --no-enable-theme  Install theme but do not enable
  --theme-only       Install only the theme (no AI binaries)
```

### Examples

```batch
# Install everything with GUI
Install_KiCad_AI.bat

# Install AI binaries only (no theme)
Install_KiCad_AI_CLI.bat --no-theme

# Install theme only (keep stock eeschema)
Install_KiCad_AI_CLI.bat --theme-only

# Install to custom KiCad path
Install_KiCad_AI_CLI.bat --kicad-path "D:\KiCad\9.0\bin"
```

---

## Backup & Restore

The installer automatically creates backups before modifying files.

**Backup location:**
```
C:\Program Files\KiCad\9.0\bin_backup_YYYYMMDD_HHMMSS\
```

**To restore manually:**
1. Close KiCad
2. Copy files from backup folder back to `bin`
3. Restart KiCad

---

## Troubleshooting

### AI features not appearing
1. Make sure you installed the AI binaries (not theme-only)
2. Restart KiCad completely
3. Check **Tools > AI Assistant** menu

### "Python not found" error
Install Python 3.8+ from [python.org](https://www.python.org/downloads/) and add to PATH

### Theme not applying
1. Run the theme patcher with `--install --enable`
2. Restart KiCad
3. Check **Preferences > Colors** for "synthwave" option

### KiCad crashes after install
1. Restore from backup
2. Report issue with crash details

### Can't find KiCad installation
Use `--kicad-path` to specify the path manually:
```batch
Install_KiCad_AI_CLI.bat --kicad-path "C:\Program Files\KiCad\9.0\bin"
```

---

## Uninstall

### Remove AI Features
1. Restore original eeschema.exe from backup folder
2. Or reinstall KiCad

### Remove Theme
```batch
cd theme_patcher
python kicad9_synthwave_patcher.py --disable
```
Then delete `%APPDATA%\kicad\9.0\colors\synthwave.json`

---

## License

GPL v2 - Same as KiCad

---

## Support

For issues and feature requests, please create an issue on the project repository.

### Reporting Bugs
Please include:
- Windows version
- KiCad version (Help > About)
- Error messages or screenshots
- Steps to reproduce

---

## Credits

- KiCad Project - [kicad.org](https://www.kicad.org/)
- AI Integration powered by Gemini, OpenAI, Claude, and Ollama
- Synthwave theme inspired by retrowave aesthetics
