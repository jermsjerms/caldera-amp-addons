#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'

$dll = Join-Path $PSScriptRoot 'version.dll'
if (-not (Test-Path $dll)) { $dll = Join-Path $PSScriptRoot 'build\version.dll' }
if (-not (Test-Path $dll)) { throw "version.dll not found (checked $PSScriptRoot and $PSScriptRoot\build)." }

$target = 'C:\Program Files\Caldera Amp\version.dll'

$proc = Get-Process -Name 'caldera-amp' -ErrorAction SilentlyContinue
if ($proc) {
    Write-Error "caldera-amp is running. Please close it and run install.ps1 again."
    exit 1
}

if (Test-Path $target) {
    $bytes = [System.IO.File]::ReadAllBytes($target)
    $ascii = [System.Text.Encoding]::ASCII.GetString($bytes)
    $utf16 = [System.Text.Encoding]::Unicode.GetString($bytes)
    if ($ascii -notmatch 'caldera-addons' -and $utf16 -notmatch 'caldera-addons') {
        Write-Error "Refusing to overwrite $target : existing file does not contain the 'caldera-addons' marker (not installed by us)."
        exit 1
    }
}

Copy-Item -Path $dll -Destination $target -Force
Write-Host "Installed $dll -> $target"
