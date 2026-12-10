# Fetch and build VTK with Qt 6 support for the Windows/MinGW toolchain.
#
# The official VTK Windows binaries are built with MSVC and cannot be linked
# against Qt's MinGW build, so Proto builds VTK from source once:
#
#   powershell -ExecutionPolicy Bypass -File scripts/build_vtk_windows.ps1
#
# The result is written to .deps\vtk-build and is picked up automatically by
# scripts\build_windows.ps1.
param(
    [string]$Version = '9.5.2',
    [string]$QtDir = '',
    [string]$DepsDir = (Join-Path $PSScriptRoot '..\.deps'),
    [switch]$Force
)

$ErrorActionPreference = 'Stop'

if (-not $QtDir) {
    if ($env:QTDIR) {
        $QtDir = $env:QTDIR
    } else {
        $QtDir = (Get-ChildItem -Path 'D:\Qt', 'C:\Qt' -Directory -ErrorAction SilentlyContinue |
            Sort-Object Name -Descending |
            ForEach-Object { Join-Path $_.FullName 'mingw_64' } |
            Where-Object { Test-Path (Join-Path $_ 'lib\cmake\Qt6\Qt6Config.cmake') } |
            Select-Object -First 1)
    }
}
if (-not $QtDir -or -not (Test-Path $QtDir)) { throw 'Qt 6 mingw_64 not found. Pass -QtDir <path>.' }
$QtDir = (Resolve-Path $QtDir).Path
$QtTools = (Resolve-Path (Join-Path $QtDir '..\..\Tools')).Path
$MingwBin = Get-ChildItem -Path $QtTools -Directory -Filter 'mingw*' -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending |
    ForEach-Object { Join-Path $_.FullName 'bin' } |
    Where-Object { Test-Path (Join-Path $_ 'g++.exe') } |
    Select-Object -First 1
$NinjaBin = Join-Path $QtTools 'Ninja'
if (-not $MingwBin) { throw "MinGW not found under $QtTools. Install it with the Qt maintenance tool." }

$DepsDir = (New-Item -ItemType Directory -Force $DepsDir).FullName
$sourceDir = Join-Path $DepsDir "VTK-$Version"
$buildDir = Join-Path $DepsDir 'vtk-build'
$archive = Join-Path $DepsDir "vtk-$Version.tar.gz"

if ($Force -and (Test-Path $buildDir)) { Remove-Item -Recurse -Force $buildDir }
if (-not (Test-Path $sourceDir)) {
    if (-not (Test-Path $archive)) {
        Write-Host "Downloading VTK $Version..."
        curl.exe -L --retry 3 -o $archive "https://codeload.github.com/Kitware/VTK/tar.gz/refs/tags/v$Version"
        if ($LASTEXITCODE -ne 0) { throw 'VTK download failed.' }
    }
    Write-Host "Extracting VTK $Version..."
    tar -xzf $archive -C $DepsDir
    if ($LASTEXITCODE -ne 0) { throw 'VTK extraction failed.' }
}

# GCC 15 turns incompatible-pointer-types into a hard error. VTK's bundled
# netcdf hands a `struct stat*` (the 32-bit-time _stat64i32 layout in MinGW)
# to _wstat64(), which expects a `struct _stat64*`; convert explicitly.
$dpathmgr = Join-Path $sourceDir 'ThirdParty\netcdf\vtknetcdf\libdispatch\dpathmgr.c'
$patchMarker = 'MinGW: struct stat is the 32-bit-time'
if ((Test-Path $dpathmgr) -and -not (Select-String -Path $dpathmgr -Pattern $patchMarker -SimpleMatch -Quiet)) {
    Write-Host 'Patching netcdf dpathmgr.c for MinGW stat layout...'
    $original = '        if(_wstat64(wpath,buf) < 0) {status = errno; goto done;}'
    $patched = @'
        {
            /* MinGW: struct stat is the 32-bit-time _stat64i32 layout, so
               _wstat64 cannot write into it directly. Convert explicitly. */
            struct _stat64 st64;
            if(_wstat64(wpath,&st64) < 0) {status = errno; goto done;}
            memset(buf, 0, sizeof(*buf));
            buf->st_dev = st64.st_dev;
            buf->st_ino = st64.st_ino;
            buf->st_mode = st64.st_mode;
            buf->st_nlink = st64.st_nlink;
            buf->st_uid = st64.st_uid;
            buf->st_gid = st64.st_gid;
            buf->st_rdev = st64.st_rdev;
            buf->st_size = (off_t)st64.st_size;
            buf->st_atime = st64.st_atime;
            buf->st_mtime = st64.st_mtime;
            buf->st_ctime = st64.st_ctime;
        }
'@
    $text = Get-Content -Path $dpathmgr -Raw
    if (-not $text.Contains($original)) { throw "Unexpected dpathmgr.c contents; VTK $Version layout changed." }
    Set-Content -Path $dpathmgr -Value $text.Replace($original, $patched.TrimEnd("`r", "`n")) -NoNewline
}

