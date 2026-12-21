# Renders controller-map.html to docs/photos/controller-map.png with headless Edge (Windows).
# Usage: .\tools\controller-map\render.ps1   (from the project folder)
$edge = 'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe'
$src = (Resolve-Path "$PSScriptRoot\controller-map.html").Path
$out = Join-Path (Resolve-Path "$PSScriptRoot\..\..").Path 'docs\photos\controller-map.png'
& $edge --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=1 `
  --window-size=1600,1180 "--screenshot=$out" "file:///$($src -replace '\\','/')" 2>$null | Out-Null
Start-Sleep -Milliseconds 500
if (Test-Path $out) { "wrote $out" } else { "render failed" }
