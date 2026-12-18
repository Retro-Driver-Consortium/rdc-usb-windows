@echo off
rem EHLEG.CMD - the guest side of an rdcuehci reading on Windows 2000 and
rem XP on QEMU's ICH9 set (tests/guests/ehci/README.md), run by the host
rem from Start, Run: %1 the medium's drive letter, %2 install, read or failstart. The
rem guest only reports: what it ran and what it saw goes to COM1, and the
rem host reads the record there. The install is RDCUDEV's Have Disk
rem install of the package's rdcuehci.inf on the EHCI; the read start
rem reports the tree and the controllers, waits for a line typed through
rem the USB keyboard alone and writes and reads the stick.
setlocal EnableExtensions
set "XC=%~1"
set "XP=%~2"
rem An absent third argument keeps the original Bulk-Only reading.
set "XD=%~3"
set "XL=C:\EHCI"
set "XT=%XC%:\RDCUDEV.EXE"
if not exist "%XL%" mkdir "%XL%"
set "XHW=PCI\VEN_8086&DEV_293A"
if /i "%XP%"=="install" goto install
if /i "%XP%"=="read" goto read
if /i "%XP%"=="failstart" goto failstart
>COM1 echo EH CHECK phase FAIL unknown phase %XP%
goto end

rem ---------------------------------------------------------------- install
:install
echo EH PHASE install>COM1
"%XT%" show "PCI\VEN_8086&DEV_293" >%XL%\SHOW-BEFORE.TXT 2>&1
call :send show-before %XL%\SHOW-BEFORE.TXT
"%XT%" havedisk %XC%:\PKG\RDCUEHCI.INF "%XHW%" >%XL%\INST.TXT 2>&1
set "XE=%ERRORLEVEL%"
>COM1 echo EH EXIT install-havedisk %XE%
call :send install %XL%\INST.TXT
rem The driver starts at once; a minute lets its root hub and its
rem devnodes settle before they are read.
ping -n 61 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-install %XL%\TREE.TXT
"%XT%" show "%XHW%" >%XL%\SHOW.TXT 2>&1
call :send show-ehci %XL%\SHOW.TXT
"%XT%" show "USB\RDCUEHCI_ROOT_HUB" >%XL%\SHOW.TXT 2>&1
call :send show-roothub %XL%\SHOW.TXT
"%XT%" svc rdcuehci >%XL%\SVC.TXT 2>&1
call :send svc-install %XL%\SVC.TXT
if exist %XC%:\POLL.TAG call :pollonly
if exist %XC%:\FAILSTART.TXT call :fsfault RFAIL.REG armed
goto off

:pollonly
rem Set the controller's driver key before the cold read.
"%XT%" show "%XHW%" >%XL%\PDRV.TXT 2>&1
set "XDK="
for /f "usebackq tokens=1,* delims== " %%a in ("%XL%\PDRV.TXT") do if /i "%%a"=="driver" if not defined XDK set "XDK=%%b"
if not "%XDK:~0,1%"=="{" goto pollfail
reg add "HKLM\SYSTEM\CurrentControlSet\Control\Class\%XDK%" /v RdcUsbInterruptMode /t REG_DWORD /d 2 /f >%XL%\POLL.TXT 2>&1
if errorlevel 1 goto pollfail
>COM1 echo EH CHECK poll-setting PASS
goto :eof
:pollfail
>COM1 echo EH CHECK poll-setting FAIL
goto :eof

