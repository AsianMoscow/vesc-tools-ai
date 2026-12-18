param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [string]$QtRoot = $env:QT_ROOT,
    [string]$BuildDir = "build",
    [string]$ExtraDllDir = ""
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
# Native tools may write warnings to stderr; do not turn them into terminating errors.
$ErrorActionPreference = "Continue"
if ($QtRoot) { $env:Path = (Join-Path $QtRoot "bin") + ";" + $env:Path }
& "$PSScriptRoot/build.ps1" -Config $Config -QtRoot $QtRoot -BuildDir $BuildDir -ExtraDllDir $ExtraDllDir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir (Join-Path $root $BuildDir) -C $Config --output-on-failure
exit $LASTEXITCODE
