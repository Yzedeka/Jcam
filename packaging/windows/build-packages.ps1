#Requires -Version 5.1
<#
.SYNOPSIS
    Builds the Windows packages for JCam: installer (.exe), single-file
    portable (.exe) and portable folder archive (.zip).

.DESCRIPTION
    Requires a self-contained build in dist\ (created by build.ps1), 7-Zip and
    Inno Setup 7. With -DownloadTools the script downloads a portable copy of
    Inno Setup into packaging\.tools if ISCC.exe is not already installed.

    The single-file portable exe is a small asInvoker launcher built with
    packaging\windows\portable\portable_launcher.cpp. It embeds the application
    as a zip payload, unpacks it on first run to
    %LOCALAPPDATA%\JCam\portable\<version>\ and starts JCam.exe from there.

.PARAMETER Version
    Version written into package names and the installer. Defaults to 1.0.0.

.PARAMETER SkipBuild
    Do not run build.ps1 first.

.PARAMETER DownloadTools
    Download Inno Setup 7 if ISCC.exe is not already installed.

.PARAMETER SevenZip
    Path to 7z.exe. Auto-detected when omitted.

.PARAMETER InnoSetupDir
    Folder containing ISCC.exe. Auto-detected when omitted.
#>
param(
    [string]$Version = "1.0.0",
    [switch]$SkipBuild,
    [switch]$DownloadTools,
    [string]$SevenZip = "",
    [string]$InnoSetupDir = ""
)

$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = (Resolve-Path (Join-Path $here "..\..")).Path
Set-Location $root

$dist = Join-Path $root "dist"
$outDir = Join-Path $root "packages"
$toolsDir = Join-Path $here ".tools"
$workDir = Join-Path $here ".work"

function Find-SevenZip {
    if ($SevenZip -and (Test-Path $SevenZip)) { return (Resolve-Path $SevenZip).Path }
    $cmd = Get-Command "7z.exe" -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($p in @("C:\Program Files\7-Zip\7z.exe", "C:\Program Files (x86)\7-Zip\7z.exe")) {
        if (Test-Path $p) { return $p }
    }
    throw "7-Zip (7z.exe) not found. Install 7-Zip or pass -SevenZip."
}

