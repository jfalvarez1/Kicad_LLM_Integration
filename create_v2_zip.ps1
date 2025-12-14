# Create v2_friend ZIP
$source = "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\v2_friend\*"
$dest = "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\KiCad_LLM_Synthwave_v2_Friend.zip"

Remove-Item $dest -ErrorAction SilentlyContinue
Compress-Archive -Path $source -DestinationPath $dest -Force

$size = (Get-Item $dest).Length / 1MB
Write-Host "ZIP created: $size MB"
