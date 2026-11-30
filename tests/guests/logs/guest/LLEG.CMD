@echo off
rem LLEG.CMD - the guest side of the driver log's readings on Windows 2000
rem to 7 (tests/guests/logs/README.md). Put on the medium as E0LEG.CMD and
rem run by tests/guests/guest/E0POLL.CMD at every logon, %1 the medium's
rem drive letter. One phase a start, by the marker files in C:\E0; each
rem ends by switching the machine off. The :stick and :send helpers are
rem tests/guests/matrix/guest/MLEG.CMD's, :tree tests/guests/tree's.
rem
rem   phase 1  RDCUINST.EXE /yes
rem   phase 2  the level the install writes (2) and RdcUsbLogDebugView 0:
rem            DebugView started, the stick plugged and written, the
rem            report; then RdcUsbLogDebugView 1 and level 0 set
rem   phase 3 to 7  levels 0 to 4 with RdcUsbLogDebugView 1, each read as
rem            phase 2, the next level set at the end; RdcUsbLogDebugView 0
rem            set at the end of phase 7
rem   phase 8  level 4 with RdcUsbLogDebugView 0, read as phase 2; END
rem DebugView is closed before its log is copied to the out disk.
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XCM=%XC%:\E0CM.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
set "XO="
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set "XO=%%d"
if exist %XL%\P9.ON goto again
if exist %XL%\P8.ON goto ph8
if exist %XL%\P7.ON goto ph7
if exist %XL%\P6.ON goto ph6
if exist %XL%\P5.ON goto ph5
if exist %XL%\P4.ON goto ph4
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2

echo x>%XL%\P2.ON
echo E0 PHASE 1 install>COM1
cscript //nologo %XC%:\E0LIST.VBS os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
rem Vista and 7: no display, disk or sleep timeout, so that no question
rem waits behind a switched-off display.
ver | find " 6." >NUL
if errorlevel 1 goto ph1a
powercfg -change -monitor-timeout-ac 0 >NUL 2>&1
powercfg -change -disk-timeout-ac 0 >NUL 2>&1
powercfg -change -standby-timeout-ac 0 >NUL 2>&1
:ph1a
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
echo E0 PHASE 2 level-2 debugview-0>COM1
echo E0 NOTE out disk %XO%>COM1
copy /y %XC%:\TRUN.VBS %XL%\TRUN.VBS >NUL
copy /y %XC%:\DBGVIEW.EXE %XL%\DBGVIEW.EXE >NUL
if exist %XC%:\DBGV6.EXE copy /y %XC%:\DBGV6.EXE %XL%\DBGV6.EXE >NUL
regedit /s %XC%:\LDV.REG
call :read 2D0
call :tree set-dv1 box /set RdcUsbLogDebugView~1
call :tree level-0 box /setlevel rdcuxhci~0
goto off

:ph3
echo x>%XL%\P4.ON
echo E0 PHASE 3 level-0 debugview-1>COM1
call :read 0D1
call :tree level-1 box /setlevel rdcuxhci~1
goto off

:ph4
echo x>%XL%\P5.ON
echo E0 PHASE 4 level-1 debugview-1>COM1
call :read 1D1
call :tree level-2 box /setlevel rdcuxhci~2
goto off

:ph5
echo x>%XL%\P6.ON
echo E0 PHASE 5 level-2 debugview-1>COM1
call :read 2D1
call :tree level-3 box /setlevel rdcuxhci~3
goto off

:ph6
echo x>%XL%\P7.ON
echo E0 PHASE 6 level-3 debugview-1>COM1
call :read 3D1
call :tree level-4 box /setlevel rdcuxhci~4
goto off

:ph7
echo x>%XL%\P8.ON
echo E0 PHASE 7 level-4 debugview-1>COM1
call :read 4D1
call :tree set-dv0 box /set RdcUsbLogDebugView~0
goto off