rem ---------------------------------------------------------------- read
:read
echo EH PHASE read>COM1
if /i not "%XD%"=="uas" goto readtree
"%XT%" havedisk %XC%:\PKG\RDCUAS.INF "USB\Class_08&SubClass_06&Prot_62" >%XL%\UASINST.TXT 2>&1
set "XE=%ERRORLEVEL%"
rem RDCUDEV selects by instance-id prefix, so the class id finds no device
rem (exit 1): retry on the instance whose serial this rig assigned.
if "%XE%"=="0" goto uasdone
if "%XE%"=="3" goto uasdone
call :send uas-selector %XL%\UASINST.TXT
"%XT%" show "USB\VID_" >%XL%\UASDEV.TXT 2>&1
for /f "tokens=2" %%i in ('findstr /b /c:"device " %XL%\UASDEV.TXT ^| find "EHUAS0001"') do call :uasdisk "%%i"
:uasdone
>COM1 echo EH EXIT uas-havedisk %XE%
call :send uas-install %XL%\UASINST.TXT
if "%XE%"=="3" goto off
:readtree
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-read %XL%\TREE.TXT
"%XT%" show "PCI\VEN_8086&DEV_293" >%XL%\SHOW.TXT 2>&1
call :send show-controllers %XL%\SHOW.TXT
"%XT%" show "USB\RDCUEHCI_ROOT_HUB" >%XL%\SHOW.TXT 2>&1
call :send show-roothub %XL%\SHOW.TXT
"%XT%" show "USB\ROOT_HUB" >%XL%\SHOW.TXT 2>&1
call :send show-msroothub %XL%\SHOW.TXT
"%XT%" show "USB\VID_" >%XL%\SHOW.TXT 2>&1
call :send show-usb %XL%\SHOW.TXT
if /i not "%XD%"=="uas" goto readsvc
rem show selects instance ids; snap includes the Enum CompatibleIDs of
rem devices bound to an RDC service. Keep both so the host can join by id.
"%XT%" snap >%XL%\UASSNAP.TXT 2>&1
call :send uas-snap %XL%\UASSNAP.TXT
:readsvc
"%XT%" show "USBSTOR\DISK" >%XL%\SHOW.TXT 2>&1
call :send show-usbstor %XL%\SHOW.TXT
"%XT%" svc rdcuehci >%XL%\SVC.TXT 2>&1
call :send svc-read %XL%\SVC.TXT
rem The driver's log door (IOCTL_RDCU_LOGX): the combined export of the
rem first controller's log, read through its own name.
"%XT%" logx RDCUEHC0 >%XL%\LOGX.TXT 2>&1
call :send logx-read %XL%\LOGX.TXT
rem Design record 0255, where the medium holds RDCUTR32.EXE: the USB Tree's
rem settings listed, two of rdcuehci's values set in its controller's
rem driver key, listed again and put back as its INF wrote them. The
rem shared name goes by its ehci: key here; the Windows 95 rig sets it
rem by its plain name, which /set takes as rdcuehci's with no rdcuxhci.
if not exist %XC%:\RDCUTR32.EXE goto kbdgo
rem The EHCI's driver key, as RDCUDEV's "driver =" line names it, sent
rem first: the host matches each class reading's rdcuehci key to it, and
rem the fallback phase below takes a value out of that key.
set "XDK="
"%XT%" show "%XHW%" >%XL%\TDRV.TXT 2>&1
rem the first "driver = {class}\NNNN" line alone: RDCUDEV also prints a
rem "driver key HKLM\...:" heading, whose first word is "driver" too
for /f "usebackq tokens=1,* delims== " %%a in ("%XL%\TDRV.TXT") do if /i "%%a"=="driver" if not defined XDK set "XDK=%%b"
rem a class key name begins with its class's brace; anything else is not one
if defined XDK if not "%XDK:~0,1%"=="{" set "XDK="
>>%XL%\TDRV.TXT echo driver key [%XDK%]
call :send tree-drv %XL%\TDRV.TXT
rem Known machine-wide values, the INF's, so that each reading shows that key
rem read whole and unchanged, and that it does not stop a controller's own.
reg add "HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb" /v RdcUsbVendorConfig /t REG_DWORD /d 1 /f >%XL%\TSEED.TXT 2>&1
reg add "HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb" /v RdcUsbForceBulkOnly /t REG_DWORD /d 0 /f >>%XL%\TSEED.TXT 2>&1
call :send tree-seed %XL%\TSEED.TXT
%XC%:\RDCUTR32.EXE /set /show >%XL%\TSET1.TXT 2>&1
>COM1 echo EH EXIT tree-show1 %ERRORLEVEL%
call :send tree-set1 %XL%\TSET1.TXT
call :treereg 1
%XC%:\RDCUTR32.EXE /set RdcUsbVendorConfig=0 ehci:RdcUsbForceBulkOnly=1 >%XL%\TSETW.TXT 2>&1
>COM1 echo EH EXIT tree-set %ERRORLEVEL%
call :send tree-setw %XL%\TSETW.TXT
%XC%:\RDCUTR32.EXE /set /show >%XL%\TSET2.TXT 2>&1
>COM1 echo EH EXIT tree-show2 %ERRORLEVEL%
call :send tree-set2 %XL%\TSET2.TXT
call :treereg 2
%XC%:\RDCUTR32.EXE /set RdcUsbVendorConfig=1 ehci:RdcUsbForceBulkOnly=0 >%XL%\TSETB.TXT 2>&1
>COM1 echo EH EXIT tree-setback %ERRORLEVEL%
call :send tree-setb %XL%\TSETB.TXT
%XC%:\RDCUTR32.EXE /set /show >%XL%\TSET3.TXT 2>&1
>COM1 echo EH EXIT tree-show3 %ERRORLEVEL%
call :send tree-set3 %XL%\TSET3.TXT
call :treereg 3
rem The fallback: RdcUsbVendorConfig taken out of the EHCI's driver key
rem (XDK, read above) and 0 set machine-wide, not the absent default 1,
rem so the list must show the machine-wide number; then that same 0 set
rem for every controller is written to the driver key.
reg delete "HKLM\SYSTEM\CurrentControlSet\Control\Class\%XDK%" /v RdcUsbVendorConfig /f >%XL%\TFB.TXT 2>&1
reg add "HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb" /v RdcUsbVendorConfig /t REG_DWORD /d 0 /f >>%XL%\TFB.TXT 2>&1
>>%XL%\TFB.TXT echo driver key [%XDK%]
call :send tree-fb %XL%\TFB.TXT
call :treereg 4
%XC%:\RDCUTR32.EXE /set /show >%XL%\TSET4.TXT 2>&1
>COM1 echo EH EXIT tree-show4 %ERRORLEVEL%
call :send tree-set4 %XL%\TSET4.TXT
%XC%:\RDCUTR32.EXE /set RdcUsbVendorConfig=0 >%XL%\TSETF.TXT 2>&1
>COM1 echo EH EXIT tree-setfb %ERRORLEVEL%
call :send tree-setf %XL%\TSETF.TXT
call :treereg 5
:kbdgo
rem The token is typed through the USB keyboard alone (EHKBD.CMD), which
rem the companion's driver serves; its arriving is the keyboard read.
if exist %XL%\KBD.ON del %XL%\KBD.ON
echo EH WANT kbd>COM1
set /a XW=0
:kbd1
if exist %XL%\KBD.ON goto kbd2
if %XW% GEQ 240 goto kbd3
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto kbd1
:kbd2
set /p XK=<%XL%\KBD.ON
>COM1 echo EH CHECK kbd PASS token %XK% after %XW% s
goto stick
:kbd3
>COM1 echo EH CHECK kbd FAIL no line typed in 240 s
:stick
rem A drive whose root holds TESTDATA.BIN looked for every 5 s: RAND.BIN
rem copied to it under EHSTICK.BIN and compared byte for byte, TESTDATA.BIN
rem compared with the medium's copy (E0LEG.CMD's and RLEG.CMD's check).
set "XS="
set /a XW=0
:st1
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if defined XS goto st2
if %XW% GEQ 300 goto st9
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto st1
:st2
>COM1 echo EH NOTE stick drive %XS%: after %XW% s
ping -n 21 127.0.0.1 >NUL 2>&1
if exist %XS%:\EHSTICK.BIN del /f /q %XS%:\EHSTICK.BIN >NUL 2>&1
copy /y %XC%:\RDATA\RAND.BIN %XS%:\EHSTICK.BIN >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\RDATA\RAND.BIN %XS%:\EHSTICK.BIN >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR=PASS"
>COM1 echo EH CHECK stick-write %XR% %XS%:\EHSTICK.BIN
fc /b %XC%:\RDATA\TESTDATA.BIN %XS%:\TESTDATA.BIN >%XL%\FC2.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL fc exit %XFE%"
if "%XFE%"=="0" find "no differences" %XL%\FC2.TXT >NUL 2>&1
if "%XFE%"=="0" if not errorlevel 1 set "XR=PASS"
>COM1 echo EH CHECK stick-read %XR%
goto off
:st9
>COM1 echo EH CHECK stick-write FAIL no drive with TESTDATA.BIN in 300 s
>COM1 echo EH CHECK stick-read FAIL no drive

