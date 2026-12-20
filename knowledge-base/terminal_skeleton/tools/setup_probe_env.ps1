$ErrorActionPreference = "Stop"

$project = Split-Path -Parent $PSScriptRoot
$venv = Join-Path $project ".venv"
$python = Join-Path $venv "Scripts\python.exe"
$requirements = Join-Path $project "requirements-probe.txt"

if (-not (Test-Path -LiteralPath $python)) {
    python -m venv $venv
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

& $python -m pip install --upgrade pip
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $python -m pip install -r $requirements
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host ""
Write-Host "Probe environment ready:"
Write-Host "  $python"
Write-Host ""
Write-Host "Examples:"
Write-Host "  & `"$python`" tools\udp_video_probe.py --duration 30 --save-h265 logs\capture.h265"
Write-Host "  & `"$python`" tools\mqtt_probe.py --client-id 3 --duration 30"
