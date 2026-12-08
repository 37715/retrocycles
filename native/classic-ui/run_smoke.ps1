param([string]$Name='classic-menu',[string]$Mode='menus',[switch]$Reuse,[int]$Width=1280,[int]$Height=800)
$ErrorActionPreference='Stop'
$workspace=Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
$stage=Join-Path $workspace 'native-build/LightSmoke'
$dest=Join-Path $workspace "native-evidence/$Name"
New-Item -ItemType Directory -Force -Path (Join-Path $dest 'var') | Out-Null
$config=@"
INCLUDE default.cfg
FIRST_USE 0
FULLSCREEN 0
CUSTOM_SCREEN_WIDTH $Width
CUSTOM_SCREEN_HEIGHT $Height
ARMAGETRON_WINDOWSIZE -1
ARMAGETRON_WINDOWSIZE_W $Width
ARMAGETRON_WINDOWSIZE_H $Height
PLAYER_1 detach
INCLUDE keys_cursor.cfg
SP_NUM_AIS 4
"@
if(!$Reuse) {
 Set-Content -LiteralPath (Join-Path $dest 'user.cfg') -Value $config
 Set-Content -LiteralPath (Join-Path $dest 'var/user.cfg') -Value $config
}
Get-ChildItem -LiteralPath $stage -File | Where-Object {$_.Name -like '*-checks.txt' -or $_.Name -in 'flow-trace.txt','menu-labels.txt','smoke-failure.txt' -or $_.Extension -eq '.ppm'} | ForEach-Object {Remove-Item -LiteralPath $_.FullName}
$started=Get-Date
$env:RETROCYCLES_SMOKE=$Mode
$env:RETROCYCLES_SMOKE_WIDTH=$Width
$env:RETROCYCLES_SMOKE_HEIGHT=$Height
$p=Start-Process -FilePath (Join-Path $stage 'retrocycles.exe') -WorkingDirectory $stage -ArgumentList "--datadir . --userdatadir $dest --userconfigdir $dest" -WindowStyle Hidden -PassThru -RedirectStandardError (Join-Path $dest 'stderr.txt') -RedirectStandardOutput (Join-Path $dest 'stdout.txt')
Remove-Item -LiteralPath Env:RETROCYCLES_SMOKE,Env:RETROCYCLES_SMOKE_WIDTH,Env:RETROCYCLES_SMOKE_HEIGHT
if(!$p.WaitForExit(80000)){Stop-Process -Id $p.Id;throw "$Name exceeded 80 seconds"}
Get-ChildItem -LiteralPath $stage -File | Where-Object {$_.LastWriteTime -ge $started -and $_.Extension -in '.txt','.ppm'} | Copy-Item -Destination $dest
"$Name exit=$($p.ExitCode)"
if($p.ExitCode -ne 0){Get-Content (Join-Path $dest 'stderr.txt') -Tail 15;throw "$Name failed"}
