#!/usr/bin/env python3
"""
KiCad 9 Synthwave Theme Patcher
===============================
A comprehensive tool to apply synthwave/retrowave theming to KiCad 9.

Features:
- Install synthwave color scheme for canvas elements
- Apply theme to eeschema, pcbnew, gerbview, and 3D viewer
- Backup and restore original settings
- GUI and CLI interfaces
- Windows/Linux/macOS support

Author: KiCad AI Tools Project
License: GPL v2
"""

import os
import sys
import json
import shutil
import argparse
from datetime import datetime
from pathlib import Path
from typing import Dict, Optional, List, Tuple

# Version info
VERSION = "1.0.0"
PROGRAM_NAME = "KiCad 9 Synthwave Patcher"

# ============================================================================
# SYNTHWAVE COLOR DEFINITIONS
# ============================================================================

# Core synthwave palette
SYNTH_COLORS = {
    # Backgrounds
    "bg_dark": "rgb(13, 2, 33)",           # Deep purple-black
    "bg_mid": "rgb(40, 15, 80)",            # Mid purple
    "bg_light": "rgb(60, 25, 100)",         # Light purple

    # Neon accents
    "neon_pink": "rgb(255, 41, 117)",       # Hot pink
    "neon_cyan": "rgb(0, 255, 255)",        # Electric cyan
    "neon_purple": "rgb(157, 78, 221)",     # Neon purple
    "neon_magenta": "rgb(255, 102, 255)",   # Bright magenta
    "neon_green": "rgb(0, 255, 200)",       # Mint/teal
    "neon_yellow": "rgb(255, 230, 109)",    # Warm yellow
    "neon_orange": "rgb(255, 180, 100)",    # Sunset orange

    # UI elements
    "grid": "rgba(80, 40, 120, 0.502)",     # Subtle purple grid
    "grid_axes": "rgba(120, 60, 160, 0.800)", # Brighter axes
    "selection": "rgba(0, 255, 255, 0.5)",  # Cyan selection
    "shadow": "rgba(100, 50, 150, 0.502)",  # Purple shadow

    # Text
    "text_primary": "rgb(252, 252, 252)",   # White text
    "text_secondary": "rgb(200, 200, 200)", # Light gray
}

# ============================================================================
# COLOR SCHEME GENERATOR
# ============================================================================

