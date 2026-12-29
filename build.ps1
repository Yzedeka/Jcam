#Requires -Version 5.1
<#
.SYNOPSIS
    Builds, tests and packages JCam on Windows.

.DESCRIPTION
    Configures the project with CMake (Visual Studio 17 2022, x64), builds the
    selected configuration, runs the test suite, and creates a self-contained
    folder in dist\ using windeployqt.

.PARAMETER QtDir
    Path to the Qt MSVC kit (folder containing bin\windeployqt.exe).
    Defaults to $env:QT_ROOT, or the newest C:\Qt\6.*\msvc2022_64 install.

.PARAMETER Config
    Build configuration: Release (default) or Debug.

.PARAMETER SkipTests
    Do not run ctest.

.PARAMETER NoDeploy
    Skip creating the self-contained dist folder.

.EXAMPLE
    .\build.ps1
    .\build.ps1 -QtDir C:\Qt\6.11.2\msvc2022_64 -Config Debug
#>
param(
    [string]$QtDir = "",
    [ValidateSet("Release", "Debug")]
    [string]$Config = "Release",
    [switch]$SkipTests,
    [switch]$NoDeploy
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $root

function Find-QtDir {
    if ($QtDir) {
        if (Test-Path (Join-Path $QtDir "bin\windeployqt.exe")) { return (Resolve-Path $QtDir).Path }
        throw "QtDir '$QtDir' does not contain bin\windeployqt.exe."
    }
    if ($env:QT_ROOT -and (Test-Path (Join-Path $env:QT_ROOT "bin\windeployqt.exe"))) {
        return (Resolve-Path $env:QT_ROOT).Path
    }
    if (Test-Path "C:\Qt") {
        $candidates = Get-ChildItem "C:\Qt" -Directory |
            Where-Object { $_.Name -match '^\d+(\.\d+)+$' -and (Test-Path (Join-Path $_.FullName "msvc2022_64\bin\windeployqt.exe")) } |
            Sort-Object { [version]$_.Name } -Descending
        if ($candidates) { return (Join-Path $candidates[0].FullName "msvc2022_64") }
    }
    throw "Qt 6 kit not found. Pass -QtDir or set QT_ROOT (for example C:\Qt\6.11.2\msvc2022_64)."
}

function Copy-MsvcRuntime([string]$destination) {
    # windeployqt's --compiler-runtime can skip the CRT when Visual Studio is
    # only registered through Build Tools. Copy the x64 CRT DLLs explicitly.
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { return }
    $vsPath = & $vswhere -latest -products * -property installationPath | Select-Object -First 1
    if (-not $vsPath) { return }
    $redistRoot = Join-Path $vsPath "VC\Redist\MSVC"
    if (-not (Test-Path $redistRoot)) { return }
    $crtDir = Get-ChildItem $redistRoot -Directory |
        Sort-Object Name -Descending |
        ForEach-Object { Join-Path $_.FullName "x64\Microsoft.VC143.CRT" } |
        Where-Object { Test-Path $_ } |
        Select-Object -First 1
    if (-not $crtDir) { return }
    Copy-Item (Join-Path $crtDir "*.dll") $destination -Force
    Write-Host "Copied MSVC runtime from $crtDir"
}

$qt = Find-QtDir
Write-Host "Qt kit: $qt"

$buildDir = Join-Path $root "build"

cmake -S $root -B $buildDir -G "Visual Studio 17 2022" -A x64 `
    "-DCMAKE_PREFIX_PATH=$($qt -replace '\\', '/')" `
    -DBUILD_TESTING=ON
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

cmake --build $buildDir --config $Config --parallel
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

if (-not $SkipTests) {
    Push-Location $buildDir
    try {
        $env:PATH = (Join-Path $qt "bin") + ";" + $env:PATH
        ctest -C $Config --output-on-failure
        if ($LASTEXITCODE -ne 0) { throw "Tests failed." }
    } finally {
        Pop-Location
    }
}

$exe = Join-Path $buildDir "$Config\JCam.exe"
if (-not (Test-Path $exe)) { throw "Built executable not found at $exe." }

if (-not $NoDeploy) {
    $dist = Join-Path $root "dist"
    if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
    New-Item -ItemType Directory -Path $dist | Out-Null
    Copy-Item $exe (Join-Path $dist "JCam.exe")

    $windeployqt = Join-Path $qt "bin\windeployqt.exe"
    & $windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw `
        (Join-Path $dist "JCam.exe")
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed." }
    Copy-MsvcRuntime $dist

    Write-Host ""
    Write-Host "Self-contained app: $(Join-Path $dist 'JCam.exe')"
} else {
    Write-Host ""
    Write-Host "Built app: $exe"
}
exit 0
