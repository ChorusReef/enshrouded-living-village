param([switch]$SilentDevice)
$ErrorActionPreference='Stop'
$runtime=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
$compiler = if($env:SOF_ZIG){(Resolve-Path -LiteralPath $env:SOF_ZIG).Path}else{(Resolve-Path -LiteralPath (Join-Path $runtime '../chair-probe/.toolchain/ziglang/zig.exe')).Path}
$build=if($env:SOF_RUNTIME_BUILD_ROOT){Join-Path ([IO.Path]::GetFullPath($env:SOF_RUNTIME_BUILD_ROOT)) 'audio-tests'}else{Join-Path $PSScriptRoot 'build'}
New-Item -ItemType Directory -Path $build,(Join-Path $build 'tmp') -Force | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $build 'zig-global';$env:ZIG_LOCAL_CACHE_DIR=Join-Path $build 'zig-local'
$env:TEMP=Join-Path $build 'tmp';$env:TMP=$env:TEMP
& node (Join-Path $PSScriptRoot 'test-render.cjs')
if($LASTEXITCODE -ne 0){throw 'Render checks failed'}
& node (Join-Path $PSScriptRoot 'test-game-music-reader.cjs')
if($LASTEXITCODE -ne 0){throw 'Standalone music reader/setup checks failed'}
& node (Join-Path $PSScriptRoot 'test-install-music.cjs')
if($LASTEXITCODE -ne 0){throw 'Music install/restore checks failed'}
& node (Join-Path $PSScriptRoot 'test-configure-world.cjs')
if($LASTEXITCODE -ne 0){throw 'Local world setup checks failed'}
& $compiler cc -std=c11 -UNDEBUG -municode -Wall -Wextra -Werror -O1 (Join-Path $PSScriptRoot 'test_audio.c') -o (Join-Path $build 'test_audio.exe')
if($LASTEXITCODE -ne 0){throw 'Audio mock harness compilation failed'}
& (Join-Path $build 'test_audio.exe') $build
if($LASTEXITCODE -ne 0){throw 'Audio mock harness failed'}
& $compiler cc -std=c11 -UNDEBUG -municode -Wall -Wextra -Werror -O1 (Join-Path $PSScriptRoot 'audio_settings.c') (Join-Path $PSScriptRoot 'test_audio_settings.c') (Join-Path $runtime 'content/content.c') -o (Join-Path $build 'test_audio_settings.exe') -ladvapi32
if($LASTEXITCODE -ne 0){throw 'Saved audio settings harness compilation failed'}
& (Join-Path $build 'test_audio_settings.exe') $build
if($LASTEXITCODE -ne 0){throw 'Saved audio settings fixture checks failed'}
if($SilentDevice){
 & $compiler cc -std=c11 -UNDEBUG -municode -Wall -Wextra -Werror -O1 (Join-Path $PSScriptRoot 'test_audio_device.c') -o (Join-Path $build 'test_audio_device.exe') -lxaudio2_9 -lole32
 if($LASTEXITCODE -ne 0){throw 'Silent device harness compilation failed'}
 & (Join-Path $build 'test_audio_device.exe') $build
 if($LASTEXITCODE -ne 0){throw 'Silent device harness failed'}
}
