@echo off
rem Build the guest's 98 SE wizard reader with Visual C++ 6.0.
setlocal
if "%~2"=="" exit /b 2
set "VC=%~1"
if not exist "%VC%\VC98\BIN\CL.EXE" exit /b 2
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /W3 /WX /O1 /MT /Fo"%~2\fdwiz.obj" /Fe"%~2\FDWIZ.EXE" "%~dp0fdwiz.c" kernel32.lib user32.lib
exit /b %ERRORLEVEL%
