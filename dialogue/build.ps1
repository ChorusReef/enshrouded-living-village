param([string]$Compiler = 'zig', [string]$BuildRoot = (Join-Path $PSScriptRoot 'build'))
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    $build = (New-Item -ItemType Directory -Force -Path $BuildRoot).FullName
    $sourceNames=@('runtime.c','packs.c','packs.h','playback.c','playback.h','load.c','load.h','layouts.h','test_packs.c','test_runtime.c','vendor/emf_api.h','build.ps1')
    $sourceBefore=@($sourceNames | ForEach-Object { [ordered]@{path=$_;sha256=(Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()} })
    $env:ZIG_GLOBAL_CACHE_DIR=Join-Path $build 'zig-global'
    $env:ZIG_LOCAL_CACHE_DIR=Join-Path $build 'zig-local'
    & $Compiler cc -std=c11 -UNDEBUG -Wall -Wextra -Werror -O1 test_packs.c packs.c playback.c load.c -o (Join-Path $build 'test_packs.exe')
    if($LASTEXITCODE -ne 0){throw 'Pack test build failed'}
    & (Join-Path $build 'test_packs.exe')
    if($LASTEXITCODE -ne 0){throw 'Pack tests failed'}
    & $Compiler cc -std=c11 -UNDEBUG -Wall -Wextra -Werror -O1 test_runtime.c packs.c playback.c load.c -o (Join-Path $build 'test_runtime.exe')
    if($LASTEXITCODE -ne 0){throw 'Runtime test build failed'}
    & (Join-Path $build 'test_runtime.exe')
    if($LASTEXITCODE -ne 0){throw 'Runtime tests failed'}
    $dll = Join-Path $build 'dynamic_npc_dialogue.dll'
    & $Compiler cc -std=c11 -Wall -Wextra -Werror -O1 -s -shared runtime.c packs.c playback.c load.c -o $dll
    if($LASTEXITCODE -ne 0){throw 'Dialogue runtime build failed'}
    foreach($row in $sourceBefore){if((Get-FileHash -LiteralPath $row.path -Algorithm SHA256).Hash.ToLowerInvariant() -ne $row.sha256){throw ('Source changed during checks: '+$row.path)}}
    $checkedBuild=[ordered]@{version='0.3.0';recordedUtc=[DateTime]::UtcNow.ToString('o');sourceTestsPassed=$true;sourceFiles=$sourceBefore;dllSHA256=(Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash.ToLowerInvariant();installed=$false;published=$false}
    [IO.File]::WriteAllText((Join-Path $build 'source-verification.json'),($checkedBuild|ConvertTo-Json -Depth 5)+[Environment]::NewLine)
} finally { Pop-Location }
