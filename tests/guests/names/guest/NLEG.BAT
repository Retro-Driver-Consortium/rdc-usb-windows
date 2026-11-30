@echo off
rem NLEG.BAT - the guest side of the names reading on Windows 98 SE and ME
rem (tests/guests/names/README.md). Put on the medium as E0LEG.BAT and run
rem by tests/guests/guest/E0POLL.BAT at every Windows start, %1 the
rem medium's drive letter. The phases are NLEG.CMD's; phase 1 is
rem tests/guests/matrix/guest/MLEG.BAT's.
set XC=%1
if exist C:\E0\P3.ON goto again
if exist C:\E0\P2.ON goto ph2

echo x>C:\E0\P2.ON
echo E0 PHASE 1 install>COM1
ver>C:\E0\VER.TXT
call %XC%:\E0SEND.BAT ver C:\E0\VER.TXT
rem The version and name by their four values alone (M9VER.VBS): the key
rem also holds the product key, so it is never exported whole.
start /w cscript //nologo %XC%:\M9VER.VBS C:\E0\CURVER.TXT
call %XC%:\E0SEND.BAT os C:\E0\CURVER.TXT
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /list /nopause /log C:\E0\LIST1.LOG>C:\E0\LIST1.TXT
call %XC%:\E0EXIT.BAT list-before
call %XC%:\E0SEND.BAT list-before C:\E0\LIST1.TXT
%XC%:\E0CM.EXE tree>C:\E0\TREE0.TXT
call %XC%:\E0SEND.BAT tree-before C:\E0\TREE0.TXT
echo E0 RUN install>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /notray /log C:\E0\INSTALL.LOG>C:\E0\INSTALL.TXT
call %XC%:\E0EXIT.BAT install
call %XC%:\E0SEND.BAT install C:\E0\INSTALL.LOG
call %XC%:\E0SEND.BAT install-out C:\E0\INSTALL.TXT
call %XC%:\E0NAP.BAT xxx
goto off

:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 names>COM1
if exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUXHCI.SYS echo E0 CHECK driver-file PASS>COM1
if not exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUXHCI.SYS echo E0 CHECK driver-file FAIL no RDCUXHCI.SYS in SYSTEM32\DRIVERS>COM1
call %XC%:\M9SNAP.BAT start
rem No INF names the device: Windows raises its Add New Hardware wizard,
rem which the host walks to its end with its defaults.
echo E0 WANT plug serial>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxx
call %XC%:\M9SNAP.BAT names
if exist C:\E0\NAMES.REG del C:\E0\NAMES.REG
start /w regedit /e C:\E0\NAMES.REG "HKEY_LOCAL_MACHINE\Enum\USB\VID_0403&PID_6001"
call %XC%:\E0SEND.BAT reg-names C:\E0\NAMES.REG
call %XC%:\E0NAP.BAT x
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
