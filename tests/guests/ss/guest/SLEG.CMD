@echo off
rem SLEG.CMD - the guest side of the SuperSpeed and UAS reading on Windows
rem 2000 to 10 (tests/guests/ss/README.md). Put on the medium as RLEG.CMD
rem and run by tests/guests/rdcu-nt/guest/RPOLL.CMD at every logon, %1 the
rem medium's drive letter. The guest only reports, on COM1; the host
rem decides. The install is the rdcuxhci reading's own phase 1
rem (tests/guests/rdcu-nt/guest/RLEG.CMD, on the medium as RLEG0.CMD); the
rem helpers follow RLEG.CMD's.
rem
rem   phase 1  RLEG.CMD's phase 1: the driver installed from PKG\rdcuxhci.inf
rem   phase 2  qemu-xhci with SuperSpeed ports (p3=4): the stick on root
rem            port 4, which QEMU attaches at 5 Gbit/s, written and
rem            compared, its location and QEMU's view of its speed; then a
rem            mouse (USB 2.0 only) on the same port 4, the USB 2.0 half of
rem            that connector, its location; a restart
rem   phase 3  the host starts this boot with no SuperSpeed ports (p3=0):
rem            the stick on port 4 again, now at 480 Mbit/s, read the same
rem            way; then, where Windows has its own UAS driver
rem            (uaspstor.sys), a restart with a UAS drive; else END
rem   phase 4  a usb-uas drive (a scsi-hd behind it) on root port 3 from
rem            power-on, with SuperSpeed ports: the device, its disk and
rem            the service read, a file written to it and compared; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XHC=PCI\VEN_1B36&DEV_000D"
if exist %XL%\S5.ON goto again
if exist %XC%:\SSCASE.TXT if exist %XL%\P2.ON goto extra
if exist %XL%\S4.ON goto ph4
if exist %XL%\S3.ON goto ph3
if exist %XL%\P2.ON goto ph2
if exist %XC%:\TDREG.ON call :tdreg
if errorlevel 1 if exist %XC%:\TDREG.ON goto extraend
call %XC%:\RLEG0.CMD %XC%
goto end

rem -------------------------------------------------------------- extra legs
:tdreg
rem The machine value takes precedence over any value in a stale driver key.
reg add HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb /v RdcUsbQemuHciVersion /t REG_DWORD /d 0 /f >NUL 2>&1
if errorlevel 1 (
    echo R CHECK td-version-source FAIL>COM1
    exit /b 1
)
echo R CHECK td-version-source PASS>COM1
exit /b 0

:extra
set /p XCASE=<%XC%:\SSCASE.TXT
echo R PHASE 2 %XCASE%>COM1
call :loc test-controller "%XHC%"
if "%XCASE%"=="td-size" goto td
echo R WANT plug uas>COM1
rem Allow the companion hold, including its timeout, to settle.
ping -n 91 127.0.0.1 >NUL 2>&1
if "%XCASE%"=="paired" goto uasinst
if "%XCASE%"=="recover" goto uasinst
goto uassnap
:uasinst
"%XT%" havedisk %XC%:\RDCUAS.INF "USB\VID_46F4&PID_0003" >%XL%\UINST.TXT 2>&1
>COM1 echo R EXIT install-uas %ERRORLEVEL%
call :send install-uas %XL%\UINST.TXT
rem The mounted volume witnesses completion of the class driver's start.
call :finddrive 180 UASDATA.BIN
:uassnap
call :loc test-uas "USB\VID_46F4&PID_0003"
call :loc test-refused "USB\RDCUXHCI_NOXPORT&VID_46F4&PID_0003"
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send test-tree %XL%\TREE.TXT
echo R WANT usbinfo uas-before>COM1
if "%XCASE%"=="recover" goto handle
if not "%XCASE%"=="paired" goto extraend
if defined XS (
    call :st2 uas 180 UASR.BIN UASDATA.BIN
) else (
    call :st9 uas 180 UASR.BIN UASDATA.BIN
)
if defined XS "%XT%" flush %XS% >%XL%\FLUSH.TXT 2>&1
ping -n 11 127.0.0.1 >NUL 2>&1
goto extraend

:handle
if not defined XS (
    echo R CHECK handle FAIL no UAS volume>COM1
    goto extraend
)
%XC%:\RDCUIO.EXE recover %XS%:\UASDATA.BIN %XC%:\RDATA\UASDATA.BIN >COM1
echo R WANT usbinfo uas-after>COM1
call :loc test-uas-after "USB\VID_46F4&PID_0003"
goto extraend

:td
echo R WANT plug stick>COM1
call :finddrive 180 TESTDATA.BIN
if defined XS (
    echo R WANT usbinfo td-stick>COM1
    %XC%:\RDCUIO.EXE td %XS%:\TESTDATA.BIN %XC%:\RDATA\TESTDATA.BIN >COM1
) else (
    echo R CHECK td-io FAIL no BOT volume>COM1
)
if exist %XL%\TD2.ON goto extraend
echo x>%XL%\TD2.ON
echo R RESTART>COM1
goto restart

