@echo off
rem OLEG.CMD - the guest side of the other drivers' controllers leg on
rem Windows 2000 and XP (README.md). Put on the medium as E0LEG.CMD and run
rem by tests/guests/guest/E0POLL.CMD at every logon, %1 the medium's drive
rem letter. One phase a start, by the marker files in C:\E0. The :tree and
rem :send helpers are tests/guests/tree/guest/TLEG.CMD's.
rem
rem   phase 1  RDCUINST.EXE /yes from the medium's package
rem   phase 2  the device tree (E0CM tree) and the USB Tree's report
rem            (RDCUTR32 /report), both to the out disk; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XCM=%XC%:\E0CM.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
if exist %XL%\P3.ON goto again
if exist %XL%\P2.ON goto ph2

echo x>%XL%\P2.ON
echo E0 PHASE 1 install>COM1
cscript //nologo %XC%:\E0LIST.VBS os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
echo E0 WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
>COM1 echo E0 RUN install
"%XP%" /yes /nopause /notray /log %XL%\INSTALL.LOG >%XL%\INSTALL.TXT 2>&1 <NUL
>COM1 echo E0 EXIT install %ERRORLEVEL%
call :send install %XL%\INSTALL.LOG
ping -n 31 127.0.0.1 >NUL 2>&1
goto off

:ph2
echo x>%XL%\P3.ON
echo E0 PHASE 2 report>COM1
copy /y %XC%:\TRUN.VBS %XL%\TRUN.VBS >NUL
set "XO="
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set "XO=%%d"
echo E0 NOTE out disk %XO%>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
"%XCM%" tree >%XO%:\TREE.TXT 2>&1
>COM1 echo E0 EXIT e0cm-tree %ERRORLEVEL%
call :send tree %XO%:\TREE.TXT
call :tree report none /report %XO%:\REP1.TXT
call :send rep1 %XO%:\REP1.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 END>COM1
goto off

rem :tree name mode argument ... - one run of the USB Tree in its own boxes,
rem the host answering them (TRUN.VBS, TLEG.CMD's).
:tree
echo E0 WANT tree %1 %2>COM1
ping -n 9 127.0.0.1 >NUL 2>&1
wscript //nologo %XL%\TRUN.VBS %1 %3 %4 %5 %6
if exist %XL%\X.TXT type %XL%\X.TXT>COM1
if exist %XL%\X.TXT del %XL%\X.TXT
goto :eof

:send
if not exist "%~2" (
    echo E0 LOG-MISSING %1 %2>COM1
    goto :eof
)
echo E0 LOG-BEGIN %1>COM1
type "%~2">COM1
echo.>COM1
echo E0 LOG-END %1>COM1
goto :eof

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -s -f -t 0
) else (
    cscript //nologo C:\E0\E0OFF.VBS
)
:end
