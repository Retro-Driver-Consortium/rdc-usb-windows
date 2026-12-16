@echo off
rem XLEG.CMD - the guest side of an install reading of the installer on
rem Windows 2000 to 10 (tests/guests/installer/README.md). Copied onto the
rem medium as RLEG.CMD and run there by tests/guests/rdcu-nt's poller at
rem every logon, %1 the medium's drive letter. One phase per Windows start,
rem chosen by the marker files in C:\RDCU. The guest only reports: what it
rem ran and what it saw goes to COM1.
rem
rem   phase 1  the system before; RDCUINST.EXE /yes from the medium's
rem            package (the install); where the medium holds XHCI.TXT, the
rem            state after that run and a second run with /xhci; switched
rem            off
rem   phase 2  the controller, root hub and services after a cold start; a
rem            USB keyboard typed on; a stick: a file written and compared;
rem            RDCUINST.EXE /yes again (the update); the keyboard and the
rem            stick again; a restart
rem   phase 3  the state after the restart; the keyboard and the stick
rem            again; the stick unplugged; RDCUINST.EXE /uninstall /yes;
rem            the state; a restart
rem   phase 4  what the uninstall left, after the restart; END
rem
rem Where the medium holds SHORT.TXT the reading is the install and the
rem uninstall alone: phase 2 reads the state after the cold start and goes
rem straight to the uninstall and its restart (no keyboard, no stick, no
rem update, no restart between), and phase 4 follows.
rem
rem Where the medium holds TWO.TXT the machine has two xHCI controllers of
rem one model, at 00:0a.0 and 00:0b.0: before the install the second is
rem left with no driver (RDCUDEV nodriver, end=58: the instance id ends
rem with the PCI address) and RDCUINST.EXE /list is run without a switch
rem and with /xhci.
rem
rem Where the medium holds OTHER.TXT the reading is another one (phase 1
rem alone), /list at each step and nothing installed by the installer: the
rem xHCI controller with no driver; the same disabled as Device Manager
rem disables it, and with /xhci; enabled again and bound to a service
rem that takes no device (guest\OTHERHC.INF: bound and not working), and
rem with /xhci; that one disabled, and with /xhci and with /takeover.
rem
rem Where the medium holds TAKE.TXT the reading is the takeover's give-back
rem (design record 0002, section 8.10): the controller bound to the
rem service that takes no device (guest\OTHERHC.INF, not working), the
rem install with /xhci /takeover, a restart, the uninstall, a restart;
rem the takeover's record (HKLM\Software\RdcUsb\Takeover) read at each.
rem
rem Where the medium holds MIXED.TXT the machine has two xHCI controllers
rem (as TWO.TXT) and the reading is the box's default with this project's
rem driver on one and Windows' own on the other (section 8.10): the install
rem with /xhci (both controllers), the one at 00:0a.0 given Windows' own
rem usbxhci.inf back (RDCUDEV havedisk, end=50), a restart, then /list
rem without a switch and with /xhci.
rem
rem Where the medium holds CONTROL.TXT nothing is installed: three starts
rem of the machine as it is, two restarts between them, and the System
rem log's unclean-shutdown and bug-check events read in the second and
rem third (the control of docs/testing/installer-decisions-68-76.md,
rem note 7).
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XI=cscript //nologo %XC%:\RINFO.VBS"
set "XHC=PCI\VEN_1B36&DEV_000D"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XP=%XC%:\PKG\tools\rdcuinst\RDCUIN64.EXE"
set "XF=nt-x86"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XF=nt-x64"
set "XNT=6"
ver | find " 5." >NUL
if not errorlevel 1 set "XNT=5"
set "XSL=%SystemRoot%\inf\setupapi.dev.log"
if "%XNT%"=="5" set "XSL=%SystemRoot%\setupapi.log"
set XW=61
ver | find "Version 10." >NUL 2>&1
if not errorlevel 1 set XW=241
if exist %XC%:\PSW.TXT goto psw
if exist %XL%\P5.ON goto again
if exist %XL%\P4.ON goto ph4
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2
if exist %XC%:\OTHER.TXT goto other
if exist %XL%\T3.ON goto take3
if exist %XL%\T2.ON goto take2
if exist %XC%:\TAKE.TXT goto take
if exist %XL%\M2.ON goto mixed2
if exist %XC%:\MIXED.TXT goto mixed
if exist %XL%\C3.ON goto ctl3
if exist %XL%\C2.ON goto ctl2
if exist %XC%:\CONTROL.TXT goto ctl

