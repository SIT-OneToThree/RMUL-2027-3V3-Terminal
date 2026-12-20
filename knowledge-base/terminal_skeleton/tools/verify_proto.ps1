$ErrorActionPreference = "Stop"

$project = Split-Path -Parent $PSScriptRoot
$workspace = Split-Path -Parent (Split-Path -Parent $project)
$proto = Join-Path $project "proto\official\2027\robomaster_2027.proto"
$out = Join-Path $project "build\proto-verify"
$pythonOut = Join-Path $out "python"
$cppOut = Join-Path $out "cpp"
$descriptor = Join-Path $out "robomaster_2027.desc"
$localTools = Join-Path $workspace ".work\proto_tools"
$localProtoc = Join-Path $workspace ".work\protoc-36.2\bin\protoc.exe"

if (-not (Test-Path -LiteralPath $proto)) {
    throw "Proto not found: $proto"
}

New-Item -ItemType Directory -Path $pythonOut -Force | Out-Null
New-Item -ItemType Directory -Path $cppOut -Force | Out-Null

if (Test-Path -LiteralPath $localProtoc) {
    & $localProtoc `
        -I (Split-Path -Parent $proto) `
        "--descriptor_set_out=$descriptor" `
        --include_imports `
        "--cpp_out=$cppOut" `
        "--python_out=$pythonOut" `
        (Split-Path -Leaf $proto)
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Write-Output "protoc: $localProtoc"
} else {
    if (Test-Path -LiteralPath $localTools) {
        $env:PYTHONPATH = "$localTools;$env:PYTHONPATH"
    }

    python -c "import grpc_tools.protoc" 2>$null
    if ($LASTEXITCODE -ne 0) {
        throw "Install grpcio-tools first: python -m pip install grpcio-tools"
    }

    python -m grpc_tools.protoc `
        -I (Split-Path -Parent $proto) `
        "--descriptor_set_out=$descriptor" `
        --include_imports `
        "--python_out=$pythonOut" `
        (Split-Path -Leaf $proto)
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

$env:PYTHONPATH = $pythonOut
python (Join-Path $PSScriptRoot "verify_proto.py")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
