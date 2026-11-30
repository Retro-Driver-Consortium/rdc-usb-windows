@echo off
rem UWATCH.CMD - started by ULEG.CMD beside the uninstall run from the
rem installed copy (tests/guests/installer/README.md): once a second, every
rem folder RDCU* under TEMP that holds a program, every file in it and
rem their access lists (cacls), once each, into C:\RDCU\WATCH.TXT,
rem until ULEG.CMD writes C:\RDCU\WSTOP.ON or ten minutes have passed.
setlocal EnableExtensions
set /a XN=0
:loop
if exist C:\RDCU\WSTOP.ON goto end
if %XN% GEQ 600 goto end
for /d %%d in ("%TEMP%\RDCU*") do call :one "%%d"
ping -n 2 127.0.0.1 >NUL 2>&1
set /a XN+=1
goto loop
:one
if not exist "%~1\*.EXE" goto :eof
findstr /x /c:"=== %~1" C:\RDCU\WATCH.TXT >NUL 2>&1
if not errorlevel 1 goto :eof
echo === %~1>>C:\RDCU\WATCH.TXT
cacls "%~1" >>C:\RDCU\WATCH.TXT 2>&1
dir /b "%~1" >>C:\RDCU\WATCH.TXT 2>&1
for %%f in ("%~1\*") do cacls "%%f" >>C:\RDCU\WATCH.TXT 2>&1
goto :eof
:end
