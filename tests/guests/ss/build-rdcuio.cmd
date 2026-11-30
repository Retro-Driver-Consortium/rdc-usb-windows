@echo off
rem Build the NT guest probe into the x86 tool folder used by run_ss.py.
setlocal
if "%~2"=="" (
    echo usage: build-rdcuio.cmd msvc6-folder absolute-tool-folder
    exit /b 1
)
set "VC=%~1"
set "OUT=%~2\x86"
if not exist "%OUT%\" md "%OUT%"
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /W3 /O1 /MT /Fo"%OUT%\rdcuio.obj" /Fe"%OUT%\RDCUIO.EXE" "%~dp0guest\rdcuio.c" kernel32.lib
exit /b %ERRORLEVEL%
