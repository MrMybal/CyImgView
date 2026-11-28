# Build with MSVC, CMake and Ninja supplied by Visual Studio.
# -Distribution: production binary; unmanaged developer builds never auto-update.
# -UpdaterTests: adapter tests and the real next-version application for acceptance.
param(
    [ValidateSet('Release','Debug')][string]$Config='Release',
    [switch]$Clean,
    [Alias('ShellTests')][switch]$UpdaterTests,
    [switch]$MetadataTests,
    [switch]$EditorTests,
    [switch]$Distribution,
    [string]$BuildDirectory=''
)
$ErrorActionPreference='Stop'
$vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs=& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(-not $vs){throw 'Visual Studio C++ tools not found.'}
$vcvars=Join-Path $vs 'VC/Auxiliary/Build/vcvars64.bat'
$build=if($BuildDirectory){[IO.Path]::GetFullPath((Join-Path $PSScriptRoot $BuildDirectory))}else{Join-Path $PSScriptRoot "build/$Config"}
$buildRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot 'build'))+[IO.Path]::DirectorySeparatorChar
if(-not $build.StartsWith($buildRoot,[StringComparison]::OrdinalIgnoreCase)){throw 'Build directory must be inside build/.'}
$env:PATH="$(Split-Path $vswhere);$env:PATH"
$cleanFirst=if($Clean){'--clean-first'}else{''}
$updateOption=if($UpdaterTests){'ON'}else{'OFF'}
$metadataOption=if($MetadataTests){'ON'}else{'OFF'}
$editorOption=if($EditorTests){'ON'}else{'OFF'}
$developmentOption=if($Distribution){'OFF'}else{'ON'}
$buildCommand='"'+$vcvars+'" >nul && cmake -S "'+$PSScriptRoot+'" -B "'+$build+'" -G Ninja -DCMAKE_BUILD_TYPE='+$Config+' -DCYIMG_UPDATER_TESTS='+$updateOption+' -DCYIMG_METADATA_TESTS='+$metadataOption+' -DCYIMG_EDITOR_TESTS='+$editorOption+' -DCYIMG_DEVELOPMENT_BUILD='+$developmentOption+' && cmake --build "'+$build+'" '+$cleanFirst
cmd /c $buildCommand
if($LASTEXITCODE -ne 0){throw 'Build failed.'}
Write-Host "OK -> $build/bin/CyImgView.exe"
