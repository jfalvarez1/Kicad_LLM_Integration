@echo off
cd /d C:\msys64
REM Ensure UCRT64/MSYS paths are set inside bash so gcc/cc1plus can find runtime DLLs.
C:\msys64\usr\bin\bash.exe -l -c "export PATH=/ucrt64/bin:/usr/bin:$PATH; cd /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source/build/release && make -j2 eeschema 2>&1" > C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\build_log.txt 2>&1
type C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\build_log.txt
