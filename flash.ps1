# Build and flash the railroad crossing firmware, then show the boot log.
# Usage (PowerShell, in this folder):
#   .\flash.ps1                 USB on COM8 (or .\flash.ps1 -Port COM9)
#   .\flash.ps1 -Ota            over Wi-Fi to crossing.local (or -Target 192.168.1.50); the PC must be
#                               on the same Wi-Fi as the crossing. -Password if you changed OTA_PASSWORD.
param([string]$Port = "COM8", [switch]$Ota, [string]$Target = "crossing.local", [string]$Password = "RR123456")
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"
if (-not (Test-Path $pio)) { Write-Error "PlatformIO not found at $pio" }
if ($Ota) {
  # Build, then send the firmware to the crossing's own update page (the same one the web page's
  # Firmware update card uses). Plain HTTP out from the PC, so no firewall rule is needed.
  & $pio run -e esp32dev
  if ($LASTEXITCODE -ne 0) { Write-Host "Build FAILED" -ForegroundColor Red; exit 1 }
  $bin = Join-Path $PSScriptRoot ".pio\build\esp32dev\firmware.bin"
  $url = "http://$Target/update?pw=" + [uri]::EscapeDataString($Password)
  $out = & curl.exe -s -m 180 -w "`n%{http_code}" -F "firmware=@$bin;type=application/octet-stream" $url
  if (($out | Select-Object -Last 1) -ne "200") { Write-Host "Update over Wi-Fi FAILED: $out" -ForegroundColor Red; exit 1 }
  Write-Host "Update over Wi-Fi OK: the crossing is restarting" -ForegroundColor Green
  exit 0
}
& $pio run -e esp32dev -t upload --upload-port $Port
if ($LASTEXITCODE -ne 0) { Write-Host "Upload FAILED" -ForegroundColor Red; exit 1 }
Write-Host "Upload OK - boot log:" -ForegroundColor Green
& "$PSScriptRoot\monitor.ps1" -Port $Port -Seconds 6