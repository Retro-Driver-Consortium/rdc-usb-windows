@echo off
rem UPLEG9.BAT - the guest side of the upgrade reading on Windows 98 SE and
rem ME (tests/guests/installer/README.md, upg_9x.py; design record 0002,
rem section 6.9, items 1 and 2). Put on the medium as E0LEG.BAT and run by
rem tests/guests/guest/E0POLL.BAT at every Windows start, %1 the medium's
rem drive letter. One phase per start, chosen by the marker files in
rem C:\E0; each phase ends by switching the machine off and the host
rem starts it again cold. The guest only reports, on COM1. The medium's
rem NOSWITCH.TXT or REF.TXT says which reading; neither is the upgrade.
rem With X98TB.TXT xHCI98 is installed with /thunderbolt (its Thunderbolt
rem part and XHCIPFW.VXD; design record 0056, section 8).
rem
rem   phase 1  the system before; xHCI98's own install from the medium's
rem            X98 folder (INSTALL.BAT /console /yes /nopause)
rem   phase 2  xHCI98 serving the controller, a USB keyboard typed on and
rem            a stick written and compared (both plugged by the host
rem            before Windows loads the driver); then the script installer
rem            with /upgrade /yes and what stage 1 left (U9UP.BAT); with
rem            NOSWITCH.TXT the script installer with /yes alone (to stop,
rem            exit 5, before any change), the same reading, END; with
rem            REF.TXT xHCI98's own uninstall
rem   phase F  the starts after stage 1 (up to five): the same reading,
rem            the device tree, the finishing program's lines in
rem            C:\RDCUINST.LOG, the keyboard and the stick at the first
rem            and the last; END once the trigger's RunServices value is
rem            gone or after the fifth
rem   phase R  with REF.TXT: this package's install by the script
rem            installer (/yes), then at the next start the reading; END
set XC=%1
if exist C:\E0\P9.ON goto again
if exist C:\E0\R3.ON goto ref3
if exist C:\E0\R2.ON goto ref2
if exist C:\E0\F5.ON goto fin5
if exist C:\E0\F4.ON goto fin4
if exist C:\E0\F3.ON goto fin3
if exist C:\E0\F2.ON goto fin2
if exist C:\E0\F1.ON goto fin1
if exist C:\E0\P2.ON goto ph2

echo x>C:\E0\P2.ON
echo E0 PHASE 1 xhci98>COM1
ver>C:\E0\VER.TXT
call %XC%:\E0SEND.BAT ver C:\E0\VER.TXT
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\SETUP.REG Software\Microsoft\Windows\CurrentVersion\Setup SourcePath
call %XC%:\E0SEND.BAT setup-key C:\E0\SETUP.REG
call %XC%:\U9UP.BAT before
%XC%:
cd \X98
if exist %XC%:\X98TB.TXT goto ph1tb
call INSTALL.BAT /console /yes /nopause /log C:\E0\X98.LOG
goto ph1x
:ph1tb
echo E0 NOTE xhci98 install with /thunderbolt>COM1
call INSTALL.BAT /console /thunderbolt /yes /nopause /log C:\E0\X98.LOG
:ph1x
call %XC%:\E0EXIT.BAT install-xhci98
C:
cd \
call %XC%:\E0SEND.BAT log-install-xhci98 C:\E0\X98.LOG
call %XC%:\E0NAP.BAT xxx
call %XC%:\U9UP.BAT x98-installed
goto off

:ph2
rem COMMAND.COM opens a redirection's file before it tests an IF, so an
rem IF line with "echo x>file" makes the file whether or not the test
rem holds: each marker is made on a line of its own, chosen by a goto.
if exist %XC%:\REF.TXT goto ph2mr
echo x>C:\E0\F1.ON
goto ph2m
:ph2mr
echo x>C:\E0\R2.ON
:ph2m
echo E0 PHASE 2 upgrade>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\U9UP.BAT x98
call %XC%:\E0WKBD.BAT kbd-x98
call %XC%:\E0STICK.BAT stick-x98 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND1.BIN
if exist %XC%:\REF.TXT goto ph2ref
if exist C:\E0\RUN.LOG del C:\E0\RUN.LOG
if exist %XC%:\NOSWITCH.TXT goto ph2n
echo E0 RUN upgrade /upgrade /yes>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /upgrade /yes /nopause /notray /log C:\E0\RUN.LOG >C:\E0\RUN.TXT
call %XC%:\E0EXIT.BAT upgrade
goto ph2r
:ph2n
echo E0 RUN noswitch /yes>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /yes /nopause /notray /log C:\E0\RUN.LOG >C:\E0\RUN.TXT
call %XC%:\E0EXIT.BAT noswitch
:ph2r
call %XC%:\E0SEND.BAT out-run C:\E0\RUN.TXT
call %XC%:\E0SEND.BAT log-run C:\E0\RUN.LOG
call %XC%:\E0NAP.BAT xxx
call %XC%:\U9UP.BAT after-run
if exist %XC%:\NOSWITCH.TXT goto done
goto off
:ph2ref
echo E0 RUN uninstall-xhci98>COM1
%XC%:
cd \X98
call INSTALL.BAT /console /uninstall /yes /nopause
call %XC%:\E0EXIT.BAT uninstall-xhci98
C:
cd \
call %XC%:\U9UP.BAT x98-uninstalled
goto off

:ref2
echo x>C:\E0\R3.ON
echo E0 PHASE R ref-install>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\U9UP.BAT x98-gone
if exist C:\E0\RUN.LOG del C:\E0\RUN.LOG
echo E0 RUN ref-install /yes>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /yes /nopause /notray /log C:\E0\RUN.LOG >C:\E0\RUN.TXT
call %XC%:\E0EXIT.BAT ref-install
call %XC%:\E0SEND.BAT out-run C:\E0\RUN.TXT
call %XC%:\E0SEND.BAT log-run C:\E0\RUN.LOG
goto off
:ref3
echo E0 PHASE R ref-read>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\U9UP.BAT end
call %XC%:\E0WKBD.BAT kbd-end
call %XC%:\E0STICK.BAT stick-end xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND2.BIN
goto done

:fin1
echo x>C:\E0\F2.ON
set UFN=1
goto fin
:fin2
echo x>C:\E0\F3.ON
set UFN=2
goto fin
:fin3
echo x>C:\E0\F4.ON
set UFN=3
goto fin
:fin4
echo x>C:\E0\F5.ON
set UFN=4
goto fin
:fin5
echo x>C:\E0\P9.ON
set UFN=5
:fin
echo E0 PHASE F finish %UFN% >COM1
rem The finishing program's check settles within 60 s of its start.
call %XC%:\E0NAP.BAT xxxxxxxxxxxx
call %XC%:\U9UP.BAT fin%UFN%
call %XC%:\E0SEND.BAT finlog-%UFN% C:\RDCUINST.LOG
if "%UFN%"=="1" call %XC%:\E0WKBD.BAT kbd-fin1
if "%UFN%"=="1" call %XC%:\E0STICK.BAT stick-fin1 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND2.BIN
if exist C:\E0\TRIG.ON goto fin8
echo E0 NOTE the trigger is gone after finish start %UFN% >COM1
goto fin9
:fin8
if not "%UFN%"=="5" goto off
:fin9
call %XC%:\E0WKBD.BAT kbd-last
call %XC%:\E0STICK.BAT stick-last xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND3.BIN
goto done

:done
echo x>C:\E0\P9.ON
echo E0 END>COM1
goto off
:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
