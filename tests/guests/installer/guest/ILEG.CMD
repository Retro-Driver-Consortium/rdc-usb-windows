@echo off
rem ILEG.CMD - the guest side of a reading of the installer's reading on
rem Windows 2000 to 10 (tests/guests/installer/README.md). Copied onto the
rem medium as RLEG.CMD and run there by tests/guests/rdcu-nt's poller at
rem every logon, %1 the medium's drive letter. One phase: once the devices
rem have settled, RDCUINST.EXE /list from the medium's package, which reads
rem the system and prints its plan and changes nothing; what it printed and
rem its log are sent to COM1 between R LOG-BEGIN and R LOG-END lines.
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XI=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
if exist %XL%\P2.ON goto again

echo x>%XL%\P2.ON
echo R PHASE 1 list>COM1
echo R WANT quiet>COM1
set XW=181
ver | find "Version 10." >NUL 2>&1
if not errorlevel 1 set XW=421
ping -n %XW% 127.0.0.1 >NUL 2>&1
if exist %XL%\LIST.TXT del %XL%\LIST.TXT
if exist %XL%\INST.LOG del %XL%\INST.LOG
"%XI%" /list /nopause /log %XL%\INST.LOG >%XL%\LIST.TXT 2>&1
>COM1 echo R EXIT list %ERRORLEVEL%
call :send list %XL%\LIST.TXT
call :send log %XL%\INST.LOG
echo R END>COM1
goto off

:send
if not exist "%~2" (
    echo R LOG-MISSING %1 %2>COM1
    goto :eof
)
echo R LOG-BEGIN %1>COM1
type "%~2">COM1
echo.>COM1
echo R LOG-END %1>COM1
goto :eof

:again
echo R END already>COM1
:off
echo R POWEROFF>COM1
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -s -f -t 0
) else (
    "%XT%" off
)
