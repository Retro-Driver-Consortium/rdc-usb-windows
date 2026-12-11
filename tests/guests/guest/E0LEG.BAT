@echo off
rem E0LEG.BAT - the guest side of a reading on Windows 98 SE and ME, run by
rem E0POLL.BAT from the reading's medium, %1 the medium's drive letter
rem (tests/guests/README.md). One phase per Windows start, chosen by the
rem marker files in C:\E0; each phase ends by switching the machine off and
rem the host starts it again cold. The guest only reports, on COM1.
rem The phase structure and the COM1 lines follow xHCI98's
rem scripts/vm-matrix/leg/LEG9X.BAT.
rem
rem   phase 1  the package installed: INSTALL /console /yes /nopause
rem   phase 2  the controller and the devices read; the controller disabled,
rem            enabled, removed and found again, the devices read after each
rem   phase 3  END
set XC=%1
if exist C:\E0\P3.ON goto again
if exist C:\E0\P2.ON goto ph2

echo x>C:\E0\P2.ON
echo E0 PHASE 1 install>COM1
ver>C:\E0\VER.TXT
call %XC%:\E0SEND.BAT ver C:\E0\VER.TXT
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\SETUP.REG Software\Microsoft\Windows\CurrentVersion\Setup SourcePath
call %XC%:\E0SEND.BAT setup-key C:\E0\SETUP.REG
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\CURVER.TXT Software\Microsoft\Windows\CurrentVersion Version VersionNumber SubVersionNumber ProductName
call %XC%:\E0SEND.BAT os C:\E0\CURVER.TXT
%XC%:
cd \PKG
TOOLS\XHCIINST\XHCIINST.EXE /dir 98-me /list>C:\E0\LIST1.TXT
call %XC%:\E0EXIT.BAT list-before
C:
cd \
call %XC%:\E0SEND.BAT list-before C:\E0\LIST1.TXT
%XC%:\E0CM.EXE tree>C:\E0\TREE0.TXT
call %XC%:\E0SEND.BAT tree-before C:\E0\TREE0.TXT
%XC%:
cd \PKG
set XUSBD=no
if exist "%windir%\SYSTEM\USBD.SYS" set XUSBD=yes
if exist "%windir%\SYSTEM32\DRIVERS\USBD.SYS" set XUSBD=yes
echo E0 USBD BEFORE %XUSBD%>COM1
set XUSBD=
call INSTALL.BAT /console /yes /nopause /log C:\E0\INSTALL.LOG
call %XC%:\E0EXIT.BAT install
C:
cd \
call %XC%:\E0SEND.BAT install C:\E0\INSTALL.LOG
goto off

:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 read>COM1
if exist C:\WINDOWS\SYSTEM32\DRIVERS\XHCI98.SYS echo E0 CHECK driver-file PASS>COM1
if not exist C:\WINDOWS\SYSTEM32\DRIVERS\XHCI98.SYS echo E0 CHECK driver-file FAIL no XHCI98.SYS in SYSTEM32\DRIVERS>COM1
%XC%:
cd \PKG
TOOLS\XHCIINST\XHCIINST.EXE /dir 98-me /list>C:\E0\LIST2.TXT
call %XC%:\E0EXIT.BAT list-after
C:
cd \
call %XC%:\E0SEND.BAT list-after C:\E0\LIST2.TXT
call %XC%:\E0SNAP.BAT start
rem 98 SE: the test uac1 staged for the audio device plugged below (a
rem no-op where the host put none on the medium).
call %XC%:\E0UAC1.BAT stage

echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\E0WKBD.BAT kbd

echo E0 WANT plug mouse>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
echo E0 WANT move mouse>COM1
call %XC%:\E0NAP.BAT xxxxx

echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT stick xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND1.BIN

echo E0 WANT plug audio>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxx
call %XC%:\E0SNAP.BAT devices

call %XC%:\E0CMDO.BAT disable
call %XC%:\E0NAP.BAT xxx
call %XC%:\E0GONE.BAT stick-disabled
call %XC%:\E0SNAP.BAT disabled
call %XC%:\E0CMDO.BAT enable
call %XC%:\E0STICK.BAT stick-enable xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND2.BIN
call %XC%:\E0WKBD.BAT kbd-enable
echo E0 WANT move mouse-enable>COM1
call %XC%:\E0NAP.BAT xxxxx
call %XC%:\E0SNAP.BAT enabled
rem the host answers the audio device copy prompt while it is cycled above; check once that is done
call %XC%:\E0UAC1.BAT check
call %XC%:\E0CMDO.BAT remove
call %XC%:\E0NAP.BAT xxx
call %XC%:\E0GONE.BAT stick-removed
call %XC%:\E0SNAP.BAT removed
%XC%:\E0CM.EXE rescan>C:\E0\CMS.TXT
call %XC%:\E0EXIT.BAT cm-rescan
call %XC%:\E0SEND.BAT cm-rescan C:\E0\CMS.TXT
call %XC%:\E0STICK.BAT stick-rescan xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND3.BIN
call %XC%:\E0WKBD.BAT kbd-rescan
echo E0 WANT move mouse-rescan>COM1
call %XC%:\E0NAP.BAT xxxxx
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E0SNAP.BAT rescanned
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
