@echo off
rem Build REGDMP31.EXE with MSVC 6.0 (RDCU_MSVC6), in the given folder.
setlocal
if "%~1"=="" (
    echo Usage: build_regdmp31.cmd OUT
    exit /b 2
)
if not defined RDCU_MSVC6 (
    echo Set RDCU_MSVC6 to the MSVC 6.0 kit folder.
    exit /b 2
)
set "VC=%RDCU_MSVC6%\VC98"
set "PATH=%VC%\Bin;%RDCU_MSVC6%\Common\MSDev98\Bin;%PATH%"
set "OUT=%~f1"
if not exist "%OUT%" mkdir "%OUT%" || exit /b 1
"%VC%\Bin\cl.exe" /nologo /c /W3 /WX /O1 /Zl /I"%VC%\Include" /Fo"%OUT%\regdmp31.obj" "%~dp0regdmp31.c" || exit /b 1
"%VC%\Bin\link.exe" /nologo /entry:mainCRTStartup /nodefaultlib /subsystem:console,3.10 /osversion:3.10 /out:"%OUT%\REGDMP31.EXE" "%OUT%\regdmp31.obj" "%VC%\Lib\kernel32.lib" "%VC%\Lib\advapi32.lib"
exit /b %errorlevel%
