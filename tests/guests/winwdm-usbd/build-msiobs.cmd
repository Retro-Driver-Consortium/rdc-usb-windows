@echo off
rem build-msiobs.cmd <MSVC 6.0 folder> <output folder>
rem Builds msiobs.c (the registry and load observer of run_msi.py) with Visual C++ 6.0:
rem <output>\MSIOBS.EXE, a console program that runs on Windows NT 3.1 to 4.0. Not tracked.
setlocal
if "%~2"=="" goto usage
set "VC=%~1"
set "OUT=%~2"
set "HERE=%~dp0"
if not exist "%VC%\VC98\BIN\CL.EXE" goto novc
if not exist "%OUT%\" md "%OUT%"
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /W3 /WX /O1 /MT /D_X86_=1 /Fo"%OUT%\msiobs.obj" /Fe"%OUT%\MSIOBS.EXE" "%HERE%msiobs.c" /link /subsystem:console,3.10 advapi32.lib kernel32.lib
exit /b %errorlevel%
:novc
echo no VC98 under %VC%
exit /b 1
:usage
echo usage: build-msiobs.cmd MSVC6-folder output-folder
exit /b 1
