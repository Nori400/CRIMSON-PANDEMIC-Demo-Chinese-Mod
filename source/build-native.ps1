$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$native = Join-Path $root 'native-toolchain'
$toolchain = Get-ChildItem -LiteralPath $native -Directory -Filter 'llvm-mingw*' | Select-Object -First 1
$toolBin = Join-Path $toolchain.FullName 'bin'
$cc = Join-Path $toolBin 'x86_64-w64-mingw32-clang.exe'
$cxx = Join-Path $toolBin 'x86_64-w64-mingw32-clang++.exe'
$minHook = Join-Path $native 'minhook-1.3.4'
$output = Join-Path $root 'native-build'
$null = New-Item -Path $output -ItemType Directory -Force
$include = Join-Path $minHook 'include'

$objects = foreach ($relative in 'buffer.c','hook.c','trampoline.c','hde\hde64.c') {
    $name = [IO.Path]::GetFileNameWithoutExtension($relative)
    $target = Join-Path $output "$name.obj"
    & $cc '-O2' '-I' $include '-c' (Join-Path $minHook ('src\' + $relative)) '-o' $target
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $target
}
& $cxx '-std=c++20' '-O2' '-Wall' '-Wextra' '-shared' '-static' '-fvisibility=hidden' '-I' $include `
    (Join-Path $root 'native-mod.cpp') (Join-Path $root 'native-version.cpp') (Join-Path $root 'native-version.def') `
    @objects '-Wl,--exclude-all-symbols' '-lgdi32' '-o' (Join-Path $output 'version.dll')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
