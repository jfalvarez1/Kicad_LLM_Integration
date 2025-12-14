#!/usr/bin/env python3
"""
KiCad 9 AI Tools Installer
==========================
Unified installer for KiCad 9 AI features and optional Synthwave theme.

Features:
- AI-powered schematic analysis (Ask AI dialog)
- Documentation generator
- BOM optimizer
- Power analysis
- Design review checklist
- Multi-provider LLM support (Gemini, OpenAI, Claude, Ollama)
- Optional Synthwave color theme

Requirements:
- KiCad 9.0 installed
- Python 3.8+ (for installer and theme patcher)
"""

import os
import sys
import json
import shutil
import subprocess
from pathlib import Path
from datetime import datetime

VERSION = "1.0.0"

# ============================================================================
# PLATFORM DETECTION
# ============================================================================

def get_kicad_bin_path():
    """Find KiCad 9 installation bin directory."""
    if sys.platform == "win32":
        # Common Windows locations
        paths = [
            Path(os.environ.get("PROGRAMFILES", "")) / "KiCad" / "9.0" / "bin",
            Path(os.environ.get("PROGRAMFILES(X86)", "")) / "KiCad" / "9.0" / "bin",
            Path("C:/Program Files/KiCad/9.0/bin"),
            Path("C:/Program Files (x86)/KiCad/9.0/bin"),
        ]
        for p in paths:
            if p.exists() and (p / "eeschema.exe").exists():
                return p
    elif sys.platform == "darwin":
        # macOS
        paths = [
            Path("/Applications/KiCad/KiCad.app/Contents/MacOS"),
        ]
        for p in paths:
            if p.exists():
                return p
    else:
        # Linux
        paths = [
            Path("/usr/bin"),
            Path("/usr/local/bin"),
            Path.home() / ".local" / "bin",
        ]
        for p in paths:
            if (p / "eeschema").exists():
                return p
    return None


def get_kicad_config_path():
    """Find KiCad 9 configuration directory."""
    if sys.platform == "win32":
        appdata = os.environ.get("APPDATA")
        if appdata:
            path = Path(appdata) / "kicad" / "9.0"
            if path.exists():
                return path
    elif sys.platform == "darwin":
        path = Path.home() / "Library" / "Preferences" / "kicad" / "9.0"
        if path.exists():
            return path
    else:
        path = Path.home() / ".config" / "kicad" / "9.0"
        if path.exists():
            return path
    return None


# ============================================================================
# INSTALLER GUI
# ============================================================================

