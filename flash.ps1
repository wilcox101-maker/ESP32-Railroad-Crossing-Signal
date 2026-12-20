# Build and flash the railroad crossing firmware to COM8, then show the boot log.
# Usage (PowerShell, in this folder):  .\flash.ps1        or  .\flash.ps1 -Port COM9
param([string]$Port = "COM8")
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"
if (-not (Test-Path $pio)) { Write-Error "PlatformIO not found at $pio" }
& $pio run -t upload --upload-port $Port
if ($LASTEXITCODE -ne 0) { Write-Host "Upload FAILED" -ForegroundColor Red; exit 1 }
Write-Host "Upload OK - boot log:" -ForegroundColor Green
& "$PSScriptRoot\monitor.ps1" -Port $Port -Seconds 6
