param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [string]$QtRoot = $env:QT_ROOT,
    [string]$BuildDir = "build"
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
& "$PSScriptRoot/build.ps1" -Config $Config -QtRoot $QtRoot -BuildDir $BuildDir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir (Join-Path $root $BuildDir) -C $Config --output-on-failure
exit $LASTEXITCODE