rem ---------------------------------------------------------------- phase 1
echo x>%XL%\P2.ON
echo R PHASE 1 install>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state before
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-before %XL%\TREE.TXT
call :snap before
if not exist %XC%:\TWO.TXT goto ph1a
"%XT%" nodriver "%XHC%" end=58 >%XL%\ND.TXT 2>&1
>COM1 echo R EXIT nodriver %ERRORLEVEL%
call :send nodriver %XL%\ND.TXT
ping -n 46 127.0.0.1 >NUL 2>&1
call :state nodriver
call :list two-default
call :list two-xhci /xhci
:ph1a
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
set "UASOPT="
if exist %XC%:\UASCOPY.VBS set "UASOPT=/uas"
call :inst install /notray %UASOPT%
if not exist %XC%:\XHCI.TXT goto inst1d
ping -n 31 127.0.0.1 >NUL 2>&1
call :state default
call :inst install-xhci /notray /xhci
:inst1d
ping -n 61 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-install %XL%\SETUPAPI.TXT
call :state install
call :files install
if exist %XC%:\MOVE.TXT goto move
goto off

rem ---------------------------------------------- the class drivers' folder
rem A move in a run without the USB drivers, an update over a changed copy, a
rem move with the USB drivers, and (6.0 and later) CLASS as a junction.
:move
call :ls installed
call :inst move-tools /notray /noxhci /to C:\RDC2
call :ls move-tools
echo ;changed>>C:\RDC2\CLASS\rdcucdc.inf
call :ls changed
call :inst update /notray
call :ls update
fc /b C:\RDC2\CLASS\rdcucdc.inf %XC%:\PKG\%XF%\rdcucdc.inf >NUL 2>&1
>COM1 echo R EXIT update-compare %ERRORLEVEL%
call :inst move-usb /notray /to C:\RDC3
call :ls move-usb
rem A copy that fails during a move: a folder in the way of its .TMP file;
rem then the same move with it gone.
md C:\RDC4\CLASS\rdcucdc.TMP
call :inst move-fail /notray /noxhci /to C:\RDC4
call :ls move-fail
rd C:\RDC4\CLASS\rdcucdc.TMP
call :inst move-again /notray /noxhci /to C:\RDC4
call :ls move-again
if "%XNT%"=="5" goto off
ren C:\RDC4\CLASS CLS2
md C:\RJ
copy C:\RDC4\CLS2\rdcucdc.inf C:\RJ >NUL
cmd /c mklink /J C:\RDC4\CLASS C:\RJ >%XL%\MJ.TXT 2>&1
call :send junction %XL%\MJ.TXT
echo ;changed>>C:\RJ\rdcucdc.inf
copy C:\RJ\rdcucdc.inf C:\RJWAS.INF >NUL
call :inst junction /notray
fc /b C:\RJ\rdcucdc.inf C:\RJWAS.INF >NUL 2>&1
>COM1 echo R EXIT junction-compare %ERRORLEVEL%
call :ls junction
goto off

rem :ls name - the install folders the move readings use.
:ls
dir /a /s C:\RDCUSB C:\RDC2 C:\RDC3 C:\RDC4 C:\RJ >%XL%\LS.TXT 2>&1
call :send ls-%1 %XL%\LS.TXT
goto :eof

