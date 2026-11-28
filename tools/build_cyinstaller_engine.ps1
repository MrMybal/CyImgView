# Build the exact trusted engine source; no global updater or unpinned latest download.
param(
    [Parameter(Mandatory)][string]$SourceDirectory,
    [Parameter(Mandatory)][string]$CyUiSourceDirectory,
    [string]$OutputDirectory='build/cyinstaller-engine'
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$lock=Get-Content -LiteralPath (Join-Path $root '.cyinstaller/engine.lock.json') -Raw | ConvertFrom-Json
$source=[IO.Path]::GetFullPath($SourceDirectory)
$cyui=[IO.Path]::GetFullPath($CyUiSourceDirectory)
$output=[IO.Path]::GetFullPath((Join-Path $root $OutputDirectory))
$buildRoot=[IO.Path]::GetFullPath((Join-Path $root 'build'))+[IO.Path]::DirectorySeparatorChar
if(-not $output.StartsWith($buildRoot,[StringComparison]::OrdinalIgnoreCase)){throw 'Engine output must be under build/.'}
$revision=(& git -C $source -c "safe.directory=$source" rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0 -or $revision -ne $lock.revision){throw 'CyInstaller source does not match engine.lock.json.'}
$uiRevision=(& git -C $cyui -c "safe.directory=$cyui" rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0 -or $uiRevision -ne $lock.cyui_revision){throw 'CyUI source does not match engine.lock.json.'}
& git -C $source -c "safe.directory=$source" diff --quiet HEAD -- CMakeLists.txt cmake src client schema assets
if($LASTEXITCODE -ne 0){throw 'CyInstaller build inputs have local modifications.'}
& git -C $cyui -c "safe.directory=$cyui" diff --quiet HEAD -- CMakeLists.txt cmake include src third_party
if($LASTEXITCODE -ne 0){throw 'CyUI build inputs have local modifications.'}
$vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs=& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(-not $vs){throw 'MSVC not found.'}
$vcvars=Join-Path $vs 'VC/Auxiliary/Build/vcvars64.bat'
$command='"'+$vcvars+'" >nul && cmake -S "'+$source+'" -B "'+$output+'" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCYI_BUILD_TESTS=OFF -DCYI_BUILD_UI=ON -DFETCHCONTENT_SOURCE_DIR_CYUI="'+$cyui+'" && cmake --build "'+$output+'"'
cmd /c $command
if($LASTEXITCODE -ne 0){throw 'CyInstaller build failed.'}
$version=& (Join-Path $output 'bin/cyinstall.exe') --version
if($LASTEXITCODE -ne 0 -or ($version -join '').Trim() -ne $lock.version){throw 'Built engine version mismatch.'}
Write-Host "Pinned CyInstaller engine: $output/bin"
