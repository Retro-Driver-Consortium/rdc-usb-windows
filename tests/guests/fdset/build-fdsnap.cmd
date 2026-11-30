@echo off
rem build-fdsnap.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <output folder>
rem Link the installer's portable SHA-256 routine into the snapshot helper.
setlocal
if "%~3"=="" goto usage
set "VC=%~1"
set "WDK=%~2"
set "OUT=%~3"
set "CORE=%~dp0..\..\..\src\installer\rdcu_inst_core.c"
if not exist "%VC%\VC98\BIN\CL.EXE" goto usage
if not exist "%WDK%\bin\x86\amd64\CL.EXE" goto usage
if not exist "%OUT%\x86\NUL" md "%OUT%\x86"
if not exist "%OUT%\amd64\NUL" md "%OUT%\amd64"
setlocal
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /W3 /O1 /Gy /MT /Fo"%OUT%\x86\\" /Fe"%OUT%\x86\FDSNAP.EXE" "%~dp0fdsnap.c" "%CORE%" advapi32.lib user32.lib /link /opt:ref
if errorlevel 1 exit /b 1
endlocal
setlocal
set "PATH=%WDK%\bin\x86\amd64;%WDK%\bin\x86;%PATH%"
set "INCLUDE=%WDK%\inc\api;%WDK%\inc\crt"
set "LIB=%WDK%\lib\win7\amd64;%WDK%\lib\Crt\amd64"
cl /nologo /W3 /O1 /Gy /MT /Fo"%OUT%\amd64\\" /Fe"%OUT%\amd64\FDSNAP.EXE" "%~dp0fdsnap.c" "%CORE%" advapi32.lib user32.lib /link /opt:ref /subsystem:console,5.02
exit /b %ERRORLEVEL%
:usage
echo usage: build-fdsnap.cmd msvc6-folder wdk71-folder output-folder
exit /b 1
