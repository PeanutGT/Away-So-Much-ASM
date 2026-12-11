# build.ps1 — 不開 Visual Studio 也能建置與測試
#   .\build.ps1              建 Debug，然後跑測試（CPU 語意測試 + 每關參考解答）
#   .\build.ps1 -Release     建 Release
#   .\build.ps1 -NoTest      只建置
# 結束代碼：建置失敗或 CPU 語意測試沒過 → 非 0。
# 關卡解答（CoreTest --all）只印進度表，不影響結束代碼：還沒做的關卡本來就會 SKIP / FAULT。
param([switch]$Release, [switch]$NoTest)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$config = if ($Release) { 'Release' } else { 'Debug' }

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found: install Visual Studio 2022 with "Desktop development with C++"' }

& $msbuild "$root\AwaySoMuch.sln" /m /nologo /v:minimal "/p:Configuration=$config" "/p:Platform=x86"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $NoTest) {
    $coretest = "$root\bin\$config\CoreTest.exe"
    Push-Location $root
    try {
        # 每一條指令的語意（旗標、溢位、LOOP…），改指令時關卡剛好沒用到的也會被抓到
        Write-Host "`n=== CPU semantics test (tests\cpu_test) ===" -ForegroundColor Cyan
        & $coretest tests\cpu_test.txt tests\cpu_test.asm
        $cpuResult = $LASTEXITCODE

        Write-Host "`n=== Level solutions (CoreTest --all) ===" -ForegroundColor Cyan
        & $coretest --all
    } finally {
        Pop-Location
    }

    if ($cpuResult -ne 0) {
        Write-Host "`nCPU semantics test FAILED" -ForegroundColor Red
        exit 1
    }
    Write-Host "`nCPU semantics test passed" -ForegroundColor Green
}
exit 0
