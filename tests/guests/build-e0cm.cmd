@echo off
rem build-e0cm.cmd <MSVC 6.0 folder> <output folder> - builds guest\e0cm.c
rem into <output folder>\E0CM.EXE with Visual C++ 6.0 (the folder that
rem holds VC98 and Common, as tools\MSVC600 in docs/build-and-test.md).
rem The image is not tracked; run_e0.py builds it when it is missing.
setlocal
if "%~2"=="" goto usage
set "VC=%~1"
if not exist "%VC%\VC98\BIN\CL.EXE" goto novc
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
if not exist "%~2\NUL" md "%~2"
cl /nologo /W3 /O1 /MT /Fo"%~2\e0cm.obj" /Fe"%~2\E0CM.EXE" "%~dp0guest\e0cm.c" advapi32.lib kernel32.lib user32.lib
exit /b %ERRORLEVEL%
:novc
echo no VC98\BIN\CL.EXE under %VC%
exit /b 1
:usage
echo usage: build-e0cm.cmd msvc6-folder output-folder
exit /b 1
