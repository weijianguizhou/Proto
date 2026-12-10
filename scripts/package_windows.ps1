# Build a distributable Windows package (zip) for Proto.
#
# Usage (from the repository root):
#   powershell -ExecutionPolicy Bypass -File scripts/package_windows.ps1 -Version 0.1.0
#
# The script expects an existing build created by scripts/build_windows.ps1
# (runtime DLLs and Qt plugins are normally deployed next to proto.exe during
# the build). It stages the executable, runtime libraries, example models and
# a short readme, then writes dist\Proto-v<version>-win64.zip plus a SHA-256
# checksum file. Nothing is uploaded; attach the zip to a GitHub Release.
param(
    [Parameter(Mandatory = $true)]
    [string]$Version,
    [string]$BuildDir = '',
    [string]$DistDir = '',
    [string]$QtDir = '',
    [string]$VtkRuntimeDir = '',
    [switch]$NoZip
)

$ErrorActionPreference = 'Stop'

$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$Version = $Version.TrimStart('v', 'V')
if (-not $BuildDir) { $BuildDir = Join-Path $repo 'build' }
if (-not $DistDir) { $DistDir = Join-Path $repo 'dist' }
$BuildDir = (Resolve-Path $BuildDir).Path
$exe = Join-Path $BuildDir 'proto.exe'
if (-not (Test-Path $exe)) {
    throw "proto.exe not found at $exe. Build it with scripts/build_windows.ps1 first."
}

$DistDir = (Resolve-Path (New-Item -ItemType Directory -Force $DistDir)).Path
$name = "Proto-v$Version-win64"
$stage = Join-Path $DistDir $name
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Path $stage | Out-Null

function Find-QtMingwDir {
    param([string]$Explicit)
    $candidates = @()
    if ($Explicit) { $candidates += (Resolve-Path $Explicit).Path }
    if ($env:QTDIR) { $candidates += (Resolve-Path $env:QTDIR).Path }
    foreach ($root in @('D:\Qt', 'C:\Qt')) {
        if (Test-Path $root) {
            Get-ChildItem -Path $root -Directory -ErrorAction SilentlyContinue |
                Sort-Object Name -Descending |
                ForEach-Object { $candidates += (Join-Path $_.FullName 'mingw_64') }
        }
    }
    foreach ($qt in $candidates) {
        if ($qt -and (Test-Path (Join-Path $qt 'bin\windeployqt.exe'))) { return $qt }
    }
    return $null
}

Write-Host "Staging $name ..."

# 1. Executable and runtime DLLs already deployed into the build directory.
Copy-Item $exe $stage
Copy-Item (Join-Path $BuildDir '*.dll') $stage -ErrorAction SilentlyContinue

# 2. Qt plugin folders (created by windeployqt during the build).
foreach ($dir in 'platforms', 'styles', 'imageformats', 'iconengines',
                 'networkinformation', 'tls', 'generic') {
    $source = Join-Path $BuildDir $dir
    if (Test-Path $source) {
        Copy-Item $source $stage -Recurse -Force
    }
}

# 3. Qt runtime fallback: if the build did not deploy Qt (e.g.
#    -DPROTO_DEPLOY_RUNTIME=OFF), ask windeployqt to fill in the staging dir.
if (-not (Test-Path (Join-Path $stage 'Qt6Core.dll')) -and
    -not (Test-Path (Join-Path $stage 'Qt5Core.dll'))) {
    $qt = Find-QtMingwDir $QtDir
    if (-not $qt) {
        throw 'Qt runtime missing from the package and windeployqt was not found. Pass -QtDir <...\mingw_64> or rebuild with PROTO_DEPLOY_RUNTIME=ON.'
    }
    $windeployqt = Join-Path $qt 'bin\windeployqt.exe'
    & $windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw --dir $stage (Join-Path $stage 'proto.exe')
    if ($LASTEXITCODE -ne 0) { throw 'windeployqt failed.' }
}

# 4. VTK runtime fallback when the build copied nothing (deployment disabled).
if (-not (Get-ChildItem $stage -Filter '*vtk*.dll' -ErrorAction SilentlyContinue)) {
    $vtkCandidates = @()
    if ($VtkRuntimeDir) { $vtkCandidates += $VtkRuntimeDir }
    $vtkCandidates += (Join-Path $repo '.deps\vtk-build\bin')
    if ($env:VTK_DIR) {
        $root = (Resolve-Path $env:VTK_DIR).Path
        $vtkCandidates += (Join-Path $root 'bin')
        $vtkCandidates += (Join-Path $root '..\..\..\bin')
    }
    foreach ($candidate in $vtkCandidates) {
        if (Test-Path (Join-Path $candidate '*.dll')) {
            Write-Host "Copying VTK runtime from $candidate"
            Copy-Item (Join-Path $candidate '*.dll') $stage -ErrorAction SilentlyContinue
            break
        }
    }
    if (-not (Get-ChildItem $stage -Filter '*vtk*.dll' -ErrorAction SilentlyContinue)) {
        Write-Warning 'No VTK DLLs found in the package. The app may still run if VTK is linked statically.'
    }
}

# 5. Example models so the zip is usable right after extraction.
Copy-Item (Join-Path $repo 'examples') $stage -Recurse

# 6. License and third-party notices (Qt LGPL, VTK BSD, tinyxml2, MinGW runtime).
Copy-Item (Join-Path $repo 'LICENSE') $stage
Copy-Item (Join-Path $repo 'THIRD_PARTY_NOTICES.md') $stage
Copy-Item (Join-Path $repo 'licenses') $stage -Recurse

# 7. A short getting-started note for end users (UTF-8 template kept outside the script).
$readme = (Get-Content (Join-Path $repo 'scripts\package_readme.txt') -Raw -Encoding UTF8).Replace('{{VERSION}}', $Version)
Set-Content -Path (Join-Path $stage 'README.txt') -Value $readme -Encoding UTF8

$staged = Get-ChildItem $stage -Recurse -File | Measure-Object Length -Sum
Write-Host ("Staged {0} files, {1:N1} MB" -f $staged.Count, ($staged.Sum / 1MB))

if ($NoZip) {
    Write-Host "Package directory: $stage"
    exit 0
}

$zip = Join-Path $DistDir "$name.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Write-Host "Compressing to $zip ..."
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal

$hash = (Get-FileHash -Path $zip -Algorithm SHA256).Hash.ToLowerInvariant()
$checksum = Join-Path $DistDir "$name.zip.sha256"
Set-Content -Path $checksum -Value ("{0}  {1}" -f $hash, (Split-Path $zip -Leaf)) -Encoding ASCII

$zipInfo = Get-Item $zip
Write-Host ''
Write-Host ("Package ready: {0} ({1:N1} MB)" -f $zip, ($zipInfo.Length / 1MB))
Write-Host "SHA-256:      $hash"
Write-Host 'Attach the zip to a GitHub Release (Releases -> Draft a new release).'
