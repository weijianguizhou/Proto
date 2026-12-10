# Build Proto on Windows with the MinGW toolchain shipped with Qt.
#
# Usage (from the repository root):
#   powershell -ExecutionPolicy Bypass -File scripts/build_windows.ps1
#   powershell -ExecutionPolicy Bypass -File scripts/build_windows.ps1 -Clean
#
# The script auto-detects:
#   * Qt 6 under D:\Qt\<version>\mingw_64 (or -QtDir / $env:QTDIR)
#   * a VTK build tree under .deps\vtk-build (or -VtkBuildDir / $env:VTK_DIR)
param(
    [string]$BuildDir = (Join-Path $PSScriptRoot '..\build'),
    [string]$QtDir = '',
    [string]$VtkBuildDir = '',
    [string]$Config = 'RelWithDebInfo',
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'

function Find-QtDir {
    param([string]$Explicit)
    if ($Explicit) { return (Resolve-Path $Explicit).Path }
    if ($env:QTDIR) { return (Resolve-Path $env:QTDIR).Path }
    $candidates = Get-ChildItem -Path 'D:\Qt', 'C:\Qt' -Directory -ErrorAction SilentlyContinue |
        Sort-Object Name -Descending
    foreach ($candidate in $candidates) {
        $mingw = Join-Path $candidate.FullName 'mingw_64'
        if (Test-Path (Join-Path $mingw 'lib\cmake\Qt6\Qt6Config.cmake')) { return $mingw }
    }
    throw 'Qt 6 (mingw_64) not found. Pass -QtDir <path> or set QTDIR.'
}

# A VTK tree may keep vtk-config.cmake at its root (installed layout) or under
# lib/cmake/vtk-<version> (build tree). Return the directory holding the config.
function Find-VtkConfigDir {
    param([string]$Root)
    if (Test-Path (Join-Path $Root 'vtk-config.cmake')) { return $Root }
    $nested = Get-ChildItem -Path (Join-Path $Root 'lib\cmake') -Directory -Filter 'vtk-*' -ErrorAction SilentlyContinue |
        Where-Object { Test-Path (Join-Path $_.FullName 'vtk-config.cmake') } |
        Select-Object -First 1
    if ($nested) { return $nested.FullName }
    return $null
}

function Find-VtkBuildDir {
    param([string]$Explicit)
    if ($Explicit) {
        $found = Find-VtkConfigDir (Resolve-Path $Explicit).Path
        if (-not $found) { throw "No vtk-config.cmake under $Explicit." }
        return $found
    }
    if ($env:VTK_DIR) {
        $found = Find-VtkConfigDir (Resolve-Path $env:VTK_DIR).Path
        if (-not $found) { throw "No vtk-config.cmake under $env:VTK_DIR." }
        return $found
    }
    $repo = Split-Path $PSScriptRoot -Parent
    foreach ($relative in '.deps\vtk-build', '..\vtk-build') {
        $root = Join-Path $repo $relative
        if (Test-Path $root) {
            $found = Find-VtkConfigDir (Resolve-Path $root).Path
            if ($found) { return $found }
        }
    }
    throw 'VTK build tree not found. Pass -VtkBuildDir <path> or set VTK_DIR (or run scripts/build_vtk_windows.ps1).'
}

function Find-MingwBin {
    param([string]$QtDir)
    $tools = Join-Path $QtDir '..\..\Tools'
    $candidates = Get-ChildItem -Path $tools -Directory -Filter 'mingw*' -ErrorAction SilentlyContinue |
        Sort-Object Name -Descending
    foreach ($candidate in $candidates) {
        $bin = Join-Path $candidate.FullName 'bin'
        if (Test-Path (Join-Path $bin 'g++.exe')) { return $bin }
    }
    throw "MinGW not found under $tools. Install it with the Qt maintenance tool."
}

$QtDir = Find-QtDir $QtDir
$VtkBuildDir = Find-VtkBuildDir $VtkBuildDir
# -DVTK_DIR wants the directory containing vtk-config.cmake, but the runtime
# DLLs always live in <build tree>\bin.
$VtkBinDir = Join-Path (Split-Path (Split-Path (Split-Path $VtkBuildDir -Parent) -Parent) -Parent) 'bin'
$MingwBin = Find-MingwBin $QtDir

# Qt's MinGW and Ninja must be first on PATH so cmake picks the right toolchain.
$toolchains = @(
    (Join-Path $QtDir 'bin'),
    $MingwBin,
    (Join-Path $QtDir '..\..\Tools\Ninja'),
    $VtkBinDir
) | Where-Object { Test-Path $_ } | ForEach-Object { (Resolve-Path $_).Path }
$env:Path = ($toolchains -join ';') + ';' + $env:Path
$env:CMAKE_PREFIX_PATH = $QtDir

$BuildDir = (Resolve-Path (New-Item -ItemType Directory -Force $BuildDir)).Path
if ($Clean -and (Test-Path (Join-Path $BuildDir 'CMakeCache.txt'))) {
    Remove-Item -Recurse -Force (Join-Path $BuildDir '*')
}

Write-Host "Qt:       $QtDir"
Write-Host "VTK:      $VtkBuildDir"
Write-Host "Build dir: $BuildDir"

$configure = @(
    '-S', (Resolve-Path (Join-Path $PSScriptRoot '..')).Path,
    '-B', $BuildDir,
    '-G', 'Ninja',
    "-DCMAKE_BUILD_TYPE=$Config",
    "-DCMAKE_PREFIX_PATH=$QtDir",
    "-DVTK_DIR=$VtkBuildDir",
    "-DQt6_DIR=$(Join-Path $QtDir 'lib\cmake\Qt6')"
)
& cmake @configure
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }

& cmake --build $BuildDir --parallel
if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }

Write-Host ''
Write-Host 'Build finished:'
Get-ChildItem (Join-Path $BuildDir 'proto*.exe') | ForEach-Object { Write-Host ("  " + $_.FullName) }
Write-Host 'Run with: powershell -File scripts/run_windows.ps1 examples/unitree_go2/go2.xml'
