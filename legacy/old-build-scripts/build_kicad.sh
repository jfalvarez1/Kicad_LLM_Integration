#!/bin/bash
echo "============================================"
echo "Building KiCad from source..."
echo "============================================"

cd /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source
mkdir -p build/release
cd build/release

echo "Configuring CMake..."
cmake ../.. \
    -DCMAKE_BUILD_TYPE=Release \
    -G "MSYS Makefiles" \
    -DCMAKE_PREFIX_PATH=/ucrt64 \
    -DCMAKE_INSTALL_PREFIX="/c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-custom" \
    -DDEFAULT_INSTALL_PATH=/ucrt64 \
    -DOCC_INCLUDE_DIR=/ucrt64/include/opencascade

if [ $? -ne 0 ]; then
    echo "[ERROR] CMake configuration failed!"
    exit 1
fi

echo ""
echo "Building with $(nproc) parallel jobs..."
make -j$(nproc)

if [ $? -ne 0 ]; then
    echo "[ERROR] Build failed!"
    exit 1
fi

echo ""
echo "Installing..."
make install

echo ""
echo "============================================"
echo "BUILD COMPLETE!"
echo "============================================"
