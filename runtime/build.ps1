# Outputs use the configured build root. No installer or live game/save mutation.
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
 $compiler=if($env:SOF_ZIG){Resolve-Path -LiteralPath $env:SOF_ZIG}else{Resolve-Path '..\chair-probe\.toolchain\ziglang\zig.exe'}
 $build=if($env:SOF_RUNTIME_BUILD_ROOT){[IO.Path]::GetFullPath($env:SOF_RUNTIME_BUILD_ROOT)}else{Join-Path $PSScriptRoot 'build'}
 New-Item -ItemType Directory -Force -Path $build,(Join-Path $build 'tmp')|Out-Null
 $env:ZIG_GLOBAL_CACHE_DIR=Join-Path $build 'zig-global'
 $env:ZIG_LOCAL_CACHE_DIR=Join-Path $build 'zig-local'
 $env:TEMP=Join-Path $build 'tmp';$env:TMP=$env:TEMP
 & $compiler cc -std=c11 -UNDEBUG -Wall -Wextra -Werror -O1 target_model.c test_target_model.c -o (Join-Path $build 'test_target_model.exe')
 if($LASTEXITCODE -ne 0){throw 'Target identity test build failed'}
 & (Join-Path $build 'test_target_model.exe')
 if($LASTEXITCODE -ne 0){throw 'Target identity tests failed'}
 & $compiler cc -std=c11 -UNDEBUG -Wall -Wextra -Werror -O1 world_binding.c target_model.c test_world_binding.c -o (Join-Path $build 'test_world_binding.exe') -lshell32 -lole32 -luuid
 if($LASTEXITCODE -ne 0){throw 'World setup test build failed'}
 & (Join-Path $build 'test_world_binding.exe')
 if($LASTEXITCODE -ne 0){throw 'World setup tests failed'}
 & $compiler cc -std=c11 -fms-extensions -Wall -Wextra -Werror -O1 -s -shared controller.c wardrobe/wardrobe_render.c world_binding.c target_model.c native\staff_runtime.c native\assignment_pool.c native\seat_kernel.c native\home_guard.c content\content.c ui\ui.c ui\preset_dialog.c ui\preset_dialog.rc music\shared-source\audio.c music\shared-source\audio_settings.c -o (Join-Path $build 'resident_controls.dll') -luser32 -lxaudio2_9 -lshell32 -lole32 -luuid -ladvapi32
 if($LASTEXITCODE -ne 0){throw 'Integrated resident controls build failed'}
 'Integrated candidate compiled; not installed and not yet verified in-game.'
} finally {Pop-Location}
