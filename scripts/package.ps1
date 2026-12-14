# scripts/package.ps1 — 把 Release 版打包成可以發布的 zip
#   .\scripts\package.ps1 -Version AwaySoMuch-beta.v.2
#     → dist\AwaySoMuch-beta.v.2.zip，裡面是 AwaySoMuch\ 資料夾：
#       AwaySoMuch.exe、README.md、levels\、solutions\、assets\（不含 saves\）
# 要先建好 Release：.\build.ps1 -Release
# GitHub Actions 的 CI 和 Release workflow 也用這個腳本。
param(
    [Parameter(Mandatory = $true)][string]$Version,
    [string]$OutDir = 'dist'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'bin\Release\AwaySoMuch.exe'
if (-not (Test-Path $exe)) { throw "bin\Release\AwaySoMuch.exe not found: run .\build.ps1 -Release first" }

$out = Join-Path $root $OutDir
$stage = Join-Path $out 'stage'
$pkg = Join-Path $stage 'AwaySoMuch'
$zip = Join-Path $out "$Version.zip"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
if (Test-Path $zip) { Remove-Item $zip -Force }
New-Item -ItemType Directory -Force $pkg | Out-Null

Copy-Item $exe, (Join-Path $root 'README.md') $pkg
foreach ($d in 'levels', 'solutions', 'assets') { Copy-Item (Join-Path $root $d) $pkg -Recurse }

# Windows 10 以後內建的 tar.exe 會做標準 zip（路徑用 /，解壓工具都認得）
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'
Push-Location $stage
try { & $tar -a -c -f $zip AwaySoMuch; if ($LASTEXITCODE -ne 0) { throw 'tar failed' } }
finally { Pop-Location }
Remove-Item $stage -Recurse -Force

$entries = & $tar -t -f $zip
if ($entries -match '(^|/)saves/') { throw 'the zip contains saves/' }
foreach ($need in 'AwaySoMuch/AwaySoMuch.exe', 'AwaySoMuch/levels/series.txt', 'AwaySoMuch/assets/') {
    if (-not ($entries -contains $need)) { throw "the zip is missing $need" }
}
$size = (Get-Item $zip).Length
Write-Host "$zip  ($($entries.Count) entries, $size bytes)" -ForegroundColor Green
