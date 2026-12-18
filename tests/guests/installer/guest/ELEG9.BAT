@echo off
rem ELEG9.BAT - installer EHCI box; E0LEG.BAT for the matrix poller.
rem %1 is the medium letter; helpers use the inherited XC.
set XC=%1
set XP=%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE
set XHC=PCI\VEN_8086&DEV_293A
if exist %XC%:\EALONE.TXT set XHC=PCI\VEN_8086&DEV_24CD
if exist C:\E0\P9.ON goto again
if exist C:\E0\P3.ON goto ph3
if exist C:\E0\P2.ON goto ph2
if exist %XC%:\EREFUSE.TXT goto refstart
echo E0 NOTE ehci-preflight>COM1
call %XC%:\E0NAP.BAT xxxxxx
if exist C:\E0\EWAIT.ON goto install
if exist %XC%:\EWAIT.TXT goto enumwait
%XC%:\E0CM.EXE find %XHC%>NUL
if errorlevel 1 goto enumwait
goto install
:enumwait
rem ME can finish enumerating the EHCI only on the next cold start.
echo x>C:\E0\EWAIT.ON
echo E0 NOTE restarting before the EHCI binding reading>COM1
goto off
:install
echo E0 PHASE 1 ehci-install>COM1
goto before
:refstart
echo E0 PHASE 1 ehci-install>COM1
call %XC%:\E0NAP.BAT xxxxxx
:before
call %XC%:\E9ST.BAT before
call %XC%:\T9RUN.BAT %XP% list /list
if exist %XC%:\EREFUSE.TXT goto refuse
if exist %XC%:\UAS9.ON goto installuas
call %XC%:\T9RUN.BAT %XP% install /ehci /yes
goto installed
:installuas
call %XC%:\T9RUN.BAT %XP% install /ehci /xhci /uas /yes
:installed
echo x>C:\E0\P2.ON
goto off
:refuse
call %XC%:\T9RUN.BAT %XP% refuse /ehci /yes
call %XC%:\E9ST.BAT refused
echo x>C:\E0\P9.ON
echo E0 END>COM1
goto off
:ph2
echo E0 PHASE 2 ehci-devices>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E9ST.BAT boot
if exist %XC%:\EALONE.TXT goto stick
echo E0 WANT plug kbd>COM1
echo E0 WANT plug mouse>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\E0WKBD.BAT kbd
:stick
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT stick-hs xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND1.BIN
call %XC%:\E9ST.BAT devices
if exist %XC%:\E9SLP.BAT goto sleep
call %XC%:\E0NAP.BAT xxx
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xxx
call %XC%:\E9ST.BAT unplugged
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT stick-replug xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND2.BIN
call %XC%:\E9ST.BAT replugged
%XC%:\E0CM.EXE disable %XHC%>C:\E0\STEP.TXT
call %XC%:\E0EXIT.BAT disable
call %XC%:\E0SEND.BAT out-disable C:\E0\STEP.TXT
call %XC%:\E0NAP.BAT xxx
call %XC%:\E9ST.BAT disabled
if not exist %XC%:\EALONE.TXT goto enable
echo E0 WANT ehci-port before-enable>COM1
call %XC%:\E0NAP.BAT xxx
:enable
if exist %XC%:\EALONE.TXT echo E0 NOTE enabling-ehci>COM1
%XC%:\E0CM.EXE enable %XHC%>C:\E0\STEP.TXT
call %XC%:\E0EXIT.BAT enable
call %XC%:\E0SEND.BAT out-enable C:\E0\STEP.TXT
if exist %XC%:\EALONE.TXT call %XC%:\E0NAP.BAT xxx
if exist %XC%:\EALONE.TXT echo E0 WANT ehci-port after-enable>COM1
call %XC%:\E0STICK.BAT stick-enabled xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND3.BIN
call %XC%:\E9ST.BAT enabled
call %XC%:\T9RUN.BAT %XP% noehci /noehci /yes
call %XC%:\E9ST.BAT unticked
echo E0 NOTE waiting for PnP dialogs before uninstall>COM1
call %XC%:\E0NAP.BAT xxx
call %XC%:\T9RUN.BAT %XP% uninstall /uninstall /yes
if "%XRC%"=="0" goto uninstalled
if "%XRC%"=="3" goto uninstalled
echo E0 NOTE uninstall blocked, exit %XRC% >COM1
call %XC%:\E9ST.BAT uninstall-blocked
goto done
:uninstalled
echo x>C:\E0\P3.ON
goto off
:ph3
echo E0 PHASE 3 ehci-afterrestart>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E9ST.BAT final
:done
echo x>C:\E0\P9.ON
echo E0 END>COM1
goto off
:sleep
call %XC%:\E9SLP.BAT
echo x>C:\E0\P9.ON
echo E0 END standby>COM1
goto off
:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