def run_gui_installer():
    """Run the graphical installer."""
    try:
        import tkinter as tk
        from tkinter import ttk, messagebox, filedialog
    except ImportError:
        print("ERROR: tkinter not available. Use --cli mode.")
        return False

    class InstallerGUI:
        def __init__(self, root):
            self.root = root
            self.root.title(f"KiCad 9 AI Tools Installer v{VERSION}")
            self.root.geometry("700x650")
            self.root.resizable(True, True)

            # Paths
            self.kicad_bin = get_kicad_bin_path()
            self.kicad_config = get_kicad_config_path()
            self.script_dir = Path(__file__).parent

            self.setup_theme()
            self.create_widgets()

        def setup_theme(self):
            self.bg_dark = "#1a1a2e"
            self.bg_mid = "#16213e"
            self.fg_text = "#eaeaea"
            self.accent = "#e94560"
            self.accent2 = "#0f3460"

            self.root.configure(bg=self.bg_dark)

            style = ttk.Style()
            style.theme_use('clam')
            style.configure(".", background=self.bg_dark, foreground=self.fg_text)
            style.configure("TFrame", background=self.bg_dark)
            style.configure("TLabel", background=self.bg_dark, foreground=self.fg_text, font=('Segoe UI', 10))
            style.configure("TButton", background=self.accent2, foreground=self.fg_text, font=('Segoe UI', 10, 'bold'), padding=10)
            style.configure("Header.TLabel", font=('Segoe UI', 20, 'bold'), foreground=self.accent)
            style.configure("Sub.TLabel", font=('Segoe UI', 11), foreground="#888")
            style.configure("TCheckbutton", background=self.bg_dark, foreground=self.fg_text)
            style.configure("TLabelframe", background=self.bg_dark, foreground=self.fg_text)
            style.configure("TLabelframe.Label", background=self.bg_dark, foreground=self.accent, font=('Segoe UI', 10, 'bold'))

            style.map("TButton",
                background=[('active', self.accent), ('pressed', '#c23a51')],
                foreground=[('active', self.fg_text)])

        def create_widgets(self):
            main = ttk.Frame(self.root, padding=20)
            main.pack(fill=tk.BOTH, expand=True)

            # Header
            ttk.Label(main, text="KiCad 9 AI Tools", style="Header.TLabel").pack(pady=(0, 5))
            ttk.Label(main, text="Intelligent Schematic Analysis & Design Assistant", style="Sub.TLabel").pack(pady=(0, 20))

            # Paths section
            paths_frame = ttk.LabelFrame(main, text="Installation Paths", padding=10)
            paths_frame.pack(fill=tk.X, pady=10)

            # KiCad bin path
            ttk.Label(paths_frame, text="KiCad 9 bin folder:").grid(row=0, column=0, sticky=tk.W, pady=5)
            self.bin_var = tk.StringVar(value=str(self.kicad_bin) if self.kicad_bin else "Not found - click Browse")
            self.bin_entry = ttk.Entry(paths_frame, textvariable=self.bin_var, width=50)
            self.bin_entry.grid(row=0, column=1, padx=5, pady=5)
            ttk.Button(paths_frame, text="Browse", command=self.browse_bin).grid(row=0, column=2, padx=5)

            # Config path
            ttk.Label(paths_frame, text="KiCad 9 config folder:").grid(row=1, column=0, sticky=tk.W, pady=5)
            self.config_var = tk.StringVar(value=str(self.kicad_config) if self.kicad_config else "Not found")
            ttk.Entry(paths_frame, textvariable=self.config_var, width=50, state='readonly').grid(row=1, column=1, padx=5, pady=5)

            # Installation options
            options_frame = ttk.LabelFrame(main, text="Installation Options", padding=10)
            options_frame.pack(fill=tk.X, pady=10)

            self.install_ai = tk.BooleanVar(value=True)
            self.install_theme = tk.BooleanVar(value=True)
            self.enable_theme = tk.BooleanVar(value=True)
            self.backup = tk.BooleanVar(value=True)

            ttk.Checkbutton(options_frame, text="Install AI-powered eeschema (replaces stock eeschema.exe)",
                           variable=self.install_ai).pack(anchor=tk.W, pady=2)
            ttk.Checkbutton(options_frame, text="Install Synthwave color theme",
                           variable=self.install_theme).pack(anchor=tk.W, pady=2)
            ttk.Checkbutton(options_frame, text="Enable Synthwave theme after install (can disable later)",
                           variable=self.enable_theme).pack(anchor=tk.W, pady=2)
            ttk.Checkbutton(options_frame, text="Create backup of original files",
                           variable=self.backup).pack(anchor=tk.W, pady=2)

            # Features info
            features_frame = ttk.LabelFrame(main, text="AI Features Included", padding=10)
            features_frame.pack(fill=tk.X, pady=10)

            features = [
                "Ask AI - Chat with AI about your schematic (vision + context)",
                "Documentation Generator - Auto-generate technical docs",
                "BOM Optimizer - Find alternatives, consolidate values",
                "Power Analysis - Estimate power consumption per rail",
                "Design Review - AI-generated checklist for your design",
                "Multi-Provider - Gemini, OpenAI, Claude, Ollama support"
            ]
            for f in features:
                ttk.Label(features_frame, text=f"  {f}").pack(anchor=tk.W)

            # Install button
            btn_frame = ttk.Frame(main)
            btn_frame.pack(fill=tk.X, pady=20)

            self.install_btn = ttk.Button(btn_frame, text="INSTALL", command=self.install)
            self.install_btn.pack(side=tk.LEFT, expand=True, fill=tk.X, padx=5)

            ttk.Button(btn_frame, text="Cancel", command=self.root.quit).pack(side=tk.RIGHT, padx=5)

            # Status
            self.status_var = tk.StringVar(value="Ready to install")
            ttk.Label(main, textvariable=self.status_var, style="Sub.TLabel").pack(pady=10)

        def browse_bin(self):
            path = filedialog.askdirectory(title="Select KiCad 9 bin folder")
            if path:
                self.bin_var.set(path)

        def install(self):
            bin_path = Path(self.bin_var.get())
            config_path = Path(self.config_var.get()) if self.config_var.get() != "Not found" else None

            if not bin_path.exists():
                messagebox.showerror("Error", "KiCad bin folder not found!")
                return

            results = []

            # Backup
            if self.backup.get():
                self.status_var.set("Creating backup...")
                self.root.update()
                backup_dir = bin_path.parent / f"bin_backup_{datetime.now().strftime('%Y%m%d_%H%M%S')}"
                try:
                    eeschema_exe = bin_path / "eeschema.exe"
                    eeschema_dll = bin_path / "_eeschema.dll"
                    backup_dir.mkdir(parents=True, exist_ok=True)
                    if eeschema_exe.exists():
                        shutil.copy2(eeschema_exe, backup_dir / "eeschema.exe")
                    if eeschema_dll.exists():
                        shutil.copy2(eeschema_dll, backup_dir / "_eeschema.dll")
                    results.append(f"Backup created: {backup_dir}")
                except Exception as e:
                    results.append(f"Backup warning: {e}")

            # Install AI binaries
            if self.install_ai.get():
                self.status_var.set("Installing AI binaries...")
                self.root.update()
                try:
                    src_exe = self.script_dir / "ai_binaries" / "eeschema.exe"
                    src_dll = self.script_dir / "ai_binaries" / "_eeschema.dll"

                    if src_exe.exists():
                        shutil.copy2(src_exe, bin_path / "eeschema.exe")
                        results.append("Installed: eeschema.exe")
                    else:
                        results.append("WARNING: eeschema.exe not found in package")

                    if src_dll.exists():
                        shutil.copy2(src_dll, bin_path / "_eeschema.dll")
                        results.append("Installed: _eeschema.dll")
                    else:
                        results.append("WARNING: _eeschema.dll not found in package")
                except Exception as e:
                    results.append(f"ERROR installing binaries: {e}")

            # Install theme
            if self.install_theme.get() and config_path:
                self.status_var.set("Installing Synthwave theme...")
                self.root.update()
                try:
                    patcher = self.script_dir / "theme_patcher" / "kicad9_synthwave_patcher.py"
                    if patcher.exists():
                        cmd = [sys.executable, str(patcher), "--install"]
                        if self.enable_theme.get():
                            cmd.append("--enable")
                        subprocess.run(cmd, capture_output=True)
                        results.append("Synthwave theme installed" + (" and enabled" if self.enable_theme.get() else ""))
                    else:
                        results.append("WARNING: Theme patcher not found")
                except Exception as e:
                    results.append(f"Theme install warning: {e}")

            # Done
            self.status_var.set("Installation complete!")

            result_text = "Installation Results:\n\n" + "\n".join(results)
            result_text += "\n\nPlease restart KiCad to use the new features."
            result_text += "\n\nAccess AI features via: Tools > AI Assistant menu"

            messagebox.showinfo("Installation Complete", result_text)

    root = tk.Tk()
    app = InstallerGUI(root)
    root.mainloop()
    return True


