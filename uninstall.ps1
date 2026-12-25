#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'

$target = 'C:\Program Files\Caldera Amp\version.dll'

$proc = Get-Process -Name 'caldera-amp' -ErrorAction SilentlyContinue
if ($proc) {
    Write-Error "caldera-amp is running. Please close it and run uninstall.ps1 again."
    exit 1
}

if (-not (Test-Path $target)) {
    Write-Host "Nothing to remove: $target does not exist."
    exit 0
}

$bytes = [System.IO.File]::ReadAllBytes($target)
$ascii = [System.Text.Encoding]::ASCII.GetString($bytes)
$utf16 = [System.Text.Encoding]::Unicode.GetString($bytes)
if ($ascii -notmatch 'caldera-addons' -and $utf16 -notmatch 'caldera-addons') {
    Write-Error "Refusing to delete $target : file does not contain the 'caldera-addons' marker (not installed by us)."
    exit 1
}

Remove-Item -Path $target -Force
Write-Host "Removed $target"
