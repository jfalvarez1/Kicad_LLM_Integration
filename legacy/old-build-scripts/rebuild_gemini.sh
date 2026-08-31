#!/bin/bash
export PATH=/ucrt64/bin:/usr/bin:$PATH
cd /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source/build/release

# Reconfigure cmake
echo "=== Reconfiguring CMake ==="
cmake .

# Build eeschema
echo ""
echo "=== Building eeschema ==="
make -j2 eeschema

# Check result
if [ $? -eq 0 ]; then
    echo ""
    echo "=== Build successful! ==="
    # Copy to custom install
    echo "=== Installing ==="
    cp eeschema/eeschema.exe /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-custom/bin/
    cp eeschema/_eeschema.dll /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-custom/bin/
    echo "Done!"
else
    echo ""
    echo "=== Build failed! ==="
fi
