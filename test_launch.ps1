# Test launching custom eeschema
Stop-Process -Name eeschema -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 1

$process = Start-Process -FilePath "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-custom\bin\eeschema.exe" -PassThru -Wait
Write-Host "Exit code: $($process.ExitCode)"

# Decode the exit code
$exitCode = $process.ExitCode
if ($exitCode -eq 0) {
    Write-Host "Normal exit"
} elseif ($exitCode -eq -1073741515) {
    Write-Host "STATUS_DLL_NOT_FOUND - Missing DLL"
} elseif ($exitCode -eq -1073741819) {
    Write-Host "STATUS_ACCESS_VIOLATION - Crash"
} elseif ($exitCode -eq -1073740791) {
    Write-Host "STATUS_STACK_BUFFER_OVERRUN"
} else {
    Write-Host "Unknown exit code: $exitCode"
    Write-Host "Hex: 0x$([Convert]::ToString($exitCode, 16))"
}
