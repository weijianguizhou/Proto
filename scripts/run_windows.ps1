# Run the Windows build with its runtime DLL search paths configured.
#
# Usage:
#   powershell -File scripts/run_windows.ps1 examples/unitree_go2/go2.xml
#   powershell -File scripts/run_windows.ps1 --screenshot out.png examples/unitree_go2/go2.urdf
param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$Arguments
)

$ErrorActionPreference = 'Stop'

$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$exe = Join-Path $repo 'build\proto.exe'
if (-not (Test-Path $exe)) {
    throw "proto.exe not found at $exe. Build it with scripts/build_windows.ps1 first."
}

$searchPaths = @(
    (Join-Path $repo 'build'),
    (Join-Path $repo '.deps\vtk-build\bin')
)
$qtCandidates = @($env:QTDIR)
$qtCandidates += Get-ChildItem -Path 'D:\Qt', 'C:\Qt' -Directory -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending |
    ForEach-Object { Join-Path $_.FullName 'mingw_64' }
foreach ($qt in $qtCandidates | Where-Object { $_ -and (Test-Path (Join-Path $_ 'bin\Qt6Core.dll')) }) {
    $searchPaths += (Join-Path $qt 'bin')
    $mingw = Get-ChildItem -Path (Join-Path $qt '..\..\Tools') -Directory -Filter 'mingw*' -ErrorAction SilentlyContinue |
        Sort-Object Name -Descending |
        Select-Object -First 1
    if ($mingw) { $searchPaths += (Join-Path $mingw.FullName 'bin') }
    break
}

$env:Path = (($searchPaths | Where-Object { Test-Path $_ } | ForEach-Object { (Resolve-Path $_).Path }) -join ';') + ';' + $env:Path

Push-Location $repo
try {
    & $exe @Arguments
} finally {
    Pop-Location
}
