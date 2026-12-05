[CmdletBinding()]
param(
    [Alias("c")]
    [switch]$Check
)

$ErrorActionPreference = "Stop"
$MinCMakeVersion = [version]"3.24.0"

function Refresh-SessionPath {
    $machinePath = [System.Environment]::GetEnvironmentVariable("Path", "Machine")
    $userPath = [System.Environment]::GetEnvironmentVariable("Path", "User")
    $env:Path = "$machinePath;$userPath"
}

function Get-CMakeVersion {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if (-not $cmd) { return $null }
    $firstLine = (& cmake --version | Select-Object -First 1)
    if ($firstLine -match '([0-9]+\.[0-9]+(\.[0-9]+)?)') {
        return [version]$Matches[1]
    }
    return $null
}

function Get-VsInstallation {
    $vswhere = Join-Path "${env:ProgramFiles(x86)}" "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { return $null }
    $path = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
    if ([string]::IsNullOrWhiteSpace($path)) { return $null }
    return $path.Trim()
}

function Invoke-Check {
    $ok = $true

    $gitCmd = Get-Command git -ErrorAction SilentlyContinue
    $gitInfo = if ($gitCmd) { (& git --version) -replace '^git version ', '' } else { $ok = $false; "missing" }

    $cmakeVer = Get-CMakeVersion
    if ($cmakeVer) {
        if ($cmakeVer -ge $MinCMakeVersion) {
            $cmakeInfo = "$cmakeVer (ok >= $MinCMakeVersion)"
        } else {
            $cmakeInfo = "$cmakeVer (TOO OLD, need >= $MinCMakeVersion)"
            $ok = $false
        }
    } else {
        $cmakeInfo = "missing"
        $ok = $false
    }

    $vsPath = Get-VsInstallation
    $vsInfo = if ($vsPath) { $vsPath } else { $ok = $false; "missing (Visual Studio / Build Tools with C++ workload required)" }

    Write-Host ""
    Write-Host "=== NungEngine Environment Check (Windows) ==="
    Write-Host ("  {0,-12} : {1}" -f "git", $gitInfo)
    Write-Host ("  {0,-12} : {1}" -f "cmake", $cmakeInfo)
    Write-Host ("  {0,-12} : {1}" -f "MSVC / VS", $vsInfo)
    Write-Host "=============================================="
    Write-Host ""

    return $ok
}

if ($Check) {
    if (Invoke-Check) { exit 0 } else { exit 1 }
}

function Ensure-Winget {
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
        Write-Error "[NungEngine] winget not found. Install 'App Installer' from Microsoft Store or install Git, CMake >= $MinCMakeVersion, and Visual Studio Build Tools manually."
        exit 1
    }
}

function Install-WingetPackage {
    param(
        [string]$Id,
        [string]$Override = ""
    )
    Ensure-Winget
    $wingetArgs = @(
        "install", "--id", $Id, "-e",
        "--accept-package-agreements", "--accept-source-agreements"
    )
    if ($Override -ne "") {
        $wingetArgs += @("--override", $Override)
    }
    Write-Host "[NungEngine] Installing $Id via winget..."
    & winget @wingetArgs
    if ($LASTEXITCODE -ne 0) {
        Write-Warning "[NungEngine] winget install exited with code $LASTEXITCODE for $Id"
    }
    Refresh-SessionPath
}

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    Install-WingetPackage -Id "Git.Git"
}

$cmakeVer = Get-CMakeVersion
if (-not $cmakeVer) {
    Install-WingetPackage -Id "Kitware.CMake"
} elseif ($cmakeVer -lt $MinCMakeVersion) {
    Ensure-Winget
    Write-Host "[NungEngine] Upgrading CMake ($cmakeVer < $MinCMakeVersion) via winget..."
    & winget upgrade --id Kitware.CMake -e --accept-package-agreements --accept-source-agreements
    if ($LASTEXITCODE -ne 0) {
        Write-Warning "[NungEngine] winget upgrade exited with code $LASTEXITCODE for Kitware.CMake — trying install..."
        Install-WingetPackage -Id "Kitware.CMake"
    } else {
        Refresh-SessionPath
    }
}

if (-not (Get-VsInstallation)) {
    Install-WingetPackage -Id "Microsoft.VisualStudio.2022.BuildTools" -Override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
}

if (Invoke-Check) {
    Write-Host "[NungEngine] Setup complete. Build with:"
    Write-Host "  cmake --preset dev-win; cmake --build --preset dev-win; ctest --preset dev-win"
    Write-Host "  (If newly installed tools are not recognized, open a new PowerShell window.)"
    exit 0
} else {
    Write-Error "[NungEngine] Some requirements are still missing. Open a new PowerShell window and run: powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup.ps1 -Check"
    exit 1
}
