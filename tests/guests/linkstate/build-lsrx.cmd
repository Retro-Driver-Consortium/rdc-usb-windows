@echo off
rem build-lsrx.cmd <MSVC 6.0 folder> <Windows 2000 DDK folder> <output folder>
rem Test scaffolding (README.md). Builds driver\lsrx.c into lsrx.sys, one x86
rem image for Windows 2000 and XP, with MSVC 6.0's cl and link and the Windows
rem 2000 DDK's headers, ntoskrnl.lib and hal.lib (the kit's setenv.bat is not
rem run), against src\wdm\cm\rdcu_linkstate.h. Nothing built is tracked.
setlocal
if "%~3"=="" (echo usage: build-lsrx.cmd msvc6-folder w2kddk-folder output-folder & exit /b 2)
set "PATH=%~1\VC98\BIN;%~1\Common\MSDev98\Bin;%SystemRoot%\system32"
set "INCLUDE=%~dp0..\..\..\src\wdm\cm;%~2\inc\ddk;%~2\inc;%~1\VC98\INCLUDE"
set "LIB="
if not exist "%~3" mkdir "%~3"
cl -nologo -c -W3 -WX -Gz -O1 -Zl -GX- -Gs99999 -QIfdiv- -D_X86_=1 -Di386=1 -DSTD_CALL -DCONDITION_HANDLING=1 -DNT_UP=0 -DWIN32_LEAN_AND_MEAN=1 -DNT_INST=0 -D_WIN32_WINNT=0x0500 -DWINVER=0x0500 -DDBG=0 -Fo"%~3\lsrx.obj" "%~dp0driver\lsrx.c" > "%~3\cl.log" 2>&1 || (type "%~3\cl.log" & exit /b 1)
link -nologo -driver -entry:DriverEntry@8 -base:0x10000 -nodefaultlib -release -incremental:no -subsystem:native,5.00 -osversion:5.00 -machine:i386 -out:"%~3\lsrx.sys" "%~3\lsrx.obj" "%~2\libfre\i386\ntoskrnl.lib" "%~2\libfre\i386\hal.lib" > "%~3\link.log" 2>&1 || (type "%~3\link.log" & exit /b 1)
echo OK: %~3\lsrx.sys
