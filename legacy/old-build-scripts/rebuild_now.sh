#!/bin/bash
export PATH=/ucrt64/bin:/usr/bin:$PATH
touch /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source/eeschema/dialogs/dialog_ask_gemini.cpp
cd /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source/build/release
make -j2 eeschema 2>&1
