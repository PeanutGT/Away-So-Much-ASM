# build.ps1 — 不開 Visual Studio 也能建置與測試
#   .\build.ps1              建 Debug，然後跑 CoreTest --all
#   .\build.ps1 -Release     建 Release
#   .\build.ps1 -NoTest      只建置
param([switch]$Release, [switch]$NoTest)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$config = if ($Release) { 'Release' } else { 'Debug' }

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found: install Visual Studio 2022 with "Desktop development with C++"' }

& $msbuild "$root\CodeBot.sln" /m /nologo /v:minimal "/p:Configuration=$config" "/p:Platform=x86"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $NoTest) {
    Write-Host "`n=== CoreTest --all ===" -ForegroundColor Cyan
    & "$root\bin\$config\CoreTest.exe" --all
}
