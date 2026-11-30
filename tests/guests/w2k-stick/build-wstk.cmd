@echo off
rem build-wstk.cmd <MSVC 6.0 folder> <output folder>
rem Builds guest\wstk.c into <output>\WSTK.EXE with Visual C++ 6.0 (the
rem folder that holds VC98 and Common, docs/build-and-test.md). The image
rem is not tracked.
setlocal
if "%~2"=="" goto usage
set "VC=%~1"
set "OUT=%~2"
set "SRC=%~dp0guest\wstk.c"
if not exist "%VC%\VC98\BIN\CL.EXE" goto novc
if not exist "%OUT%\" md "%OUT%"
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /W3 /O1 /MT /Fo"%OUT%\wstk.obj" /Fe"%OUT%\WSTK.EXE" "%SRC%" advapi32.lib kernel32.lib user32.lib
if errorlevel 1 exit /b 1
exit /b 0
:novc
echo no VC98\BIN\CL.EXE under %VC%
exit /b 1
:usage
echo usage: build-wstk.cmd msvc6-folder output-folder
exit /b 1
