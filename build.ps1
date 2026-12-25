$ErrorActionPreference = "Stop"
$clang = "C:\Program Files\LLVM\bin\clang++.exe"
$clangC = "C:\Program Files\LLVM\bin\clang.exe"
$out = Join-Path $PSScriptRoot "build"
$obj = Join-Path $out "obj"
New-Item -ItemType Directory -Force $out | Out-Null
New-Item -ItemType Directory -Force $obj | Out-Null
$mhInc = Join-Path $PSScriptRoot "third_party\minhook\include"
$mhSrc = Join-Path $PSScriptRoot "third_party\minhook\src"
$objs = @()
foreach ($f in @("buffer.c", "hook.c", "trampoline.c", "hde\hde64.c")) {
    $o = Join-Path $obj ([IO.Path]::GetFileNameWithoutExtension($f) + ".obj")
    & $clangC -c -O2 -fno-builtin -fno-builtin-memcpy -fno-builtin-memmove -fno-builtin-memset -include intrin.h -I $mhInc (Join-Path $mhSrc $f) -o $o
    if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
    $objs += $o
}
& $clang -shared -static -O2 -std=c++17 -I $mhInc (Join-Path $PSScriptRoot "src\core\main.cpp") (Join-Path $PSScriptRoot "src\core\proxy_version.cpp") (Join-Path $PSScriptRoot "src\features\overlay_probe.cpp") @objs -o (Join-Path $out "version.dll") -lbcrypt -lshell32 -ld3d11 -ld3dcompiler -luser32
if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
Write-Host "built $out\version.dll"