function Find-Iscc {
    if ($InnoSetupDir) {
        $candidate = Join-Path $InnoSetupDir "ISCC.exe"
        if (Test-Path $candidate) { return (Resolve-Path $candidate).Path }
        throw "ISCC.exe not found in $InnoSetupDir."
    }
    $cmd = Get-Command "ISCC.exe" -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    foreach ($p in @(
        "C:\Program Files (x86)\Inno Setup 7\ISCC.exe",
        "C:\Program Files\Inno Setup 7\ISCC.exe",
        (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 7\ISCC.exe"),
        (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"),
        (Join-Path $toolsDir "InnoSetup\ISCC.exe")
    )) {
        if (Test-Path $p) { return $p }
    }
    if ($DownloadTools) {
        New-Item -ItemType Directory -Force -Path $toolsDir | Out-Null
        $setup = Join-Path $toolsDir "innosetup-7.1.1-x64.exe"
        $target = Join-Path $toolsDir "InnoSetup"
        Write-Host "Downloading Inno Setup 7..."
        Invoke-WebRequest -Uri "https://github.com/jrsoftware/issrc/releases/download/is-7_1_1/innosetup-7.1.1-x64.exe" -OutFile $setup -UseBasicParsing
        Write-Host "Installing Inno Setup to $target..."
        $proc = Start-Process -FilePath $setup -ArgumentList @("/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/CURRENTUSER", "/DIR=$target") -Wait -PassThru
        if ($proc.ExitCode -ne 0) { throw "Inno Setup installer failed with exit code $($proc.ExitCode)." }
        $iscc = Join-Path $target "ISCC.exe"
        if (Test-Path $iscc) { return $iscc }
    }
    throw "Inno Setup 7 (ISCC.exe) not found. Install it or pass -DownloadTools / -InnoSetupDir."
}

function Invoke-Native([string]$exe, [string[]]$arguments, [string]$what) {
    & $exe @arguments | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "$what failed (exit code $LASTEXITCODE)." }
}

if (-not $SkipBuild) {
    & (Join-Path $root "build.ps1") -NoDeploy
    if ($LASTEXITCODE -ne 0) { throw "build.ps1 failed." }
}
if (-not (Test-Path (Join-Path $dist "JCam.exe"))) {
    throw "dist\JCam.exe not found. Run build.ps1 first (or omit -SkipBuild)."
}

$sevenZipPath = Find-SevenZip
$isccPath = Find-Iscc
Write-Host "7-Zip: $sevenZipPath"
Write-Host "Inno Setup: $isccPath"

New-Item -ItemType Directory -Force -Path $outDir | Out-Null
if (Test-Path $workDir) { Remove-Item -Recurse -Force $workDir }
New-Item -ItemType Directory -Force -Path $workDir | Out-Null

# ---------------------------------------------------------------- installer
Write-Host "Building installer..."
$setupBase = "JCam-$Version-win64-setup"
Invoke-Native $isccPath @(
    "/Q",
    "/DMyAppVersion=$Version",
    "/DMySourceDir=$dist",
    "/DMyOutputDir=$outDir",
    "/DMyOutputBaseFilename=$setupBase",
    "/DMyLicenseFile=$(Join-Path $root 'LICENSE')",
    "/DMyIconFile=$(Join-Path $root 'resources\icons\jcam.ico')",
    (Join-Path $here "installer.iss")
) "Inno Setup compile"
$setupExe = Join-Path $outDir "$setupBase.exe"
if (-not (Test-Path $setupExe)) { throw "Installer was not created: $setupExe" }

# ----------------------------------------------------------- portable folder
Write-Host "Building portable zip..."
$portableName = "JCam-$Version-win64-portable"
$portableStage = Join-Path $workDir "zip"
$portableRoot = Join-Path $portableStage $portableName
Copy-Item -Recurse -Force $dist $portableRoot
$zipPath = Join-Path $outDir "$portableName.zip"
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
Push-Location $portableStage
try {
    Invoke-Native $sevenZipPath @("a", "-tzip", "-mx=9", $zipPath, $portableName, "-y") "Portable zip creation"
} finally {
    Pop-Location
}

# ------------------------------------------------------ portable single-file
Write-Host "Building portable single-file exe..."
$launcherSrc = Join-Path $workDir "launcher-src"
$launcherBuild = Join-Path $workDir "launcher-build"
New-Item -ItemType Directory -Force -Path $launcherSrc | Out-Null

Copy-Item (Join-Path $here "portable\portable_launcher.cpp") $launcherSrc -Force
Copy-Item (Join-Path $here "portable\CMakeLists.txt") $launcherSrc -Force
Copy-Item (Join-Path $root "resources\icons\jcam.ico") (Join-Path $launcherSrc "jcam.ico") -Force

# Zip with the application at the archive root; the launcher extracts it with tar.exe.
$payloadZip = Join-Path $launcherSrc "payload.zip"
Push-Location $dist
try {
    Invoke-Native $sevenZipPath @("a", "-tzip", "-mx=9", $payloadZip, ".\*", "-y") "Portable payload zip"
} finally {
    Pop-Location
}

$launcherRc = @"
#include <windows.h>
101 ICON "jcam.ico"
200 RCDATA "payload.zip"
"@
[System.IO.File]::WriteAllText((Join-Path $launcherSrc "launcher.rc"), $launcherRc, (New-Object System.Text.UTF8Encoding($false)))
$versionHeader = "#pragma once`r`n#define JCAM_PORTABLE_VERSION L`"$Version`"`r`n"
[System.IO.File]::WriteAllText((Join-Path $launcherSrc "portable_version.h"), $versionHeader, (New-Object System.Text.UTF8Encoding($false)))

Invoke-Native "cmake" @("-S", $launcherSrc, "-B", $launcherBuild, "-G", "Visual Studio 17 2022", "-A", "x64") "Portable launcher configure"
Invoke-Native "cmake" @("--build", $launcherBuild, "--config", "Release", "--parallel") "Portable launcher build"
$builtLauncher = Join-Path $launcherBuild "Release\JCam-portable.exe"
if (-not (Test-Path $builtLauncher)) { throw "Portable launcher was not created: $builtLauncher" }
$portableExe = Join-Path $outDir "$portableName.exe"
Copy-Item $builtLauncher $portableExe -Force

Write-Host ""
Get-ChildItem $outDir -File | Where-Object { $_.Name -like "JCam-$Version-*" } |
    Sort-Object Name | ForEach-Object { "{0}  ({1:N1} MB)" -f $_.FullName, ($_.Length / 1MB) }
exit 0
