@echo off
rem build-psleep.cmd <MSVC 6.0 folder> <output folder> - builds
rem guest\psleep.c into <output folder>\PSLEEP.EXE with Visual C++ 6.0 (the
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
if not exist "%~2\NUL" md "%~2"
cl /nologo /W3 /O1 /MT /Fo"%~2\psleep.obj" /Fe"%~2\PSLEEP.EXE" "%~dp0guest\psleep.c" advapi32.lib kernel32.lib
exit /b %ERRORLEVEL%
:novc
echo no VC98\BIN\CL.EXE under %VC%
exit /b 1
:usage
echo usage: build-psleep.cmd msvc6-folder output-folder
exit /b 1
