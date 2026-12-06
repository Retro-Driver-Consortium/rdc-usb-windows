@echo off
rem Build PRNJOB.EXE with MSVC 6.0 (RDCU_MSVC6), in the given folder.
setlocal
if "%~1"=="" (
    echo Usage: build_prnjob.cmd OUT
    exit /b 2
)
if not defined RDCU_MSVC6 (
    echo Set RDCU_MSVC6 to the MSVC 6.0 kit folder.
    exit /b 2
)
set "VC=%RDCU_MSVC6%\VC98"
set "PATH=%VC%\Bin;%RDCU_MSVC6%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\Include"
set "LIB=%VC%\Lib"
set "OUT=%~f1"
if not exist "%OUT%" mkdir "%OUT%" || exit /b 1
"%VC%\Bin\cl.exe" /nologo /c /W3 /WX /O1 /MT /Fo"%OUT%\prnjob.obj" "%~dp0prnjob.c" || exit /b 1
"%VC%\Bin\link.exe" /nologo /subsystem:console,4.0 /out:"%OUT%\PRNJOB.EXE" "%OUT%\prnjob.obj" libcmt.lib kernel32.lib advapi32.lib winspool.lib
exit /b %errorlevel%