:ph8
echo x>%XL%\P9.ON
echo E0 PHASE 8 level-4 debugview-0>COM1
call :read 4D0
"%XCM%" tree >%XL%\TREE.TXT 2>&1
if defined XO copy /y %XL%\TREE.TXT %XO%:\TREE.TXT >NUL 2>&1
if not defined XO call :send tree %XL%\TREE.TXT
ping -n 11 127.0.0.1 >NUL 2>&1
echo E0 END>COM1
goto off

rem :read name - the log of a start at one setting: DebugView started with a
rem log file; the stick plugged and written (the driver's notes of an
rem enumeration and of a transfer); the Tree's report to the out disk;
rem DebugView closed and its log copied to the out disk.
:read
rem Vista and 7: the later DebugView (DBGV6.EXE), its licence taken, with
rem kernel capture and what it calls its verbose kernel output on.
set "XDV=%XL%\DBGVIEW.EXE /l %XL%\DV%1.LOG"
ver | find " 6." >NUL
if not errorlevel 1 set "XDV=%XL%\DBGV6.EXE /accepteula /k /v /l %XL%\DV%1.LOG"
>COM1 echo E0 NOTE debugview: %XDV%
start "" /min %XDV%
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT shot dv-%1>COM1
ping -n 6 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
call :stick stick-%1 420 R%1.BIN
ping -n 31 127.0.0.1 >NUL 2>&1
rem With no out disk (7 gave it no drive letter), the report and
rem the DebugView log go to C:\E0 and from there on COM1.
set "XRD=%XO%:"
if not defined XO set "XRD=%XL%"
call :tree report-%1 none /report %XRD%\REP%1.TXT
if not defined XO call :send rep-%1 %XL%\REP%1.TXT
ping -n 11 127.0.0.1 >NUL 2>&1
rem Vista and 7: closed by taskkill, which asks its window to close as
rem Alt+F4 does (LDVQ.VBS could not bring the window forward there).
set "XV6="
ver | find " 6." >NUL
if not errorlevel 1 set "XV6=1"
if not defined XV6 cscript //nologo %XC%:\LDVQ.VBS >%XL%\DVQ.TXT 2>&1
if defined XV6 taskkill /im DBGV6.EXE >%XL%\DVQ.TXT 2>&1
call :send dvq-%1 %XL%\DVQ.TXT
ping -n 6 127.0.0.1 >NUL 2>&1
call :keep %1
if not defined XO call :send dv-%1 %XL%\DV%1.LOG
goto :eof

:keep
if exist %XL%\DV%1.LOG (
    copy /y %XL%\DV%1.LOG %XO%:\DV%1.LOG >NUL 2>&1
    >COM1 echo E0 NOTE debugview log DV%1 kept
) else (
    >COM1 echo E0 NOTE debugview log DV%1 not there
)
goto :eof

rem :tree name mode argument ... - one run of the USB Tree
rem (tests/guests/tree/guest/TLEG.CMD's).
:tree
echo E0 WANT tree %1 %2>COM1
ping -n 9 127.0.0.1 >NUL 2>&1
wscript //nologo %XL%\TRUN.VBS %1 %3 %4 %5 %6
if exist %XL%\X.TXT type %XL%\X.TXT>COM1
if exist %XL%\X.TXT del %XL%\X.TXT
goto :eof

:stick
set "XS="
set /a XW=0
:st1
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if defined XS goto st2
if %XW% GEQ %2 goto st9
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto st1
:st2
>COM1 echo E0 NOTE %1 drive %XS%: after %XW% s
ping -n 31 127.0.0.1 >NUL 2>&1
if exist %XS%:\%3 del /f /q %XS%:\%3 >NUL 2>&1
copy /y %XC%:\E0DATA\RAND.BIN %XS%:\%3 >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\E0DATA\RAND.BIN %XS%:\%3 >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR=PASS"
>COM1 echo E0 CHECK %1-write %XR% %XS%:\%3
goto :eof
:st9
>COM1 echo E0 CHECK %1-write FAIL no drive with TESTDATA.BIN in %2 s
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
