@echo off
rem build-urb32.cmd <WDK 7.1 folder> <output folder> <MSVC 6.0 folder>
rem Test scaffolding (README.md). Builds, free, with WDK 7.1's build
rem environment: the test-only function driver driver\urb32t.sys for x86
rem with the XP target (WXP; it also loads on Windows 2000) and for x64
rem with Vista's (WLH), and
rem the filter filter\urb32f.sys for both with Vista's; the client
rem guest\u32cli.c for x86 with MSVC 6.0 and for x64 with WDK 7.1's amd64
rem compiler; into <output>\x86 and <output>\amd64. The sources are copied
rem to <output>\src first, so nothing is written beside the tracked files.
rem Nothing built is tracked.
setlocal
if "%~3"=="" goto usage
set "WDK=%~1"
set "OUT=%~2"
set "VC=%~3"
if not exist "%VC%\VC98\BIN\CL.EXE" goto novc
if not exist "%WDK%\bin\setenv.bat" goto nowdk
if not exist "%OUT%\NUL" md "%OUT%"
if exist "%OUT%\src" rd /s /q "%OUT%\src"
xcopy /e /i /q "%~dp0driver" "%OUT%\src\driver" >NUL
xcopy /e /i /q "%~dp0guest" "%OUT%\src\guest" >NUL
xcopy /e /i /q "%~dp0filter" "%OUT%\src\filter" >NUL
if not exist "%OUT%\x86\NUL" md "%OUT%\x86"
if not exist "%OUT%\amd64\NUL" md "%OUT%\amd64"
rem The x86 test driver with the XP target (WDK 7.1 has no Windows 2000 one;
rem the driver calls nothing 2000 lacks), the filter and the
rem x64 driver for Vista and later (WLH).
call :drv x86 x86 i386 x86 driver urb32t WXP wxp
if errorlevel 1 exit /b 1
call :drv x64 amd64 amd64 amd64 driver urb32t WLH wlh
if errorlevel 1 exit /b 1
call :drv x86 x86 i386 x86 filter urb32f WLH wlh
if errorlevel 1 exit /b 1
call :drv x64 amd64 amd64 amd64 filter urb32f WLH wlh
if errorlevel 1 exit /b 1
rem The x86 client with MSVC 6.0, so that it runs on Windows 2000.
setlocal
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /W3 /O1 /MT /Fo"%OUT%\x86\u32cli.obj" /Fe"%OUT%\x86\U32CLI.EXE" "%OUT%\src\guest\u32cli.c" kernel32.lib
if errorlevel 1 exit /b 1
endlocal
setlocal
set "PATH=%WDK%\bin\x86\amd64;%WDK%\bin\x86;%PATH%"
set "INCLUDE=%WDK%\inc\api;%WDK%\inc\crt"
set "LIB=%WDK%\lib\wlh\amd64;%WDK%\lib\Crt\amd64"
cl /nologo /W3 /O1 /MT /Fo"%OUT%\amd64\u32cli.obj" /Fe"%OUT%\amd64\U32CLI.EXE" "%OUT%\src\guest\u32cli.c" kernel32.lib
if errorlevel 1 exit /b 1
endlocal
exit /b 0

:drv
rem %1 setenv's architecture, %2 the object folder's suffix, %3 its
rem subfolder, %4 the output's, %5 the source folder, %6 the image's name,
rem %7 setenv's target and %8 its object folder's name for it
if exist "%OUT%\src\%5\objfre_%8_%2" rd /s /q "%OUT%\src\%5\objfre_%8_%2"
cmd /c "call "%WDK%\bin\setenv.bat" %WDK% fre %1 %7 no_oacr && cd /d "%OUT%\src\%5" && build -cZ"
if not exist "%OUT%\src\%5\objfre_%8_%2\%3\%6.sys" (
    echo %6.sys for %4 not built
    exit /b 1
)
copy /y "%OUT%\src\%5\objfre_%8_%2\%3\%6.sys" "%OUT%\%4\%6.sys" >NUL
if exist "%OUT%\src\%5\urb32t.inf" copy /y "%OUT%\src\%5\urb32t.inf" "%OUT%\%4\urb32t.inf" >NUL
exit /b 0

:novc
echo no VC98\BIN\CL.EXE under %VC%
exit /b 1
:nowdk
echo no bin\setenv.bat under %WDK%
exit /b 1
:usage
echo usage: build-urb32.cmd wdk71-folder output-folder msvc6-folder
exit /b 1