:extraend
echo x>%XL%\S5.ON
echo R END>COM1
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\S3.ON
echo R PHASE 2 superspeed>COM1
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-ss %XL%\SHOW.TXT
"%XT%" show "USB\RDCUXHCI_ROOT_HUB" >%XL%\SHOW.TXT 2>&1
call :send roothub-ss %XL%\SHOW.TXT
echo R WANT plug stick>COM1
call :stick stick-ss 300 RAND1.BIN TESTDATA.BIN
echo R WANT usbinfo stick-ss>COM1
call :loc stick-ss "USB\VID_46F4&PID_0001"
"%XT%" show "USBSTOR\DISK" >%XL%\SHOW.TXT 2>&1
call :send usbstor-ss %XL%\SHOW.TXT
call :out stick-ss
echo R WANT plug mouse4>COM1
ping -n 46 127.0.0.1 >NUL 2>&1
echo R WANT usbinfo mouse4>COM1
call :loc mouse4 "USB\VID_0627&PID_0001"
echo R WANT unplug mouse4>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-ss %XL%\TREE.TXT
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\S4.ON
echo R PHASE 3 highspeed>COM1
echo R WANT plug stick>COM1
call :stick stick-hs 300 RAND2.BIN TESTDATA.BIN
echo R WANT usbinfo stick-hs>COM1
call :loc stick-hs "USB\VID_46F4&PID_0001"
call :out stick-hs
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-hs %XL%\TREE.TXT
if exist %SystemRoot%\system32\drivers\uaspstor.sys goto uas
>COM1 echo R NOTE uas not served: no uaspstor.sys on this system
echo R END>COM1
goto off
:uas
>COM1 echo R NOTE uas served: uaspstor.sys present
echo R WANT uasboot>COM1
ping -n 6 127.0.0.1 >NUL 2>&1
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 4
:ph4
echo x>%XL%\S5.ON
echo R PHASE 4 uas>COM1
rem The drive was there from power-on: time for Windows to find it.
ping -n 61 127.0.0.1 >NUL 2>&1
"%XT%" show "USB\VID_46F4&PID_0003" >%XL%\SHOW.TXT 2>&1
>COM1 echo R EXIT show-uas %ERRORLEVEL%
call :send uas-device %XL%\SHOW.TXT
"%XT%" show "SCSI\DISK" >%XL%\SHOW.TXT 2>&1
>COM1 echo R EXIT show-uas-disk %ERRORLEVEL%
call :send uas-disk %XL%\SHOW.TXT
"%XT%" svc uaspstor >%XL%\SVC.TXT 2>&1
call :send svc-uaspstor %XL%\SVC.TXT
echo R WANT usbinfo uas>COM1
call :stick uas 300 UASR.BIN UASDATA.BIN
if defined XS "%XT%" flush %XS% >%XL%\FLUSH.TXT 2>&1
ping -n 11 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-uas %XL%\TREE.TXT
echo R END>COM1
goto off

rem ---------------------------------------------------------------- parts
rem :loc name prefix - the present devices of the prefix: names, status,
rem service and location, as RDCUDEV shows them.
:loc
"%XT%" show "%~2" >%XL%\SHOW.TXT 2>&1
>COM1 echo R EXIT loc-%1 %ERRORLEVEL%
call :send loc-%1 %XL%\SHOW.TXT
goto :eof

rem :out name - the stick's volume flushed and 20 s let pass, then the
rem stick unplugged (as RLEG.CMD's phase 3).
:out
if not defined XS goto out2
"%XT%" flush %XS% >%XL%\FLUSH.TXT 2>&1
>COM1 echo R EXIT flush-%1 %ERRORLEVEL%
ping -n 21 127.0.0.1 >NUL 2>&1
:out2
echo R WANT unplug stick>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
goto :eof

rem :stick check seconds name marker - as RLEG.CMD's, the drive found by
rem the marker file the host put on it: RAND.BIN copied to it under the
rem name and compared byte for byte, the marker compared with the medium's
rem copy.
:stick
call :finddrive %2 %4
if not defined XS goto st9
goto st2

:finddrive
set "XS="
set /a XW=0
:st1
for %%d in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do if /i not "%%d"=="%XC%" if exist %%d:\%2 set "XS=%%d"
if defined XS goto :eof
if %XW% GEQ %1 goto :eof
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
fc /b %XC%:\RDATA\%4 %XS%:\%4 >%XL%\FC2.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL fc exit %XFE%"
if "%XFE%"=="0" find "no differences" %XL%\FC2.TXT >NUL 2>&1
if "%XFE%"=="0" if not errorlevel 1 set "XR=PASS"
>COM1 echo R CHECK %1-read %XR%
goto :eof
:st9
>COM1 echo R CHECK %1-write FAIL no drive with %4 in %2 s
>COM1 echo R CHECK %1-read FAIL no drive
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

:again
echo R END already>COM1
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
