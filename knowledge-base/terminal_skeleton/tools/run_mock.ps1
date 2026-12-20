$ErrorActionPreference = "Stop"
$project = Split-Path -Parent $PSScriptRoot
$build = Join-Path $project "build\dev-mingw"
$exe = Join-Path $build "rm_terminal_mock.exe"
$logDir = Join-Path $project "logs\runtime"

if (-not (Test-Path -LiteralPath $exe)) {
    throw "Build first: powershell -ExecutionPolicy Bypass -File .\tools\build.ps1"
}

& $exe $logDir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
