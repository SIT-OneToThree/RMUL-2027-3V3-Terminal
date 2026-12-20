param(
    [string]$BuildRoot = "build\windows-ucrt64",
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$ProbeArguments
)

$ErrorActionPreference = "Stop"
. "$PSScriptRoot\..\..\tools\windows\environment.ps1"

$probeExe = Join-Path (Join-Path $RepoRoot $BuildRoot) "rm_serial_probe.exe"
if (-not (Test-Path -LiteralPath $probeExe)) {
    throw "Serial probe missing: $probeExe"
}

& $probeExe @ProbeArguments
exit $LASTEXITCODE
