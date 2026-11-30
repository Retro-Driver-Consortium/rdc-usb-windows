@echo off
rem TLEG.BAT - the guest side of the USB Tree's readings on Windows 98 SE
rem and ME (README.md). Put on the medium as E0LEG.BAT and run by
rem tests/guests/guest/E0POLL.BAT at every Windows start, %1 the medium's
rem drive letter. One phase a start, by the marker files in C:\E0.
set XC=%1
if exist C:\E0\P4.ON goto again
if exist C:\E0\P3.ON goto ph3
if exist C:\E0\P2.ON goto ph2

echo x>C:\E0\P2.ON
echo E0 PHASE 1 install>COM1
start /w cscript //nologo %XC%:\M9VER.VBS C:\E0\CURVER.TXT
call %XC%:\E0SEND.BAT os C:\E0\CURVER.TXT
echo E0 RUN install>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /notray /log C:\E0\INSTALL.LOG>C:\E0\INSTALL.TXT
call %XC%:\E0EXIT.BAT install
call %XC%:\E0SEND.BAT install C:\E0\INSTALL.LOG
call %XC%:\E0NAP.BAT xxx
goto off

rem The devices' first plug: Windows installs each one's driver.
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
call %XC%:\TV9.BAT first RAND1.BIN
goto off

:ph3
echo x>C:\E0\P4.ON
echo E0 PHASE 3 treewin>COM1
copy %XC%:\TRUN.VBS C:\E0\TRUN.VBS>NUL
set XO=
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set XO=%%d
echo E0 NOTE out disk %XO%>COM1
md C:\E0\W
md C:\E0\A1
md C:\E0\A2
C:
cd \E0\W
echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug hub>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug hmouse>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\TV9.BAT before RAND2.BIN
%XC%:\E0CM.EXE find PCI\VEN_1B36&DEV_000D>C:\E0\CTL.TXT
%XC%:\E0CM.EXE find USB\VID_46F4&PID_0001>C:\E0\STK.TXT
%XC%:\E0CM.EXE find PCI\VEN_8086&DEV_7000>C:\E0\ISA.TXT
call %XC%:\E0SEND.BAT ctl C:\E0\CTL.TXT
call %XC%:\E0SEND.BAT stk C:\E0\STK.TXT
call %XC%:\E0SEND.BAT isa C:\E0\ISA.TXT

rem cli: the Tree command line, before any window changes.
echo E0 NOTE cli Vista/7 poller is elevated; read retained boxes for any administrator-rights request and its outcome>COM1
call %XC%:\WTR9.BAT cli-lv2 box /setlevel rdcuxhci~2
start /w cscript //nologo %XC%:\WCLI.VBS cli-lv2 level 2 0 %XC%
type C:\E0\CR.TXT>COM1
call %XC%:\WTR9.BAT cli-lv1 box /setlevel rdcuxhci~1
start /w cscript //nologo %XC%:\WCLI.VBS cli-lv1 level 1 0 %XC%
type C:\E0\CR.TXT>COM1
call %XC%:\WTR9.BAT cli-on box /set RdcUsbLogDebugView~1 /yes
start /w cscript //nologo %XC%:\WCLI.VBS cli-on machine 1 3 %XC%
type C:\E0\CR.TXT>COM1
call %XC%:\WTR9.BAT cli-def box /set RdcUsbLogDebugView~default /yes
start /w cscript //nologo %XC%:\WCLI.VBS cli-def machine default 3 %XC%
type C:\E0\CR.TXT>COM1
call %XC%:\WTR9.BAT cli-bad box /set RdcUsbLogDebugView~5 /yes
start /w cscript //nologo %XC%:\WCLI.VBS cli-bad machine cli-def 1 %XC%
type C:\E0\CR.TXT>COM1
call %XC%:\WTR9.BAT cli-lv9 box /setlevel rdcuxhci~9
start /w cscript //nologo %XC%:\WCLI.VBS cli-lv9 level cli-lv1 1 %XC%
type C:\E0\CR.TXT>COM1

