# Real CyImgView + CyInstaller acceptance in a fresh build/ sandbox.
param([string]$EnginePath='',[string]$BuildDirectory='build/Release',[string]$PayloadDirectory='dist/win-x64',[string]$WorkDirectory='',[switch]$CustomInstall)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(-not $EnginePath){$EnginePath=Join-Path (Split-Path $root -Parent) 'CyInstaller/build/bin/Release/cyinstall.exe'}
$cli=[IO.Path]::GetFullPath($EnginePath)
$build=[IO.Path]::GetFullPath((Join-Path $root $BuildDirectory))
$payload=[IO.Path]::GetFullPath((Join-Path $root $PayloadDirectory))
if(-not $WorkDirectory){$WorkDirectory='build/cyinstaller-acceptance-'+[Guid]::NewGuid().ToString('N')}
$work=[IO.Path]::GetFullPath((Join-Path $root $WorkDirectory))
$buildRoot=[IO.Path]::GetFullPath((Join-Path $root 'build'))+[IO.Path]::DirectorySeparatorChar
if(-not $work.StartsWith($buildRoot,[StringComparison]::OrdinalIgnoreCase)){throw 'Acceptance work must stay below build/.'}
if(Test-Path -LiteralPath $work){throw 'Acceptance requires a new work directory.'}
if(-not(Test-Path -LiteralPath (Join-Path $build 'bin/editor-test.cyimg'))){throw 'Run editor tests with CYIMG_KEEP_EDITOR_FIXTURE=1 first.'}
$script:checks=0
function Check([bool]$condition,[string]$message){if(-not $condition){throw $message};$script:checks++;Write-Host "PASS $message"}
function Invoke-Cyi([string[]]$Arguments,[string]$Executable=$cli){
    $lines=@(& $Executable @Arguments 2>&1 | ForEach-Object{"$_"})
    $exitCode=$LASTEXITCODE;$result=$null
    foreach($line in $lines){try{$item=$line|ConvertFrom-Json;if($item.type -eq 'result'){$result=$item}}catch{}}
    [pscustomobject]@{Code=$exitCode;Result=$result;Lines=$lines}
}
function Must-Cyi([string[]]$Arguments,[string]$Executable=$cli){
    $r=Invoke-Cyi $Arguments $Executable
    if($r.Code -ne 0){throw "CyInstaller failed ($($r.Code)): $($r.Lines -join [Environment]::NewLine)"}
    $r
}
function Wait-Until([scriptblock]$Condition,[int]$Seconds=120){
    $deadline=[DateTime]::UtcNow.AddSeconds($Seconds)
    do{if(& $Condition){return $true};Start-Sleep -Milliseconds 100}while([DateTime]::UtcNow -lt $deadline)
    return $false
}
function Hash([string]$Path){(Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash}
$environmentNames=@('CYI_SANDBOX','CYI_RELEASES_DIR','CYI_TEST_NO_ELEVATION','LOCALAPPDATA','TEMP','TMP')
$environmentBefore=@{}
foreach($name in $environmentNames){$environmentBefore[$name]=[Environment]::GetEnvironmentVariable($name,'Process')}
$registryRoot='HKCU:\Software\CyInstaller-Sandbox\HKCU\Software'
$appId='mrmybal.cyimgview'
$uninstallKey="$registryRoot\Microsoft\Windows\CurrentVersion\Uninstall\$appId"
if(Test-Path -LiteralPath $uninstallKey){throw 'Another CyImgView sandbox installation exists; it will not be modified.'}
$projectRegistry="$registryRoot\Classes\.cyimg"
$createdDefault=$false
$legacyRegistry="$registryRoot\Microsoft\Windows\CurrentVersion\Uninstall\CyImgView"
$createdLegacy=$false
$installed=$false
try{
    New-Item -ItemType Directory -Force $work | Out-Null
    $sandbox=Join-Path $work 'sandbox';$releases=Join-Path $work 'releases'
    $repo=Join-Path $releases 'MrMybal/CyImgView'
    $config=Join-Path $sandbox 'AppData/CyImgView';$documents=Join-Path $sandbox 'Documents'
    $legacy=Join-Path $sandbox 'Legacy/CyImgView'
    $install=Join-Path $sandbox $(if($CustomInstall){'Chosen Location/CyImgView'}else{'LocalAppData/Programs/CyImgView'})
    New-Item -ItemType Directory -Force $repo,$config,$documents,$legacy,(Join-Path $sandbox 'Temp') | Out-Null
    $env:CYI_SANDBOX=$sandbox;$env:CYI_RELEASES_DIR=$releases;$env:CYI_TEST_NO_ELEVATION='1'
    $env:LOCALAPPDATA=Join-Path $sandbox 'LocalAppData';$env:TEMP=Join-Path $sandbox 'Temp';$env:TMP=$env:TEMP
    $legacyMarker=Join-Path $legacy 'legacy-program.txt'
    'Existing unmanaged program: preserve this directory.' | Set-Content -LiteralPath $legacyMarker -Encoding utf8
    $settings=Join-Path $config 'settings.ini'
    (@('[settings]','language=fr','single_instance=1','custom_marker=preserve-me','[update]','auto=0','') -join [Environment]::NewLine) | Set-Content -LiteralPath $settings -Encoding utf8
    'Existing develop preset data' | Set-Content -LiteralPath (Join-Path $config 'develop_last.ini') -Encoding utf8
    $project=Join-Path $documents 'Projet témoin 日本.cyimg'
    Copy-Item -LiteralPath (Join-Path $build 'bin/editor-test.cyimg') -Destination $project
    $projectHash=Hash $project;$developHash=Hash (Join-Path $config 'develop_last.ini')
    $backup=Join-Path $work 'configuration-backup';Copy-Item -LiteralPath $config -Destination $backup -Recurse
    Check ((Hash (Join-Path $backup 'settings.ini')) -eq (Hash $settings)) 'independent configuration backup verified'
    $oldDefault=if(Test-Path -LiteralPath $projectRegistry){(Get-Item -LiteralPath $projectRegistry).GetValue('')}else{$null}
    if($null -eq $oldDefault){
        New-Item -Path $projectRegistry -Force | Out-Null
        $writeKey=[Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($projectRegistry.Substring(6),$true)
        try{$writeKey.SetValue('','Legacy.OtherProject')}finally{$writeKey.Dispose()}
        $oldDefault='Legacy.OtherProject';$createdDefault=$true
    }
    if(-not(Test-Path -LiteralPath $legacyRegistry)){
        New-Item -Path $legacyRegistry -Force | Out-Null
        New-ItemProperty -LiteralPath $legacyRegistry -Name InstallLocation -Value $legacy -PropertyType String | Out-Null
        $createdLegacy=$true
    }
    $manifestDir=Join-Path $work 'manifest';New-Item -ItemType Directory -Force $manifestDir | Out-Null
    Copy-Item -LiteralPath (Join-Path $root '.cyinstaller/assets') -Destination (Join-Path $manifestDir 'assets') -Recurse
    $manifest=Get-Content -LiteralPath (Join-Path $root '.cyinstaller/cyinstaller.json') -Raw | ConvertFrom-Json
    $manifest.install.launch_after_install=$false
    $manifestFile=Join-Path $manifestDir 'cyinstaller.json';$manifest | ConvertTo-Json -Depth 30 | Set-Content -LiteralPath $manifestFile -Encoding utf8
    $base=(Get-Item -LiteralPath (Join-Path $payload 'CyImgView.exe')).VersionInfo.ProductVersion
    $nextExe=Join-Path $build 'integration-next/CyImgView.exe'
    $next=(Get-Item -LiteralPath $nextExe).VersionInfo.ProductVersion
    Check ([version]$next -gt [version]$base) 'two real application binaries have increasing product versions'
    $nextPayload=Join-Path $work 'next-payload';Copy-Item -LiteralPath $payload -Destination $nextPayload -Recurse
    Copy-Item -LiteralPath $nextExe -Destination (Join-Path $nextPayload 'CyImgView.exe') -Force
    $changelog=Join-Path $work 'CHANGELOG.md'
    (@('# Acceptance changelog','',"## [$next] - 2026-11-27",'<!-- cyinstaller: severity=recommended -->','- Next native application, same adapter.',"","## [$base] - 2026-11-27",'- First managed native application.','') -join [Environment]::NewLine) | Set-Content -LiteralPath $changelog -Encoding utf8
    $first=Join-Path $repo "v$base";$second=Join-Path $repo "v$next"
    $null=Must-Cyi @('--json','release','--manifest',$manifestFile,'--changelog',$changelog,'--app-dir',$payload,'--version',$base,'--out',$first,'--no-websetup')
    $null=Must-Cyi @('--json','release','--manifest',$manifestFile,'--changelog',$changelog,'--app-dir',$nextPayload,'--version',$next,'--out',$second,'--previous',(Join-Path $first 'update.json'),'--no-websetup')
    Check (-not (Test-Path -LiteralPath (Join-Path $second 'update.json.sig'))) 'two GitHub-mode CyInstaller releases generated'
    $setup=Join-Path $first "CyImgView-$base-win-x64-setup.exe"
    $occupied=Join-Path $sandbox 'Occupied';New-Item -ItemType Directory -Force $occupied | Out-Null
    'preserve occupied destination' | Set-Content -LiteralPath (Join-Path $occupied 'marker.txt')
    $occupiedHash=Hash (Join-Path $occupied 'marker.txt')
    $occupiedResult=Invoke-Cyi @('--json','install','--manifest',$manifestFile,'--payload',(Join-Path $first "CyImgView-$base-win-x64.zip"),'--version',$base,'--dir',$occupied,'--defaults','--no-launch')
    Check ($occupiedResult.Code -ne 0 -and (Hash (Join-Path $occupied 'marker.txt')) -eq $occupiedHash) 'occupied destination rejected without touching existing files'
    $setupArgs=@('--silent')
    if($CustomInstall){$setupArgs+=@('--dir',('"'+$install+'"'))}
    $setupProcess=Start-Process -FilePath $setup -ArgumentList $setupArgs -WindowStyle Hidden -PassThru -Wait
    Check ($setupProcess.ExitCode -eq 0 -and (Test-Path -LiteralPath (Join-Path $install '_cyinstall/app-install.json'))) 'real offline setup installs engine, receipt and application'
    $installed=$true;$installedCli=Join-Path $install '_cyinstall/cyinstall.exe'
    Check ((Get-Content -LiteralPath $settings -Raw).Contains('custom_marker=preserve-me')) 'legacy settings preserved by first setup'
    Check (Test-Path -LiteralPath $legacyMarker) 'first setup leaves the separate legacy program intact'
    Check ((Get-Item -LiteralPath $projectRegistry).GetValue('') -eq $oldDefault) 'existing project default application preserved'
    $shader=Join-Path $install 'plugins/effects/warmth.hlsl';Add-Content -LiteralPath $shader -Value '// acceptance: user shader customization'
    $shaderHash=Hash $shader
    $customShader=Join-Path $install 'plugins/effects/Personal.hlsl'
    '// personal HLSL effect, preserve across update' | Set-Content -LiteralPath $customShader
    $customShaderHash=Hash $customShader
    $application=Join-Path $install 'CyImgView.exe'
    $baseProcess=Start-Process -FilePath $application -ArgumentList ('"' + $project + '"') -WindowStyle Hidden -PassThru
    Check (Wait-Until { (Get-Content -LiteralPath $settings -Raw).Contains('preferences_migrated=1') }) 'real application completes startup and imports automatic-check preference'
    $preferences=Must-Cyi @('--json','config','get','auto_check') $installedCli
    Check ($preferences.Result.value -eq $false) 'disabled legacy automatic checks transferred to engine configuration'
    $available=Invoke-Cyi @('--json','check') $installedCli
    Check ($available.Code -eq 100 -and $available.Result.latest_version -eq $next) 'engine discovers the next application version'
    $updateInfo=Get-Content -LiteralPath (Join-Path $second 'update.json') -Raw | ConvertFrom-Json
    $zipFile=Join-Path $second $updateInfo.assets.'win-x64'.payload.file;$zipBytes=[IO.File]::ReadAllBytes($zipFile)
    try{
        $tampered=[byte[]]$zipBytes.Clone();$tampered[0]=$tampered[0] -bxor 1;[IO.File]::WriteAllBytes($zipFile,$tampered)
        $bad=Invoke-Cyi @('--json','update','--download-only') $installedCli
        Check ($bad.Code -eq 4 -and (Hash $project) -eq $projectHash) 'invalid payload hash refused with user document intact'
    }finally{[IO.File]::WriteAllBytes($zipFile,$zipBytes)}
    $ready=Invoke-Cyi @('--json','update','--download-only') $installedCli
    Check ($ready.Code -eq 102) 'engine downloads and verifies the complete update'
    $applied=Invoke-Cyi @('--json','update','--apply','--wait-pid',"$($baseProcess.Id)",'--relaunch','--relaunch-args',('"' + $project + '"')) $installedCli
    Check ($applied.Code -eq 0) 'engine applies update after normal application close and relaunches it'
    $state=Join-Path $sandbox "LocalAppData/CyInstaller/apps/$appId"
    Check (Wait-Until { ((Get-Content -LiteralPath $settings -Raw).Contains("last_updated_from=$base")) -and -not(Test-Path -LiteralPath (Join-Path $state 'startup.json')) }) 'restarted application parses updated-from and confirms healthy startup'
    Check ((Get-Item -LiteralPath $application).VersionInfo.ProductVersion -eq $next) 'installed native version matches update.json'
    Check ((Hash $project) -eq $projectHash -and (Hash (Join-Path $config 'develop_last.ini')) -eq $developHash) 'native image project and photo presets unchanged'
    Check ((Hash $shader) -eq $shaderHash -and (Hash $customShader) -eq $customShaderHash) 'modified and newly added HLSL effects preserved'
    $null=Must-Cyi @('--json','verify') $installedCli;Check $true 'managed installation verifies after startup and mutable shader edits'
    $null=Must-Cyi @('--json','rollback') $installedCli
    Check ((Get-Item -LiteralPath $application).VersionInfo.ProductVersion -eq $base) 'real rollback restores previous native application'
    $again=Invoke-Cyi @('--json','update','--apply') $installedCli;Check ($again.Code -eq 0) 'controlled unconfirmed update prepared'
    $suggested=$false
    for($i=0;$i -le $manifest.update.confirm_attempts;$i++){
        $start=Invoke-Cyi @('--json','startup') $installedCli
        if($start.Code -eq 103){$suggested=$true;break}
        Check ($start.Code -eq 0) 'unconfirmed startup attempt recorded'
    }
    Check $suggested 'real engine returns code 103 after unconfirmed startups'
    $null=Must-Cyi @('--json','rollback') $installedCli
    Check (-not(Test-Path -LiteralPath (Join-Path $state 'startup.json'))) 'rollback clears pending confirmation'
    $null=Must-Cyi @('--json','--yes','uninstall','--clean','--keep','config,data','--include','user_files') $installedCli
    $installed=$false
    Check (Wait-Until { -not(Test-Path -LiteralPath $install) } 20) 'complete test installation uninstalled'
    Check ((Hash $project) -eq $projectHash -and (Test-Path -LiteralPath $settings) -and (Test-Path -LiteralPath $legacyMarker)) 'uninstall preserves configuration, personal project and separate old program'
    Check ((Get-Item -LiteralPath $projectRegistry).GetValue('') -eq $oldDefault) 'uninstall preserves previous Windows association'
    Write-Host "$script:checks acceptance checks passed. Evidence retained in $work"
}finally{
    if($installed -and (Test-Path -LiteralPath (Join-Path $install '_cyinstall/cyinstall.exe'))){
        $cleanup=Invoke-Cyi @('--json','--yes','uninstall','--clean','--keep','config,data','--include','user_files') (Join-Path $install '_cyinstall/cyinstall.exe')
        if($cleanup.Code -ne 0){Write-Warning "Test installation retained: $install"}
    }
    if($createdDefault -and (Test-Path -LiteralPath $projectRegistry)){
        $key=Get-Item -LiteralPath $projectRegistry
        if($key.GetValue('') -eq 'Legacy.OtherProject'){
            $writeKey=[Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($projectRegistry.Substring(6),$true)
            try{$writeKey.DeleteValue('', $false)}finally{$writeKey.Dispose()}
        }
        if(-not $key.GetValueNames().Count -and -not $key.GetSubKeyNames().Count){Remove-Item -LiteralPath $projectRegistry}
    }
    if($createdLegacy -and (Test-Path -LiteralPath $legacyRegistry)){
        $key=Get-Item -LiteralPath $legacyRegistry
        if($key.GetValue('InstallLocation') -eq $legacy){Remove-ItemProperty -LiteralPath $legacyRegistry -Name InstallLocation}
        if(-not $key.GetValueNames().Count -and -not $key.GetSubKeyNames().Count){Remove-Item -LiteralPath $legacyRegistry}
    }
    foreach($name in $environmentNames){[Environment]::SetEnvironmentVariable($name,$environmentBefore[$name],'Process')}
}
