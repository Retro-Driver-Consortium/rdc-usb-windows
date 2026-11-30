@echo off
rem YLEG.BAT - the guest side of the tray leg on Windows 98 SE and ME
rem (README.md). Put on the medium as E0LEG.BAT and run by
rem tests/guests/guest/E0POLL.BAT at every Windows start, %1 the medium's
rem drive letter. One phase a start, by the marker files in C:\E0. The
rem phases are YLEG.CMD's.
set XC=%1
if exist C:\E0\P4.ON goto again
if exist C:\E0\P3.ON goto ph3
if exist C:\E0\P2.ON goto ph2

echo x>C:\E0\P2.ON
echo E0 PHASE 1 install>COM1
start /w cscript //nologo %XC%:\M9VER.VBS C:\E0\CURVER.TXT
call %XC%:\E0SEND.BAT os C:\E0\CURVER.TXT
start /w cscript //nologo %XC%:\YOLD.VBS
start /w cscript //nologo %XC%:\YSAVER.VBS
call %XC%:\YV9.BAT y0
echo E0 RUN install>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /log C:\E0\INSTALL.LOG>C:\E0\INSTALL.TXT
call %XC%:\E0EXIT.BAT install
call %XC%:\E0SEND.BAT install C:\E0\INSTALL.LOG
call %XC%:\E0SEND.BAT installout C:\E0\INSTALL.TXT
call %XC%:\YV9.BAT y1
call %XC%:\E0NAP.BAT xxx
goto off

rem The devices' first plug: Windows installs each one's driver, the
rem stick's on the root port and behind the hub.
:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 devices>COM1
echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
echo E0 WANT plug hub>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
echo E0 WANT plug hmouse>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\E0STICK.BAT stick-first xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND1.BIN
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xx
echo E0 WANT plug hstick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\E0STICK.BAT stick-hubfirst xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND2.BIN
call %XC%:\E0NAP.BAT xxx
goto off

:ph3
echo x>C:\E0\P4.ON
echo E0 PHASE 3 tray>COM1
set XO=
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set XO=%%d
echo E0 NOTE out disk %XO%>COM1
md C:\E0\W
C:
cd \E0\W
call %XC%:\E0NAP.BAT xxx
call %XC%:\YV9.BAT ps1 ps
echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug hub>COM1
call %XC%:\E0NAP.BAT xxx
rem No mouse behind the hub here: QEMU's usb-mouse can run at High Speed,
rem so behind the full-speed hub it alone would turn the icon red.
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E0STICK.BAT stick-root xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND3.BIN
echo E0 WANT tray start 40>COM1
call %XC%:\E0NAP.BAT xxxxxx
rem The stick behind the full-speed hub: a High Speed device at Full Speed.
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xx
echo E0 WANT plug hstick>COM1
echo E0 WANT tray hub 120>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxx
call %XC%:\E0STICK.BAT stick-hub xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND4.BIN
%XC%:\E0CM.EXE tree>C:\E0\W\TREEHUB.TXT
echo E0 WANT tray hubafter 20>COM1
call %XC%:\E0NAP.BAT xxxx
rem Back on the root port.
echo E0 WANT unplug hstick>COM1
call %XC%:\E0NAP.BAT xx
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E0STICK.BAT stick-back xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND5.BIN
echo E0 WANT tray back 60>COM1
call %XC%:\E0NAP.BAT xxxxxxxx
rem The Run value: /notray, a run without it, and the uninstall.
echo E0 RUN notray>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /notray /log C:\E0\W\NOTRAY.LOG>C:\E0\W\NOTRAY.TXT
call %XC%:\E0EXIT.BAT notray
call %XC%:\E0SEND.BAT notray C:\E0\W\NOTRAY.TXT
call %XC%:\YV9.BAT y2
echo E0 RUN again>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /log C:\E0\W\AGAIN.LOG>C:\E0\W\AGAIN.TXT
call %XC%:\E0EXIT.BAT again
call %XC%:\E0SEND.BAT again C:\E0\W\AGAIN.TXT
call %XC%:\YV9.BAT y3
echo E0 RUN uninstall>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /uninstall /yes /nopause /log C:\E0\W\UNINST.LOG>C:\E0\W\UNINST.TXT
call %XC%:\E0EXIT.BAT uninstall
call %XC%:\E0SEND.BAT uninstall C:\E0\W\UNINST.TXT
call %XC%:\YV9.BAT y4
copy C:\E0\W\*.* %XO%:\>NUL
copy C:\E0\INSTALL.* %XO%:\>NUL
call %XC%:\E0NAP.BAT xxx
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
