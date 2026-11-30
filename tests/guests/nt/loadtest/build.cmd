@echo off
rem Builds the load test with MSVC 6.0 and the NT 4.0 DDK, nothing installed.
rem
rem   build.cmd MSVC600 DDK OUT
rem
rem MSVC600: the unpacked MSVC600.zip (VC98\BIN\CL.EXE, Common\MSDev98\Bin).
rem DDK: the NT 4.0 DDK's ddk folder, extracted from its image (inc and
rem lib\i386\free). OUT: where the objects and images go.
rem
rem Every library comes from the DDK. The headers the DDK leaves to the
rem compiler (excpt.h, ctype.h) and the console program's windows.h come from
rem MSVC 6.0's VC98\INCLUDE, searched after the DDK's.
rem
rem The driver is linked six times, to read which PE header NT 3.1 takes:
rem   LDTEST.SYS    -align:0x20, versions 4.00: as the DDK's makefile.def
rem                 links a driver (DRIVER_ALIGNMENT, LINK_OS_VERSIONS)
rem   LDTEST31.SYS  -align:0x20, subsystem and OS version 3.10
rem   LDTA4.SYS     -align:0x200, versions 4.00
rem   LDTA31.SYS    -align:0x200, versions 3.10
rem   LDTP4.SYS     the linker's own alignment, versions 4.00
rem   LDTP31.SYS    the linker's own alignment, versions 3.10
rem The console program four times, to tell the version from the file
rem alignment:
rem   LDTESTU.EXE   versions 3.10 (the linker then aligns the file to 0x200)
rem   LDTESTU4.EXE  the linker's defaults: versions 4.00, file alignment 0x1000
rem   LDTU4A.EXE    versions 4.00, -opt:nowin98: file alignment 0x200
rem   LDTU31W.EXE   versions 3.10, -filealign:0x1000
setlocal
if "%~3"=="" (
  echo usage: build.cmd MSVC600 DDK OUT
  exit /b 2
)
set VC=%~1
set DDK=%~2
set OUT=%~3
set SRC=%~dp0
if not exist "%OUT%" mkdir "%OUT%"
set PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%
set INCLUDE=
set LIB=
set DDKLIB=%DDK%\lib\i386\free

rem The NT 4.0 DDK's free x86 build (its makefile.def): stdcall, x86 defines,
rem no default library.
set KDEFS=-D_X86_=1 -Di386=1 -DSTD_CALL -DCONDITION_HANDLING=1 -DNT_UP=1 -DNT_INST=0 -DWIN32=100 -D_NT1X_=100 -DWINNT=1 -D_WIN32_WINNT=0x0400 -DDEVL=1 -DFPO=1 -DNDEBUG
set KFLAGS=-nologo -c -W3 -WX -Gz -Zp8 -Gy -Oxs -Oy -GF -Zl -GX-

echo cl ldtest.c
cl %KFLAGS% %KDEFS% -I"%DDK%\inc" -I"%VC%\VC98\INCLUDE" -Fo"%OUT%\ldtest.obj" "%SRC%ldtest.c" || exit /b 1

set KLINK=-nologo -driver -base:0x10000 -entry:DriverEntry@8 -nodefaultlib -release -map
call :klink ldtest -align:0x20 "-subsystem:native,4.00 -osversion:4.00 -version:4.00" || exit /b 1
call :klink ldtest31 -align:0x20 "-subsystem:native,3.10 -osversion:3.10" || exit /b 1
call :klink ldta4 -align:0x200 "-subsystem:native,4.00 -osversion:4.00 -version:4.00" || exit /b 1
call :klink ldta31 -align:0x200 "-subsystem:native,3.10 -osversion:3.10" || exit /b 1
call :klink ldtp4 "" "-subsystem:native,4.00 -osversion:4.00 -version:4.00" || exit /b 1
call :klink ldtp31 "" "-subsystem:native,3.10 -osversion:3.10" || exit /b 1

set UDEFS=-D_X86_=1 -DWIN32 -D_WIN32_WINNT=0x0400 -DNDEBUG -DWIN32_LEAN_AND_MEAN
set UFLAGS=-nologo -c -W3 -WX -Gz -O1 -GF -Zl -GX- -Gs99999
echo cl ldtestu.c
cl %UFLAGS% %UDEFS% -I"%VC%\VC98\INCLUDE" -Fo"%OUT%\ldtestu.obj" "%SRC%ldtestu.c" || exit /b 1

set ULINK=-nologo -entry:mainCRTStartup -nodefaultlib -release -map
echo link ldtestu4.exe
link %ULINK% -subsystem:console -out:"%OUT%\ldtestu4.exe" "%OUT%\ldtestu.obj" "%DDKLIB%\kernel32.lib" "%DDKLIB%\advapi32.lib" || exit /b 1
echo link ldtestu.exe
link %ULINK% -subsystem:console,3.10 -osversion:3.10 -out:"%OUT%\ldtestu.exe" "%OUT%\ldtestu.obj" "%DDKLIB%\kernel32.lib" "%DDKLIB%\advapi32.lib" || exit /b 1
echo link ldtu4a.exe
link %ULINK% -subsystem:console -opt:nowin98 -out:"%OUT%\ldtu4a.exe" "%OUT%\ldtestu.obj" "%DDKLIB%\kernel32.lib" "%DDKLIB%\advapi32.lib" || exit /b 1
echo link ldtu31w.exe
link %ULINK% -subsystem:console,3.10 -osversion:3.10 -filealign:0x1000 -out:"%OUT%\ldtu31w.exe" "%OUT%\ldtestu.obj" "%DDKLIB%\kernel32.lib" "%DDKLIB%\advapi32.lib" || exit /b 1
exit /b 0

:klink
echo link %1.sys
link %KLINK% %~2 %~3 -out:"%OUT%\%1.sys" "%OUT%\ldtest.obj" "%DDKLIB%\ntoskrnl.lib" "%DDKLIB%\hal.lib"
exit /b %errorlevel%
