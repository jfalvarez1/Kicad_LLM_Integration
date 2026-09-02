# PCB editor plugin (standalone, older)

A Python action plugin for KiCad's **PCB editor** that explains selected footprints using
OpenAI. It is **separate from the C++ schematic fork** in the rest of this repository —
different editor, different language, different install path. Nothing here is needed to
use the schematic assistant.

It was written against **KiCad 9** and has not been retested on KiCad 10.

## Install

```
install.bat          (as Administrator)
```

Or by hand:

```
copy this folder      -> %APPDATA%\kicad\<version>\scripting\plugins\
copy behave-dark.json -> %APPDATA%\kicad\<version>\colors\
```

Set `OPENAI_API_KEY` in your environment, or enter the key when the plugin first asks.

## Use

In the PCB editor, select one or more footprints, then
**Tools ▸ External Plugins ▸ LLM Component Assistant**.

If it does not appear, use **Tools ▸ External Plugins ▸ Refresh Plugins**.

## Also here

`behave-dark.json` is a dark colour scheme, usable on its own: drop it in the `colors\`
folder and pick "Behave Dark" under **Preferences ▸ Colors**. Based on
[kicad-color-schemes](https://github.com/pointhi/kicad-color-schemes).

`create_icon.py` regenerates the toolbar icons; it needs Pillow.
