@echo off
setlocal
REM 在 "x86 Native Tools Command Prompt for VS" 中執行
if "%IRVINE%"=="" set IRVINE=C:\Irvine
if not exist build mkdir build

ml /nologo /c /coff /Zi /I"%IRVINE%" /Fo"build\\" src\*.asm || exit /b 1
link /nologo /DEBUG /SUBSYSTEM:CONSOLE /LIBPATH:"%IRVINE%" /OUT:build\main.exe build\*.obj Irvine32.lib kernel32.lib user32.lib || exit /b 1

echo Build OK: build\main.exe
if /i "%1"=="run" build\main.exe
