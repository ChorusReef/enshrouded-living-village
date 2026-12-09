$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
 $compiler=if($env:SOF_ZIG){Resolve-Path -LiteralPath $env:SOF_ZIG}else{Resolve-Path '..\..\chair-probe\.toolchain\ziglang\zig.exe'}
 $build=if($env:SOF_RUNTIME_BUILD_ROOT){Join-Path ([IO.Path]::GetFullPath($env:SOF_RUNTIME_BUILD_ROOT)) 'native'}else{Join-Path $PSScriptRoot 'build'}
 New-Item -ItemType Directory -Force -Path $build,(Join-Path $build 'tmp')|Out-Null
 $env:ZIG_GLOBAL_CACHE_DIR=Join-Path $build 'zig-global'
 $env:ZIG_LOCAL_CACHE_DIR=Join-Path $build 'zig-local'
 $env:TEMP=Join-Path $build 'tmp';$env:TMP=$env:TEMP
 & $compiler cc -std=c11 -UNDEBUG -Wall -Wextra -Werror -O1 seat_kernel.c test_seat_kernel.c -o (Join-Path $build 'test_seat_kernel.exe')
 if($LASTEXITCODE -ne 0){throw 'Seat kernel compilation failed'}
 & (Join-Path $build 'test_seat_kernel.exe')
 if($LASTEXITCODE -ne 0){throw 'Seat kernel tests failed'}
 & $compiler cc -std=c11 -UNDEBUG -Wall -Wextra -Werror -O1 home_guard.c test_home_guard.c -o (Join-Path $build 'test_home_guard.exe')
 if($LASTEXITCODE -ne 0){throw 'Home guard compilation failed'}
 & (Join-Path $build 'test_home_guard.exe')
 if($LASTEXITCODE -ne 0){throw 'Home guard tests failed'}
 & $compiler cc -std=c11 -UNDEBUG -Wall -Wextra -Werror -O1 assignment_pool.c seat_kernel.c test_assignment_pool.c -o (Join-Path $build 'test_assignment_pool.exe')
 if($LASTEXITCODE -ne 0){throw 'Assignment pool compilation failed'}
 & (Join-Path $build 'test_assignment_pool.exe')
 if($LASTEXITCODE -ne 0){throw 'Assignment pool tests failed'}
 & $compiler cc -std=c11 -UNDEBUG -fms-extensions -Wall -Wextra -Werror -O1 test_adapter.c assignment_pool.c seat_kernel.c home_guard.c -o (Join-Path $build 'test_adapter.exe') -luser32
 if($LASTEXITCODE -ne 0){throw 'Native adapter harness compilation failed'}
 # A lock-unwind regression can deadlock inside its exception handler. Bound
 # only our offline harness; never leave a stalled test waiting for user input.
 $adapterOut=Join-Path $build 'test_adapter.stdout.log'
 $adapterErr=Join-Path $build 'test_adapter.stderr.log'
 $adapterTest=Start-Process -FilePath (Join-Path $build 'test_adapter.exe') -PassThru -WindowStyle Hidden -RedirectStandardOutput $adapterOut -RedirectStandardError $adapterErr
 try {
  if(-not $adapterTest.WaitForExit(20000)){
   $adapterTest.Kill();$adapterTest.WaitForExit()
   throw 'Native adapter harness exceeded 20 seconds (possible leaked lock)'
  }
  Get-Content -LiteralPath $adapterOut
  Get-Content -LiteralPath $adapterErr
  if($adapterTest.ExitCode -ne 0){throw "Native adapter harness tests failed ($($adapterTest.ExitCode))"}
 } finally {$adapterTest.Dispose()}
 & $compiler cc -std=c11 -fms-extensions -Wall -Wextra -Werror -O1 -shared staff_runtime.c assignment_pool.c seat_kernel.c home_guard.c bridge_stub.c -o (Join-Path $build 'staff_native_smoke.dll') -luser32
 if($LASTEXITCODE -ne 0){throw 'Native DLL link smoke test failed'}
 'Offline tests and native-only link passed. NOT installed and NOT proof of in-game behavior.'
} finally {Pop-Location}
