@echo off
rem OLEG.BAT - the guest side of the other drivers' controllers leg on
rem Windows 98 SE and ME (README.md). Put on the medium as E0LEG.BAT and run
rem by tests/guests/guest/E0POLL.BAT at every Windows start, %1 the medium's
rem drive letter. One phase a start, by the marker files in C:\E0. TR9.BAT
rem and TRUN.VBS are tests/guests/tree/guest's.
rem
rem   phase 1  RDCUINST.EXE /yes from the medium's package
rem   phase 2  the device tree (E0CM tree) and the USB Tree's report
rem            (RDCUTR32 /report), both to the out disk; END
set XC=%1
if exist C:\E0\P3.ON goto again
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

:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 report>COM1
copy %XC%:\TRUN.VBS C:\E0\TRUN.VBS>NUL
set XO=
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set XO=%%d
echo E0 NOTE out disk %XO%>COM1
call %XC%:\E0NAP.BAT xxxxxx
%XC%:\E0CM.EXE tree>%XO%:\TREE.TXT
call %XC%:\E0EXIT.BAT e0cm-tree
call %XC%:\E0SEND.BAT tree %XO%:\TREE.TXT
call %XC%:\TR9.BAT report none /report %XO%:\REP1.TXT
call %XC%:\E0SEND.BAT rep1 %XO%:\REP1.TXT
call %XC%:\E0NAP.BAT xxx
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
