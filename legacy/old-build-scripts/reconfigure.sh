#!/bin/bash
export PATH=/ucrt64/bin:/usr/bin:$PATH
cd /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source/build/release
cmake -DKICAD_SCRIPTING=OFF -DKICAD_SCRIPTING_WXPYTHON=OFF -DKICAD_SCRIPTING_PYTHON3=OFF .
