@echo off
rem build-prun.cmd <MSVC 6.0 folder> <output folder> - builds
rem guest\prun.c into <output folder>\PRUN.EXE with Visual C++ 6.0 (the
rem folder that holds VC98 and Common, as tools\MSVC600 in
rem docs/build-and-test.md), as tests\guests\build-e0cm.cmd builds E0CM.EXE.
rem The image is not tracked.
setlocal
if "%~2"=="" goto usage
set "VC=%~1"
if not exist "%VC%\VC98\BIN\CL.EXE" goto novc
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
if not exist "%~2\." md "%~2"
cl /nologo /W3 /O1 /MT /Fo"%~2\prun.obj" /Fe"%~2\PRUN.EXE" "%~dp0guest\prun.c" kernel32.lib
exit /b %ERRORLEVEL%
:novc
echo no VC98\BIN\CL.EXE under %VC%
exit /b 1
:usage
echo usage: build-prun.cmd msvc6-folder output-folder
exit /b 1
