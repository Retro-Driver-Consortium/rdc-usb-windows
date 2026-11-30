@echo off
rem build-rddet.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <output folder>
rem Builds guest\rddet.c, the detection readings' probe, twice, with no C
rem run time: <output>\x86\RDDET.EXE with Visual C++ 6.0 (the folder that
rem holds VC98 and Common), marked subsystem and OS version 3.10 so that
rem NT 3.51 and 4.0 run it as well as 98 to 10; and <output>\amd64\RDDET.EXE
rem with WDK 7.1's amd64 compiler for 64-bit Windows. Neither image is
rem tracked.
setlocal
if "%~3"=="" goto usage
set "VC=%~1"
set "WDK=%~2"
set "OUT=%~3"
set "SRC=%~dp0guest\rddet.c"
if not exist "%VC%\VC98\BIN\CL.EXE" goto novc
if not exist "%WDK%\bin\x86\amd64\cl.exe" goto nowdk
if not exist "%OUT%\x86\NUL" md "%OUT%\x86"
if not exist "%OUT%\amd64\NUL" md "%OUT%\amd64"
setlocal
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /c /W3 /WX /O1 /Gz /GF /Zl /Gs99999 /DWIN32 /D_WIN32_WINNT=0x0400 /Fo"%OUT%\x86\rddet.obj" "%SRC%"
if errorlevel 1 exit /b 1
link /nologo /entry:mainCRTStartup /nodefaultlib /release /subsystem:console,3.10 /osversion:3.10 /out:"%OUT%\x86\RDDET.EXE" "%OUT%\x86\rddet.obj" kernel32.lib advapi32.lib user32.lib
if errorlevel 1 exit /b 1
endlocal
setlocal
set "PATH=%WDK%\bin\x86\amd64;%WDK%\bin\x86;%PATH%"
set "INCLUDE=%WDK%\inc\api;%WDK%\inc\crt"
set "LIB=%WDK%\lib\win7\amd64"
cl /nologo /c /W3 /WX /O1 /GS- /Zl /Gs99999 /DWIN32 /D_WIN32_WINNT=0x0501 /Fo"%OUT%\amd64\rddet.obj" "%SRC%"
if errorlevel 1 exit /b 1
link /nologo /entry:mainCRTStartup /nodefaultlib /release /subsystem:console /out:"%OUT%\amd64\RDDET.EXE" "%OUT%\amd64\rddet.obj" kernel32.lib advapi32.lib user32.lib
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
echo usage: build-rddet.cmd msvc6-folder wdk71-folder output-folder
exit /b 1
