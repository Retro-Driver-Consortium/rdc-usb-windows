@echo off
rem U32LEG.CMD - the guest side of the urb32 test (tests/guests/urb32/README.md),
rem put on the medium as RLEG.CMD and run by rdcu-nt's poller RPOLL.CMD at
rem each logon, %1 the medium's drive letter. Test scaffolding.
rem
rem   start 1  the test certificate added; where the medium holds PKG\rdcuxhci.inf,
rem            this project's driver installed on qemu-xhci first; the
rem            test-only driver urb32t.sys installed on QEMU's usb-storage
rem            device (USB\VID_46F4&PID_0001) in place of usbstor; the device
rem            read; U32CLI.EXE, every case twice; END, or a restart when
rem            the device could not be opened
rem            With U32\WATCH.ON on the medium (Windows' own xHCI stack),
rem            before the test driver: the filter urb32f.sys set below
rem            every USB and HID device, the keyboard, mouse and stick
rem            plugged, the requests their own drivers send watched
rem   start 2  (only after that restart) urb32t.sys installed on the stick
rem            again, the device read and U32CLI.EXE again
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XS=USB\VID_46F4&PID_0001"
set "XHC=PCI\VEN_1B36&DEV_000D"
rem The controller's driver: on Windows 2000 and XP as Device Manager's Have
rem Disk installs it, as tests/guests/rdcu-nt's RLEG.CMD does there; on Vista
rem and later by update. The test driver by update everywhere (RDCUDEV's Have
rem Disk takes only this project's drivers).
set "XU=update"
ver | find " 5." >NUL
if not errorlevel 1 set "XU=havedisk"
if exist %XL%\U2.ON goto two
echo x>%XL%\U2.ON
echo R PHASE U1>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
certutil -addstore -f Root %XC%:\U32\urb32t.cer >%XL%\U32CERT.TXT 2>&1
set "XT1=%ERRORLEVEL%"
certutil -addstore -f TrustedPublisher %XC%:\U32\urb32t.cer >>%XL%\U32CERT.TXT 2>&1
>COM1 echo R NOTE urb32t.cer Root exit %XT1%, TrustedPublisher exit %ERRORLEVEL%
if not exist %XC%:\PKG\rdcuxhci.inf goto nohc
"%XT%" %XU% %XC%:\PKG\rdcuxhci.inf "%XHC%" >%XL%\INST.TXT 2>&1
set "XE=%ERRORLEVEL%"
>COM1 echo R EXIT install-rdcuxhci %XE%
call :send install-rdcuxhci %XL%\INST.TXT
rem A restart asked for (the 32-bit package's helper is a boot driver): the
rem rest of this start runs after it, on the controller started.
if not "%XE%"=="3" goto hcnow
echo x>%XL%\HCR.ON
echo R RESTART>COM1
call :restart
goto end
:hcnow
ping -n 61 127.0.0.1 >NUL 2>&1
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send controller %XL%\SHOW.TXT
:nohc
if not exist %XC%:\U32\WATCH.ON goto nowatch
rem Windows' own stack watched: the test-only filter urb32f.sys as a class
rem lower filter of the USB and HIDClass setup classes (what each held
rem before is sent first), then the keyboard, the mouse and the stick
rem plugged one by one; the filter writes each 0x32 to port 0xE9.
set "XKU=HKLM\SYSTEM\CurrentControlSet\Control\Class\{36FC9E60-C465-11CF-8056-444553540000}"
set "XKH=HKLM\SYSTEM\CurrentControlSet\Control\Class\{745A17A0-74D3-11D0-B6FE-00A0C90F57DA}"
reg query "%XKU%" /v LowerFilters >%XL%\FILT0.TXT 2>&1
reg query "%XKH%" /v LowerFilters >>%XL%\FILT0.TXT 2>&1
call :send filters-before %XL%\FILT0.TXT
copy /y %XC%:\U32\urb32f.sys %SystemRoot%\System32\drivers\urb32f.sys >NUL
sc create urb32f type= kernel start= demand error= normal binPath= System32\drivers\urb32f.sys >%XL%\FILT1.TXT 2>&1
reg add "%XKU%" /v LowerFilters /t REG_MULTI_SZ /d urb32f /f >>%XL%\FILT1.TXT 2>&1
reg add "%XKH%" /v LowerFilters /t REG_MULTI_SZ /d urb32f /f >>%XL%\FILT1.TXT 2>&1
call :send filter-install %XL%\FILT1.TXT
echo R WANT plug kbd>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
echo R WANT plug mouse>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
rem The keyboard's LEDs: the host presses Caps Lock, Num Lock and Scroll Lock
rem and reads the output reports Windows sends in QEMU's capture.
echo R WANT leds>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo R WANT plug stick>COM1
ping -n 121 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-watch %XL%\TREE.TXT
"%XT%" svc urb32f >%XL%\SVC.TXT 2>&1
call :send svc-urb32f %XL%\SVC.TXT
:nowatch
"%XT%" show "%XS%" >%XL%\SHOW.TXT 2>&1
call :send stick-before %XL%\SHOW.TXT
"%XT%" update %XC%:\U32\urb32t.inf "%XS%" >%XL%\U32INST.TXT 2>&1
>COM1 echo R EXIT install-urb32t %ERRORLEVEL%
call :send install-urb32t %XL%\U32INST.TXT
ping -n 21 127.0.0.1 >NUL 2>&1
call :cli 1
if exist %XL%\U32OK.TXT goto done
echo R RESTART>COM1
call :restart
goto end

:two
echo R PHASE U2>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
if not exist %XL%\HCR.ON goto two2
del %XL%\HCR.ON
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send controller %XL%\SHOW.TXT
goto nohc
:two2
rem The stick may have had no driver in start 1 (a controller driver that
rem asked for a restart, or the test driver's install that did): urb32t.sys
rem installed on it now. With WATCH.ON the stick is plugged only on request.
if not exist %XC%:\U32\WATCH.ON goto plugged2
echo R WANT plug stick>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
:plugged2
"%XT%" show "%XS%" >%XL%\SHOW.TXT 2>&1
call :send stick-before-2 %XL%\SHOW.TXT
"%XT%" update %XC%:\U32\urb32t.inf "%XS%" >%XL%\U32INST.TXT 2>&1
>COM1 echo R EXIT install-urb32t-2 %ERRORLEVEL%
call :send install-urb32t-2 %XL%\U32INST.TXT
ping -n 21 127.0.0.1 >NUL 2>&1
call :cli 2
:done
echo R END>COM1
echo R POWEROFF>COM1
call :off
goto end

:cli
"%XT%" show "%XS%" >%XL%\SHOW.TXT 2>&1
call :send stick-%1 %XL%\SHOW.TXT
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-%1 %XL%\TREE.TXT
set "XA="
rem U32\CASES.TXT, where the medium holds one, names the cases and their order.
if exist %XC%:\U32\CASES.TXT set /p XA=<%XC%:\U32\CASES.TXT
%XC%:\U32\U32CLI.EXE %XA% >%XL%\U32OUT.TXT 2>&1
set "XE=%ERRORLEVEL%"
type %XL%\U32OUT.TXT >COM1
>COM1 echo R EXIT u32cli %XE%
if "%XE%"=="0" echo x>%XL%\U32OK.TXT
goto :eof

:restart
rem Windows 2000 has no shutdown.exe: RDCUDEV's ExitWindowsEx there.
if exist %SystemRoot%\system32\shutdown.exe (shutdown -r -f -t 0) else ("%XT%" restart)
goto :eof
:off
if exist %SystemRoot%\system32\shutdown.exe (shutdown -s -f -t 0) else ("%XT%" off)
goto :eof
:send
if not exist "%~2" goto :eof
echo R LOG-BEGIN %1>COM1
type "%~2">COM1
echo.>COM1
echo R LOG-END %1>COM1
goto :eof
:end
