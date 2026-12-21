$ErrorActionPreference = 'Stop'
$runtimeDir = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$zig = if($env:SOF_ZIG){(Resolve-Path -LiteralPath $env:SOF_ZIG).Path}else{(Resolve-Path -LiteralPath (Join-Path $runtimeDir '../chair-probe/.toolchain/ziglang/zig.exe')).Path}
$buildDir = if($env:SOF_RUNTIME_BUILD_ROOT){Join-Path ([IO.Path]::GetFullPath($env:SOF_RUNTIME_BUILD_ROOT)) 'tests'}else{Join-Path $PSScriptRoot 'build'}
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $buildDir 'zig-global'
$env:ZIG_LOCAL_CACHE_DIR=Join-Path $buildDir 'zig-local'
$env:TEMP=Join-Path $buildDir 'tmp'
$env:TMP=$env:TEMP
New-Item -ItemType Directory -Force -Path $env:TEMP | Out-Null
$exe = Join-Path $buildDir 'test_controller.exe'
& $zig cc -std=c11 -Wall -Wextra -Werror -O0 -g (Join-Path $PSScriptRoot 'test_controller.c') (Join-Path $runtimeDir 'wardrobe/wardrobe_render.c') (Join-Path $runtimeDir 'target_model.c') (Join-Path $runtimeDir 'content/content.c') (Join-Path $runtimeDir 'ui/ui.c') (Join-Path $runtimeDir 'ui/preset_dialog.c') (Join-Path $runtimeDir 'ui/preset_dialog.rc') (Join-Path $runtimeDir 'native/assignment_pool.c') (Join-Path $runtimeDir 'native/seat_kernel.c') -o $exe -luser32
if ($LASTEXITCODE -ne 0) { throw "Integrated controller test compilation failed ($LASTEXITCODE)" }
& $exe $buildDir
if ($LASTEXITCODE -ne 0) { throw "Integrated controller tests failed ($LASTEXITCODE)" }