def generate_synthwave_color_scheme() -> Dict:
    """Generate a complete KiCad 9 synthwave color scheme."""
    return {
        "meta": {
            "filename": "synthwave",
            "name": "Synthwave",
            "version": 5
        },
        "schematic": {
            "anchor": SYNTH_COLORS["neon_pink"],
            "aux_items": SYNTH_COLORS["text_primary"],
            "background": SYNTH_COLORS["bg_dark"],
            "brightened": "rgb(255, 0, 255)",
            "bus": SYNTH_COLORS["neon_magenta"],
            "bus_junction": SYNTH_COLORS["neon_magenta"],
            "component_body": "rgba(40, 15, 80, 0.800)",
            "component_outline": SYNTH_COLORS["neon_purple"],
            "cursor": SYNTH_COLORS["text_primary"],
            "dnp_marker": "rgba(220, 9, 13, 0.851)",
            "erc_error": "rgb(255, 0, 64)",
            "erc_exclusion": "rgba(194, 194, 194, 0.800)",
            "erc_warning": "rgb(255, 200, 0)",
            "excluded_from_sim": "rgba(194, 194, 194, 0.949)",
            "fields": SYNTH_COLORS["neon_cyan"],
            "grid": SYNTH_COLORS["grid"],
            "grid_axes": SYNTH_COLORS["grid_axes"],
            "hidden": "rgba(100, 100, 100, 0.502)",
            "hovered": "rgb(0, 0, 255)",
            "junction": SYNTH_COLORS["neon_cyan"],
            "label_global": SYNTH_COLORS["neon_magenta"],
            "label_hier": SYNTH_COLORS["neon_orange"],
            "label_local": SYNTH_COLORS["neon_green"],
            "lib_body": "rgba(40, 15, 80, 0.8)",
            "lib_outline": SYNTH_COLORS["neon_purple"],
            "net_name": SYNTH_COLORS["neon_cyan"],
            "netclass_flag": "rgb(72, 72, 72)",
            "no_connect": SYNTH_COLORS["neon_pink"],
            "note": SYNTH_COLORS["neon_yellow"],
            "note_background": "rgba(0, 0, 0, 0.000)",
            "note_bg": "rgba(40, 15, 80, 0.6)",
            "op_current": SYNTH_COLORS["neon_orange"],
            "op_currents": "rgb(224, 0, 12)",
            "op_voltage": SYNTH_COLORS["neon_green"],
            "op_voltages": "rgb(132, 0, 50)",
            "override_item_colors": False,
            "page_limits": "rgba(80, 40, 120, 0.302)",
            "pin": SYNTH_COLORS["neon_pink"],
            "pin_name": SYNTH_COLORS["neon_cyan"],
            "pin_number": SYNTH_COLORS["neon_magenta"],
            "private_note": SYNTH_COLORS["neon_orange"],
            "reference": SYNTH_COLORS["neon_cyan"],
            "rule_area": "rgb(255, 0, 0)",
            "schematic_page_1": SYNTH_COLORS["neon_pink"],
            "schematic_page_2": SYNTH_COLORS["neon_cyan"],
            "schematic_page_3": SYNTH_COLORS["neon_purple"],
            "schematic_page_4": SYNTH_COLORS["neon_yellow"],
            "schematic_page_5": SYNTH_COLORS["neon_green"],
            "schematic_page_6": SYNTH_COLORS["neon_magenta"],
            "schematic_page_7": SYNTH_COLORS["neon_orange"],
            "schematic_page_8": "rgb(200, 100, 255)",
            "selection": SYNTH_COLORS["selection"],
            "shadow": SYNTH_COLORS["shadow"],
            "sheet": SYNTH_COLORS["neon_purple"],
            "sheet_background": "rgba(30, 10, 60, 0.800)",
            "sheet_fields": SYNTH_COLORS["neon_yellow"],
            "sheet_filename": SYNTH_COLORS["neon_orange"],
            "sheet_label": SYNTH_COLORS["neon_magenta"],
            "sheet_name": SYNTH_COLORS["neon_cyan"],
            "unit_binder": SYNTH_COLORS["neon_pink"],
            "value": SYNTH_COLORS["neon_green"],
            "wire": SYNTH_COLORS["neon_pink"],
            "worksheet": SYNTH_COLORS["neon_purple"]
        },
        "board": {
            "anchor": SYNTH_COLORS["neon_pink"],
            "aux_items": "rgb(255, 255, 255)",
            "b_adhes": SYNTH_COLORS["neon_purple"],
            "b_crtyd": SYNTH_COLORS["neon_magenta"],
            "b_fab": SYNTH_COLORS["neon_green"],
            "b_mask": "rgba(0, 150, 150, 0.600)",
            "b_paste": "rgba(100, 200, 200, 0.902)",
            "b_silks": SYNTH_COLORS["neon_cyan"],
            "background": SYNTH_COLORS["bg_dark"],
            "cmts_user": SYNTH_COLORS["neon_yellow"],
            "conflicts_shadow": "rgba(255, 0, 5, 0.502)",
            "copper": {
                "b": SYNTH_COLORS["neon_cyan"],
                "f": SYNTH_COLORS["neon_pink"],
                "in1": SYNTH_COLORS["neon_purple"],
                "in2": SYNTH_COLORS["neon_magenta"],
                "in3": SYNTH_COLORS["neon_green"],
                "in4": SYNTH_COLORS["neon_yellow"],
                "in5": "rgb(255, 180, 100)",
                "in6": "rgb(200, 100, 255)",
                "in7": "rgb(100, 255, 200)",
                "in8": "rgb(255, 100, 200)",
                "in9": "rgb(200, 255, 100)",
                "in10": "rgb(255, 180, 100)",
                "in11": "rgb(200, 100, 255)",
                "in12": "rgb(100, 255, 200)",
                "in13": "rgb(255, 100, 200)",
                "in14": "rgb(200, 255, 100)",
                "in15": "rgb(100, 200, 255)",
                "in16": "rgb(255, 200, 100)",
                "in17": "rgb(150, 100, 255)",
                "in18": "rgb(100, 255, 150)",
                "in19": "rgb(255, 150, 100)",
                "in20": "rgb(100, 150, 255)",
                "in21": "rgb(255, 100, 150)",
                "in22": "rgb(150, 255, 100)",
                "in23": "rgb(100, 255, 255)",
                "in24": "rgb(255, 100, 255)",
                "in25": "rgb(255, 255, 100)",
                "in26": "rgb(100, 100, 255)",
                "in27": "rgb(255, 100, 100)",
                "in28": "rgb(100, 255, 100)",
                "in29": "rgb(200, 200, 255)",
                "in30": "rgb(255, 200, 200)"
            },
            "cursor": "rgb(255, 255, 255)",
            "drc_error": "rgba(255, 0, 64, 0.800)",
            "drc_exclusion": "rgba(150, 150, 150, 0.800)",
            "drc_warning": "rgba(255, 200, 0, 0.800)",
            "dwgs_user": SYNTH_COLORS["neon_purple"],
            "eco1_user": SYNTH_COLORS["neon_green"],
            "eco2_user": SYNTH_COLORS["neon_orange"],
            "edge_cuts": SYNTH_COLORS["neon_yellow"],
            "f_adhes": SYNTH_COLORS["neon_purple"],
            "f_crtyd": SYNTH_COLORS["neon_magenta"],
            "f_fab": SYNTH_COLORS["neon_green"],
            "f_mask": "rgba(150, 0, 150, 0.600)",
            "f_paste": "rgba(200, 100, 100, 0.902)",
            "f_silks": SYNTH_COLORS["neon_pink"],
            "footprint_text_invisible": "rgba(100, 100, 100, 0.5)",
            "grid": SYNTH_COLORS["grid"],
            "grid_axes": SYNTH_COLORS["grid_axes"],
            "locked_shadow": "rgba(255, 38, 226, 0.502)",
            "margin": SYNTH_COLORS["neon_magenta"],
            "microvia": SYNTH_COLORS["neon_green"],
            "no_connect": SYNTH_COLORS["neon_pink"],
            "non_plated": SYNTH_COLORS["neon_yellow"],
            "pad_back": SYNTH_COLORS["neon_cyan"],
            "pad_front": SYNTH_COLORS["neon_pink"],
            "pad_net_names": "rgba(255, 255, 255, 0.902)",
            "pad_plated_hole": SYNTH_COLORS["neon_yellow"],
            "pad_through_hole": SYNTH_COLORS["neon_yellow"],
            "page_limits": "rgba(80, 40, 120, 0.302)",
            "plated_hole": SYNTH_COLORS["neon_yellow"],
            "ratsnest": "rgba(255, 255, 255, 0.400)",
            "track_net_names": "rgba(255, 255, 255, 0.702)",
            "user_1": SYNTH_COLORS["neon_pink"],
            "user_2": SYNTH_COLORS["neon_cyan"],
            "user_3": SYNTH_COLORS["neon_purple"],
            "user_4": SYNTH_COLORS["neon_yellow"],
            "user_5": SYNTH_COLORS["neon_green"],
            "user_6": SYNTH_COLORS["neon_magenta"],
            "user_7": "rgb(255, 180, 100)",
            "user_8": "rgb(200, 100, 255)",
            "user_9": "rgb(100, 255, 200)",
            "via_blind_buried": SYNTH_COLORS["neon_purple"],
            "via_hole": SYNTH_COLORS["bg_dark"],
            "via_hole_walls": "rgb(236, 236, 236)",
            "via_micro": SYNTH_COLORS["neon_green"],
            "via_net_names": "rgba(50, 50, 50, 0.902)",
            "via_through": SYNTH_COLORS["neon_yellow"],
            "worksheet": SYNTH_COLORS["neon_purple"]
        },
        "3d_viewer": {
            "background_bottom": SYNTH_COLORS["bg_dark"],
            "background_top": SYNTH_COLORS["bg_mid"],
            "board": "rgb(30, 10, 60)",
            "copper": "rgb(255, 180, 100)",
            "silkscreen_bottom": SYNTH_COLORS["neon_cyan"],
            "silkscreen_top": SYNTH_COLORS["neon_pink"],
            "soldermask_bottom": "rgba(0, 100, 100, 0.800)",
            "soldermask_top": "rgba(100, 0, 100, 0.800)",
            "solderpaste": "rgb(200, 200, 200)"
        },
        "gerbview": {
            "axes": SYNTH_COLORS["neon_purple"],
            "background": SYNTH_COLORS["bg_dark"],
            "dcodes": "rgb(255, 255, 255)",
            "drawingsheet": SYNTH_COLORS["neon_purple"],
            "grid": SYNTH_COLORS["grid"],
            "layers": [
                SYNTH_COLORS["neon_pink"],
                SYNTH_COLORS["neon_cyan"],
                SYNTH_COLORS["neon_purple"],
                SYNTH_COLORS["neon_magenta"],
                SYNTH_COLORS["neon_green"],
                SYNTH_COLORS["neon_yellow"],
                SYNTH_COLORS["neon_orange"],
                "rgb(200, 100, 255)",
                "rgb(242, 237, 161)",
                "rgb(141, 203, 129)",
                "rgb(237, 124, 51)",
                "rgb(91, 195, 235)",
                "rgb(247, 111, 142)",
                "rgb(77, 127, 196)",
                "rgb(200, 52, 52)",
                "rgb(127, 200, 127)"
            ] * 4,  # Repeat for all 60+ layers
            "negative_objects": "rgba(13, 2, 33, 0.800)",
            "page_limits": "rgba(80, 40, 120, 0.302)",
            "worksheet": "rgb(0, 0, 132)"
        }
    }


