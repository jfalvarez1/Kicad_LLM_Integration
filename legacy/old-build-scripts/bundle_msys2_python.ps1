# Bundles the MSYS2/UCRT64 Python runtime into a KiCad install tree so the build
# is portable (no external MSYS2/Python needed).
#
# Default layout matches KiCad's MSYS2 runtime expectations:
#   <install>\bin\python.exe
#   <install>\bin\libpythonX.Y.dll
#   <install>\lib\pythonX.Y\...
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File .\bundle_msys2_python.ps1
#   powershell -File .\bundle_msys2_python.ps1 -InstallRoot "...\installer_package"

param(
    [string]$InstallRoot = (Join-Path $PSScriptRoot "kicad-custom"),
    [string]$MsysUcrtRoot = "C:\msys64\ucrt64"
)

$ErrorActionPreference = "Stop"

function Require-Path($p, $label) {
    if (-not (Test-Path $p)) {
        throw "$label not found: $p"
    }
}

Require-Path $MsysUcrtRoot "MSYS2 UCRT64 root"
Require-Path (Join-Path $MsysUcrtRoot "bin\python.exe") "MSYS2 python.exe"

Write-Host "Bundling MSYS2 Python from: $MsysUcrtRoot"
Write-Host "Into KiCad install root:  $InstallRoot"

# Determine python major.minor from MSYS2 python.
$pyVer = & (Join-Path $MsysUcrtRoot "bin\python.exe") -c "import sys; print(f'{sys.version_info[0]}.{sys.version_info[1]}')"
if (-not $pyVer) { throw "Failed to detect python version." }
$pyTag = "python$pyVer"

$srcBin = Join-Path $MsysUcrtRoot "bin"
$srcLib = Join-Path $MsysUcrtRoot "lib\$pyTag"

Require-Path $srcLib "MSYS2 python stdlib"

$dstBin = Join-Path $InstallRoot "bin"
$dstLibRoot = Join-Path $InstallRoot "lib"
$dstLib = Join-Path $dstLibRoot $pyTag

New-Item -ItemType Directory -Force -Path $dstBin,$dstLibRoot | Out-Null

Write-Host "Copying python executables..."
foreach ($exe in @("python.exe","python3.exe","python$pyVer.exe","pythonw.exe","python3w.exe")) {
    $src = Join-Path $srcBin $exe
    if (Test-Path $src) {
        Copy-Item -Force $src $dstBin
    }
}

Write-Host "Copying python DLL(s)..."
Get-ChildItem -Path $srcBin -Filter "libpython*.dll" | ForEach-Object {
    Copy-Item -Force $_.FullName $dstBin
}

Write-Host "Copying stdlib folder $pyTag ..."
if (Test-Path $dstLib) {
    Remove-Item -Recurse -Force $dstLib
}
Copy-Item -Recurse -Force $srcLib $dstLibRoot

Write-Host "Copying Fontconfig config (for portable rendering)..."
$srcFonts = Join-Path $MsysUcrtRoot "etc\\fonts"
if (Test-Path $srcFonts) {
    $dstEtc = Join-Path $InstallRoot "etc"
    $dstFonts = Join-Path $dstEtc "fonts"
    New-Item -ItemType Directory -Force -Path $dstEtc | Out-Null
    if (Test-Path $dstFonts) {
        Remove-Item -Recurse -Force $dstFonts
    }
    Copy-Item -Recurse -Force $srcFonts $dstEtc
}

Write-Host "Done. KiCad should now run without external MSYS2/Python."
