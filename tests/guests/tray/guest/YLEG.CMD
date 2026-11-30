@echo off
rem YLEG.CMD - the guest side of the tray leg on Windows 2000 and XP
rem (README.md). Put on the medium as E0LEG.CMD and run by
rem tests/guests/guest/E0POLL.CMD at every logon, %1 the medium's drive
rem letter. One phase a start, by the marker files in C:\E0. The :stick and
rem :send helpers are tests/guests/cmdline/guest/CLEG.CMD's.
rem
rem   phase 1  the Run value an earlier build wrote under xHCI98's name set;
rem            RDCUINST.EXE /yes from the medium's package, without /notray;
rem            both Run values read; the screen saver off (YSAVER.VBS)
rem   phase 2  the keyboard, the hub with the mouse, and the stick plugged
rem            for the first time, on a root port and then behind the hub
rem   phase 3  the Tree started at logon by its Run value: its process; the
rem            tray read with the stick on a root port, behind the
rem            full-speed hub, and back on the root port; RDCUINST.EXE
rem            /notray, a run without it, and /uninstall, the Run values
rem            read after each; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XCM=%XC%:\E0CM.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
if exist %XL%\P4.ON goto again
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2

echo x>%XL%\P2.ON
echo E0 PHASE 1 install>COM1
cscript //nologo %XC%:\E0LIST.VBS os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
cscript //nologo %XC%:\YOLD.VBS
cscript //nologo %XC%:\YSAVER.VBS
call :val y0
echo E0 WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
>COM1 echo E0 RUN install
"%XP%" /yes /nopause /log %XL%\INSTALL.LOG >%XL%\INSTALL.TXT 2>&1 <NUL
>COM1 echo E0 EXIT install %ERRORLEVEL%
call :send install %XL%\INSTALL.LOG
call :send installout %XL%\INSTALL.TXT
call :val y1
ping -n 31 127.0.0.1 >NUL 2>&1
goto off

rem The devices' first plug: Windows installs each one's driver, the
rem stick's on the root port and behind the hub.
:ph2
echo x>%XL%\P3.ON
echo E0 PHASE 2 devices>COM1
echo E0 WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hub>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hmouse>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :stick stick-first 420 RAND1.BIN
echo E0 WANT unplug stick>COM1
ping -n 16 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hstick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :stick stick-hubfirst 420 RAND2.BIN
ping -n 31 127.0.0.1 >NUL 2>&1
goto off

:ph3
echo x>%XL%\P4.ON
echo E0 PHASE 3 tray>COM1
set "XO="
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set "XO=%%d"
echo E0 NOTE out disk %XO%>COM1
md %XL%\W
cd /d %XL%\W
rem The Tree as the logon started it, before any device.
ping -n 31 127.0.0.1 >NUL 2>&1
call :ps ps1
echo E0 WANT plug kbd>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hub>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
rem No mouse behind the hub here: QEMU's usb-mouse can run at High Speed,
rem so behind the full-speed hub it alone would turn the icon red.
echo E0 WANT plug stick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :stick stick-root 420 RAND3.BIN
call :tray start 40
rem The stick behind the full-speed hub: a High Speed device at Full Speed.
echo E0 WANT unplug stick>COM1
ping -n 16 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hstick>COM1
call :tray hub 120
call :stick stick-hub 420 RAND4.BIN
"%XCM%" tree >%XL%\W\TREEHUB.TXT 2>&1
call :tray hubafter 20
rem Back on the root port.
echo E0 WANT unplug hstick>COM1
ping -n 16 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :stick stick-back 420 RAND5.BIN
call :tray back 60
rem The Run value: /notray, a run without it, and the uninstall.
>COM1 echo E0 RUN notray
"%XP%" /yes /nopause /notray /log %XL%\W\NOTRAY.LOG >%XL%\W\NOTRAY.TXT 2>&1 <NUL
>COM1 echo E0 EXIT notray %ERRORLEVEL%
call :send notray %XL%\W\NOTRAY.TXT
call :val y2
call :ps ps2
>COM1 echo E0 RUN again
"%XP%" /yes /nopause /log %XL%\W\AGAIN.LOG >%XL%\W\AGAIN.TXT 2>&1 <NUL
>COM1 echo E0 EXIT again %ERRORLEVEL%
call :send again %XL%\W\AGAIN.TXT
call :val y3
>COM1 echo E0 RUN uninstall
"%XP%" /uninstall /yes /nopause /log %XL%\W\UNINST.LOG >%XL%\W\UNINST.TXT 2>&1 <NUL
>COM1 echo E0 EXIT uninstall %ERRORLEVEL%
call :send uninstall %XL%\W\UNINST.TXT
call :val y4
call :ps ps4
copy /y %XL%\W\*.* %XO%:\ >NUL 2>&1
copy /y %XL%\INSTALL.* %XO%:\ >NUL 2>&1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 END>COM1
goto off

rem :tray name seconds - the host reads the notification area for the
rem seconds given; the guest waits that long and 15 s more.
:tray
echo E0 WANT tray %1 %2>COM1
set /a XN=%2+16
ping -n %XN% 127.0.0.1 >NUL 2>&1
goto :eof

rem :val point - the two Run values (YVAL.VBS) on COM1.
:val
cscript //nologo %XC%:\YVAL.VBS %1 %XL%\V.TXT >NUL 2>&1
if exist %XL%\V.TXT type %XL%\V.TXT>COM1
if exist %XL%\V.TXT copy /y %XL%\V.TXT %XL%\W\%1.TXT >NUL 2>&1
if exist %XL%\V.TXT del %XL%\V.TXT
goto :eof

rem :ps point - the Tree's processes (YPS.VBS) on COM1.
:ps
cscript //nologo %XC%:\YPS.VBS %1 %XL%\V.TXT >NUL 2>&1
if exist %XL%\V.TXT type %XL%\V.TXT>COM1
if exist %XL%\V.TXT copy /y %XL%\V.TXT %XL%\W\%1.TXT >NUL 2>&1
if exist %XL%\V.TXT del %XL%\V.TXT
goto :eof

:stick
set "XD="
set /a XW=0
:st1
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XD=%%d"
if defined XD goto st2
if %XW% GEQ %2 goto st9
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto st1
:st2
>COM1 echo E0 NOTE %1 drive %XD%: after %XW% s
ping -n 31 127.0.0.1 >NUL 2>&1
if exist %XD%:\%3 del /f /q %XD%:\%3 >NUL 2>&1
copy /y %XC%:\E0DATA\RAND.BIN %XD%:\%3 >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\E0DATA\RAND.BIN %XD%:\%3 >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR=PASS"
>COM1 echo E0 CHECK %1-write %XR% %XD%:\%3
fc /b %XC%:\E0DATA\TESTDATA.BIN %XD%:\TESTDATA.BIN >%XL%\FC2.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL fc exit %XFE%"
if "%XFE%"=="0" find "no differences" %XL%\FC2.TXT >NUL 2>&1
if "%XFE%"=="0" if not errorlevel 1 set "XR=PASS"
>COM1 echo E0 CHECK %1-read %XR%
goto :eof
:st9
>COM1 echo E0 CHECK %1-write FAIL no drive with TESTDATA.BIN in %2 s
>COM1 echo E0 CHECK %1-read FAIL no drive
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
