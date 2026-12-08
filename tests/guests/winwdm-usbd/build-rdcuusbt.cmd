@echo off
rem build-rdcuusbt.cmd <MSVC 6.0 folder> <Windows 2000 DDK folder> <output folder> [<WDK 7.1 folder>]
rem Builds rdcuusbt.c twice with Visual C++ 6.0 (the folder that holds VC98
rem and Common, docs/build-and-test.md) and the Windows 2000 DDK's wdm.h,
rem usbdlib.h and import libraries: <output>\rdcuusbt.sys, which imports
rem usbd.sys, and <output>\rdcuabst.sys, which imports absent.sys's
rem RdcuAbsent as well, through an import library made here from absent.def.
rem Given WDK 7.1 too, it also builds <output>\rdcuusb4.sys (RDCU_UT_FOUR),
rem which imports Windows 7's four names of usbd.sys through WDK 7.1's
rem lib\win7\i386\usbd.lib. No image is tracked.
setlocal
if "%~3"=="" goto usage
set "VC=%~1"
set "DDK=%~2"
set "OUT=%~3"
set "HERE=%~dp0"
if not exist "%VC%\VC98\BIN\CL.EXE" goto novc
if not exist "%DDK%\libfre\i386\usbd.lib" goto noddk
if not exist "%OUT%\" md "%OUT%"
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%DDK%\inc\ddk\wdm;%DDK%\inc;%VC%\VC98\INCLUDE"
set "LIB="
set "CFLAGS=/nologo /c /W3 /WX /Gz /O1 /Oi /GF /Zl /GX- /Gs99999 /D_X86_=1 /Di386=1 /DSTD_CALL /DCONDITION_HANDLING=1 /DNT_UP=1 /DNT_INST=0 /DWIN32=100 /D_NT1X_=100 /DWINNT=1 /D_WIN32_WINNT=0x0400 /DWIN32_LEAN_AND_MEAN=1 /DDEVL=1 /DFPO=1 /DNDEBUG"
set "LFLAGS=/nologo /driver:wdm /subsystem:native,1.10 /entry:DriverEntry@8 /base:0x10000 /nodefaultlib /release /incremental:no /opt:ref"
set LIBS="%DDK%\libfre\i386\ntoskrnl.lib" "%DDK%\libfre\i386\hal.lib" "%DDK%\libfre\i386\usbd.lib"
lib /nologo /machine:ix86 /def:"%HERE%absent.def" /out:"%OUT%\absent.lib"
if errorlevel 1 exit /b 1
cl %CFLAGS% /Fo"%OUT%\rdcuusbt.obj" "%HERE%rdcuusbt.c"
if errorlevel 1 exit /b 1
link %LFLAGS% /out:"%OUT%\rdcuusbt.sys" "%OUT%\rdcuusbt.obj" %LIBS%
if errorlevel 1 exit /b 1
cl %CFLAGS% /DRDCU_UT_ABSENT /Fo"%OUT%\rdcuabst.obj" "%HERE%rdcuusbt.c"
if errorlevel 1 exit /b 1
link %LFLAGS% /out:"%OUT%\rdcuabst.sys" "%OUT%\rdcuabst.obj" %LIBS% "%OUT%\absent.lib"
if errorlevel 1 exit /b 1
if "%~4"=="" exit /b 0
if not exist "%~4\lib\win7\i386\usbd.lib" goto nowdk
cl %CFLAGS% /DRDCU_UT_FOUR /Fo"%OUT%\rdcuusb4.obj" "%HERE%rdcuusbt.c"
if errorlevel 1 exit /b 1
link %LFLAGS% /out:"%OUT%\rdcuusb4.sys" "%OUT%\rdcuusb4.obj" %LIBS% "%~4\lib\win7\i386\usbd.lib"
if errorlevel 1 exit /b 1
exit /b 0
:nowdk
echo no lib\win7\i386\usbd.lib under %~4
exit /b 1
:novc
echo no VC98\BIN\CL.EXE under %VC%
exit /b 1
:noddk
echo no libfre\i386\usbd.lib under %DDK%
exit /b 1
:usage
echo usage: build-rdcuusbt.cmd msvc6-folder w2k-ddk-folder output-folder [wdk71-folder]
exit /b 1
