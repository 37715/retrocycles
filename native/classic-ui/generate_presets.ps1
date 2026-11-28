param([string]$OutputDirectory='', [switch]$Install)
$ErrorActionPreference='Stop'
$workspace=Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
if(!$OutputDirectory) { $OutputDirectory=Join-Path $workspace 'native-evidence/preset-gallery' }
$OutputDirectory=[IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$previousOutput=$env:AA_PRESET_OUTPUT
$previousIsolated=$env:AA_PRESET_ISOLATED
try {
    $env:AA_PRESET_OUTPUT=$OutputDirectory
    $env:AA_PRESET_ISOLATED='1'
    # run_smoke creates a disposable profile and supplies --userdatadir. The
    # capture hook never invokes preset persistence or touches a personal profile.
    & "$PSScriptRoot/run_smoke.ps1" -Name 'preset-capture' -Mode 'capture-presets'
} finally {
    $env:AA_PRESET_OUTPUT=$previousOutput
    $env:AA_PRESET_ISOLATED=$previousIsolated
}
$groups=@{'camera-previews'=@('legacy','balanced','elevated','fixed','adaptive');'wall-previews'=@('legacy','glass','smooth','neon')}
foreach($group in $groups.Keys) {
    foreach($name in $groups[$group]) {
        $path=Join-Path $OutputDirectory "$group/$name.png"
        $bytes=[IO.File]::ReadAllBytes($path)
        if($bytes.Length -lt 24 -or [BitConverter]::ToString($bytes,0,8) -ne '89-50-4E-47-0D-0A-1A-0A') { throw "Missing PNG: $path" }
        $width=[Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($bytes,16))
        $height=[Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($bytes,20))
        if($width -ne 512 -or $height -ne 288) { throw "Unexpected preview dimensions: $path" }
        if($Install) { Copy-Item -LiteralPath $path -Destination (Join-Path $PSScriptRoot "presets/$group/$name.png") }
        "${group}/${name}.png: ${width}x${height}, $($bytes.Length) bytes, $((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash)"
    }
}
Get-Content -LiteralPath (Join-Path $OutputDirectory 'capture-report.txt')