# ============================================================================
# PATH DETECTION
# ============================================================================

def get_kicad_config_path() -> Optional[Path]:
    """Detect KiCad 9 configuration directory."""
    if sys.platform == "win32":
        # Windows: %APPDATA%\kicad\9.0
        appdata = os.environ.get("APPDATA")
        if appdata:
            path = Path(appdata) / "kicad" / "9.0"
            if path.exists():
                return path
    elif sys.platform == "darwin":
        # macOS: ~/Library/Preferences/kicad/9.0
        path = Path.home() / "Library" / "Preferences" / "kicad" / "9.0"
        if path.exists():
            return path
    else:
        # Linux: ~/.config/kicad/9.0
        path = Path.home() / ".config" / "kicad" / "9.0"
        if path.exists():
            return path

    return None


def get_kicad_colors_path(config_path: Path) -> Path:
    """Get the colors directory path."""
    return config_path / "colors"


# ============================================================================
# BACKUP & RESTORE
# ============================================================================

def create_backup(config_path: Path) -> Path:
    """Create a backup of current KiCad configuration."""
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    backup_dir = config_path.parent / f"9.0_backup_{timestamp}"

    print(f"Creating backup at: {backup_dir}")
    shutil.copytree(config_path, backup_dir)

    return backup_dir


