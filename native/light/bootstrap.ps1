$ErrorActionPreference='Stop'
$repo=(Resolve-Path "$PSScriptRoot/../..").Path
$workspace=Split-Path $repo -Parent
$lock=Get-Content "$PSScriptRoot/toolchain-lock.json" -Raw | ConvertFrom-Json
# The native branch imported upstream source without its tag/history. The turn
# regressions need that exact annotated tag, even after a full repository clone.
if(Test-Path -LiteralPath (Join-Path $repo '.git')) {
    $baselineRef='refs/rcl/upstream/v0.2.9.3.1'
    git -C $repo fetch --no-tags --depth=1 https://gitlab.com/armagetronad/armagetronad.git "refs/tags/v0.2.9.3.1:$baselineRef"
    if($LASTEXITCODE -ne 0) {throw 'Could not fetch the pinned upstream baseline for turn regressions'}
    $baseline=git -C $repo rev-parse $baselineRef
    if($LASTEXITCODE -ne 0 -or $baseline -ne $lock.source_base) {throw 'Upstream tag differs from source_base in the lock file'}
}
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
