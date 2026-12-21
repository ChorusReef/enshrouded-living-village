# Build and check all three Windows modules from the source tree. No game access.
[CmdletBinding()]
param(
    [string]$Compiler = 'zig',
    [string]$OutputDirectory = (Join-Path $PSScriptRoot 'build/candidate')
)
$ErrorActionPreference = 'Stop'
$zig = (Get-Command $Compiler -CommandType Application -ErrorAction Stop).Source
$out = [IO.Path]::GetFullPath($OutputDirectory)
$before = @{}
foreach ($key in 'SOF_ZIG','SOF_RUNTIME_BUILD_ROOT','TMP','TEMP','ZIG_GLOBAL_CACHE_DIR','ZIG_LOCAL_CACHE_DIR') {
    $before[$key] = [Environment]::GetEnvironmentVariable($key)
}
Push-Location $PSScriptRoot
try {
    $env:SOF_ZIG = $zig
    $env:SOF_RUNTIME_BUILD_ROOT = Join-Path $out 'staff'
    & './runtime/check.ps1' -SilentAudioDevice
    & './dialogue/build.ps1' -Compiler $zig -BuildRoot (Join-Path $out 'dialogue')
    $bed = Join-Path $out 'bed'
    $env:TEMP = Join-Path $bed 'tmp'
    $env:TMP = $env:TEMP
    $env:ZIG_GLOBAL_CACHE_DIR = Join-Path $bed 'zig-global'
    $env:ZIG_LOCAL_CACHE_DIR = Join-Path $bed 'zig-local'
    New-Item -ItemType Directory -Force -Path $env:TEMP | Out-Null
    $common = @('-std=c11','-UNDEBUG','-Wall','-Wextra','-Werror','-O2','-Iruntime/native/vendor','-Iruntime',
                'runtime/world_binding.c','runtime/target_model.c','-lshell32','-lole32','-luuid')
    $test = Join-Path $bed 'test_lifecycle.exe'
    & $zig cc @common 'bed-recovery/test_lifecycle.c' -o $test
    if ($LASTEXITCODE) { throw 'Bed recovery tests did not compile' }
    & $test
    if ($LASTEXITCODE) { throw 'Bed recovery tests failed' }
    & $zig cc @common -shared -s 'bed-recovery/resident_rally.c' -o (Join-Path $bed 'resident_rally.dll')
    if ($LASTEXITCODE) { throw 'Bed recovery build failed' }
    $artifacts = foreach ($path in 'staff/resident_controls.dll','dialogue/dynamic_npc_dialogue.dll','bed/resident_rally.dll') {
        [ordered]@{ path=$path; sha256=(Get-FileHash -LiteralPath (Join-Path $out $path) -Algorithm SHA256).Hash }
    }
    $receipt = [ordered]@{ version=(Get-Content -Raw 'runtime/mod.json' | ConvertFrom-Json).version
        offlineTestsPassed=$true; artifacts=$artifacts }
    [IO.File]::WriteAllText((Join-Path $out 'verified-build.json'),($receipt | ConvertTo-Json -Depth 4))
    Write-Output 'All three modules built and checked offline. No installation or publication.'
} finally {
    Pop-Location
    foreach ($key in $before.Keys) { [Environment]::SetEnvironmentVariable($key,$before[$key]) }
}
