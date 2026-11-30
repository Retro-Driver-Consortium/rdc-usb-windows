@echo off
rem build-wt98ctl.cmd MSVC NT4DDK INCLUDE OUT - wt98ctl.exe, the Windows 98
rem stress program of the test driver's reference reading
rem (docs/testing/ntwdm-win98-reference.md), built as rdcuwctl.exe is
rem (scripts\build-ntwdm.ps1): MSVC 6.0's cl and link, the NT 4.0 DDK's
rem kernel32.lib, no C run time. INCLUDE is the folder holding rdcuwt.h
rem (tests\ntwdm); OUT the folder the program and the logs are written to.
setlocal
if "%~4"=="" (echo usage: build-wt98ctl.cmd MSVC NT4DDK INCLUDE OUT & exit /b 2)
set "PATH=%~1\VC98\BIN;%~1\Common\MSDev98\Bin;%SystemRoot%\system32"
set "INCLUDE="
set "LIB="
if not exist "%~4" mkdir "%~4"
cl -nologo -c -W3 -WX -Gz -O1 -GF -Zl -GX- -Gs99999 -D_X86_=1 -DWIN32 -D_WIN32_WINNT=0x0400 -DNDEBUG -DWIN32_LEAN_AND_MEAN -I"%~1\VC98\INCLUDE" -I"%~3" -Fo"%~4\wt98ctl.obj" "%~dp0wt98ctl.c" > "%~4\cl.log" 2>&1 || exit /b 1
link -nologo -entry:mainCRTStartup -nodefaultlib -release -subsystem:console,3.10 -osversion:3.10 -out:"%~4\wt98ctl.exe" "%~4\wt98ctl.obj" "%~2\lib\i386\free\kernel32.lib" > "%~4\link.log" 2>&1 || exit /b 1
echo OK: %~4\wt98ctl.exe
