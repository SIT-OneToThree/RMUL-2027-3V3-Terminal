param(
    [string]$MqttHost = "192.168.12.1",
    [int]$MqttPort = 3333,
    [int]$VideoPort = 3334,
    [string]$ExpectedLocalIp = "192.168.12.2",
    [switch]$SkipRemote
)

$ErrorActionPreference = "Stop"
$project = Split-Path -Parent $PSScriptRoot
$workspace = Split-Path -Parent (Split-Path -Parent $project)
$rulesDirectory = Get-ChildItem -LiteralPath $workspace -Directory |
    Where-Object { $_.Name -like "01_*" } |
    Select-Object -First 1
$protocolPdf = if ($rulesDirectory) {
    Join-Path $rulesDirectory.FullName "RoboMaster_2027_Communication_Protocol_V1.0.0_20261029.pdf"
} else {
    ""
}
$proto = Join-Path $project "proto\official\2027\robomaster_2027.proto"
$warnings = New-Object System.Collections.Generic.List[string]
$failures = New-Object System.Collections.Generic.List[string]

function Write-Check {
    param([string]$Status, [string]$Name, [string]$Detail)
    Write-Host ("[{0,-5}] {1,-24} {2}" -f $Status, $Name, $Detail)
}

if (Test-Path -LiteralPath $protocolPdf) {
    $pdfMd5 = (Get-FileHash -LiteralPath $protocolPdf -Algorithm MD5).Hash.ToLowerInvariant()
    if ($pdfMd5 -eq "1ce2ec4322d6eb989122f6b651ef96a1") {
        Write-Check "OK" "Protocol PDF" $pdfMd5
    } else {
        Write-Check "FAIL" "Protocol PDF" "MD5 mismatch: $pdfMd5"
        $failures.Add("Protocol PDF hash mismatch")
    }
} else {
    Write-Check "FAIL" "Protocol PDF" "not found: $protocolPdf"
    $failures.Add("Protocol PDF missing")
}

if (Test-Path -LiteralPath $proto) {
    $protoHash = (Get-FileHash -LiteralPath $proto -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($protoHash -eq "2069328dce0842843c8632dc55db349f92137e1e702fee31cb143f2bf4802f18") {
        Write-Check "OK" "Proto schema" $protoHash
    } else {
        Write-Check "WARN" "Proto schema" "changed locally: $protoHash"
        $warnings.Add("Proto schema hash differs from the verified baseline")
    }
} else {
    Write-Check "FAIL" "Proto schema" "not found: $proto"
    $failures.Add("Proto schema missing")
}

$cmake = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmake) {
    Write-Check "OK" "CMake" $cmake.Source
} else {
    Write-Check "FAIL" "CMake" "not found"
    $failures.Add("CMake missing")
}

$compiler = Get-Command g++ -ErrorAction SilentlyContinue
if ($compiler) {
    Write-Check "OK" "C++ compiler" $compiler.Source
} else {
    Write-Check "FAIL" "C++ compiler" "g++ not found"
    $failures.Add("C++ compiler missing")
}

$python = Get-Command python -ErrorAction SilentlyContinue
if ($python) {
    Write-Check "OK" "Python" $python.Source
} else {
    Write-Check "WARN" "Python" "not found; probes unavailable"
    $warnings.Add("Python missing")
}

$addresses = @()
try {
    $addresses = Get-NetIPAddress -AddressFamily IPv4 -ErrorAction Stop |
        Where-Object { $_.IPAddress -notlike "127.*" } |
        Select-Object -ExpandProperty IPAddress
} catch {
    $addresses = @()
}
if ($addresses -contains $ExpectedLocalIp) {
    Write-Check "OK" "Local IPv4" $ExpectedLocalIp
} else {
    Write-Check "WARN" "Local IPv4" "expected $ExpectedLocalIp, found: $($addresses -join ', ')"
    $warnings.Add("Terminal IP is not $ExpectedLocalIp")
}

try {
    $udp = [System.Net.Sockets.UdpClient]::new($VideoPort)
    $udp.Close()
    Write-Check "OK" "UDP bind" "0.0.0.0:$VideoPort"
} catch {
    Write-Check "WARN" "UDP bind" "port $VideoPort is unavailable or in use"
    $warnings.Add("UDP $VideoPort could not be bound")
}

if (-not $SkipRemote) {
    $tcp = [System.Net.Sockets.TcpClient]::new()
    try {
        $connect = $tcp.ConnectAsync($MqttHost, $MqttPort)
        if ($connect.Wait(2000) -and $tcp.Connected) {
            Write-Check "OK" "MQTT TCP" "$MqttHost`:$MqttPort"
        } else {
            Write-Check "WARN" "MQTT TCP" "$MqttHost`:$MqttPort unreachable"
            $warnings.Add("MQTT TCP endpoint unreachable")
        }
    } catch {
        Write-Check "WARN" "MQTT TCP" "$MqttHost`:$MqttPort unreachable"
        $warnings.Add("MQTT TCP endpoint unreachable")
    } finally {
        $tcp.Dispose()
    }
}

Write-Host ""
if ($failures.Count -gt 0) {
    Write-Host "Critical failures:"
    $failures | ForEach-Object { Write-Host " - $_" }
    exit 1
}

if ($warnings.Count -gt 0) {
    Write-Host "Warnings:"
    $warnings | ForEach-Object { Write-Host " - $_" }
    Write-Host "Next: run with the event-engine network connected and inspect the warning above."
    exit 0
}

Write-Host "Doctor checks passed."
Write-Host "Next: run udp_video_probe.py, then mqtt_probe.py."
