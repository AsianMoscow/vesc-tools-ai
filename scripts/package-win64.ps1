param(
    [string]$Config = "Release",
    [string]$BuildDir = "",
    [string]$QtRoot = "",
    [string]$OutDir = "",
    [string]$ExtraDllDir = ""
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($BuildDir)) { $BuildDir = Join-Path $root "build" }
if ([string]::IsNullOrWhiteSpace($OutDir)) { $OutDir = Join-Path $root "dist\motor-cli-win64" }
if ([string]::IsNullOrWhiteSpace($QtRoot)) {
    Write-Error "QtRoot is required (for example C:/Qt/6.12.0/msvc2022_64)"
    exit 1
}
if (-not (Test-Path -LiteralPath $QtRoot -PathType Container)) {
    Write-Error "Qt root not found: $QtRoot"
    exit 1
}

$buildPath = (Resolve-Path -LiteralPath $BuildDir).Path
$qtPath = (Resolve-Path -LiteralPath $QtRoot).Path
$qtBin = Join-Path $qtPath "bin"
if (-not (Test-Path -LiteralPath $qtBin -PathType Container)) {
    Write-Error "Qt bin directory not found: $qtBin"
    exit 1
}

$exeCandidates = @(
    (Join-Path $buildPath "bin\$Config\motor-cli.exe"),
    (Join-Path $buildPath "bin\motor-cli.exe")
)
$exe = $exeCandidates | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
if (-not $exe) {
    Write-Error "motor-cli.exe not found in build directory: $buildPath (looked for bin\$Config\motor-cli.exe and bin\motor-cli.exe)"
    exit 1
}

if (Test-Path -LiteralPath $OutDir) {
    Remove-Item -LiteralPath $OutDir -Recurse -Force
}
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

Copy-Item -LiteralPath $exe -Destination (Join-Path $OutDir "motor-cli.exe")
Copy-Item -LiteralPath (Join-Path $root "LICENSE") -Destination (Join-Path $OutDir "LICENSE")

$notices = @'
# NOTICES

motor-cli (vesc-tools-ai) is a CLI wrapper around components of VESC Tool.

VESC Tool is Copyright Benjamin Vedder and licensed under GPL-3.0-or-later.
This is not an official VESC Tool build and is not endorsed by the VESC project.
Source: https://github.com/AsianMoscow/vesc-tools-ai (submodule upstream/vesc_tool pinned).

Bundled runtime components:
- Qt runtime DLLs (Qt6Core.dll, Qt6Network.dll, Qt6SerialPort.dll) are subject to the
  Qt license (LGPL-3.0/GPL-3.0/commercial).
- Microsoft Visual C++ runtime DLLs (VCRUNTIME140.dll, VCRUNTIME140_1.dll,
  MSVCP140.dll, MSVCP140_1.dll) come from the Visual C++ Redistributable.
- icuuc.dll is the ICU common library provided with Windows.
'@
Set-Content -LiteralPath (Join-Path $OutDir "NOTICES.md") -Value $notices -Encoding UTF8

$qtDlls = @("Qt6Core.dll", "Qt6Network.dll", "Qt6SerialPort.dll")
$crtDlls = @("VCRUNTIME140.dll", "VCRUNTIME140_1.dll", "MSVCP140.dll", "MSVCP140_1.dll")
$systemDlls = @("icuuc.dll")

$crtDir = ""
$vsRoot = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio"
if (Test-Path -LiteralPath $vsRoot) {
    $crtDir = Get-ChildItem -Path $vsRoot -Directory -ErrorAction SilentlyContinue |
        ForEach-Object { Join-Path $_.FullName "*\VC\Redist\MSVC" } |
        ForEach-Object { Get-ChildItem -Path $_ -Directory -ErrorAction SilentlyContinue } |
        ForEach-Object { Join-Path $_.FullName "x64\Microsoft.VC143.CRT" } |
        Where-Object { Test-Path -LiteralPath $_ -PathType Container } |
        Select-Object -First 1
}
if (-not $crtDir) {
    # Fall back to any Visual Studio installation (including Build Tools under other versions).
    $installer = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path -LiteralPath $installer -PathType Leaf) {
        $vsInstall = & $installer -latest -products * -property installationPath 2>$null
        if ($vsInstall) {
            $candidate = Join-Path $vsInstall "VC\Redist\MSVC"
            if (Test-Path -LiteralPath $candidate) {
                $crtDir = Get-ChildItem -Path $candidate -Directory -ErrorAction SilentlyContinue |
                    ForEach-Object { Join-Path $_.FullName "x64\Microsoft.VC143.CRT" } |
                    Where-Object { Test-Path -LiteralPath $_ -PathType Container } |
                    Select-Object -First 1
            }
        }
    }
}

$extra = ""
if (-not [string]::IsNullOrWhiteSpace($ExtraDllDir)) {
    if (-not (Test-Path -LiteralPath $ExtraDllDir -PathType Container)) {
        Write-Error "ExtraDllDir not found: $ExtraDllDir"
        exit 1
    }
    $extra = (Resolve-Path -LiteralPath $ExtraDllDir).Path
}

$system32 = Join-Path $env:SystemRoot "System32"
$missing = New-Object System.Collections.Generic.List[string]

function Copy-RequiredDll {
    param(
        [string]$Name,
        [string[]]$SearchDirs
    )
    foreach ($dir in $SearchDirs) {
        if ([string]::IsNullOrWhiteSpace($dir)) { continue }
        $source = Join-Path $dir $Name
        if (Test-Path -LiteralPath $source -PathType Leaf) {
            Copy-Item -LiteralPath $source -Destination (Join-Path $OutDir $Name)
            return $true
        }
    }
    $script:missing.Add($Name)
    return $false
}

foreach ($dll in $qtDlls) { Copy-RequiredDll -Name $dll -SearchDirs @($qtBin, $extra) | Out-Null }
foreach ($dll in $crtDlls) { Copy-RequiredDll -Name $dll -SearchDirs @($extra, $crtDir) | Out-Null }
foreach ($dll in $systemDlls) { Copy-RequiredDll -Name $dll -SearchDirs @($extra, $system32) | Out-Null }

if ($missing.Count -gt 0) {
    $text = "Missing runtime DLLs: " + ($missing -join " ")
    Set-Content -LiteralPath (Join-Path $OutDir "MISSING_RUNTIME.txt") -Value $text -Encoding UTF8
    Write-Error ("Package incomplete, " + $text)
    exit 1
}

$stale = Join-Path $OutDir "MISSING_RUNTIME.txt"
if (Test-Path -LiteralPath $stale) { Remove-Item -LiteralPath $stale -Force }
Write-Host "Packaged: $OutDir"
exit 0
