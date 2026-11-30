@echo off
rem The native regression phases, called by E0POLL.BAT from the IDE medium.
set XC=%1
if exist C:\E0\RGTEST.ON goto test
if exist C:\E0\RGINST.ON goto installed

echo x>C:\E0\RGINST.ON
echo E0 PHASE 1 install>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /notray /log C:\E0\INSTALL.LOG >C:\E0\INSTALL.TXT
call %XC%:\E0EXIT.BAT install
call %XC%:\E0SEND.BAT install C:\E0\INSTALL.LOG
echo E0 NEXT installed>COM1
goto off

:installed
echo E0 PHASE 2 installed>COM1
if exist %XC%:\FAULT.TXT goto swap
goto test

:swap
rem The release installer binds the controller. WININIT replaces the driver
rem on the overlay at the next boot, after Setup's pending renames have run.
if exist %windir%\WININIT.INI goto failed
if not exist %windir%\SYSTEM32\DRIVERS\RDCUXHCI.SYS goto failed
copy /b %XC%:\XHQ.SYS C:\E0\XHQ.SYS >NUL
if not exist C:\E0\XHQ.SYS goto failed
echo [Rename]>%windir%\WININIT.INI
echo %windir%\SYSTEM32\DRIVERS\RDCUXHCI.SYS=C:\E0\XHQ.SYS>>%windir%\WININIT.INI
echo x>C:\E0\RGTEST.ON
echo E0 NEXT fault>COM1
goto off

:test
set XI=%XC%:\PKG\98-ME\RDCUXHCI.SYS
if exist %XC%:\FAULT.TXT set XI=%XC%:\XHQ.SYS
fc /b %XI% %windir%\SYSTEM32\DRIVERS\RDCUXHCI.SYS >C:\E0\IMG.TXT
find "no differences" C:\E0\IMG.TXT >NUL
if errorlevel 1 goto failed
echo E0 CHECK image PASS>COM1
if exist %XC%:\FAULT.TXT goto fault

echo E0 WANT plug tablet>COM1
call %XC%:\E0NAP.BAT xxxxx
start %XC%:\RDCUHIT.EXE
echo E0 WANT absolute tablet>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
goto done

:fault
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT before xxxxxxxxxxxx BEFORE.BIN
echo E0 NOTE fire-inj05>COM1
start /w regedit.exe /s %XC%:\FIRE.REG
call %XC%:\E0NAP.BAT xxxxxx
start /w regedit.exe /s %XC%:\OFF.REG
echo E0 NOTE post-fault-compare>COM1
call %XC%:\E0STICK.BAT after xxxxxxxxxxxx AFTER.BIN
call %XC%:\E0NAP.BAT xxx
goto done

:failed
echo E0 CHECK image FAIL>COM1
:done
echo E0 END>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