# ============================================================================
# CLI INSTALLER
# ============================================================================

def run_cli_installer(args):
    """Run command-line installer."""
    print(f"""
================================================================================
                    KiCad 9 AI Tools Installer v{VERSION}
================================================================================
""")

    kicad_bin = get_kicad_bin_path()
    kicad_config = get_kicad_config_path()
    script_dir = Path(__file__).parent

    if args.kicad_path:
        kicad_bin = Path(args.kicad_path)

    print(f"KiCad bin path: {kicad_bin or 'Not found'}")
    print(f"KiCad config path: {kicad_config or 'Not found'}")
    print()

    if not kicad_bin or not kicad_bin.exists():
        print("ERROR: KiCad 9 bin folder not found!")
        print("Use --kicad-path to specify the path manually")
        return False

    # Backup
    if not args.no_backup:
        print("Creating backup...")
        backup_dir = kicad_bin.parent / f"bin_backup_{datetime.now().strftime('%Y%m%d_%H%M%S')}"
        try:
            backup_dir.mkdir(parents=True, exist_ok=True)
            eeschema_exe = kicad_bin / "eeschema.exe"
            eeschema_dll = kicad_bin / "_eeschema.dll"
            if eeschema_exe.exists():
                shutil.copy2(eeschema_exe, backup_dir)
            if eeschema_dll.exists():
                shutil.copy2(eeschema_dll, backup_dir)
            print(f"  Backup created: {backup_dir}")
        except Exception as e:
            print(f"  Backup warning: {e}")

    # Install AI binaries
    if not args.theme_only:
        print("Installing AI binaries...")
        try:
            src_exe = script_dir / "ai_binaries" / "eeschema.exe"
            src_dll = script_dir / "ai_binaries" / "_eeschema.dll"

            if src_exe.exists():
                shutil.copy2(src_exe, kicad_bin / "eeschema.exe")
                print("  Installed: eeschema.exe")

            if src_dll.exists():
                shutil.copy2(src_dll, kicad_bin / "_eeschema.dll")
                print("  Installed: _eeschema.dll")
        except Exception as e:
            print(f"  ERROR: {e}")
            return False

    # Install theme
    if not args.no_theme and kicad_config:
        print("Installing Synthwave theme...")
        try:
            patcher = script_dir / "theme_patcher" / "kicad9_synthwave_patcher.py"
            if patcher.exists():
                cmd = [sys.executable, str(patcher), "--install"]
                if not args.no_enable_theme:
                    cmd.append("--enable")
                subprocess.run(cmd)
                print("  Theme installed" + ("" if args.no_enable_theme else " and enabled"))
        except Exception as e:
            print(f"  Theme warning: {e}")

    print()
    print("=" * 80)
    print("Installation complete!")
    print()
    print("AI features are now available in KiCad eeschema under:")
    print("  Tools > AI Assistant")
    print()
    print("Restart KiCad to use the new features.")
    print("=" * 80)

    return True


# ============================================================================
# MAIN
# ============================================================================

def main():
    import argparse

    parser = argparse.ArgumentParser(
        description=f"KiCad 9 AI Tools Installer v{VERSION}",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  %(prog)s                    Launch GUI installer
  %(prog)s --cli              Run CLI installer with defaults
  %(prog)s --cli --theme-only Install only the Synthwave theme
  %(prog)s --cli --no-theme   Install only AI binaries (no theme)
        """
    )

    parser.add_argument('--cli', action='store_true', help='Run in CLI mode (no GUI)')
    parser.add_argument('--kicad-path', type=str, help='KiCad 9 bin folder path')
    parser.add_argument('--no-backup', action='store_true', help='Skip creating backup')
    parser.add_argument('--no-theme', action='store_true', help='Skip theme installation')
    parser.add_argument('--no-enable-theme', action='store_true', help='Install theme but do not enable')
    parser.add_argument('--theme-only', action='store_true', help='Install only the theme (no AI binaries)')
    parser.add_argument('--version', action='version', version=f'{VERSION}')

    args = parser.parse_args()

    if args.cli:
        success = run_cli_installer(args)
        sys.exit(0 if success else 1)
    else:
        run_gui_installer()


if __name__ == "__main__":
    main()
