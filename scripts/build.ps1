param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [string]$QtRoot = $env:QT_ROOT,
    [string]$BuildDir = "build",
    [string]$ExtraDllDir = ""
)
$ErrorActionPreference = "Stop"
if (-not $QtRoot) { throw "Укажите -QtRoot или переменную окружения QT_ROOT (каталог Qt msvc2022_64)." }
$root = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "runtime-dlls.ps1")
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw "cmake не найден в PATH; установите CMake 3.24+ или обновите PATH."
}
# Native tools may write warnings to stderr; do not turn them into terminating errors.
$ErrorActionPreference = "Continue"
cmake -S $root -B (Join-Path $root $BuildDir) -DCMAKE_BUILD_TYPE=$Config `
    -DCMAKE_PREFIX_PATH="$QtRoot" -DMOTOR_CLI_BUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build (Join-Path $root $BuildDir) --config $Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# Make the build output self-contained: CMake copies Qt DLLs next to the
# executables; add VC++ CRT and ICU DLLs so exe/ctest run without Qt bin in PATH.
$ErrorActionPreference = "Stop"
$extra = ""
if (-not [string]::IsNullOrWhiteSpace($ExtraDllDir)) {
    if (-not (Test-Path -LiteralPath $ExtraDllDir -PathType Container)) {
        Write-Error "ExtraDllDir not found: $ExtraDllDir"
        exit 1
    }
    $extra = (Resolve-Path -LiteralPath $ExtraDllDir).Path
}
$crtDir = Find-MotorCliCrtDir -Config $Config
$buildPath = Join-Path $root $BuildDir
$exeCandidates = @(
    (Join-Path $buildPath "bin\$Config\motor-cli.exe"),
    (Join-Path $buildPath "bin\motor-cli.exe"),
    (Join-Path $buildPath "$Config\motor-cli-tests.exe"),
    (Join-Path $buildPath "bin\$Config\motor-cli-tests.exe"),
    (Join-Path $buildPath "bin\motor-cli-tests.exe"),
    (Join-Path $buildPath "motor-cli-tests.exe")
)
$targetDirs = New-Object System.Collections.Generic.List[string]
foreach ($candidate in $exeCandidates) {
    if (Test-Path -LiteralPath $candidate -PathType Leaf) {
        $dir = Split-Path -Parent $candidate
        if (-not $targetDirs.Contains($dir)) { $targetDirs.Add($dir) }
    }
}
if ($targetDirs.Count -eq 0) {
    Write-Error "Built executables not found in build directory: $buildPath"
    exit 1
}
foreach ($dir in $targetDirs) {
    $missing = New-Object System.Collections.Generic.List[string]
    Copy-MotorCliRuntimeSupportDlls -TargetDir $dir -CrtDir $crtDir -ExtraDllDir $extra -Missing $missing
    if ($missing.Count -gt 0) {
        Write-Error ("Build output is not self-contained, missing runtime DLLs in " + $dir + ": " + ($missing -join " "))
        exit 1
    }
}
exit 0
