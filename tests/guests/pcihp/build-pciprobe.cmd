@echo off
setlocal
if "%~2"=="" goto usage
set "DDK=%~1"
if not exist "%DDK%\bin\x86\x86\cl.exe" goto usage
set "PATH=%DDK%\bin\x86\x86;%DDK%\bin\x86;%PATH%"
set "INCLUDE=%DDK%\inc\api;%DDK%\inc\crt;%DDK%\inc\ddk"
set "LIB=%DDK%\lib\win7\i386;%DDK%\lib\Crt\i386"
if not exist "%~2\" md "%~2"
cl /nologo /W3 /WX /O1 /MT /Fo"%~2\pciprobe.obj" /Fe"%~2\PCIPROBE.EXE" "%~dp0guest\pcihp.c" setupapi.lib cfgmgr32.lib psapi.lib
exit /b %ERRORLEVEL%
:usage
echo usage: build-pciprobe.cmd wdk71-folder output-folder
exit /b 1