label %XO%: TREEOUT
regedit /s %XC%:\TQS.REG
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
start C:\RDCUSB\RDCUTR32.EXE
call %XC%:\E0NAP.BAT xxxxx
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win tree 1800>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
echo E0 EXIT tree 0 >COM1
C:\RDCUSB\RDCUTR32.EXE /report %XO%:\REP1.TXT
call %XC%:\E0EXIT.BAT report-evidence
%XC%:\E0CM.EXE tree>%XO%:\TREE.TXT
start /w cscript //nologo %XC%:\WREAD.VBS present eject
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win eject 600>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
echo E0 EXIT eject 0 >COM1
start /w cscript //nologo %XC%:\WREAD.VBS gone eject-gone
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WREAD.VBS devices eject %XC%
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WKEEP.VBS off
type C:\E0\WR.TXT>COM1
echo E0 WANT win close 60>COM1
call %XC%:\E0NAP.BAT xxxxxx
echo E0 EXIT close 0 >COM1
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xx
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\E0STICK.BAT stick-back xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND3.BIN
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
start C:\RDCUSB\RDCUTR32.EXE
call %XC%:\E0NAP.BAT xxxxx
start /w cscript //nologo %XC%:\WREAD.VBS present eject-menu
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win eject-menu 600>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
echo E0 EXIT eject-menu 0 >COM1
start /w cscript //nologo %XC%:\WREAD.VBS gone eject-menu-gone
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WREAD.VBS devices eject-menu %XC%
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WKEEP.VBS off
type C:\E0\WR.TXT>COM1
echo E0 WANT win close 60>COM1
call %XC%:\E0NAP.BAT xxxxxx
echo E0 EXIT close 0 >COM1
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xx
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\E0STICK.BAT stick-back xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND3.BIN
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
start C:\RDCUSB\RDCUTR32.EXE
call %XC%:\E0NAP.BAT xxxxx
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win settings 600>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
echo E0 EXIT settings 0 >COM1
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win level2 180>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxx
echo E0 EXIT level2 0 >COM1
start /w cscript //nologo %XC%:\WVAL.VBS level2
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win level1 180>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxx
echo E0 EXIT level1 0 >COM1
start /w cscript //nologo %XC%:\WVAL.VBS level1
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win save 900>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
echo E0 EXIT save 0 >COM1
start /w cscript //nologo %XC%:\WREAD.VBS files %XO%
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win quick-key 240>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxx
echo E0 EXIT quick-key 0 >COM1
start /w cscript //nologo %XC%:\TQS.VBS %XO%
start /w cscript //nologo %XC%:\WREAD.VBS quick quick-key %XO%
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WKEEP.VBS off
type C:\E0\WR.TXT>COM1
echo E0 WANT win close 60>COM1
call %XC%:\E0NAP.BAT xxxxxx
echo E0 EXIT close 0 >COM1
start /w cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
start C:\RDCUSB\RDCUTR32.EXE /tray
call %XC%:\E0NAP.BAT xxxxx
start /w cscript //nologo %XC%:\WKEEP.VBS off
type C:\E0\WR.TXT>COM1
echo E0 WANT win icon-open 180>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxx
echo E0 EXIT icon-open 0 >COM1
start /w cscript //nologo %XC%:\WREAD.VBS present icon
type C:\E0\WR.TXT>COM1
echo E0 WANT win icon 300>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
echo E0 EXIT icon 0 >COM1
start /w cscript //nologo %XC%:\WREAD.VBS gone icon-gone
type C:\E0\WR.TXT>COM1
start /w cscript //nologo %XC%:\WREAD.VBS devices icon %XC%
type C:\E0\WR.TXT>COM1
echo E0 WANT win quick-icon 240>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxx
echo E0 EXIT quick-icon 0 >COM1
start /w cscript //nologo %XC%:\TQS.VBS %XO%
start /w cscript //nologo %XC%:\WREAD.VBS quick quick-icon %XO%
type C:\E0\WR.TXT>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