def list_backups(config_path: Path) -> List[Path]:
    """List available backups."""
    parent = config_path.parent
    backups = []
    for item in parent.iterdir():
        if item.is_dir() and item.name.startswith("9.0_backup_"):
            backups.append(item)
    return sorted(backups, reverse=True)


def restore_backup(backup_path: Path, config_path: Path) -> bool:
    """Restore from a backup."""
    try:
        if config_path.exists():
            shutil.rmtree(config_path)
        shutil.copytree(backup_path, config_path)
        return True
    except Exception as e:
        print(f"Error restoring backup: {e}")
        return False


# ============================================================================
# THEME APPLICATION
# ============================================================================

def install_color_scheme(colors_path: Path) -> bool:
    """Install the synthwave color scheme."""
    try:
        colors_path.mkdir(parents=True, exist_ok=True)
        scheme_path = colors_path / "synthwave.json"

        scheme = generate_synthwave_color_scheme()

        with open(scheme_path, 'w', encoding='utf-8') as f:
            json.dump(scheme, f, indent=2)

        print(f"Installed color scheme: {scheme_path}")
        return True
    except Exception as e:
        print(f"Error installing color scheme: {e}")
        return False


def apply_theme_to_config(config_path: Path, app_name: str, enable: bool = True) -> bool:
    """Apply synthwave theme to a KiCad app configuration."""
    config_file = config_path / f"{app_name}.json"

    if not config_file.exists():
        print(f"Config file not found: {config_file}")
        return False

    try:
        with open(config_file, 'r', encoding='utf-8') as f:
            config = json.load(f)

        theme_name = "synthwave" if enable else "user"

        # Apply to appearance settings
        if "appearance" in config:
            config["appearance"]["color_theme"] = theme_name

        # Special handling for plot settings
        if "plot" in config:
            config["plot"]["color_theme"] = theme_name

        with open(config_file, 'w', encoding='utf-8') as f:
            json.dump(config, f, indent=2)

        status = "enabled" if enable else "disabled"
        print(f"Synthwave theme {status} for: {app_name}")
        return True
    except Exception as e:
        print(f"Error applying theme to {app_name}: {e}")
        return False


