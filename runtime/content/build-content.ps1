param([switch]$CompileOnly)
$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
$zig = if($env:SOF_ZIG){(Resolve-Path -LiteralPath $env:SOF_ZIG).Path}else{Join-Path $projectRoot 'chair-probe/.toolchain/ziglang/zig.exe'}
if (-not (Test-Path -LiteralPath $zig)) { throw "Project-local Zig compiler missing: $zig" }
$buildDir = if($env:SOF_RUNTIME_BUILD_ROOT){Join-Path ([IO.Path]::GetFullPath($env:SOF_RUNTIME_BUILD_ROOT)) 'content'}else{Join-Path $PSScriptRoot 'build'}
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $buildDir 'zig-global'
$env:ZIG_LOCAL_CACHE_DIR=Join-Path $buildDir 'zig-local'
$env:TEMP=Join-Path $buildDir 'tmp';$env:TMP=$env:TEMP
$env:SOF_CONTENT_TEST_OUTPUT=$buildDir
New-Item -ItemType Directory -Force -Path $env:TEMP | Out-Null
$exe = Join-Path $buildDir 'test_content.exe'
& $zig cc -std=c11 -Wall -Wextra -Werror -O0 -g (Join-Path $PSScriptRoot 'content.c') (Join-Path $PSScriptRoot 'test_content.c') -o $exe
if ($LASTEXITCODE -ne 0) { throw "Content compilation failed ($LASTEXITCODE)" }
if (-not $CompileOnly) {
 Push-Location (Split-Path -Parent $projectRoot)
 try {
  & $exe (Join-Path $PSScriptRoot 'residents.example.json') (Join-Path $PSScriptRoot 'dialogue.example.json')
  if ($LASTEXITCODE -ne 0) { throw "Content tests failed ($LASTEXITCODE)" }
 } finally { Pop-Location }
}
