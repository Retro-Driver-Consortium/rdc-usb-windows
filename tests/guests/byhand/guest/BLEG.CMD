@echo off
rem BLEG.CMD - the guest side of the reading of task 8.2, the install and
rem the update by hand (tests/guests/byhand/README.md). run_byhand.py puts
rem it on the medium as RLEG.CMD, so that tests/guests/rdcu-nt's poller
rem (RPOLL.CMD) runs it, %1 the medium's drive letter. One phase per
rem Windows start, chosen by the marker files in C:\RDCU; the guest only
rem reports, on COM1. Its parts (:state, :kbd, :stick, :snap, :send) are
rem those of tests/guests/rdcu-nt/guest/RLEG.CMD.
rem
rem   phase 1  the driver installed by hand from the family folder as the
rem            package has it (PKG\rdcuxhci.inf): Have Disk's way on 2000
rem            and XP; on Vista and later the update of a device's driver
rem            from a folder, and Have Disk's way after it when that is
rem            refused; the device read; switched off
rem   phase 2  after a cold start: the controller, root hub and service; a
rem            USB keyboard and a stick at SuperSpeed; then the update by
rem            hand from the second folder (PKG2\rdcuxhci.inf, the same
rem            files with a higher DriverVer), the same way; read; restart
rem   phase 3  after the restart, with no USB 3 ports: the state, the
rem            keyboard and the stick at High Speed again; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XI=cscript //nologo %XC%:\RINFO.VBS"
set "XHC=PCI\VEN_1B36&DEV_000D"
set "XNT=6"
ver | find " 5." >NUL
if not errorlevel 1 set "XNT=5"
set "XSL=%SystemRoot%\inf\setupapi.dev.log"
if "%XNT%"=="5" set "XSL=%SystemRoot%\setupapi.log"
if exist %XL%\P4.ON goto off
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2

rem ---------------------------------------------------------------- phase 1
echo x>%XL%\P2.ON
echo R PHASE 1 install-by-hand>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
%XI% os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-before %XL%\SHOW.TXT
dir /b %XC%:\PKG >%XL%\PKGDIR.TXT 2>&1
call :send pkg-folder %XL%\PKGDIR.TXT
call :snap before
rem A Found New Hardware wizard still open holds the install back: the host
rem closes it in this pause (2000 and XP).
echo R WANT quiet>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :byhand install PKG
call :state install
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\P3.ON
echo R PHASE 2 read-then-update>COM1
call :state boot
echo R WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd kbd-first
echo R WANT plug stick>COM1
call :stick stick-ss 300 RAND1.BIN
dir /b %XC%:\PKG2 >%XL%\PKGDIR.TXT 2>&1
call :send pkg2-folder %XL%\PKGDIR.TXT
call :byhand update PKG2
call :state updated
dir /b %SystemRoot%\inf\oem*.inf >%XL%\OEM.TXT 2>&1
call :send oem-infs %XL%\OEM.TXT
call :snap updated
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\P4.ON
echo R PHASE 3 after-update-restart>COM1
call :state afterupdate
echo R WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd kbd-updated
echo R WANT plug stick>COM1
call :stick stick-hs 300 RAND2.BIN
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-afterupdate %XL%\TREE.TXT
rem Windows 2000 writes a copied file's directory entry and FAT 8 to 13 s
rem after the copy returns (docs/testing/w2k-highspeed-stick-directory-loss.md):
rem the volume is flushed and 20 s let pass before the guest switches off.
if not defined XS goto ph3end
"%XT%" flush %XS% >%XL%\FLUSH.TXT 2>&1
>COM1 echo R EXIT flush-stick-hs %ERRORLEVEL%
ping -n 21 127.0.0.1 >NUL 2>&1
:ph3end
echo R END>COM1
goto off

