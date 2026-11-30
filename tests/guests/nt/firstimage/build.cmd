@echo off
rem Builds ntsvc.exe, the first NT image's guest reading's console program,
rem with MSVC 6.0 and the NT 4.0 DDK's libraries, nothing installed, as
rem tests\guests\nt\loadtest\build.cmd builds ldtestu.exe.
rem
rem   build.cmd MSVC600 DDK OUT
rem
rem MSVC600: the unpacked MSVC600.zip (VC98\BIN\CL.EXE, Common\MSDev98\Bin).
rem DDK: the NT 4.0 DDK's ddk folder, extracted from its image (lib\i386\free).
rem OUT: where the object and the image go.
rem
rem Marked subsystem and OS version 3.10: NT 3.1 runs no console program
rem marked 4.00 (docs\testing\nt31-msvc6-nt4ddk-load.md).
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
set UDEFS=-D_X86_=1 -DWIN32 -D_WIN32_WINNT=0x0400 -DNDEBUG -DWIN32_LEAN_AND_MEAN
set UFLAGS=-nologo -c -W3 -WX -Gz -O1 -GF -Zl -GX- -Gs99999
echo cl ntsvc.c
cl %UFLAGS% %UDEFS% -I"%VC%\VC98\INCLUDE" -Fo"%OUT%\ntsvc.obj" "%SRC%ntsvc.c" || exit /b 1
echo link ntsvc.exe
link -nologo -entry:mainCRTStartup -nodefaultlib -release -map -subsystem:console,3.10 -osversion:3.10 -out:"%OUT%\ntsvc.exe" "%OUT%\ntsvc.obj" "%DDKLIB%\kernel32.lib" "%DDKLIB%\advapi32.lib" || exit /b 1
exit /b 0
