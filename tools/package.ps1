# CyInstaller GitHub-mode release.
param(
    [switch]$NoBuild,
    [switch]$PreparedPayload,
    [string]$BuildDirectory='build/Release',
    [string]$PayloadDirectory='dist/win-x64',
    [string]$EnginePath='',
    [string]$Previous='',
    [string]$OutputDirectory='',
    [switch]$NoWebSetup,
    [switch]$Force
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$header=Get-Content -LiteralPath (Join-Path $root 'src/version.h') -Raw
$version=(@('MAJOR','MINOR','PATCH') | ForEach-Object{[regex]::Match($header,"CYIMG_VERSION_$_ (\d+)").Groups[1].Value}) -join '.'
$contract=Get-Content -LiteralPath (Join-Path $root '.cyinstaller/cyinstaller.json') -Raw | ConvertFrom-Json
$lock=Get-Content -LiteralPath (Join-Path $root '.cyinstaller/engine.lock.json') -Raw | ConvertFrom-Json
if(-not $EnginePath){
    if($env:CYINSTALLER_ENGINE){$EnginePath=$env:CYINSTALLER_ENGINE}
    else{$EnginePath=Join-Path (Split-Path $root -Parent) 'CyInstaller/build/bin/Release/cyinstall.exe'}
}
$cli=[IO.Path]::GetFullPath($EnginePath)
if(Test-Path -LiteralPath $cli -PathType Container){$cli=Join-Path $cli 'cyinstall.exe'}
if(-not(Test-Path -LiteralPath $cli) -or -not(Test-Path -LiteralPath (Join-Path (Split-Path $cli -Parent) 'cyinstall-ui.exe'))){throw 'Supply a trusted CyInstaller CLI with its matching UI via -EnginePath.'}
$engineOutput=& $cli --version
$engineExit=$LASTEXITCODE
$engineVersion=($engineOutput -join [Environment]::NewLine).Trim()
if($engineExit -ne 0 -or $engineVersion -ne $lock.version){throw "Expected CyInstaller $($lock.version), got $engineVersion (exit $engineExit)."}
if($Previous){
    $Previous=[IO.Path]::GetFullPath($Previous)
    if(-not(Test-Path -LiteralPath $Previous)){throw 'Previous must be a CyInstaller update.json.'}
    $prior=Get-Content -LiteralPath $Previous -Raw | ConvertFrom-Json
    if($prior.app_id -ne $contract.app.id -or $prior.schema_version -ne 1){throw 'Previous release identity/protocol mismatch.'}
}
if(-not $OutputDirectory){$OutputDirectory="dist/cyinstaller/v$version"}
$output=[IO.Path]::GetFullPath((Join-Path $root $OutputDirectory))
$distRoot=[IO.Path]::GetFullPath((Join-Path $root 'dist'))+[IO.Path]::DirectorySeparatorChar
if(-not $output.StartsWith($distRoot,[StringComparison]::OrdinalIgnoreCase)){throw 'Release output must be a child of dist/.'}
$cursor=$output
while($cursor.Length -gt $root.Length){
    if((Test-Path -LiteralPath $cursor) -and ((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Reparse point in release output: $cursor"}
    $cursor=Split-Path $cursor -Parent
}
if((Test-Path -LiteralPath $output) -and @(Get-ChildItem -LiteralPath $output -Force).Count){
    if(-not $Force){throw 'Output already exists. Use -Force only to rebuild this generated release directory.'}
    Remove-Item -LiteralPath $output -Recurse -Force
}
if(-not $PreparedPayload){& (Join-Path $PSScriptRoot 'stage_payload.ps1') -NoBuild:$NoBuild -BuildDirectory $BuildDirectory -OutputDirectory $PayloadDirectory}
$payload=[IO.Path]::GetFullPath((Join-Path $root $PayloadDirectory))
if((Get-Item -LiteralPath (Join-Path $payload 'CyImgView.exe')).VersionInfo.ProductVersion -ne $version){throw 'Prepared payload version does not match src/version.h.'}
if(-not(Test-Path -LiteralPath (Join-Path $payload 'Documentation/Documentation.html'))){throw 'Prepared payload has no offline documentation reader.'}

if(Test-Path -LiteralPath (Join-Path $payload '_cyinstall')){throw 'A payload must not contain manually created CyInstaller state.'}
& $cli --json manifest validate (Join-Path $root '.cyinstaller/cyinstaller.json')
if($LASTEXITCODE -ne 0){throw 'CyInstaller manifest validation failed.'}
$notes=Join-Path (Split-Path $output -Parent) "notes-$version.md"
$releaseArguments=@('release','--manifest',(Join-Path $root '.cyinstaller/cyinstaller.json'),'--changelog',(Join-Path $root 'CHANGELOG.md'),'--app-dir',$payload,'--version',$version,'--platform','win-x64','--out',$output,'--notes-file',$notes)
if($Previous){$releaseArguments+=@('--previous',$Previous)}
if($NoWebSetup){$releaseArguments+='--no-websetup'}
& $cli @releaseArguments
if($LASTEXITCODE -ne 0){throw 'CyInstaller release generation failed.'}
Write-Host "CyInstaller release: $output"
Write-Host "Release notes: $notes"
