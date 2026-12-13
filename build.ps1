# build.ps1 — 不開 Visual Studio 也能建置與測試
#   .\build.ps1              建 Debug，然後跑測試（CPU 語意測試 + 指令說明檢查 + 每關參考解答）
#   .\build.ps1 -Release     建 Release
#   .\build.ps1 -NoTest      只建置
# 結束代碼：建置失敗、CPU 語意測試沒過、或 levels/reference.txt 檢查沒過 → 非 0。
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
        # XCHG 和字串指令（MOVS / CMPS / SCAS / STOS / LODS、REP）- tests\cpu_test2
        & $coretest tests\cpu_test2.txt tests\cpu_test2.asm
        if ($LASTEXITCODE -ne 0) { $cpuResult = $LASTEXITCODE }
        # 比 16 x 10 大的地圖（地圖可變大小）：邊界、傳送門、終點在右下角 - tests\big_map
        & $coretest tests\big_map.txt tests\big_map.asm
        if ($LASTEXITCODE -ne 0) { $cpuResult = $LASTEXITCODE }

        # 每關 new: 的指令都要有說明和範例（關卡簡報用），範例要組譯得過
        Write-Host "`n=== Instruction reference (CoreTest --check) ===" -ForegroundColor Cyan
        & $coretest --check
        $refResult = $LASTEXITCODE

        Write-Host "`n=== Level solutions (CoreTest --all) ===" -ForegroundColor Cyan
        & $coretest --all
    } finally {
        Pop-Location
    }

    if ($cpuResult -ne 0) {
        Write-Host "`nCPU semantics test FAILED" -ForegroundColor Red
        exit 1
    }
    if ($refResult -ne 0) {
        Write-Host "`nlevels\reference.txt check FAILED (see the list above)" -ForegroundColor Red
        exit 1
    }
    Write-Host "`nCPU semantics test and reference check passed" -ForegroundColor Green
}
exit 0
