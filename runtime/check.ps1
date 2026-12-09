param([switch]$SilentAudioDevice)
# Offline verification only; no live game/save writes.
$ErrorActionPreference='Stop'
& (Join-Path $PSScriptRoot 'native\build.ps1')
& (Join-Path $PSScriptRoot 'content\build-content.ps1')
& (Join-Path $PSScriptRoot 'music\shared-source\check.ps1') -SilentDevice:$SilentAudioDevice
Push-Location $PSScriptRoot
try {
 $compiler=if($env:SOF_ZIG){Resolve-Path -LiteralPath $env:SOF_ZIG}else{Resolve-Path '..\chair-probe\.toolchain\ziglang\zig.exe'}
 $build=if($env:SOF_RUNTIME_BUILD_ROOT){Join-Path ([IO.Path]::GetFullPath($env:SOF_RUNTIME_BUILD_ROOT)) 'ui'}else{Join-Path $PSScriptRoot 'build'}
 New-Item -ItemType Directory -Force -Path $build,(Join-Path $build 'tmp')|Out-Null
 $env:ZIG_GLOBAL_CACHE_DIR=Join-Path $build 'zig-global'
 $env:ZIG_LOCAL_CACHE_DIR=Join-Path $build 'zig-local'
 $env:TEMP=Join-Path $build 'tmp';$env:TMP=$env:TEMP
 & $compiler cc -std=c11 -UNDEBUG -Wall -Wextra -Werror -O1 ui\ui.c ui\test_ui.c -o (Join-Path $build 'test_ui.exe')
 if($LASTEXITCODE -ne 0){throw 'UI test compilation failed'}
 & (Join-Path $build 'test_ui.exe')
 if($LASTEXITCODE -ne 0){throw 'UI tests failed'}
} finally {Pop-Location}
& (Join-Path $PSScriptRoot 'tests\build-controller-tests.ps1')
& (Join-Path $PSScriptRoot 'build.ps1')
'All offline suites and integrated DLL link passed. Live behavior remains unverified.'
