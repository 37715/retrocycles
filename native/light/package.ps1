param([ValidateSet('Classic','Light')][string]$Variant='Light',[Parameter(Mandatory=$true)][string]$Destination)
$ErrorActionPreference='Stop'
python "$PSScriptRoot/package_native.py" --variant $Variant --destination $Destination
if($LASTEXITCODE -ne 0) {throw 'Package validation failed.'}
