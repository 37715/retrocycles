$ErrorActionPreference='Stop'
$repo=(Resolve-Path "$PSScriptRoot/../..").Path
$workspace=Split-Path $repo -Parent
$lock=Get-Content "$PSScriptRoot/toolchain-lock.json" -Raw | ConvertFrom-Json
foreach($dependency in @('build_codeblocks','winlibs')) {
    $destination=Join-Path $workspace $dependency
    if(!(Test-Path -LiteralPath $destination)) {
        git clone "https://gitlab.com/armagetronad/$dependency.git" $destination
        if($LASTEXITCODE -ne 0) {throw "Clone failed: $dependency"}
        git -C $destination checkout --detach $lock.$dependency
        if($LASTEXITCODE -ne 0) {throw "Checkout failed: $dependency"}
    }
    if(Test-Path -LiteralPath (Join-Path $destination '.source-revision')) {
        $revision=(Get-Content (Join-Path $destination '.source-revision') -Raw).Trim()
    } else { $revision=git -C $destination rev-parse HEAD }
    if($revision -ne $lock.$dependency) {throw "Existing $dependency differs from the lock file; keep it safe and use a fresh parent directory."}
}
$archive=Join-Path $workspace 'w64devkit-i686-1.23.0.zip'
$compiler=Join-Path $workspace 'toolchain/w64devkit/bin/g++.exe'
if(!(Test-Path -LiteralPath $compiler)) {
    if(!(Test-Path -LiteralPath $archive)) {Invoke-WebRequest $lock.toolchain_url -OutFile $archive}
    if((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $lock.toolchain_sha256) {throw 'Toolchain SHA256 mismatch'}
    Expand-Archive -LiteralPath $archive -DestinationPath (Join-Path $workspace 'toolchain')
}
Write-Output 'Pinned native build dependencies are ready.'
