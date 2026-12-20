param(
    [string]$Date = (Get-Date -Format "yyyy-MM-dd"),
    [switch]$Force
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$template = Join-Path $root "daily_log_template.md"
$logDir = Join-Path $root "logs"
$target = Join-Path $logDir "$Date.md"

if (-not (Test-Path -LiteralPath $template)) {
    throw "Log template not found: $template"
}

New-Item -ItemType Directory -Path $logDir -Force | Out-Null

if ((Test-Path -LiteralPath $target) -and -not $Force) {
    Write-Output $target
    exit 0
}

$content = Get-Content -LiteralPath $template -Raw -Encoding UTF8
$content = $content.Replace("{{DATE}}", $Date)
Set-Content -LiteralPath $target -Value $content -Encoding UTF8
Write-Output $target
