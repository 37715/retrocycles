param(
    [ValidateSet('Classic','Light')][string]$Variant='Light',
    [ValidateSet('Release','Debug')][string]$Configuration='Release',
    [switch]$Smoke, [switch]$Dedicated
)
$ErrorActionPreference='Stop'
$buildArgs=@("$PSScriptRoot/build_native.py",'--variant',$Variant)
if($Configuration -eq 'Debug') { $buildArgs+='--debug' }
if($Smoke) { $buildArgs+='--smoke' }
if($Dedicated) { $buildArgs+='--dedicated' }
python @buildArgs
if($LASTEXITCODE -ne 0) { throw 'Native build failed. See the retained object/link logs.' }