rem --------------------------------------------------------- failed start
rem Design record 0261: the install armed the fault for this cold start.
:failstart
echo EH PHASE failstart>COM1
"%XT%" show "%XHW%" >%XL%\FS.TXT 2>&1
call :send ctrl-failstart %XL%\FS.TXT
if exist %XC%:\RDCUTR32.EXE call :fsreport report-failstart
call :fsfault RFAILOFF.REG disarmed
"%XT%" disable "%XHW%" >%XL%\FSD.TXT 2>&1
>COM1 echo EH EXIT failstart-disable %ERRORLEVEL%
ping -n 11 127.0.0.1 >NUL 2>&1
"%XT%" enable "%XHW%" >>%XL%\FSD.TXT 2>&1
>COM1 echo EH EXIT failstart-enable %ERRORLEVEL%
call :send failstart-restart %XL%\FSD.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" show "%XHW%" >%XL%\FS.TXT 2>&1
call :send ctrl-failstart-cleared %XL%\FS.TXT
if exist %XC%:\RDCUTR32.EXE call :fsreport report-failstart-cleared
>COM1 echo EH END failstart
goto off

:fsfault
start "" /wait regedit /s %XC%:\%1
reg query "HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb" /v RdcUsbQemuStartFailLate >%XL%\FAULT.TXT 2>&1
call :send failstart-%2 %XL%\FAULT.TXT
goto :eof

