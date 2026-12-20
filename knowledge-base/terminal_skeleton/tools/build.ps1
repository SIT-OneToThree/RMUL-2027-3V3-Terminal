$ErrorActionPreference = "Stop"
$project = Split-Path -Parent $PSScriptRoot
$build = Join-Path $project "build\dev-mingw"

cmake -S $project -B $build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug -DRMT_BUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build $build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir $build --output-on-failure
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