rem ---------------------------------------------------------------- phase 2
:ph2
if exist %XC%:\SHORT.TXT goto ph2s
echo x>%XL%\P3.ON
echo R PHASE 2 read-update>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :state boot
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-boot %XL%\TREE.TXT
echo R WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd kbd
echo R WANT plug stick>COM1
call :stick stick1 300 RAND1.BIN
if exist %XC%:\UASCOPY.VBS echo R WANT install-uas>COM1
if exist %XC%:\UASCOPY.VBS cscript //nologo %XC%:\UASCOPY.VBS %XC%: R RDATA %XF% >COM1
"%XT%" show "USB\VID_" >%XL%\SHOW.TXT 2>&1
call :send usb-read %XL%\SHOW.TXT
"%XT%" show "USBSTOR\DISK" >%XL%\SHOW.TXT 2>&1
call :send usbstor-read %XL%\SHOW.TXT
call :inst update /notray
ping -n 61 127.0.0.1 >NUL 2>&1
call :state updated
call :kbd kbd-updated
call :stick stick2 120 RAND2.BIN
if not defined XS goto ph2r
"%XT%" flush %XS% >%XL%\FLUSH.TXT 2>&1
ping -n 21 127.0.0.1 >NUL 2>&1
:ph2r
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 2, short
rem The state after the cold start, then the uninstall and its restart.
:ph2s
echo x>%XL%\P3.ON
echo x>%XL%\P4.ON
echo R PHASE 2 read-uninstall>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :state boot
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-boot %XL%\TREE.TXT
call :snap boot
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
call :inst uninstall /uninstall
echo R WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-uninstall %XL%\SETUPAPI.TXT
call :state uninstalled
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-uninstalled %XL%\TREE.TXT
call :files uninstalled
if exist %XC%:\MOVE.TXT call :ls uninstalled
if exist C:\RJWAS.INF fc /b C:\RJ\rdcucdc.inf C:\RJWAS.INF >NUL 2>&1
if exist C:\RJWAS.INF >COM1 echo R EXIT uninstall-compare %ERRORLEVEL%
call :snap uninstalled
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\P4.ON
echo R PHASE 3 restart-uninstall>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :state restart
echo R WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd kbd-restart
echo R WANT plug stick>COM1
call :stick stick3 300 RAND3.BIN
if not defined XS goto unplug
"%XT%" flush %XS% >%XL%\FLUSH.TXT 2>&1
>COM1 echo R EXIT flush-stick3 %ERRORLEVEL%
ping -n 21 127.0.0.1 >NUL 2>&1
:unplug
echo R WANT unplug stick>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
echo R WANT unplug kbd>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
call :inst uninstall /uninstall
echo R WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-uninstall %XL%\SETUPAPI.TXT
call :state uninstalled
call :files uninstalled
if exist %XC%:\MOVE.TXT call :ls uninstalled
if exist C:\RJWAS.INF fc /b C:\RJ\rdcucdc.inf C:\RJWAS.INF >NUL 2>&1
if exist C:\RJWAS.INF >COM1 echo R EXIT uninstall-compare %ERRORLEVEL%
call :snap uninstalled
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 4
:ph4
echo x>%XL%\P5.ON
echo R PHASE 4 after-uninstall-restart>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state afterrestart
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-afterrestart %XL%\TREE.TXT
call :files afterrestart
call :snap afterrestart
echo R END>COM1
goto off

rem ---------------------------------------------------------------- other
rem The xHCI controller run by another driver that does not work, then
rem disabled: what the installer's reading says of each (/list alone).
:other
echo x>%XL%\P5.ON
echo R PHASE 1 other>COM1
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :list unserved
"%XT%" disable "%XHC%" >%XL%\OTH.TXT 2>&1
>COM1 echo R EXIT nodrv-disable %ERRORLEVEL%
call :send nodrv-disable %XL%\OTH.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-nodrv-disabled %XL%\SHOW.TXT
call :list nodrv-disabled
call :list nodrv-disabled-xhci /xhci
"%XT%" enable "%XHC%" >%XL%\OTH.TXT 2>&1
>COM1 echo R EXIT nodrv-enable %ERRORLEVEL%
call :send nodrv-enable %XL%\OTH.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" update %XC%:\OTHERHC.INF "%XHC%" >%XL%\OTH.TXT 2>&1
>COM1 echo R EXIT other-update %ERRORLEVEL%
call :send other-update %XL%\OTH.TXT
ping -n 46 127.0.0.1 >NUL 2>&1
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-other %XL%\SHOW.TXT
call :list notworking
call :list notworking-xhci /xhci
"%XT%" disable "%XHC%" >%XL%\OTH.TXT 2>&1
>COM1 echo R EXIT other-disable %ERRORLEVEL%
call :send other-disable %XL%\OTH.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-disabled %XL%\SHOW.TXT
call :list disabled
call :list disabled-xhci /xhci
call :list disabled-takeover /takeover
echo R END>COM1
goto off

