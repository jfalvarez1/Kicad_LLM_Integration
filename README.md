# KiCad LLM Assistant & Synthwave Edition

This project integrates AI (ChatGPT, Gemini, Claude) with KiCad 9.0 through two powerful tools:

1.  **Native Eeschema Integration (C++)**: A custom build of the Schematic Editor with built-in AI dialogs, Synthwave UI, and direct Gemini API support.
2.  **PCB Editor Plugin (Python)**: A Python Action Plugin for Pcbnew to analyze components.

## 1. Native Eeschema Integration (Synthwave Edition)

**New in v1.0.1!** A modified version of `eeschema.exe` that runs natively on Windows without external Python dependencies for the UI.

-   **Ask Assistant**: Chat with AI about your schematic using vision + context.
-   **BOM Optimizer**: Analyze bill of materials for consolidation and cost.
-   **Design Review**: Automated AI checklist for common circuit errors.
-   **Doc Generator**: Auto-generate documentation and functional descriptions.
-   **Power Analysis**: Estimate power consumption per rail.
-   **Synthwave Theme**: Custom neon UI with buffered rendering for smooth performance.

### Installation (Eeschema)
1.  Download the **portable release** or run the installer in `KiCad9_AI_Installer`.
2.  Launch `bin/eeschema.exe`.
3.  Go to **Tools > AI Assistant > Config** to set your API keys.

---

## 2. PCB Editor Plugin (Python)

Integrates ChatGPT (OpenAI) with KiCad 9.0 PCB Editor.

## Features (PCB Plugin)

- **Component Analysis**: Select components in PCB Editor and get detailed AI-generated summaries
- **Intelligent Context**: Get information about component functions, applications, specifications, and design tips
- **Dark Theme**: Includes the "Behave Dark" color scheme for KiCad

## Requirements

- KiCad 9.0 (installed at `C:\Program Files\KiCad\9.0`)
- OpenAI API key ([Get one here](https://platform.openai.com/api-keys))
- Windows 10/11

### Portable Fork Distribution

- This KiCad fork relies on Python for scripting, but packaged releases **embed the required Python runtime** in the install folder. Users should not need to install MSYS2 or a separate Python to run the fork.

## Installation

### Automatic Installation

1. Run `install.bat` as Administrator
2. Follow the on-screen instructions

### Manual Installation

1. **Copy the plugin**:
   ```
   Copy the `kicad_llm_assistant` folder to:
   %APPDATA%\kicad\9.0\scripting\plugins\
   ```

2. **Install dark theme**:
   ```
   Copy `dark_theme\behave-dark.json` to:
   %APPDATA%\kicad\9.0\colors\
   ```

3. **Set up API key** (choose one):
   - Set environment variable: `OPENAI_API_KEY=your-key-here`
   - Or run the plugin once and enter your key in the dialog

## Usage

### Using the LLM Assistant

1. Open KiCad PCB Editor (Pcbnew)
2. Open or create a PCB design
3. Select one or more components (footprints)
4. Go to **Tools > External Plugins > LLM Component Assistant**
   - Or click the plugin icon in the toolbar
5. Wait for the AI response
6. View the component analysis in the popup dialog

### Enabling Dark Theme

1. Open KiCad (any editor)
2. Go to **Preferences > Preferences**
3. Navigate to **Colors** section
4. Select **"Behave Dark"** from the theme dropdown
5. Click **OK** to apply

Do this separately for:
- Schematic Editor (Eeschema)
- PCB Editor (Pcbnew)
- Footprint Editor

## Configuration

### API Key Storage

The API key is stored in:
```
%APPDATA%\kicad\9.0\llm_assistant_config.json
```

### Changing the AI Model

Edit `kicad_llm_assistant\__init__.py` and change the model in the `query_llm` method:

```python
"model": "gpt-4o-mini",  # Change to "gpt-4o" for better results (higher cost)
```

Available models:
- `gpt-4o-mini` - Fast and cost-effective (default)
- `gpt-4o` - More capable, higher cost
- `gpt-4-turbo` - Previous generation flagship

## File Structure

```
Kicad_Chatgpt/
├── kicad_llm_assistant/
│   ├── __init__.py      # Main plugin code
│   ├── icon.png         # Toolbar icon (light theme)
│   └── icon_dark.png    # Toolbar icon (dark theme)
├── dark_theme/
│   └── behave-dark.json # Dark color scheme
├── install.bat          # Windows installer
├── create_icon.py       # Icon generator script
└── README.md            # This file
```

## Troubleshooting

### Plugin not appearing in menu

1. Go to **Tools > External Plugins > Refresh Plugins**
2. Check the plugin is in the correct directory
3. Open KiCad's scripting console and check for errors

### API errors

- Verify your API key is valid
- Check your OpenAI account has credits
- Ensure you have internet connectivity

### Icon not showing

- Run `create_icon.py` to regenerate icons
- Ensure PIL (Pillow) is installed: `pip install Pillow`

## Technical Details

### How it works

1. The plugin registers as a KiCad Action Plugin
2. When triggered, it reads selected footprint data using `pcbnew.GetCurrentSelection()`
3. Component information (reference, value, footprint, properties) is extracted
4. A prompt is constructed and sent to OpenAI's API
5. The response is displayed in a wxPython dialog

### API Usage

The plugin uses OpenAI's Chat Completions API with:
- Model: `gpt-4o-mini` (configurable)
- Max tokens: 1500
- Temperature: 0.7

Typical API cost: ~$0.001-0.01 per query

## License

MIT License - Free to use and modify.

## Credits

- Dark theme based on [kicad-color-schemes](https://github.com/pointhi/kicad-color-schemes)
- KiCad plugin architecture from [KiCad Developer Documentation](https://dev-docs.kicad.org/)

## Support

For issues with:
- **KiCad**: [KiCad Forums](https://forum.kicad.info/)
- **OpenAI API**: [OpenAI Documentation](https://platform.openai.com/docs)