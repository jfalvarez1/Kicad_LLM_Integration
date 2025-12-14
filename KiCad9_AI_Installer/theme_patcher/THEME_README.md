# KiCad 9 Synthwave Theme Patcher

A tool to apply a beautiful synthwave/retrowave color theme to KiCad 9's canvas and editors.

```
   _____ __  __ _   _ _____ _    _ _       __     __     ______
  / ____|\ \/ /| \ | |_   _| |  | | |      \ \   / /\   |  ____|
 | (___   \  / |  \| | | | | |__| | |  _ __ \ \_/ /  \  | |__
  \___ \   | | | . ` | | | |  __  | |_| '_ \ \   / /\ \ |  __|
  ____) |  | | | |\  | | | | |  | |   | |_) | | |/ ____ \| |____
 |_____/   |_| |_| \_| |_| |_|  |_|___|_.__/  |_/_/    \_\______|
                                    for KiCad 9
```

## Features

- **Synthwave Color Scheme** - Deep purple backgrounds with neon pink, cyan, and purple accents
- **Full Application Support** - Works with eeschema, pcbnew, gerbview, symbol editor, footprint editor, and 3D viewer
- **Optional Theme** - Enable or disable at any time
- **Per-App Control** - Apply theme to specific applications only
- **Backup & Restore** - Safe modifications with automatic backup support
- **GUI & CLI** - Both graphical and command-line interfaces

## Quick Start

### Windows (GUI)
1. Double-click `KiCad9_Synthwave_Patcher_GUI.bat`
2. Click **"Install + Enable"**
3. Restart KiCad

### Windows (CLI)
```batch
KiCad9_Synthwave_Patcher.bat --install --enable
```

### Python Direct
```bash
python kicad9_synthwave_patcher.py --install --enable
```

## Installation Options

### Install Only (without enabling)
```bash
python kicad9_synthwave_patcher.py --install
```
This installs the color scheme file but doesn't activate it. You can then enable it manually in KiCad preferences.

### Enable Theme
```bash
python kicad9_synthwave_patcher.py --enable
```

### Enable for Specific App Only
```bash
python kicad9_synthwave_patcher.py --enable --app eeschema
python kicad9_synthwave_patcher.py --enable --app pcbnew
```

### Disable Theme (Restore Defaults)
```bash
python kicad9_synthwave_patcher.py --disable
```

### Disable for Specific App
```bash
python kicad9_synthwave_patcher.py --disable --app eeschema
```

## GUI Interface

Launch the graphical interface:
```bash
python kicad9_synthwave_patcher.py --gui
```

Or on Windows, double-click `KiCad9_Synthwave_Patcher_GUI.bat`

The GUI provides:
- Checkboxes to select target applications
- One-click install and enable
- Backup and restore buttons
- Real-time status log

## Backup & Restore

### Create Backup
```bash
python kicad9_synthwave_patcher.py --backup
```
Creates a timestamped backup of your entire KiCad 9 configuration.

### List Backups
```bash
python kicad9_synthwave_patcher.py --list-backups
```

### Restore from Latest Backup
```bash
python kicad9_synthwave_patcher.py --restore
```

## Manual Theme Selection in KiCad

After installing the theme, you can also switch themes directly in KiCad:

1. Open any KiCad application (eeschema, pcbnew, etc.)
2. Go to **Preferences** → **Preferences**
3. Select **Colors** in the left panel
4. Choose from the **Color theme** dropdown:
   - `synthwave` - Neon retrowave theme
   - `user` - KiCad default theme
   - Other installed themes

## Color Palette

| Element | Color | Hex |
|---------|-------|-----|
| Background | Deep Purple | `#0d0221` |
| Wires | Neon Pink | `#ff2975` |
| Junctions | Neon Cyan | `#00ffff` |
| References | Neon Cyan | `#00ffff` |
| Values | Mint Green | `#00ffc8` |
| Component Outline | Purple | `#9d4edd` |
| Bus | Magenta | `#ff66ff` |
| Labels | Various Neons | - |
| Grid | Subtle Purple | `rgba(80,40,120,0.5)` |

## Supported Applications

| Application | Theme Support |
|-------------|---------------|
| eeschema (Schematic Editor) | Full |
| pcbnew (PCB Editor) | Full |
| gerbview (Gerber Viewer) | Full |
| Symbol Editor | Full |
| Footprint Editor | Full |
| 3D Viewer | Color scheme only |

## Requirements

- **KiCad 9.0** installed
- **Python 3.8+** (for running the patcher)
- **tkinter** (optional, for GUI - usually included with Python)

## File Locations

The patcher modifies files in your KiCad configuration directory:

| OS | Path |
|----|------|
| Windows | `%APPDATA%\kicad\9.0\` |
| macOS | `~/Library/Preferences/kicad/9.0/` |
| Linux | `~/.config/kicad/9.0/` |

### Files Modified
- `colors/synthwave.json` - Color scheme (created)
- `eeschema.json` - Schematic editor config
- `pcbnew.json` - PCB editor config
- `gerbview.json` - Gerber viewer config
- `symbol_editor.json` - Symbol editor config
- `fpedit.json` - Footprint editor config

## Troubleshooting

### Theme not appearing
1. Make sure you ran `--install` before `--enable`
2. Restart KiCad after applying changes
3. Check if the theme appears in Preferences → Colors

### KiCad config not found
Specify the path manually:
```bash
python kicad9_synthwave_patcher.py --config-path "C:\path\to\kicad\9.0" --install --enable
```

### Restore original settings
```bash
python kicad9_synthwave_patcher.py --restore
```
Or manually change the theme in KiCad Preferences → Colors → select "user"

### GUI not launching
If tkinter is not installed:
```bash
# Use CLI instead
python kicad9_synthwave_patcher.py --install --enable
```

## Command Reference

```
usage: kicad9_synthwave_patcher.py [-h] [--version] [--install] [--enable]
                                   [--disable] [--backup] [--restore]
                                   [--list-backups] [--gui] [--app APP]
                                   [--config-path CONFIG_PATH]

Options:
  --install          Install synthwave color scheme file
  --enable           Enable synthwave theme for all/selected apps
  --disable          Disable synthwave theme (restore defaults)
  --backup           Create configuration backup
  --restore          Restore from latest backup
  --list-backups     List available backups
  --gui              Launch GUI interface
  --app APP          Target specific app (eeschema, pcbnew, etc.)
  --config-path PATH Custom KiCad config path
  --version          Show version
  --help             Show help
```

## License

GPL v2 - Same as KiCad

## Credits

Part of the KiCad AI Tools Project