rem ---------------------------------------------------------------- take
:take
echo x>%XL%\T2.ON
echo R PHASE 1 take>COM1
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
if exist %XC%:\NATIVE.TXT goto native-take
"%XT%" update %XC%:\OTHERHC.INF "%XHC%" >%XL%\OTH.TXT 2>&1
>COM1 echo R EXIT other-update %ERRORLEVEL%
call :send other-update %XL%\OTH.TXT
ping -n 46 127.0.0.1 >NUL 2>&1
call :state other
if not exist %XC%:\MISSING.TXT goto take-other-list
call :old-inf
if not errorlevel 1 goto take-other-list
>COM1 echo R CHECK missing-source FAIL alternate OEM INF could not be identified
goto take-end
:take-other-list
call :rec other
call :list take-other /xhci /takeover
call :inst take /notray /xhci /takeover
goto take-read
:native-take
call :state native-before
if exist %XC%:\NATUI.TXT (
    call :manual install
    goto take-read
)
call :inst take /notray /xhci
:take-read
ping -n 61 127.0.0.1 >NUL 2>&1
call :state take
call :rec take
echo R RESTART>COM1
goto restart
:take2
del %XL%\T2.ON
echo x>%XL%\T3.ON
echo R PHASE 2 take-uninstall>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :state take-boot
call :rec take-boot
if not exist %XC%:\MISSING.TXT goto take-do-uninstall
call :drop-old-inf
if not errorlevel 1 goto take-do-uninstall
>COM1 echo R CHECK missing-source FAIL the prior package was not removed
goto take-end
:take-do-uninstall
if exist %XC%:\NATUI.TXT (
    call :manual rollback
) else (
    call :inst take-uninstall /uninstall
)
ping -n 31 127.0.0.1 >NUL 2>&1
call :state take-uninstalled
call :rec take-uninstalled
echo R RESTART>COM1
goto restart
:take3
echo x>%XL%\P5.ON
del %XL%\T3.ON
echo R PHASE 3 take-afterrestart>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state take-afterrestart
call :rec take-afterrestart
if not exist %XC%:\NATIVE.TXT goto take-end
echo R WANT plug stick>COM1
call :stick restored 300 RAND1.BIN
ping -n 21 127.0.0.1 >NUL 2>&1
:take-end
echo R END>COM1
goto off

