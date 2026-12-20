# Show the ESP32 serial log. Resets the board first so you see the boot messages.
# Usage:  .\monitor.ps1            (runs until Ctrl+C)
#         .\monitor.ps1 -Seconds 6 (stops after 6 s)
param([string]$Port = "COM8", [int]$Seconds = 0, [switch]$NoReset)
$p = New-Object System.IO.Ports.SerialPort $Port, 115200
$p.DtrEnable = $false
$p.RtsEnable = -not $NoReset
$p.Open()
if (-not $NoReset) { Start-Sleep -Milliseconds 150; $p.RtsEnable = $false }
try {
  $end = if ($Seconds -gt 0) { (Get-Date).AddSeconds($Seconds) } else { [datetime]::MaxValue }
  while ((Get-Date) -lt $end) {
    $t = $p.ReadExisting()
    if ($t) { Write-Host -NoNewline $t }
    Start-Sleep -Milliseconds 50
  }
} finally { $p.Close() }
