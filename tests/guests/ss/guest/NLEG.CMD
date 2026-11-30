@echo off
rem NLEG.CMD - the guest side of the SuperSpeed reading with a real device
rem in place of the stick (tests/guests/ss/README.md, "A real device";
rem run_ss.py one --real). Put on the medium as RLEG.CMD and run by
rem tests/guests/rdcu-nt/guest/RPOLL.CMD at every logon, %1 the medium's
rem drive letter. The guest only reports, on COM1; the host decides. No
rem driver for the device is installed: the reading is its enumeration.
rem
rem   phase 1  RLEG.CMD's phase 1: the driver installed from PKG\rdcuxhci.inf
rem   phase 2  qemu-xhci with SuperSpeed ports (p3=4): the real device on
rem            root port 4, QEMU's view of its speed, its entry and
rem            location; unplugged; then a mouse (USB 2.0 only) on the same
rem            port 4, the USB 2.0 half of that connector; a restart
rem   phase 3  the host starts this boot with no SuperSpeed ports (p3=0):
rem            the real device on port 4 again, now at 480 Mbit/s, read the
rem            same way; unplugged; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XHC=PCI\VEN_1B36&DEV_000D"
set "XID=USB\VID_0BDA&PID_8157"
if exist %XL%\S4.ON goto again
if exist %XL%\S3.ON goto ph3
if exist %XL%\P2.ON goto ph2
call %XC%:\RLEG0.CMD %XC%
goto end

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\S3.ON
echo R PHASE 2 superspeed real>COM1
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-ss %XL%\SHOW.TXT
"%XT%" show "USB\RDCUXHCI_ROOT_HUB" >%XL%\SHOW.TXT 2>&1
call :send roothub-ss %XL%\SHOW.TXT
echo R WANT plug rtl>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo R WANT usbinfo rtl-ss>COM1
call :loc rtl-ss "%XID%"
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-rtl-ss %XL%\TREE.TXT
echo R WANT unplug rtl>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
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
echo R PHASE 3 highspeed real>COM1
echo R WANT plug rtl>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo R WANT usbinfo rtl-hs>COM1
call :loc rtl-hs "%XID%"
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-rtl-hs %XL%\TREE.TXT
echo R WANT unplug rtl>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
echo R END>COM1
goto off

rem ---------------------------------------------------------------- parts
rem :loc name prefix - the present devices of the prefix: names, status,
rem problem, service and location, as RDCUDEV shows them.
:loc
"%XT%" show "%~2" >%XL%\SHOW.TXT 2>&1
>COM1 echo R EXIT loc-%1 %ERRORLEVEL%
call :send loc-%1 %XL%\SHOW.TXT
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
