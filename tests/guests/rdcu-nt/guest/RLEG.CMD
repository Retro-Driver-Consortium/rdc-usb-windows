@echo off
rem RLEG.CMD - the guest side of an rdcuxhci reading on Windows 2000 to
rem 10, run by RPOLL.CMD from the reading's medium, %1 the medium's drive
rem letter (tests/guests/rdcu-nt/README.md). One phase per Windows start,
rem chosen by the marker files in C:\RDCU. The guest only reports: what it
rem ran and what it saw goes to COM1, and the host reads the record there.
rem The phase structure, the COM1 lines and the stick's copy check follow
rem tests/guests/guest/E0LEG.CMD.
rem
rem   phase 1  the driver installed from PKG\rdcuxhci.inf on QEMU's xHCI
rem            (PCI\VEN_1B36&DEV_000D); the device read; switched off
rem   phase 2  the controller, root hub and service read after a cold
rem            start; a USB keyboard, mouse, tablet and a stick at
rem            SuperSpeed on the root ports; then a restart (2000: RDCUDEV restart)
rem   phase 3  read again after the restart; a stick at High Speed (the
rem            host starts this boot with no USB 3 ports), its volume
rem            flushed and 20 s let pass before the unplug; the driver
rem            uninstalled (UNIMODE.TXT), the controller found again; a
rem            restart
rem   phase 4  what the uninstall left, after the restart; then the
rem            services, images and OEM INFs of the package deleted; a
rem            restart
rem   phase 5  the state after that restart; END
rem The system's state (RDCUDEV snap) is read before the install, after the
rem uninstall, after each restart and after the deletions.
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XI=cscript //nologo %XC%:\RINFO.VBS"
set "XHC=PCI\VEN_1B36&DEV_000D"
rem A QEMU model can give the controller another identity (run_rdcu.py
rem --xhci-id): its hardware id is then on the medium.
if exist %XC%:\XHCID.TXT set /p XHC=<%XC%:\XHCID.TXT
set "XNT=6"
ver | find " 5." >NUL
if not errorlevel 1 set "XNT=5"
set "XSL=%SystemRoot%\inf\setupapi.dev.log"
if "%XNT%"=="5" set "XSL=%SystemRoot%\setupapi.log"
if exist %XC%:\AGAIN.TXT goto again
if exist %XL%\P6.ON goto again
if exist %XL%\P5.ON goto ph5
if exist %XL%\P4.ON goto ph4
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2

rem ---------------------------------------------------------------- phase 1
echo x>%XL%\P2.ON
echo R PHASE 1 install>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
%XI% os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-before %XL%\SHOW.TXT
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-before %XL%\TREE.TXT
call :snap before
rem A Found New Hardware wizard still open holds the install back: the host
rem closes it in this pause (2000 and XP).
echo R WANT quiet>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
if "%XNT%"=="5" goto inst5
"%XT%" update %XC%:\PKG\rdcuxhci.inf "%XHC%" >%XL%\INST.TXT 2>&1
set "XE=%ERRORLEVEL%"
>COM1 echo R EXIT install-update %XE%
call :send install-update %XL%\INST.TXT
if "%XE%"=="0" goto instd
if "%XE%"=="3" goto instd
rem The update refused: the same INF chosen as Have Disk chooses it.
"%XT%" havedisk %XC%:\PKG\rdcuxhci.inf "%XHC%" >%XL%\INST2.TXT 2>&1
>COM1 echo R EXIT install-havedisk %ERRORLEVEL%
call :send install-havedisk %XL%\INST2.TXT
goto instd
:inst5
"%XT%" havedisk %XC%:\PKG\rdcuxhci.inf "%XHC%" >%XL%\INST.TXT 2>&1
>COM1 echo R EXIT install-havedisk %ERRORLEVEL%
call :send install-havedisk %XL%\INST.TXT
:instd
ping -n 61 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-install %XL%\SETUPAPI.TXT
call :state install
if exist %XC%:\ROUTE.TXT (
    set /p XROUTE=<%XC%:\ROUTE.TXT
    call :route-arm
)
if exist %XC%:\FAILSTART.TXT call :fs-arm
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\P3.ON
echo R PHASE 2 read>COM1
call :state boot
if exist %XC%:\ROUTE.TXT goto route
if exist %XC%:\FAILSTART.TXT goto failstart
if exist %XC%:\DISABLE.TXT goto dis
if exist %XC%:\FLAP.TXT goto flap
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-boot %XL%\TREE.TXT
rem The USB Tree's report (its driver log: the interrupt notes intr.* and msg4.*),
rem where run_rdcu.py --tree put the Tree on the medium as RTREE.EXE.
if exist %XC%:\RTREE.EXE start "" /wait %XC%:\RTREE.EXE /report %XL%\REP.TXT
if exist %XC%:\RTREE.EXE >COM1 echo R EXIT report-boot %ERRORLEVEL%
if exist %XC%:\RTREE.EXE call :send report-boot %XL%\REP.TXT
if exist %XC%:\RENESAS.TXT goto renesas

