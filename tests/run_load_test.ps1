$ErrorActionPreference = 'Continue'
$root = Split-Path $PSScriptRoot
$t = Join-Path $env:TEMP 'caldera-addons-test'
New-Item -ItemType Directory -Force $t | Out-Null
Set-Content "$t\t.cpp" "#include <windows.h>`nint main(){DWORD h=0;GetFileVersionInfoSizeW(L""kernel32.dll"",&h);Sleep(5000);return 0;}"
& "C:\Program Files\LLVM\bin\clang++.exe" "$t\t.cpp" -o "$t\caldera-amp.exe" -lversion
"build exit $LASTEXITCODE"
Copy-Item "$root\build\version.dll" $t -Force
$p = Start-Process "$t\caldera-amp.exe" -PassThru
Start-Sleep 2
$p.Refresh()
$p.Modules | Where-Object ModuleName -ieq 'version.dll' | ForEach-Object FileName
$p.WaitForExit(15000)
$log = "$env:LOCALAPPDATA\caldera-addons\addon.log"
if (Test-Path $log) { Get-Content $log; Move-Item $log "$t\addon-test.log" -Force } else { "NO LOG" }
