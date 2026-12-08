@echo off
rem build-oldtree.cmd <MSVC 6.0 folder> <output folder>
setlocal
if "%~2"=="" exit /b 2
set "VC=%~1"
set "OUT=%~2"
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
if not exist "%OUT%\" md "%OUT%"
cl /nologo /c /W3 /WX /O1 /Zl /Fo"%OUT%\oldtree.obj" "%~dp0oldtree.c"
if errorlevel 1 exit /b 1
link /nologo /nodefaultlib /entry:entry /subsystem:console,3.10 /machine:ix86 /out:"%OUT%\RDCUTRUN.EXE" "%OUT%\oldtree.obj" kernel32.lib user32.lib advapi32.lib
exit /b %errorlevel%
