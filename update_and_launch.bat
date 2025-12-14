@echo off
taskkill /F /IM eeschema.exe 2>nul
timeout /t 1 /nobreak >nul

xcopy /Y "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\build\release\eeschema\eeschema.exe" "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-custom\bin\"
xcopy /Y "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\build\release\eeschema\_eeschema.dll" "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-custom\bin\"

echo Files copied!

set PATH=C:\msys64\ucrt64\bin;%PATH%
set SSL_CERT_FILE=C:\msys64\ucrt64\etc\ssl\certs\ca-bundle.crt
set CURL_CA_BUNDLE=C:\msys64\ucrt64\etc\ssl\certs\ca-bundle.crt
set PYTHONHOME=C:\msys64\ucrt64
set PYTHONPATH=C:\msys64\ucrt64\lib\python3.12

echo Launching eeschema...
start "" "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-custom\bin\eeschema.exe"
