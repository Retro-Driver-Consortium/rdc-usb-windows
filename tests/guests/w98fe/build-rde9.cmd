@echo off
rem build-rde9.cmd <NASM folder> <output folder>
rem Builds guest\rde9.asm into <output>\RDE9.COM with NASM. Not tracked.
setlocal
if "%~2"=="" goto usage
if not exist "%~1\nasm.exe" goto nonasm
if not exist "%~2\NUL" md "%~2"
"%~1\nasm.exe" -f bin -o "%~2\RDE9.COM" "%~dp0guest\rde9.asm"
if errorlevel 1 exit /b 1
exit /b 0
:nonasm
echo no nasm.exe under %~1
exit /b 1
:usage
echo usage: build-rde9.cmd nasm-folder output-folder
exit /b 1