echo R WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd kbd
echo R WANT plug mouse>COM1
ping -n 46 127.0.0.1 >NUL 2>&1
echo R WANT move mouse>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo R WANT plug tablet>COM1
ping -n 46 127.0.0.1 >NUL 2>&1
echo R WANT tmove tablet>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" show "USB\VID_" >%XL%\SHOW.TXT 2>&1
call :send usb-hid %XL%\SHOW.TXT
"%XT%" show "HID\VID_" >%XL%\SHOW.TXT 2>&1
call :send hid %XL%\SHOW.TXT

echo R WANT plug stick>COM1
call :stick stick-ss 300 RAND1.BIN
"%XT%" show "USB\VID_" >%XL%\SHOW.TXT 2>&1
call :send usb-stick-ss %XL%\SHOW.TXT
"%XT%" show "USBSTOR\DISK" >%XL%\SHOW.TXT 2>&1
call :send usbstor-ss %XL%\SHOW.TXT
%XI% pnp >%XL%\PNP.TXT 2>&1
call :send pnp-read %XL%\PNP.TXT
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-read %XL%\TREE.TXT
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\P4.ON
echo R PHASE 3 restart-uninstall>COM1
call :state restart
echo R WANT plug stick>COM1
call :stick stick-hs 300 RAND2.BIN
"%XT%" show "USB\VID_" >%XL%\SHOW.TXT 2>&1
call :send usb-stick-hs %XL%\SHOW.TXT
rem Windows 2000 writes a copied file's directory entry and FAT 8 to 13 s
rem after the copy returns (docs/testing/w2k-highspeed-stick-directory-loss.md):
rem the volume is flushed and 20 s let pass before the unplug is asked.
if not defined XS goto unplug
"%XT%" flush %XS% >%XL%\FLUSH.TXT 2>&1
>COM1 echo R EXIT flush-stick-hs %ERRORLEVEL%
call :send flush-stick-hs %XL%\FLUSH.TXT
ping -n 21 127.0.0.1 >NUL 2>&1
:unplug
echo R WANT unplug stick>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
rem UNIMODE.TXT on the medium (run_rdcu.py --uninstall): "remove", the
rem device removed and its OEM INF deleted (the first readings' way);
rem "restore", Windows' own usbxhci.inf put back on the controller by a
rem selected-driver install naming it, then this package's OEM INF deleted
rem (8.1 and 10, whose controller had Windows' own driver before).
set "XUM=remove"
if exist %XC%:\UNIMODE.TXT set /p XUM=<%XC%:\UNIMODE.TXT
>COM1 echo R NOTE uninstall mode %XUM%
if /i "%XUM%"=="restore" goto restore
"%XT%" uninstall "%XHC%" >%XL%\UNI.TXT 2>&1
>COM1 echo R EXIT uninstall %ERRORLEVEL%
call :send uninstall %XL%\UNI.TXT
goto unidone
:restore
"%XT%" update %SystemRoot%\inf\usbxhci.inf "%XHC%" >%XL%\UNI.TXT 2>&1
>COM1 echo R EXIT restore-update %ERRORLEVEL%
call :send restore-update %XL%\UNI.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
call :state restored
call :deloem restore
:unidone
ping -n 21 127.0.0.1 >NUL 2>&1
"%XT%" rescan >%XL%\RESCAN.TXT 2>&1
>COM1 echo R EXIT rescan %ERRORLEVEL%
echo R WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-uninstall %XL%\SETUPAPI.TXT
call :state uninstalled
dir /b %SystemRoot%\inf\oem*.inf >%XL%\OEM.TXT 2>&1
call :send oem-infs %XL%\OEM.TXT
call :snap uninstalled
rem Then a restart with nothing else changed: what the uninstall leaves
rem at the next start (phase 4).
echo R RESTART>COM1
goto restart

:route-arm
if not "%XROUTE%"=="failed-start" goto :eof
regedit /s %XC%:\RFAIL.REG
>COM1 echo R EXIT route-armed %ERRORLEVEL%
goto :eof

:route
set /p XROUTE=<%XC%:\ROUTE.TXT
>COM1 echo R WANT route-action
if "%XROUTE%"=="failed-start" goto route-end
rem Leave the initial ownership visible while the host records the trace bracket.
ping -n 21 127.0.0.1 >NUL 2>&1
if "%XROUTE%"=="shutdown" goto route-end
"%XT%" %XROUTE% "%XHC%" >%XL%\ROUTE.TXT 2>&1
>COM1 echo R EXIT route-%XROUTE% %ERRORLEVEL%
call :send route-action %XL%\ROUTE.TXT
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-route-after %XL%\SHOW.TXT
>COM1 echo R WANT route-end
rem Keep the immediate action's writeback apart from the subsequent poweroff.
ping -n 21 127.0.0.1 >NUL 2>&1
:route-end
>COM1 echo R END route-%XROUTE%
goto off

rem ---------------------------------------------------------------- failed start
rem The start-failure record (run_rdcu.py --fail-start, FAILSTART.TXT on the
rem medium; design record 0261): the install armed the test build's late
rem start fault (RFAIL.REG), so this start failed. The controller at Code 10
rem with RdcUsbStartFailure in its driver key, the USB Tree's report listing
rem it as not started with the record; then the fault set to 0
rem (RFAILOFF.REG), the controller disabled and enabled, and the same read
rem again: started, the record cleared.
:fs-arm
regedit /s %XC%:\RFAIL.REG
>COM1 echo R EXIT failstart-armed %ERRORLEVEL%
rem Design record 0262: the Tree's start at login as Setup writes it, the
rem Tree on the disk and the Run value naming it with /tray (RFRUN.REG).
if not exist %XC%:\RTREE.EXE goto :eof
copy /y %XC%:\RTREE.EXE %XL%\RDCUTR32.EXE >NUL
regedit /s %XC%:\RFRUN.REG
>COM1 echo R EXIT failstart-login %ERRORLEVEL%
if exist C:\RDCUDIAG.TXT del C:\RDCUDIAG.TXT >NUL 2>&1
goto :eof

:failstart
if exist %XC%:\RTREE.EXE call :fs-login
"%XT%" show "%XHC%" >%XL%\FS.TXT 2>&1
call :send ctrl-failstart %XL%\FS.TXT
call :fscheck failstart-code10 "problem = 10 (not started)"
call :fscheck failstart-record "RdcUsbStartFailure"
rem The record's magic RSFR, version 1, 96 bytes, rdcuxhci, as rdcudev dumps
rem a binary value (little-endian dwords); its step 14 (other) and code 3
rem (the test build's fault); its text "other".
call :fscheck failstart-record-head " 52465352 00000001 00000060 00000001 "
call :fscheck failstart-record-step " 0000000E C0000001 00000003 "
call :fscheck failstart-record-text " 6568746F 00000072 "
if not exist %XC%:\RTREE.EXE goto fs-clear
del %XL%\REP.TXT >NUL 2>&1
start "" /wait %XC%:\RTREE.EXE /report %XL%\REP.TXT
>COM1 echo R EXIT report-failstart %ERRORLEVEL%
call :send report-failstart %XL%\REP.TXT
copy /y %XL%\REP.TXT %XL%\FS.TXT >NUL
call :fscheck failstart-tree-listed "not started (Code 10)"
call :fscheck failstart-tree-record "Start failure: another step of the start failed."
call :fscheck failstart-tree-detail "RdcUsbQemuStartFailLate"
rem Write the unified report to the second output path as well.
del %XL%\DIAG.TXT >NUL 2>&1
start "" /wait %XC%:\RTREE.EXE /report %XL%\DIAG.TXT
>COM1 echo R EXIT collect-failstart %ERRORLEVEL%
call :send collect-failstart %XL%\DIAG.TXT
copy /y %XL%\DIAG.TXT %XL%\FS.TXT >NUL 2>&1
call :fscheck failstart-collect-made "Made by: /report"
call :fscheck failstart-collect-code "Problem code:  10"
call :fscheck failstart-collect-record "Start failure: another step of the start failed."
call :fscheck failstart-collect-setup "Setup's log"
call :fscheck failstart-collect-report "(rdcuxhci)  not started (Code 10)"
call :fscheck failstart-collect-pointer "The driver log is in the USB host controllers part above."
call :fscheck failstart-collect-end "End of the report."
:fs-clear
regedit /s %XC%:\RFAILOFF.REG
>COM1 echo R EXIT failstart-disarmed %ERRORLEVEL%
"%XT%" disable "%XHC%" >%XL%\FSD.TXT 2>&1
>COM1 echo R EXIT failstart-disable %ERRORLEVEL%
ping -n 11 127.0.0.1 >NUL 2>&1
"%XT%" enable "%XHC%" >>%XL%\FSD.TXT 2>&1
>COM1 echo R EXIT failstart-enable %ERRORLEVEL%
call :send failstart-restart %XL%\FSD.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" show "%XHC%" >%XL%\FS.TXT 2>&1
call :send ctrl-failstart-cleared %XL%\FS.TXT
call :fscheck failstart-restarted "problem = 0 (started)"
rem The cleared record: step 0 and the text "cleared".
call :fscheck failstart-record-cleared " 61656C63 00646572 "
if not exist %XC%:\RTREE.EXE goto fs-end
del %XL%\REP.TXT >NUL 2>&1
start "" /wait %XC%:\RTREE.EXE /report %XL%\REP.TXT
>COM1 echo R EXIT report-failstart-cleared %ERRORLEVEL%
call :send report-failstart-cleared %XL%\REP.TXT
copy /y %XL%\REP.TXT %XL%\FS.TXT >NUL 2>&1
call :fscheck failstart-tree-cleared-report "The driver log is in the USB host controllers part above."
findstr /c:"not started (Code" %XL%\FS.TXT >NUL 2>&1
if errorlevel 1 (>COM1 echo R CHECK failstart-tree-running PASS) else (>COM1 echo R CHECK failstart-tree-running FAIL)
if exist C:\RDCUDIAG.TXT (>COM1 echo R CHECK failstart-cleared-nofile FAIL) else (>COM1 echo R CHECK failstart-cleared-nofile PASS)
:fs-end
>COM1 echo R END failstart
goto off

:fs-login
rem The poller runs after login. Allow 90 s for the Tree to settle.
ping -n 91 127.0.0.1 >NUL 2>&1
if exist C:\RDCUDIAG.TXT (>COM1 echo R CHECK failstart-login-nofile FAIL) else (>COM1 echo R CHECK failstart-login-nofile PASS)
rem Run directly: a batch file waits for the program, and start /wait /b
rem lost the redirected output on XP.
%XL%\RDCUTR32.EXE /collect /auto >%XL%\REFUSE.TXT 2>&1
set "XE=%ERRORLEVEL%"
>COM1 echo R EXIT collect-refused %XE%
call :send collect-refused %XL%\REFUSE.TXT
if "%XE%"=="0" goto fs-collect-fail
if exist C:\RDCUDIAG.TXT goto fs-collect-fail
findstr /l /c:"Unknown switch" %XL%\REFUSE.TXT >NUL 2>&1
if errorlevel 1 goto fs-collect-fail
>COM1 echo R CHECK failstart-collect-refused PASS
goto :eof
:fs-collect-fail
>COM1 echo R CHECK failstart-collect-refused FAIL
goto :eof

rem :fscheck name text - R CHECK name PASS when %XL%\FS.TXT holds the text.
:fscheck
findstr /c:%2 %XL%\FS.TXT >NUL 2>&1
if errorlevel 1 goto fscheck-no
>COM1 echo R CHECK %1 PASS
goto :eof
:fscheck-no
>COM1 echo R CHECK %1 FAIL
goto :eof

rem ---------------------------------------------------------------- phase 4
rem After the uninstall and a restart: the state read again, then what the
rem uninstall left removed (the services stopped and deleted, the images
rem deleted, any OEM INF and driver store package of this package deleted),
rem and a restart.
:ph4
echo x>%XL%\P5.ON
echo R PHASE 4 after-uninstall-restart>COM1
call :state afterrestart
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-afterrestart %XL%\TREE.TXT
call :snap afterrestart
"%XT%" svcdel rdcuxhci >%XL%\CLEAN.TXT 2>&1
>COM1 echo R EXIT svcdel-rdcuxhci %ERRORLEVEL%
"%XT%" svcdel rdcuhlpr >>%XL%\CLEAN.TXT 2>&1
>COM1 echo R EXIT svcdel-rdcuhlpr %ERRORLEVEL%
"%XT%" delfile %SystemRoot%\system32\drivers\rdcuxhci.sys >>%XL%\CLEAN.TXT 2>&1
>COM1 echo R EXIT delfile-rdcuxhci %ERRORLEVEL%
"%XT%" delfile %SystemRoot%\system32\drivers\rdcuhlpr.sys >>%XL%\CLEAN.TXT 2>&1
>COM1 echo R EXIT delfile-rdcuhlpr %ERRORLEVEL%
call :send cleanup %XL%\CLEAN.TXT
call :deloem cleanup
call :state cleaned
call :snap cleaned
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 5
:ph5
echo x>%XL%\P6.ON
echo R PHASE 5 after-cleanup-restart>COM1
call :state final
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-final %XL%\TREE.TXT
call :snap final
echo R END>COM1
goto off

rem ---------------------------------------------------------------- disable
rem The controller's Device Manager state and a Disable then Enable (run_rdcu.py
rem --disable-read, DISABLE.TXT on the medium): the controller's and root hub's
rem status read with nothing attached, with the stick, with the stick and the
rem keyboard; Disable and Enable with the stick attached (its drive must come
rem back), then with the keyboard as well. DN_DISABLEABLE is 0x2000 in the
rem status; a refused Disable names error 3758096945 (0xE0000231).
:dis
call :dstate nodev
echo R WANT plug stick>COM1
call :stick dstick 300 RAND1.BIN
call :dstate stick
call :ddis stick
echo R WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :dstate stick-kbd
call :ddis stick-kbd
if exist %XL%\KBD.ON del %XL%\KBD.ON
call :kbd dkbd-after
if exist %XC%:\EHCICTL.TXT call :dehci
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-dis-end %XL%\TREE.TXT
echo R END disable>COM1
goto off

rem :dehci - the control: a keyboard on Windows' own EHCI (usb-ehci, 8086:24CD), its
rem status before and with the keyboard, and a Disable and Enable of it.
:dehci
set "XEH=PCI\VEN_8086&DEV_24CD"
"%XT%" show "%XEH%" >%XL%\SHOW.TXT 2>&1
call :send dehci-before %XL%\SHOW.TXT
echo R WANT plug kbd2>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
"%XT%" show "%XEH%" >%XL%\SHOW.TXT 2>&1
call :send dehci-kbd %XL%\SHOW.TXT
"%XT%" show "USB\ROOT_HUB" >%XL%\SHOW.TXT 2>&1
call :send dehci-roothub-kbd %XL%\SHOW.TXT
"%XT%" disable "%XEH%" >%XL%\DIS.TXT 2>&1
>COM1 echo R EXIT ddisable-ehci %ERRORLEVEL%
call :send ddisable-ehci %XL%\DIS.TXT
ping -n 21 127.0.0.1 >NUL 2>&1
"%XT%" enable "%XEH%" >%XL%\DIS.TXT 2>&1
ping -n 31 127.0.0.1 >NUL 2>&1
goto :eof

rem :dstate name - the controller's and the root hub's status and the stack below.
:dstate
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send dctrl-%1 %XL%\SHOW.TXT
"%XT%" show "USB\RDCUXHCI_ROOT_HUB" >%XL%\SHOW.TXT 2>&1
call :send droothub-%1 %XL%\SHOW.TXT
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send dtree-%1 %XL%\TREE.TXT
goto :eof

rem :ddis name - Disable then Enable of the controller as Device Manager does
rem them, the states after each, and the stick's drive read again.
:ddis
"%XT%" disable "%XHC%" >%XL%\DIS.TXT 2>&1
set "XDE=%ERRORLEVEL%"
>COM1 echo R EXIT ddisable-%1 %XDE%
call :send ddisable-%1 %XL%\DIS.TXT
ping -n 21 127.0.0.1 >NUL 2>&1
call :dstate %1-disabled
if not "%XDE%"=="0" goto :eof
"%XT%" enable "%XHC%" >%XL%\DIS.TXT 2>&1
>COM1 echo R EXIT denable-%1 %ERRORLEVEL%
call :send denable-%1 %XL%\DIS.TXT
ping -n 61 127.0.0.1 >NUL 2>&1
call :dstate %1-enabled
call :stick dstick-%1-after 300 RAND2.BIN
goto :eof

rem ---------------------------------------------------------------- flap
rem A full-speed mouse that reconnects every 0.3 s (run_rdcu.py --flap-read,
rem FLAP.TXT on the medium; design record 0225): the device tree must stand
rem still once the core's guard holds the port, the Tree's report and the
rem driver's log are read twice (the second after the back-off), then a
rem normal replug on the same port, and a keyboard.
:flap
call :state flapboot
echo R WANT flapstart>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE1.TXT 2>&1
set "XE1=%ERRORLEVEL%"
call :send flap-tree-1 %XL%\TREE1.TXT
ping -n 6 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE2.TXT 2>&1
set "XE2=%ERRORLEVEL%"
call :send flap-tree-2 %XL%\TREE2.TXT
fc %XL%\TREE1.TXT %XL%\TREE2.TXT >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL the tree changed during 5 s of the loop"
if "%XFE%%XE1%%XE2%"=="000" set "XR=PASS"
>COM1 echo R CHECK flap-tree-steady %XR%
if exist %XC%:\RTREE.EXE start "" /wait %XC%:\RTREE.EXE /report %XL%\REP.TXT
if exist %XC%:\RTREE.EXE call :send report-flap-1 %XL%\REP.TXT
call :fgrep flap-guard-noted usb2.flap.guard %XL%\REP.TXT
call :fgrep flap-port-on-hold "(on hold)" %XL%\REP.TXT
rem Past the back-off (60 s by default, from an engagement that a slow guest may reach late): the port is tried again, the guard engages again.
ping -n 106 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE3.TXT 2>&1
call :send flap-tree-3 %XL%\TREE3.TXT
if exist %XC%:\RTREE.EXE start "" /wait %XC%:\RTREE.EXE /report %XL%\REP.TXT
if exist %XC%:\RTREE.EXE call :send report-flap-2 %XL%\REP.TXT
call :fbackoff %XL%\REP.TXT
echo R WANT flapstop>COM1
ping -n 11 127.0.0.1 >NUL 2>&1
call :state flapstop
rem The control: a real replug on the port that was held, and a keyboard.
echo R WANT plug mouse>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo R WANT move mouse>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" show "USB\VID_" >%XL%\SHOW.TXT 2>&1
call :send flap-replug-usb %XL%\SHOW.TXT
call :fgrep flap-replug-enumerated "VID_0627&PID_0001" %XL%\SHOW.TXT
echo R WANT plug kbd>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :kbd flap-kbd
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send flap-tree-end %XL%\TREE.TXT
if exist %XC%:\RTREE.EXE start "" /wait %XC%:\RTREE.EXE /report %XL%\REP.TXT
if exist %XC%:\RTREE.EXE call :send report-flap-end %XL%\REP.TXT
echo R END flap>COM1
goto off

rem :fgrep check text file - R CHECK PASS when the text is in the file.
:fgrep
find "%~2" %3 >NUL 2>&1
if errorlevel 1 (
    >COM1 echo R CHECK %1 FAIL "%~2" not in %~nx3
) else (
    >COM1 echo R CHECK %1 PASS
)
goto :eof

rem :fbackoff report - the back-off ended: a release note is in the report, or the
rem guard engaged again (its note is listed twice per engagement in the report; a
rem port that is empty at the very moment the back-off ends is released with no
rem note, and the loop then engages it again).
:fbackoff
set "XN=0"
for /f "tokens=3" %%n in ('find /c "usb2.flap.guard" %1') do set "XN=%%n"
find "usb2.flap.release" %1 >NUL 2>&1
if not errorlevel 1 goto fbo-ok
if %XN% GEQ 4 goto fbo-ok
>COM1 echo R CHECK flap-backoff-ended FAIL guard notes %XN%, no release note
goto :eof
:fbo-ok
>COM1 echo R CHECK flap-backoff-ended PASS guard notes %XN%
goto :eof

:renesas
rem Let the ready controller's worker drain its startup ring.
ping -n 11 127.0.0.1 >NUL 2>&1
echo R END renesas>COM1
goto off

rem ---------------------------------------------------------------- parts
rem :state name - the controller, its root hub, the service and the file.
:state
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-%1 %XL%\SHOW.TXT
"%XT%" show "USB\RDCUXHCI_ROOT_HUB" >%XL%\SHOW.TXT 2>&1
>COM1 echo R EXIT roothub-%1 %ERRORLEVEL%
call :send roothub-%1 %XL%\SHOW.TXT
"%XT%" show "USB\ROOT_HUB" >%XL%\SHOW.TXT 2>&1
call :send msroothub-%1 %XL%\SHOW.TXT
"%XT%" svc rdcuxhci >%XL%\SVC.TXT 2>&1
call :send svc-%1 %XL%\SVC.TXT
%XI% ver %SystemRoot%\system32\drivers\rdcuxhci.sys >%XL%\FILE.TXT 2>&1
call :send file-%1 %XL%\FILE.TXT
rem The x86 helper, which the 32-bit INF installs on 2000 and later.
"%XT%" svc rdcuhlpr >%XL%\SVC.TXT 2>&1
call :send svc-hlpr-%1 %XL%\SVC.TXT
%XI% ver %SystemRoot%\system32\drivers\rdcuhlpr.sys >%XL%\FILE.TXT 2>&1
call :send file-hlpr-%1 %XL%\FILE.TXT
rem Windows' own xHCI driver (8 and later), which the controller had before.
"%XT%" svc usbxhci >%XL%\SVC.TXT 2>&1
call :send svc-usbxhci-%1 %XL%\SVC.TXT
goto :eof

:kbd
if exist %XL%\KBD.ON del %XL%\KBD.ON
>COM1 echo R WANT type %1 %XC%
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

rem :stick check seconds name - as E0LEG.CMD's: a drive with TESTDATA.BIN
rem looked for every 5 s, RAND.BIN copied to it under the name and compared
rem byte for byte, TESTDATA.BIN compared with the medium's copy.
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

rem :snap name - the state an uninstall is compared by (RDCUDEV snap), and
rem on Vista and later the driver store's packages as pnputil lists them.
:snap
"%XT%" snap >%XL%\SNAP.TXT 2>&1
call :send snap-%1 %XL%\SNAP.TXT
if not "%XNT%"=="6" goto :eof
pnputil -e >%XL%\PNPU.TXT 2>&1
call :send pnputil-%1 %XL%\PNPU.TXT
goto :eof

rem :deloem name - every OEM INF that names rdcuxhci deleted: on Vista and
rem later with pnputil -f -d, which also takes its package out of the driver
rem store; on 2000 and XP the INF and its PNF deleted.
:deloem
dir /b %SystemRoot%\inf\oem*.inf >%XL%\OEMS.TXT 2>&1
if exist %XL%\DELOEM.TXT del %XL%\DELOEM.TXT
for /f %%f in (%XL%\OEMS.TXT) do call :deloem1 %%f
call :send deloem-%1 %XL%\DELOEM.TXT
goto :eof
:deloem1
find /i "rdcuxhci" %SystemRoot%\inf\%1 >NUL 2>&1
if errorlevel 1 goto :eof
echo %1 names rdcuxhci>>%XL%\DELOEM.TXT
if "%XNT%"=="6" (
    pnputil -f -d %1 >>%XL%\DELOEM.TXT 2>&1
) else (
    "%XT%" delfile %SystemRoot%\inf\%1 >>%XL%\DELOEM.TXT 2>&1
    "%XT%" delfile %SystemRoot%\inf\%~n1.pnf >>%XL%\DELOEM.TXT 2>&1
)
goto :eof

:send
if not exist "%~2" (
    >COM1 echo R LOG-MISSING %1 %2
    goto :eof
)
>COM1 echo R LOG-BEGIN %1
type "%~2">COM1
echo.>COM1
>COM1 echo R LOG-END %1
goto :eof

:again
rem A start after the reading's end (again_rdcu.py): the state read once
rem more.
echo R PHASE again>COM1
call :state again
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-again %XL%\TREE.TXT
call :snap again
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
