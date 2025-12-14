# PowerShell script to create KiCad with LLM - Synthwave Edition ZIP distribution
$ErrorActionPreference = "Stop"

$sourceDir = "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_package"
$outputDir = "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_output"
$zipName = "KiCad_LLM_Synthwave_x64_v1.0.0.zip"
$zipPath = Join-Path $outputDir $zipName

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "  Creating KiCad with LLM Distribution" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""

# Create output directory if it doesn't exist
if (-not (Test-Path $outputDir)) {
    New-Item -ItemType Directory -Path $outputDir -Force | Out-Null
    Write-Host "Created output directory" -ForegroundColor Green
}

# Remove existing ZIP if present
if (Test-Path $zipPath) {
    Remove-Item $zipPath -Force
    Write-Host "Removed existing ZIP file" -ForegroundColor Yellow
}

# Count files
$fileCount = (Get-ChildItem -Path $sourceDir -Recurse -File).Count
Write-Host "Total files to compress: $fileCount" -ForegroundColor White
Write-Host ""
Write-Host "Compressing files (this may take a few minutes)..." -ForegroundColor Yellow

# Create ZIP file
Compress-Archive -Path "$sourceDir\*" -DestinationPath $zipPath -CompressionLevel Optimal

# Get ZIP file size
$zipSize = (Get-Item $zipPath).Length
$zipSizeMB = [math]::Round($zipSize / 1MB, 2)

Write-Host ""
Write-Host "========================================" -ForegroundColor Green
Write-Host "  ZIP CREATED SUCCESSFULLY!" -ForegroundColor Green
Write-Host "========================================" -ForegroundColor Green
Write-Host ""
Write-Host "Output: $zipPath" -ForegroundColor White
Write-Host "Size: $zipSizeMB MB" -ForegroundColor White
Write-Host "Files: $fileCount" -ForegroundColor White
