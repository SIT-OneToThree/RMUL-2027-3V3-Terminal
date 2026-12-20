param(
    [int]$Port = 17711,
    [string]$BuildRoot = "build\windows-devtools"
)

$ErrorActionPreference = "Stop"
. "$PSScriptRoot\..\..\tools\windows\environment.ps1"

$resolvedBuildRoot = Join-Path $RepoRoot $BuildRoot
$clientExe = Join-Path $resolvedBuildRoot "RoboMasterClient2025.exe"
if (-not (Test-Path -LiteralPath $clientExe)) {
    throw "Devtools client missing: $clientExe"
}

$env:RM_DEVTOOLS = "1"
$env:RM_DEVTOOLS_PORT = "$Port"
$env:RM_DISABLE_AUDIO = "1"

Push-Location $resolvedBuildRoot
try {
    & $clientExe
} finally {
    Pop-Location
}
