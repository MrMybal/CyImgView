# Assemble the GitHub-mode Windows and Linux release.
param(
    [Parameter(Mandatory)][string]$LinuxAssets,
    [Parameter(Mandatory)][string]$ReleaseDirectory,
    [Parameter(Mandatory)][string]$EnginePath,
    [string]$Previous=''
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$release=[IO.Path]::GetFullPath((Join-Path $root $ReleaseDirectory))
$dist=[IO.Path]::GetFullPath((Join-Path $root 'dist'))+[IO.Path]::DirectorySeparatorChar
if(-not $release.StartsWith($dist,[StringComparison]::OrdinalIgnoreCase)){throw 'Release output must stay below project dist/.'}
$cursor=$release
while($cursor.Length -gt $root.Length){
    if((Test-Path -LiteralPath $cursor) -and ((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Reparse point in release output.'}
    $cursor=Split-Path $cursor -Parent
}
$linux=[IO.Path]::GetFullPath($LinuxAssets)
$cli=[IO.Path]::GetFullPath($EnginePath)
$h=Get-Content -LiteralPath (Join-Path $root 'src/version.h') -Raw
$version=(@('MAJOR','MINOR','PATCH') | ForEach-Object{[regex]::Match($h,"CYIMG_VERSION_$_ (\d+)").Groups[1].Value}) -join '.'
if((Get-FileHash -LiteralPath (Join-Path $linux 'cyinstaller.json')).Hash -ne (Get-FileHash -LiteralPath (Join-Path $release 'cyinstaller.json')).Hash){throw 'Platform exports must use the exact same reviewed manifest.'}
foreach($name in @("CyImgView-$version-linux-x64.zip","CyImgView-$version-linux-x64-setup.run","CyImgView-$version-linux-x64.deb","CyImgView-$version-linux-x64-portable.zip","CyImgView-$version-linux-x64-portable-payload.zip",'cyinstall-linux-x64.zip')){
    Copy-Item -LiteralPath (Join-Path $linux $name) -Destination (Join-Path $release $name) -Force
}
$arguments=@('release-manifest','--manifest',(Join-Path $root '.cyinstaller/cyinstaller.json'),'--changelog',(Join-Path $root 'CHANGELOG.md'),'--version',$version,'--assets',$release)
if($Previous){$arguments+=@('--previous',[IO.Path]::GetFullPath($Previous))}
& $cli @arguments
if($LASTEXITCODE -ne 0){throw 'Multi-platform metadata generation failed.'}
$metadata=Get-Content -LiteralPath (Join-Path $release 'update.json') -Raw | ConvertFrom-Json
if(-not $metadata.assets.'win-x64' -or -not $metadata.assets.'linux-x64'){throw 'Missing platform.'}
$sums=@(Get-ChildItem -LiteralPath $release -File | Where-Object Name -ne 'SHA256SUMS.txt' | Sort-Object Name | ForEach-Object{(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()+'  '+$_.Name})
[IO.File]::WriteAllText((Join-Path $release 'SHA256SUMS.txt'),(($sums -join "`n")+"`n"),[Text.UTF8Encoding]::new($false))
Write-Host "Windows + Linux CyInstaller export: $release"