:fsreport
if exist %XL%\REP.TXT del %XL%\REP.TXT
start "" /wait %XC%:\RDCUTR32.EXE /report %XL%\REP.TXT
>COM1 echo EH EXIT %1 %ERRORLEVEL%
call :send %1 %XL%\REP.TXT
goto :eof

rem ---------------------------------------------------------------- off
:off
echo EH END>COM1
echo EH POWEROFF>COM1
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -s -f -t 0
) else (
    "%XT%" off
)
goto end

:uasdisk
"%XT%" havedisk %XC%:\PKG\RDCUAS.INF "%~1" >%XL%\UASINST.TXT 2>&1
set "XE=%ERRORLEVEL%"
goto :eof

rem :treereg n - design record 0255: the USB class's driver keys and the
rem machine-wide key read with REG.EXE, apart from the Tree.
:treereg
reg query "HKLM\SYSTEM\CurrentControlSet\Control\Class\{36FC9E60-C465-11CF-8056-444553540000}" /s >%XL%\TREG%1.TXT 2>&1
>COM1 echo EH EXIT tree-regq%1 %ERRORLEVEL%
call :send tree-reg%1 %XL%\TREG%1.TXT
reg query "HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb" >%XL%\TMW%1.TXT 2>&1
>COM1 echo EH EXIT tree-mwq%1 %ERRORLEVEL%
call :send tree-mw%1 %XL%\TMW%1.TXT
goto :eof

rem :send name file - a file on COM1 between EH LOG-BEGIN and EH LOG-END.
:send
if not exist "%~2" (
    echo EH LOG-MISSING %1 %2>COM1
    goto :eof
)
echo EH LOG-BEGIN %1>COM1
type "%~2">COM1
echo.>COM1
echo EH LOG-END %1>COM1
goto :eof

:end
