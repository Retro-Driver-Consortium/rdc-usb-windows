@echo off
rem LLEG.BAT - the guest side of the driver log's readings on Windows 98 SE
rem and ME (tests/guests/logs/README.md). Put on the medium as E0LEG.BAT and
rem run by tests/guests/guest/E0POLL.BAT at every Windows start, %1 the
rem medium's drive letter. The phases are LLEG.CMD's; the helpers are
rem tests/guests/guest's E0*.BAT, tests/guests/tree's TR9.BAT and this
rem folder's LR9.BAT.
set XC=%1
set XO=
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set XO=%%d
if exist C:\E0\P9.ON goto again
if exist C:\E0\P8.ON goto ph8
if exist C:\E0\P7.ON goto ph7
if exist C:\E0\P6.ON goto ph6
if exist C:\E0\P5.ON goto ph5
if exist C:\E0\P4.ON goto ph4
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

:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 level-2 debugview-0>COM1
echo E0 NOTE out disk %XO%>COM1
copy %XC%:\TRUN.VBS C:\E0\TRUN.VBS>NUL
copy %XC%:\DBGVIEW.EXE C:\E0\DBGVIEW.EXE>NUL
regedit /s %XC%:\LDV.REG
call %XC%:\LR9.BAT 2D0
call %XC%:\TR9.BAT set-dv1 box /set RdcUsbLogDebugView~1
call %XC%:\TR9.BAT level-0 box /setlevel rdcuxhci~0
goto off

:ph3
echo x>C:\E0\P4.ON
echo E0 PHASE 3 level-0 debugview-1>COM1
call %XC%:\LR9.BAT 0D1
call %XC%:\TR9.BAT level-1 box /setlevel rdcuxhci~1
goto off

:ph4
echo x>C:\E0\P5.ON
echo E0 PHASE 4 level-1 debugview-1>COM1
call %XC%:\LR9.BAT 1D1
call %XC%:\TR9.BAT level-2 box /setlevel rdcuxhci~2
goto off

:ph5
echo x>C:\E0\P6.ON
echo E0 PHASE 5 level-2 debugview-1>COM1
call %XC%:\LR9.BAT 2D1
call %XC%:\TR9.BAT level-3 box /setlevel rdcuxhci~3
goto off

:ph6
echo x>C:\E0\P7.ON
echo E0 PHASE 6 level-3 debugview-1>COM1
call %XC%:\LR9.BAT 3D1
call %XC%:\TR9.BAT level-4 box /setlevel rdcuxhci~4
goto off

:ph7
echo x>C:\E0\P8.ON
echo E0 PHASE 7 level-4 debugview-1>COM1
call %XC%:\LR9.BAT 4D1
call %XC%:\TR9.BAT set-dv0 box /set RdcUsbLogDebugView~0
goto off

:ph8
echo x>C:\E0\P9.ON
echo E0 PHASE 8 level-4 debugview-0>COM1
call %XC%:\LR9.BAT 4D0
%XC%:\E0CM.EXE tree>%XO%:\TREE.TXT
call %XC%:\E0NAP.BAT x
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
