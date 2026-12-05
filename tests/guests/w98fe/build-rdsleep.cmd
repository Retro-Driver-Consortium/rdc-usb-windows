@echo off
rem build-rdsleep.cmd <MSVC 6.0 folder> <output folder>
rem Builds guest\rdsleep.c into <output>\RDSLEEP.EXE with Visual C++ 6.0, no C
rem run time, subsystem 3.10 as the detection probe is. Not tracked.
setlocal
if "%~2"=="" goto usage
set "VC=%~1"
set "OUT=%~2"
if not exist "%VC%\VC98\BIN\CL.EXE" goto novc
if not exist "%OUT%\NUL" md "%OUT%"
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /c /W3 /WX /O1 /Gz /GF /Zl /Gs99999 /DWIN32 /Fo"%OUT%\rdsleep.obj" "%~dp0guest\rdsleep.c"
if errorlevel 1 exit /b 1
link /nologo /entry:mainCRTStartup /nodefaultlib /release /subsystem:console,3.10 /osversion:3.10 /out:"%OUT%\RDSLEEP.EXE" "%OUT%\rdsleep.obj" kernel32.lib
if errorlevel 1 exit /b 1
exit /b 0
:novc
echo no VC98\BIN\CL.EXE under %VC%
exit /b 1
:usage
echo usage: build-rdsleep.cmd msvc6-folder output-folder
exit /b 1
