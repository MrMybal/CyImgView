# Stage only application files. Never creates CyInstaller's managed _cyinstall/ record.
param(
    [switch]$NoBuild,
    [string]$BuildDirectory='build/Release',
    [string]$OutputDirectory='dist/win-x64'
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$build=[IO.Path]::GetFullPath((Join-Path $root $BuildDirectory))
$stage=[IO.Path]::GetFullPath((Join-Path $root $OutputDirectory))
$allowed=@((Join-Path $root 'dist'),(Join-Path $root 'build')) | ForEach-Object{[IO.Path]::GetFullPath($_)+[IO.Path]::DirectorySeparatorChar}
if(-not ($allowed | Where-Object{$stage.StartsWith($_,[StringComparison]::OrdinalIgnoreCase)})){throw 'Payload directory must be a child of dist/ or build/.'}
if($stage.StartsWith($build+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'Payload must not replace the native build directory.'}
# Reject reparse points before removing a previous generated payload.
$cursor=$stage
while($cursor.Length -gt $root.Length){
    if((Test-Path -LiteralPath $cursor) -and ((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Reparse point in payload path: $cursor"}
    $cursor=Split-Path $cursor -Parent
}
if(-not $NoBuild){& (Join-Path $root 'build.ps1') -Clean -Distribution -BuildDirectory $BuildDirectory}
$cache=Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt') -Raw
if($cache -notmatch '(?m)^CYIMG_DEVELOPMENT_BUILD:BOOL=OFF\r?$'){throw 'Use build.ps1 -Distribution before staging a release.'}
$header=Get-Content -LiteralPath (Join-Path $root 'src/version.h') -Raw
$version=(@('MAJOR','MINOR','PATCH') | ForEach-Object{[regex]::Match($header,"CYIMG_VERSION_$_ (\d+)").Groups[1].Value}) -join '.'
$bin=Join-Path $build 'bin'
if((Get-Item -LiteralPath (Join-Path $bin 'CyImgView.exe')).VersionInfo.ProductVersion -ne $version){throw 'The native executable does not match src/version.h.'}
if(-not(Test-Path -LiteralPath (Join-Path $bin 'plugins/vcomp140.dll'))){throw 'RAW OpenMP runtime missing.'}
& node (Join-Path $root '.CyDocBuild/build.mjs') --out ((Join-Path $bin 'Documentation'))
if($LASTEXITCODE -ne 0){throw 'Offline documentation generation failed.'}
if(Test-Path -LiteralPath $stage){Remove-Item -LiteralPath $stage -Recurse -Force}
New-Item -ItemType Directory -Force (Join-Path $stage 'plugins') | Out-Null
Copy-Item (Join-Path $bin 'CyImgView.exe') $stage
Copy-Item -LiteralPath (Join-Path $bin 'Documentation') -Destination (Join-Path $stage 'Documentation') -Recurse -Force
# Oodle n'est jamais redistribué ; les plugins de test (CYIMG_TEST_PLUGINS) vont dans bin/testplugins,
# jamais dans bin\plugins : le filtre crashtest* n'est qu'une sécurité en cas de copie manuelle.
Get-ChildItem (Join-Path $bin 'plugins') -Filter *.dll | Where-Object { $_.Name -notlike 'oo2core*' -and $_.Name -notlike 'crashtest*' } |
    Copy-Item -Destination (Join-Path $stage 'plugins')
Copy-Item (Join-Path $root 'README.md') $stage
Copy-Item (Join-Path $root 'README.fr.md') $stage
Copy-Item (Join-Path $root 'LICENSE') $stage
New-Item -ItemType Directory -Force (Join-Path $stage 'licenses') | Out-Null
Copy-Item (Join-Path $root 'third_party\LibRaw\LICENSE.LGPL') (Join-Path $stage 'licenses\LibRaw-LICENSE.LGPL')
Copy-Item (Join-Path $root 'third_party\LibRaw\LICENSE.CDDL') (Join-Path $stage 'licenses\LibRaw-LICENSE.CDDL')
Copy-Item (Join-Path $root 'third_party\LibRaw\COPYRIGHT') (Join-Path $stage 'licenses\LibRaw-COPYRIGHT')
New-Item -ItemType Directory -Force (Join-Path $stage 'plugins/effects') | Out-Null
Get-ChildItem -LiteralPath (Join-Path $root 'plugins/hlsl') -Filter '*.hlsl' | Copy-Item -Destination (Join-Path $stage 'plugins/effects')


# Licences des bibliothèques intégrées aux plugins : licenses\<bibliothèque>-<fichier>
$thirdLicenses = @(
    'libwebp\COPYING', 'libwebp\PATENTS', 'libheif\COPYING', 'libde265\COPYING', 'dav1d\COPYING',
    'libjxl\LICENSE', 'libjxl\PATENTS', 'highway\LICENSE', 'openjpeg\LICENSE', 'openexr\LICENSE.md',
    'openexr\PATENTS', 'openexr\external\zstd\LICENSE', 'openexr\external\OpenJPH\LICENSE',
    'libdeflate\COPYING', 'Imath\LICENSE.md', 'exiv2\COPYING', 'exiv2\LICENSE.txt', 'exiv2\doc\COPYING-XMPSDK',
    'expat\expat\COPYING', 'zlib\LICENSE', 'nlohmann\LICENSE.MIT', 'cyinstaller-client\LICENSE')
foreach ($l in $thirdLicenses) {
    $src = Join-Path $root "third_party\$l"
    if (-not (Test-Path $src)) { throw "Licence manquante : $src" }
    Copy-Item $src (Join-Path $stage ('licenses\' + $l.Replace('\', '-')))
}


Get-ChildItem -LiteralPath (Join-Path $root '.cyinstaller/notices') -File | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $stage ('licenses/CyInstaller-'+$_.Name))
}
Write-Host "Application payload: $stage ($version)"
