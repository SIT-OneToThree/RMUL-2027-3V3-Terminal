$ErrorActionPreference = "Stop"

$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Python = Join-Path $root "sim\.venv\Scripts\python.exe"
if (-not (Test-Path -LiteralPath $Python)) {
    $Python = (Get-Command python -ErrorAction Stop).Source
}
Push-Location $root
try {
    & $Python .\team\scripts\verify_snapshot.py
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    & $Python .\tools\release\check_example_config.py .\config.example.json
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    & $Python -m unittest discover -s sim\tests -t sim -p "test_*.py"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    node --test sim\tests\test_map_geometry.js
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    Write-Host ""
    Write-Host "Offline checks passed."
    Write-Host "Next: replace placeholder resources, then run tools/windows/build.ps1 -Test."
} finally {
    Pop-Location
}
