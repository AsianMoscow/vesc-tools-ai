# Shared helpers for locating and copying Windows runtime support DLLs.

function Find-MotorCliCrtDir {
    param(
        [ValidateSet("Release", "Debug")]
        [string]$Config = "Release"
    )
    $relative = if ($Config -eq "Debug") { "debug_nonredist\x64\Microsoft.VC143.DebugCRT" } else { "x64\Microsoft.VC143.CRT" }
    $candidates = @()
    $vsRoot = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio"
    if (Test-Path -LiteralPath $vsRoot) {
        $redistRoots = Get-ChildItem -Path $vsRoot -Directory -ErrorAction SilentlyContinue |
            ForEach-Object { Join-Path $_.FullName "*\VC\Redist\MSVC" }
        $versions = $redistRoots |
            ForEach-Object { Get-ChildItem -Path $_ -Directory -ErrorAction SilentlyContinue }
        $candidates += $versions |
            ForEach-Object { Join-Path $_.FullName $relative } |
            Where-Object { Test-Path -LiteralPath $_ -PathType Container }
    }
    if (-not $candidates) {
        $installer = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
        if (Test-Path -LiteralPath $installer -PathType Leaf) {
            $vsInstall = & $installer -latest -products * -property installationPath 2>$null
            if ($vsInstall) {
                $redist = Join-Path $vsInstall "VC\Redist\MSVC"
                if (Test-Path -LiteralPath $redist -PathType Container) {
                    $candidates += Get-ChildItem -Path $redist -Directory -ErrorAction SilentlyContinue |
                        ForEach-Object { Join-Path $_.FullName $relative } |
                        Where-Object { Test-Path -LiteralPath $_ -PathType Container }
                }
            }
        }
    }
    $found = $candidates | Select-Object -First 1
    if ($found) { return $found }
    return ""
}

function Copy-MotorCliRuntimeSupportDlls {
    param(
        [Parameter(Mandatory = $true)]
        [string]$TargetDir,
        [string]$CrtDir = "",
        [string]$ExtraDllDir = "",
        [string]$System32Dir = "",
        [System.Collections.Generic.List[string]]$Missing
    )
    if ([string]::IsNullOrWhiteSpace($System32Dir)) {
        $System32Dir = Join-Path $env:SystemRoot "System32"
    }
    New-Item -ItemType Directory -Path $TargetDir -Force | Out-Null
    $crtDlls = @("VCRUNTIME140.dll", "VCRUNTIME140_1.dll", "MSVCP140.dll", "MSVCP140_1.dll")
    $systemDlls = @("icuuc.dll")
    foreach ($dll in $crtDlls) {
        $copied = $false
        foreach ($dir in @($ExtraDllDir, $CrtDir)) {
            if ([string]::IsNullOrWhiteSpace($dir)) { continue }
            $source = Join-Path $dir $dll
            if (Test-Path -LiteralPath $source -PathType Leaf) {
                Copy-Item -LiteralPath $source -Destination (Join-Path $TargetDir $dll) -Force
                $copied = $true
                break
            }
        }
        if (-not $copied -and -not $Missing.Contains($dll)) { $Missing.Add($dll) }
    }
    foreach ($dll in $systemDlls) {
        $copied = $false
        foreach ($dir in @($ExtraDllDir, $System32Dir)) {
            if ([string]::IsNullOrWhiteSpace($dir)) { continue }
            $source = Join-Path $dir $dll
            if (Test-Path -LiteralPath $source -PathType Leaf) {
                Copy-Item -LiteralPath $source -Destination (Join-Path $TargetDir $dll) -Force
                $copied = $true
                break
            }
        }
        if (-not $copied -and -not $Missing.Contains($dll)) { $Missing.Add($dll) }
    }
}
