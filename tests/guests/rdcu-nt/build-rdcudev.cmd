@echo off
rem build-rdcudev.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <output folder>
rem Builds guest\rdcudev.c twice: <output>\x86\RDCUDEV.EXE with Visual C++
rem 6.0 (the folder that holds VC98 and Common, docs/build-and-test.md) and
rem <output>\amd64\RDCUDEV.EXE with WDK 7.1's amd64 compiler. A 32-bit
rem program cannot install a driver on 64-bit Windows
rem (UpdateDriverForPlugAndPlayDevices fails with ERROR_IN_WOW64), so the
rem x64 guests take the second. Neither image is tracked.
setlocal
if "%~3"=="" goto usage
set "VC=%~1"
set "WDK=%~2"
set "OUT=%~3"
set "SRC=%~dp0guest\rdcudev.c"
if not exist "%VC%\VC98\BIN\CL.EXE" goto novc
if not exist "%WDK%\bin\x86\amd64\cl.exe" goto nowdk
if not exist "%OUT%\x86\NUL" md "%OUT%\x86"
if not exist "%OUT%\amd64\NUL" md "%OUT%\amd64"
setlocal
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /W3 /O1 /MT /Fo"%OUT%\x86\rdcudev.obj" /Fe"%OUT%\x86\RDCUDEV.EXE" "%SRC%" advapi32.lib kernel32.lib user32.lib
if errorlevel 1 exit /b 1
endlocal
setlocal
set "PATH=%WDK%\bin\x86\amd64;%WDK%\bin\x86;%PATH%"
set "INCLUDE=%WDK%\inc\api;%WDK%\inc\crt"
set "LIB=%WDK%\lib\win7\amd64;%WDK%\lib\Crt\amd64"
cl /nologo /W3 /O1 /MT /Fo"%OUT%\amd64\rdcudev.obj" /Fe"%OUT%\amd64\RDCUDEV.EXE" "%SRC%" advapi32.lib kernel32.lib user32.lib
if errorlevel 1 exit /b 1
endlocal
exit /b 0
:novc
echo no VC98\BIN\CL.EXE under %VC%
exit /b 1
:nowdk
echo no bin\x86\amd64\cl.exe under %WDK%
exit /b 1
:usage
echo usage: build-rdcudev.cmd msvc6-folder wdk71-folder output-folder
exit /b 1
