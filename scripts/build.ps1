param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [string]$QtRoot = $env:QT_ROOT,
    [string]$BuildDir = "build"
)
$ErrorActionPreference = "Stop"
if (-not $QtRoot) { throw "Укажите -QtRoot или переменную окружения QT_ROOT (каталог Qt msvc2022_64)." }
$root = Split-Path -Parent $PSScriptRoot
# Native tools may write warnings to stderr; do not turn them into terminating errors.
$ErrorActionPreference = "Continue"
cmake -S $root -B (Join-Path $root $BuildDir) -DCMAKE_BUILD_TYPE=$Config `
    -DCMAKE_PREFIX_PATH="$QtRoot" -DMOTOR_CLI_BUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build (Join-Path $root $BuildDir) --config $Config
exit $LASTEXITCODE
