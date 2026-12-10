@echo off
REM 建置整個方案並跑 CoreTest（實際工作在 build.ps1）
REM   build.bat            Debug 建置 + CoreTest --all
REM   build.bat run        建置後直接開遊戲
REM   build.bat -Release   Release 建置
REM 一般的命令提示字元就可以執行，不需要 Developer Command Prompt。
setlocal
cd /d "%~dp0"
if /i "%1"=="run" (
    powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1 -NoTest || exit /b 1
    start "" bin\Debug\AwaySoMuch.exe
    exit /b 0
)
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1 %*
