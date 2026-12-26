$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
# Single source of truth for the version; CI bumps it and names the zip from it.
$ver = (Get-Content (Join-Path $root 'VERSION')).Trim()
$out = Join-Path $root "build\caldera-amp-addons-v$ver.zip"
New-Item -ItemType Directory -Force -Path (Join-Path $root 'build') | Out-Null

$items = @(
    @{ src = 'build\version.dll';                    dst = 'version.dll' },
    @{ src = 'install.ps1';                          dst = 'install.ps1' },
    @{ src = 'uninstall.ps1';                        dst = 'uninstall.ps1' },
    @{ src = 'README.md';                            dst = 'README.md' },
    @{ src = 'LICENSE';                              dst = 'LICENSE.txt' },
    @{ src = 'third_party\minhook\LICENSE.txt';      dst = 'MinHook-LICENSE.txt' }
)

$stage = Join-Path $root 'build\_pkg_stage'
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force -Path $stage | Out-Null
foreach ($i in $items) {
    $s = Join-Path $root $i.src
    if (-not (Test-Path $s)) { throw "Missing required file: $($i.src)" }
    Copy-Item $s (Join-Path $stage $i.dst)
}
if (Test-Path $out) { Remove-Item $out -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $out
Remove-Item $stage -Recurse -Force
Write-Host "Created $out"
