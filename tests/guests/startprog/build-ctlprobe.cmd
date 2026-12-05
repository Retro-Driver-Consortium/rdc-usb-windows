@echo off
rem Builds ctlprobe.exe with MSVC 6.0 and the NT 4.0 DDK's libraries, nothing installed.
rem
rem   build-ctlprobe.cmd MSVC600 DDK OUT
rem
rem MSVC600: the unpacked MSVC600.zip (VC98\BIN\CL.EXE, Common\MSDev98\Bin).
rem DDK: the NT 4.0 DDK's ddk folder (lib\i386\free\KERNEL32.LIB, USER32.LIB).
rem OUT: where ctlprobe.obj and ctlprobe.exe go. Neither is tracked.
rem
rem A console program of version 3.10, no run time library, the entry
rem mainStart: the same recipe as tests\guests\nt\loadtest\build.cmd's
rem LDTESTU.EXE, which Windows NT 3.1 loads.
setlocal
if "%~3"=="" (
  echo usage: build-ctlprobe.cmd MSVC600 DDK OUT
  exit /b 2
)
set VC=%~1
set DDK=%~2
set OUT=%~3
set SRC=%~dp0
if not exist "%VC%\VC98\BIN\CL.EXE" (
  echo no VC98\BIN\CL.EXE in %VC%
  exit /b 1
)
if not exist "%DDK%\lib\i386\free\USER32.LIB" (
  echo no lib\i386\free\USER32.LIB in %DDK%
  exit /b 1
)
if not exist "%OUT%" mkdir "%OUT%"
set PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%
set INCLUDE=
set LIB=
set DDKLIB=%DDK%\lib\i386\free
set UDEFS=-D_X86_=1 -DWIN32 -D_WIN32_WINNT=0x0400 -DNDEBUG -DWIN32_LEAN_AND_MEAN
set UFLAGS=-nologo -c -W3 -WX -Gz -O1 -GF -Zl -GX- -Gs99999
echo cl ctlprobe.c
cl %UFLAGS% %UDEFS% -I"%VC%\VC98\INCLUDE" -Fo"%OUT%\ctlprobe.obj" "%SRC%ctlprobe.c" || exit /b 1
echo link ctlprobe.exe
link -nologo -entry:mainStart -nodefaultlib -release -subsystem:console,3.10 -osversion:3.10 -out:"%OUT%\ctlprobe.exe" "%OUT%\ctlprobe.obj" "%DDKLIB%\kernel32.lib" "%DDKLIB%\user32.lib" || exit /b 1
exit /b 0