rem ---------------------------------------------------------------- parts
rem :byhand name folder - the driver put on the controller from
rem folder\rdcuxhci.inf by hand: on 2000 and XP as Device Manager's Have
rem Disk puts it (RDCUDEV havedisk); on Vista and later as the update of
rem the device's driver from a folder (RDCUDEV update), then Have Disk's
rem way when that is refused. The part of the setup log it wrote is sent.
:byhand
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
if "%XNT%"=="5" goto bh5
"%XT%" update %XC%:\%2\rdcuxhci.inf "%XHC%" >%XL%\INST.TXT 2>&1
set "XE=%ERRORLEVEL%"
>COM1 echo R EXIT %1-update %XE%
call :send %1-update %XL%\INST.TXT
if "%XE%"=="0" goto bhd
if "%XE%"=="3" goto bhd
"%XT%" havedisk %XC%:\%2\rdcuxhci.inf "%XHC%" >%XL%\INST2.TXT 2>&1
>COM1 echo R EXIT %1-havedisk %ERRORLEVEL%
call :send %1-havedisk %XL%\INST2.TXT
goto bhd
:bh5
"%XT%" havedisk %XC%:\%2\rdcuxhci.inf "%XHC%" >%XL%\INST.TXT 2>&1
>COM1 echo R EXIT %1-havedisk %ERRORLEVEL%
call :send %1-havedisk %XL%\INST.TXT
:bhd
ping -n 61 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-%1 %XL%\SETUPAPI.TXT
goto :eof

rem :state name - the controller, its root hub, the service and the file.
:state
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-%1 %XL%\SHOW.TXT
"%XT%" show "USB\RDCUXHCI_ROOT_HUB" >%XL%\SHOW.TXT 2>&1
>COM1 echo R EXIT roothub-%1 %ERRORLEVEL%
call :send roothub-%1 %XL%\SHOW.TXT
"%XT%" svc rdcuxhci >%XL%\SVC.TXT 2>&1
call :send svc-%1 %XL%\SVC.TXT
%XI% ver %SystemRoot%\system32\drivers\rdcuxhci.sys >%XL%\FILE.TXT 2>&1
call :send file-%1 %XL%\FILE.TXT
"%XT%" svc rdcuhlpr >%XL%\SVC.TXT 2>&1
call :send svc-hlpr-%1 %XL%\SVC.TXT
goto :eof

:kbd
if exist %XL%\KBD.ON del %XL%\KBD.ON
echo R WANT type %1 %XC%>COM1
set /a XW=0
:kbd1
if exist %XL%\KBD.ON goto kbd2
if %XW% GEQ 240 goto kbd3
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto kbd1
:kbd2
set /p XK=<%XL%\KBD.ON
>COM1 echo R CHECK %1 PASS token %XK% after %XW% s
goto :eof
:kbd3
>COM1 echo R CHECK %1 FAIL no line typed in 240 s
goto :eof

rem :stick check seconds name - a drive with TESTDATA.BIN looked for every
rem 5 s, RAND.BIN copied to it under the name and compared byte for byte,
rem TESTDATA.BIN compared with the medium's copy.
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
>COM1 echo R NOTE %1 drive %XS%: after %XW% s
ping -n 21 127.0.0.1 >NUL 2>&1
if exist %XS%:\%3 del /f /q %XS%:\%3 >NUL 2>&1
copy /y %XC%:\RDATA\RAND.BIN %XS%:\%3 >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\RDATA\RAND.BIN %XS%:\%3 >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR=PASS"
>COM1 echo R CHECK %1-write %XR% %XS%:\%3
fc /b %XC%:\RDATA\TESTDATA.BIN %XS%:\TESTDATA.BIN >%XL%\FC2.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL fc exit %XFE%"
if "%XFE%"=="0" find "no differences" %XL%\FC2.TXT >NUL 2>&1
if "%XFE%"=="0" if not errorlevel 1 set "XR=PASS"
>COM1 echo R CHECK %1-read %XR%
goto :eof
:st9
>COM1 echo R CHECK %1-write FAIL no drive with TESTDATA.BIN in %2 s
>COM1 echo R CHECK %1-read FAIL no drive
goto :eof

rem :snap name - the system's state (RDCUDEV snap), and on Vista and later
rem the driver store's packages as pnputil lists them.
:snap
"%XT%" snap >%XL%\SNAP.TXT 2>&1
call :send snap-%1 %XL%\SNAP.TXT
if not "%XNT%"=="6" goto :eof
pnputil -e >%XL%\PNPU.TXT 2>&1
call :send pnputil-%1 %XL%\PNPU.TXT
goto :eof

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

:off
echo R POWEROFF>COM1
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -s -f -t 0
) else (
    "%XT%" off
)
goto end
:restart
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -r -f -t 0
) else (
    "%XT%" restart
)
:end