rem In the missing-source leg the fallback package is a disposable, unique
rem stand-in. Get its published INF only from the controller bound to it.
:old-inf
"%XT%" snap >%XL%\OLD.TXT 2>&1
call :send missing-original %XL%\OLD.TXT
set "XINF="
for /f "delims=" %%i in ('findstr /i /c:"VEN_1B36&DEV_000D" %XL%\OLD.TXT ^| findstr /i /c:"service rdtother"') do call :read-old-inf "%%i"
echo(%XINF%| findstr /i /r /x "oem[0-9][0-9]*[.]inf" >NUL
if errorlevel 1 exit /b 1
if not exist "%SystemRoot%\inf\%XINF%" exit /b 1
echo %XINF%>%XL%\SOURCE.TXT
exit /b 0

:read-old-inf
set "XFIELD=%~1"
set "XFIELD=%XFIELD:*| inf =%"
if "%XFIELD%"=="%~1" exit /b 0
for /f "tokens=1" %%i in ("%XFIELD%") do set "XINF=%%i"
exit /b 0

:drop-old-inf
"%XT%" show "%XHC%" | findstr /i /c:"service = rdcuxhci" >NUL
if errorlevel 1 exit /b 1
if not exist %XL%\SOURCE.TXT exit /b 1
set /p XINF=<%XL%\SOURCE.TXT
echo(%XINF%| findstr /i /r /x "oem[0-9][0-9]*[.]inf" >NUL
if errorlevel 1 exit /b 1
if not exist "%SystemRoot%\inf\%XINF%" exit /b 1
pnputil /delete-driver "%XINF%" >%XL%\DROP.TXT 2>&1
set "XDE=%ERRORLEVEL%"
call :send missing-package-delete %XL%\DROP.TXT
if not "%XDE%"=="0" exit /b 1
if exist "%SystemRoot%\inf\%XINF%" exit /b 1
>COM1 echo R NOTE removed restore source %XINF%
exit /b 0

:manual
powershell -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File %XC%:\DEVUI.PS1 %1 "%XHC%" "%XC%:\PKG\nt-x64\rdcuxhci.inf" >%XL%\MANUAL.TXT 2>&1
>COM1 echo R EXIT manual-%1 %ERRORLEVEL%
call :send manual-%1 %XL%\MANUAL.TXT
goto :eof

rem ---------------------------------------------------------------- mixed
:mixed
echo x>%XL%\M2.ON
echo R PHASE 1 mixed>COM1
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state before
call :inst mixed-install /notray /xhci
ping -n 61 127.0.0.1 >NUL 2>&1
"%XT%" havedisk %SystemRoot%\inf\usbxhci.inf "%XHC%" end=50 >%XL%\OTH.TXT 2>&1
>COM1 echo R EXIT mixed-havedisk %ERRORLEVEL%
call :send mixed-havedisk %XL%\OTH.TXT
ping -n 61 127.0.0.1 >NUL 2>&1
call :state mixed-back
echo R RESTART>COM1
goto restart
:mixed2
echo x>%XL%\P5.ON
del %XL%\M2.ON
echo R PHASE 2 mixed-default>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state mixed-boot
call :list mixed-default
call :list mixed-xhci /xhci
echo R END>COM1
goto off

rem ---------------------------------------------------------------- control
:ctl
echo x>%XL%\C2.ON
echo R PHASE 1 control>COM1
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state control-1
call :events control-1
echo R RESTART>COM1
goto restart
:ctl2
del %XL%\C2.ON
echo x>%XL%\C3.ON
echo R PHASE 2 control>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state control-2
call :events control-2
echo R RESTART>COM1
goto restart
:ctl3
echo x>%XL%\P5.ON
del %XL%\C3.ON
echo R PHASE 3 control>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state control-3
call :events control-3
echo R END>COM1
goto off

rem ---------------------------------------------------------------- parts
rem :inst name switches - RDCUINST.EXE /yes /nopause with the switches;
rem its exit code, what it printed and its log.
:inst
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
>COM1 echo R RUN %1 %2 %3 %4
"%XP%" /yes /nopause %2 %3 %4 %5 /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT %1 %ERRORLEVEL%
call :send out-%1 %XL%\RUN.TXT
call :send log-%1 %XL%\RUN.LOG
goto :eof

rem :list name switches - RDCUINST.EXE /list.
:list
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
"%XP%" /list /nopause %2 %3 /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT list-%1 %ERRORLEVEL%
call :send out-list-%1 %XL%\RUN.TXT
call :send log-list-%1 %XL%\RUN.LOG
goto :eof

rem :state name - the controller, its root hub, the services and the files.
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
%XI% ver %SystemRoot%\system32\drivers\rdcuhlpr.sys >%XL%\FILE.TXT 2>&1
call :send file-hlpr-%1 %XL%\FILE.TXT
"%XT%" svc usbxhci >%XL%\SVC.TXT 2>&1
call :send svc-usbxhci-%1 %XL%\SVC.TXT
goto :eof

rem :events name - the System log's events 41, 1074, 6008 and 1001
rem (Vista and later).
:events
if not "%XNT%"=="6" goto :eof
wevtutil qe System /q:"*[System[(EventID=41 or EventID=1074 or EventID=6008 or EventID=1001)]]" /f:text /c:12 /rd:true >%XL%\EVT.TXT 2>&1
call :send events-%1 %XL%\EVT.TXT
goto :eof

rem :rec name - the takeover's record (design record 0002, section 8.10).
:rec
reg query HKLM\Software\RdcUsb\Takeover >%XL%\REC.TXT 2>&1
call :send rec-%1 %XL%\REC.TXT
goto :eof

rem :files name - what the installer puts outside the driver's own files:
rem its install folder, the folder of its local copies, its uninstall
rem entry and its record.
:files
if exist %XL%\FILES.TXT del %XL%\FILES.TXT
echo --- C:\RDCUSB>>%XL%\FILES.TXT
dir /s /b C:\RDCUSB >>%XL%\FILES.TXT 2>&1
echo --- %SystemRoot%\RDCUSB>>%XL%\FILES.TXT
dir /s /b %SystemRoot%\RDCUSB >>%XL%\FILES.TXT 2>&1
echo --- oem infs>>%XL%\FILES.TXT
dir /b %SystemRoot%\inf\oem*.inf >>%XL%\FILES.TXT 2>&1
echo --- drivers>>%XL%\FILES.TXT
dir /b %SystemRoot%\system32\drivers\rdcu*.* >>%XL%\FILES.TXT 2>&1
dir %SystemRoot%\system32\drivers\usbd.sys >>%XL%\FILES.TXT 2>&1
call :send files-%1 %XL%\FILES.TXT
goto :eof

:kbd
if exist %XL%\KBD.ON del %XL%\KBD.ON
echo R WANT type %1 %XC%>COM1
set /a XW2=0
:kbd1
if exist %XL%\KBD.ON goto kbd2
if %XW2% GEQ 240 goto kbd3
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW2+=5
goto kbd1
:kbd2
set /p XK=<%XL%\KBD.ON
>COM1 echo R CHECK %1 PASS token %XK% after %XW2% s
goto :eof
:kbd3
>COM1 echo R CHECK %1 FAIL no line typed in 240 s
goto :eof

rem :stick check seconds name - as tests/guests/rdcu-nt's RLEG.CMD.
:stick
set "XS="
set /a XW2=0
:st1
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if defined XS goto st2
if %XW2% GEQ %2 goto st9
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW2+=5
goto st1
:st2
>COM1 echo R NOTE %1 drive %XS%: after %XW2% s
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
goto end

:psw
set "PSWMODE="
set /p PSWMODE=<%XC%:\PSW.TXT
set "PSWKEY=HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb"
if exist %XL%\PSWDONE.ON goto again
if exist %XL%\PSWFIN.ON goto psw-final
if exist %XL%\PSWGUARD.ON goto psw-guard
if exist %XL%\PSWBOOT.ON goto psw-update

echo R PHASE 1 psw-install>COM1
echo R WANT quiet>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
if /i "%PSWMODE%"=="update" reg add "%PSWKEY%" /v RdcUsbIntelPortSwitch /t REG_DWORD /d 0 /f >NUL 2>&1
rem Keep the driver's ring on for the post-restart routing witness.
reg add "%PSWKEY%" /v RdcUsbLogVerbosity /t REG_DWORD /d 2 /f >NUL 2>&1
call :psw-value before
echo R WANT psw before>COM1
ping -n 6 127.0.0.1 >NUL 2>&1
call :inst psw-install /notray
call :psw-value installed
if /i "%PSWMODE%"=="fresh" (echo x>%XL%\PSWGUARD.ON) else (echo x>%XL%\PSWBOOT.ON)
goto psw-restart

:psw-guard
echo R PHASE 2 psw-guard>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :psw-value guard
call :psw-report psw-guard-driver
echo R WANT psw guard>COM1
ping -n 6 127.0.0.1 >NUL 2>&1
echo x>%XL%\PSWFIN.ON
goto psw-restart

:psw-update
echo R PHASE 2 psw-update>COM1
call :psw-value before-update
echo R WANT psw before-update>COM1
ping -n 6 127.0.0.1 >NUL 2>&1
call :inst psw-update /notray
call :psw-value updated
echo x>%XL%\PSWFIN.ON
goto psw-restart

:psw-final
echo R PHASE 3 psw-final>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :psw-value final
if /i "%PSWMODE%"=="fresh" (
    call :stick psw-stick 300 RAND1.BIN
    if defined XS call :psw-flush
    call :psw-report psw-driver
)
echo R WANT psw final>COM1
ping -n 6 127.0.0.1 >NUL 2>&1
echo x>%XL%\PSWDONE.ON
echo R END psw>COM1
goto off

:psw-report
del /q %XL%\PSWREP.TXT >NUL 2>&1
"%XC%:\PKG\tools\rdcutree\RDCUTR32.EXE" /report %XL%\PSWREP.TXT
call :send %1 %XL%\PSWREP.TXT
goto :eof

:psw-flush
"%XT%" flush %XS% >NUL 2>&1
goto :eof

:psw-value
reg query "%PSWKEY%" /v RdcUsbIntelPortSwitch >%XL%\PSWREG.TXT 2>&1
call :send psw-%1 %XL%\PSWREG.TXT
goto :eof

:psw-restart
echo R RESTART>COM1
goto restart

:end