# GCC 15 no longer provides <cstdint> transitively; libproj's filemanager.cpp
# uses uint32_t in FileWin32::seek() without including it.
$filemanager = Join-Path $sourceDir 'ThirdParty\libproj\vtklibproj\src\filemanager.cpp'
if ((Test-Path $filemanager) -and -not (Select-String -Path $filemanager -Pattern '#include <cstdint>' -SimpleMatch -Quiet)) {
    Write-Host 'Patching libproj filemanager.cpp for <cstdint>...'
    $text = Get-Content -Path $filemanager -Raw
    if (-not $text.Contains('#include <limits>')) { throw "Unexpected filemanager.cpp contents; VTK $Version layout changed." }
    $text = $text -replace '(?m)^#include <limits>', "#include <cstdint>`n#include <limits>"
    Set-Content -Path $filemanager -Value $text -NoNewline
}

$env:Path = "$MingwBin;$NinjaBin;$env:Path"

$configure = @(
    '-S', $sourceDir,
    '-B', $buildDir,
    '-G', 'Ninja',
    '-DCMAKE_BUILD_TYPE=Release',
    "-DCMAKE_C_COMPILER=$($MingwBin -replace '\\','/')/gcc.exe",
    "-DCMAKE_CXX_COMPILER=$($MingwBin -replace '\\','/')/g++.exe",
    "-DCMAKE_PREFIX_PATH=$($QtDir -replace '\\','/')",
    "-DQt6_DIR=$($QtDir -replace '\\','/')/lib/cmake/Qt6",
    '-DBUILD_SHARED_LIBS=ON',
    # GCC 10+ defaults to -fno-common; VTK's bundled libtiff then fails to link
    # with "multiple definition of vtktiff__TIFFerrorHandler". Bundled HDF5 also
    # calls vasprintf(), which MinGW only declares with _GNU_SOURCE.
    '-DCMAKE_C_FLAGS=-fcommon -D_GNU_SOURCE',
    '-DVTK_BUILD_TESTING=OFF',
    '-DVTK_BUILD_EXAMPLES=OFF',
    '-DVTK_WRAP_PYTHON=OFF',
    '-DVTK_WRAP_JAVA=OFF',
    '-DVTK_WRAP_SERIALIZATION=OFF',
    '-DVTK_GROUP_ENABLE_Imaging=NO',
    '-DVTK_GROUP_ENABLE_Views=NO',
    '-DVTK_GROUP_ENABLE_Web=NO',
    '-DVTK_GROUP_ENABLE_Qt=NO',
    '-DVTK_MODULE_ENABLE_VTK_GUISupportQt=YES',
    '-DVTK_MODULE_ENABLE_VTK_RenderingAnnotation=YES',
    '-DVTK_MODULE_ENABLE_VTK_IOGeometry=YES',
    '-DVTK_MODULE_ENABLE_VTK_IOImage=YES',
    '-DVTK_MODULE_ENABLE_VTK_FiltersSources=YES',
    '-DVTK_MODULE_ENABLE_VTK_FiltersGeneral=YES',
    '-DVTK_MODULE_ENABLE_VTK_InteractionStyle=YES',
    '-DVTK_MODULE_ENABLE_VTK_RenderingOpenGL2=YES'
)
& cmake @configure
if ($LASTEXITCODE -ne 0) { throw 'VTK configure failed.' }

& cmake --build $buildDir --parallel
if ($LASTEXITCODE -ne 0) { throw 'VTK build failed.' }

Write-Host ''
Write-Host "VTK is ready at $buildDir"