def apply_to_all_apps(config_path: Path, enable: bool = True) -> Dict[str, bool]:
    """Apply synthwave theme to all KiCad apps."""
    apps = ["eeschema", "pcbnew", "gerbview", "symbol_editor", "fpedit"]
    results = {}

    for app in apps:
        results[app] = apply_theme_to_config(config_path, app, enable)

    return results


# ============================================================================
# CLI INTERFACE
# ============================================================================

def cli_main():
    """Command-line interface."""
    parser = argparse.ArgumentParser(
        description=f"{PROGRAM_NAME} v{VERSION}",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  %(prog)s --install           Install synthwave theme
  %(prog)s --enable            Enable synthwave theme for all apps
  %(prog)s --disable           Disable synthwave theme (restore defaults)
  %(prog)s --backup            Create a backup
  %(prog)s --restore           Restore from latest backup
  %(prog)s --gui               Launch GUI interface
        """
    )

    parser.add_argument('--version', action='version', version=f'{PROGRAM_NAME} {VERSION}')
    parser.add_argument('--install', action='store_true', help='Install synthwave color scheme')
    parser.add_argument('--enable', action='store_true', help='Enable synthwave theme for all apps')
    parser.add_argument('--disable', action='store_true', help='Disable synthwave theme')
    parser.add_argument('--backup', action='store_true', help='Create configuration backup')
    parser.add_argument('--restore', action='store_true', help='Restore from latest backup')
    parser.add_argument('--list-backups', action='store_true', help='List available backups')
    parser.add_argument('--gui', action='store_true', help='Launch GUI interface')
    parser.add_argument('--app', type=str, help='Target specific app (eeschema, pcbnew, etc.)')
    parser.add_argument('--config-path', type=str, help='Custom KiCad config path')

    args = parser.parse_args()

    # Detect config path
    if args.config_path:
        config_path = Path(args.config_path)
    else:
        config_path = get_kicad_config_path()

    if not config_path or not config_path.exists():
        print("ERROR: KiCad 9 configuration directory not found!")
        print("Please specify --config-path or ensure KiCad 9 is installed.")
        sys.exit(1)

    print(f"KiCad 9 config path: {config_path}")

    # Handle GUI mode
    if args.gui or len(sys.argv) == 1:
        launch_gui(config_path)
        return

    # Handle CLI actions
    if args.backup:
        backup_path = create_backup(config_path)
        print(f"Backup created: {backup_path}")

    if args.list_backups:
        backups = list_backups(config_path)
        if backups:
            print("\nAvailable backups:")
            for b in backups:
                print(f"  - {b.name}")
        else:
            print("No backups found.")

    if args.restore:
        backups = list_backups(config_path)
        if backups:
            if restore_backup(backups[0], config_path):
                print(f"Restored from: {backups[0].name}")
            else:
                print("Restore failed!")
        else:
            print("No backups available to restore.")

    if args.install:
        colors_path = get_kicad_colors_path(config_path)
        install_color_scheme(colors_path)

    if args.enable:
        if args.app:
            apply_theme_to_config(config_path, args.app, True)
        else:
            apply_to_all_apps(config_path, True)

    if args.disable:
        if args.app:
            apply_theme_to_config(config_path, args.app, False)
        else:
            apply_to_all_apps(config_path, False)


# ============================================================================
# GUI INTERFACE
# ============================================================================

def launch_gui(config_path: Path):
    """Launch the graphical user interface."""
    try:
        import tkinter as tk
        from tkinter import ttk, messagebox, filedialog
    except ImportError:
        print("ERROR: tkinter not available. Please use CLI mode.")
        print("Install tkinter or run with --install --enable")
        sys.exit(1)

    class SynthwavePatcherGUI:
        def __init__(self, root, config_path):
            self.root = root
            self.config_path = config_path
            self.root.title(f"{PROGRAM_NAME} v{VERSION}")
            self.root.geometry("600x700")
            self.root.resizable(True, True)

            # Apply dark theme
            self.setup_dark_theme()
            self.create_widgets()

        def setup_dark_theme(self):
            """Configure dark theme for tkinter."""
            self.bg_dark = "#0d0221"
            self.bg_mid = "#1a0a3e"
            self.fg_text = "#ffffff"
            self.accent_pink = "#ff2975"
            self.accent_cyan = "#00ffff"
            self.accent_purple = "#9d4edd"

            self.root.configure(bg=self.bg_dark)

            style = ttk.Style()
            style.theme_use('clam')

            style.configure(".", background=self.bg_dark, foreground=self.fg_text)
            style.configure("TFrame", background=self.bg_dark)
            style.configure("TLabel", background=self.bg_dark, foreground=self.fg_text, font=('Consolas', 10))
            style.configure("TButton", background=self.bg_mid, foreground=self.fg_text, font=('Consolas', 10, 'bold'))
            style.configure("Header.TLabel", font=('Consolas', 18, 'bold'), foreground=self.accent_cyan)
            style.configure("Subheader.TLabel", font=('Consolas', 12), foreground=self.accent_pink)
            style.configure("Status.TLabel", font=('Consolas', 9), foreground=self.accent_purple)
            style.configure("TCheckbutton", background=self.bg_dark, foreground=self.fg_text)

            style.map("TButton",
                background=[('active', self.accent_purple), ('pressed', self.accent_pink)],
                foreground=[('active', self.fg_text), ('pressed', self.fg_text)])

        def create_widgets(self):
            """Create all GUI widgets."""
            # Main container
            main_frame = ttk.Frame(self.root, padding="20")
            main_frame.pack(fill=tk.BOTH, expand=True)

            # Header
            header = ttk.Label(main_frame, text="SYNTHWAVE THEME PATCHER", style="Header.TLabel")
            header.pack(pady=(0, 5))

            subtitle = ttk.Label(main_frame, text="[ KiCad 9 Theme Manager ]", style="Subheader.TLabel")
            subtitle.pack(pady=(0, 20))

            # Config path display
            path_frame = ttk.Frame(main_frame)
            path_frame.pack(fill=tk.X, pady=10)

            ttk.Label(path_frame, text="Config Path:").pack(side=tk.LEFT)
            self.path_var = tk.StringVar(value=str(self.config_path))
            path_entry = ttk.Entry(path_frame, textvariable=self.path_var, width=50)
            path_entry.pack(side=tk.LEFT, padx=10, fill=tk.X, expand=True)

            # App selection
            apps_frame = ttk.LabelFrame(main_frame, text="Target Applications", padding=10)
            apps_frame.pack(fill=tk.X, pady=10)

            self.app_vars = {}
            apps = [
                ("eeschema", "Schematic Editor (eeschema)"),
                ("pcbnew", "PCB Editor (pcbnew)"),
                ("gerbview", "Gerber Viewer"),
                ("symbol_editor", "Symbol Editor"),
                ("fpedit", "Footprint Editor"),
                ("3d_viewer", "3D Viewer (color scheme only)")
            ]

            for app_id, app_name in apps:
                var = tk.BooleanVar(value=True)
                self.app_vars[app_id] = var
                cb = ttk.Checkbutton(apps_frame, text=app_name, variable=var)
                cb.pack(anchor=tk.W)

            # Action buttons
            actions_frame = ttk.Frame(main_frame)
            actions_frame.pack(fill=tk.X, pady=20)

            btn_width = 20

            # Row 1: Install & Enable
            row1 = ttk.Frame(actions_frame)
            row1.pack(fill=tk.X, pady=5)

            ttk.Button(row1, text="Install Theme", width=btn_width,
                      command=self.install_theme).pack(side=tk.LEFT, padx=5, expand=True)
            ttk.Button(row1, text="Enable Synthwave", width=btn_width,
                      command=self.enable_theme).pack(side=tk.LEFT, padx=5, expand=True)

            # Row 2: Disable & Apply All
            row2 = ttk.Frame(actions_frame)
            row2.pack(fill=tk.X, pady=5)

            ttk.Button(row2, text="Disable Theme", width=btn_width,
                      command=self.disable_theme).pack(side=tk.LEFT, padx=5, expand=True)
            ttk.Button(row2, text="Install + Enable", width=btn_width,
                      command=self.full_install).pack(side=tk.LEFT, padx=5, expand=True)

            # Backup section
            backup_frame = ttk.LabelFrame(main_frame, text="Backup & Restore", padding=10)
            backup_frame.pack(fill=tk.X, pady=10)

            backup_btns = ttk.Frame(backup_frame)
            backup_btns.pack(fill=tk.X)

            ttk.Button(backup_btns, text="Create Backup", width=btn_width,
                      command=self.create_backup).pack(side=tk.LEFT, padx=5, expand=True)
            ttk.Button(backup_btns, text="Restore Latest", width=btn_width,
                      command=self.restore_backup).pack(side=tk.LEFT, padx=5, expand=True)
            ttk.Button(backup_btns, text="List Backups", width=btn_width,
                      command=self.list_backups).pack(side=tk.LEFT, padx=5, expand=True)

            # Status/Log area
            log_frame = ttk.LabelFrame(main_frame, text="Status Log", padding=10)
            log_frame.pack(fill=tk.BOTH, expand=True, pady=10)

            self.log_text = tk.Text(log_frame, height=10, bg=self.bg_mid, fg=self.accent_cyan,
                                   font=('Consolas', 9), insertbackground=self.accent_cyan)
            self.log_text.pack(fill=tk.BOTH, expand=True)

            scrollbar = ttk.Scrollbar(log_frame, orient=tk.VERTICAL, command=self.log_text.yview)
            scrollbar.pack(side=tk.RIGHT, fill=tk.Y)
            self.log_text.config(yscrollcommand=scrollbar.set)

            # Initial log message
            self.log("SYNTHWAVE THEME PATCHER INITIALIZED")
            self.log(f"Config path: {self.config_path}")
            self.log("")

        def log(self, message):
            """Add message to log."""
            timestamp = datetime.now().strftime("%H:%M:%S")
            self.log_text.insert(tk.END, f"[{timestamp}] {message}\n")
            self.log_text.see(tk.END)

        def get_selected_apps(self):
            """Get list of selected apps."""
            return [app for app, var in self.app_vars.items() if var.get()]

        def install_theme(self):
            """Install the color scheme."""
            self.log("Installing synthwave color scheme...")
            colors_path = get_kicad_colors_path(self.config_path)
            if install_color_scheme(colors_path):
                self.log("Color scheme installed successfully!")
                messagebox.showinfo("Success", "Synthwave color scheme installed!")
            else:
                self.log("ERROR: Failed to install color scheme")
                messagebox.showerror("Error", "Failed to install color scheme")

        def enable_theme(self):
            """Enable theme for selected apps."""
            apps = self.get_selected_apps()
            self.log(f"Enabling synthwave for: {', '.join(apps)}")

            for app in apps:
                if app != "3d_viewer":  # 3D viewer only uses color scheme
                    if apply_theme_to_config(self.config_path, app, True):
                        self.log(f"  Enabled for {app}")
                    else:
                        self.log(f"  FAILED for {app}")

            self.log("Theme enabled!")
            messagebox.showinfo("Success", "Synthwave theme enabled for selected apps!")

        def disable_theme(self):
            """Disable theme for selected apps."""
            apps = self.get_selected_apps()
            self.log(f"Disabling synthwave for: {', '.join(apps)}")

            for app in apps:
                if app != "3d_viewer":
                    if apply_theme_to_config(self.config_path, app, False):
                        self.log(f"  Disabled for {app}")
                    else:
                        self.log(f"  FAILED for {app}")

            self.log("Theme disabled!")
            messagebox.showinfo("Success", "Synthwave theme disabled for selected apps!")

        def full_install(self):
            """Install and enable in one step."""
            self.log("=== FULL INSTALLATION ===")
            self.install_theme()
            self.enable_theme()
            self.log("=== INSTALLATION COMPLETE ===")

        def create_backup(self):
            """Create a backup."""
            self.log("Creating backup...")
            try:
                backup_path = create_backup(self.config_path)
                self.log(f"Backup created: {backup_path.name}")
                messagebox.showinfo("Success", f"Backup created:\n{backup_path}")
            except Exception as e:
                self.log(f"ERROR: {e}")
                messagebox.showerror("Error", f"Backup failed: {e}")

        def restore_backup(self):
            """Restore from latest backup."""
            backups = list_backups(self.config_path)
            if not backups:
                self.log("No backups available!")
                messagebox.showwarning("Warning", "No backups found!")
                return

            if messagebox.askyesno("Confirm", f"Restore from {backups[0].name}?\n\nThis will overwrite current settings."):
                self.log(f"Restoring from {backups[0].name}...")
                if restore_backup(backups[0], self.config_path):
                    self.log("Restore successful!")
                    messagebox.showinfo("Success", "Configuration restored!")
                else:
                    self.log("Restore failed!")
                    messagebox.showerror("Error", "Restore failed!")

        def list_backups(self):
            """List available backups."""
            backups = list_backups(self.config_path)
            self.log("Available backups:")
            if backups:
                for b in backups:
                    self.log(f"  - {b.name}")
            else:
                self.log("  (none)")

    # Create and run GUI
    root = tk.Tk()
    app = SynthwavePatcherGUI(root, config_path)
    root.mainloop()


# ============================================================================
# ENTRY POINT
# ============================================================================

if __name__ == "__main__":
    cli_main()
