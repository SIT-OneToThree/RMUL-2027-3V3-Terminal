param([int]$Port = 3333)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
. "$root\tools\windows\environment.ps1"

$testExe = Join-Path $root "build\windows-ucrt64\tests\test_rmul2027_transport.exe"
if (-not (Test-Path -LiteralPath $testExe)) {
    throw "Transport test executable is missing. Build the project first."
}

$listener = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
if ($listener) {
    throw "Port $Port is already occupied; live transport test will not stop another process."
}

$runRoot = Join-Path $root ".deps\live-transport"
New-Item -ItemType Directory -Force -Path $runRoot | Out-Null
$configPath = Join-Path $runRoot "mosquitto.conf"
$stdoutPath = Join-Path $runRoot "broker.stdout.log"
$stderrPath = Join-Path $runRoot "broker.stderr.log"
Set-Content -LiteralPath $configPath -Encoding ASCII -Value @(
    "listener $Port 127.0.0.1"
    "allow_anonymous true"
    "persistence false"
)

$broker = $null
try {
    $broker = Start-Process -FilePath (Join-Path $NativeBin "mosquitto.exe") `
        -ArgumentList @("-c", ('"' + $configPath + '"')) `
        -WindowStyle Hidden -PassThru `
        -RedirectStandardOutput $stdoutPath `
        -RedirectStandardError $stderrPath

    $deadline = (Get-Date).AddSeconds(10)
    do {
        $broker.Refresh()
        if ($broker.HasExited) {
            throw "Mosquitto exited before opening port $Port. See $stderrPath"
        }
        $listener = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
        if ($listener) { break }
        Start-Sleep -Milliseconds 200
    } while ((Get-Date) -lt $deadline)
    if (-not $listener) {
        throw "Mosquitto did not open port $Port."
    }

    $env:RMUL_TRANSPORT_MQTT_URI = "tcp://127.0.0.1:$Port"
    $env:QT_QPA_PLATFORM = "offscreen"
    $stamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $resultPath = Join-Path $RepoRoot ".deps\transport-live-$stamp.txt"
    & $testExe liveMqttBoundariesAndRouting -v1 -o "$resultPath,txt"
    if ($LASTEXITCODE -ne 0) {
        throw "Live transport test failed. See $resultPath"
    }

    Write-Host "Live transport checks passed."
    Write-Host "Evidence: $resultPath"
} finally {
    if ($broker -and -not $broker.HasExited) {
        Stop-Process -Id $broker.Id -Force
        $broker.WaitForExit()
    }
}
