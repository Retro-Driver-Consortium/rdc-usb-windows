@echo off
rem KLEG.BAT - the guest side of the Tree's settings key reading on Windows
rem 98 SE and ME (README.md, "The settings key"). Put on the medium as
rem E0LEG.BAT and run by tests/guests/guest/E0POLL.BAT at every Windows
rem start, %1 the medium's drive letter. One phase a start, by the marker
rem files in C:\E0. The phases and what is sent are KLEG.CMD's.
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

:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 trkey>COM1
copy %XC%:\TRUN.VBS C:\E0\TRUN.VBS>NUL
set XO=
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set XO=%%d
md C:\E0\W
C:
cd \E0\W
call %XC%:\KWHO.BAT plant
start /w regedit /s %XC%:\RDCUTREE.REG
if not exist %XC%:\TREEFOR.NAM goto ownTree
copy %XC%:\E0CM.EXE C:\RDCUSB\RDCUTREE.EXE>NUL
if errorlevel 1 goto badTree
echo E0 TREE-FIXTURE foreign>COM1
goto gotTree
:ownTree
copy %XC%:\PKG\TOOLS\RDCUTREE\RDCUTR32.EXE C:\RDCUSB\RDCUTREE.EXE>NUL
if errorlevel 1 goto badTree
echo E0 TREE-FIXTURE genuine>COM1
:gotTree
set XS=0
call %XC%:\K9FILES.BAT
set XS=
set XN=RDC0
set XK=HKEY_CURRENT_USER\Software\RDC
call %XC%:\K9EXP.BAT
call %XC%:\TR9.BAT start1 none /report C:\E0\REP1.TXT
call %XC%:\E0NAP.BAT x
set XN=RDC1
set XK=HKEY_CURRENT_USER\Software\RDC
call %XC%:\K9EXP.BAT
rem Plant the earlier key again so /list and uninstall see both keys.
call %XC%:\KWHO.BAT replant
start /w regedit /s %XC%:\RDCUTREE.REG
set XN=RDCBLIST
call %XC%:\K9EXP.BAT
call %XC%:\KWHO.BAT uninstall-list
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /uninstall /list /nopause /log C:\E0\UL.LOG>C:\E0\UL.TXT
call %XC%:\E0EXIT.BAT uninstall-list
copy /b C:\E0\UL.TXT+C:\E0\UL.LOG C:\E0\ULL.TXT>NUL
call %XC%:\E0SEND.BAT list C:\E0\ULL.TXT
set XN=RDCALIST
call %XC%:\K9EXP.BAT
set XS=list
call %XC%:\K9FILES.BAT
set XS=
call %XC%:\KWHO.BAT uninstall
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /uninstall /yes /nopause /notray /log C:\E0\UI.LOG>C:\E0\UI.TXT
call %XC%:\E0EXIT.BAT uninstall save
call %XC%:\E0SEND.BAT uninstall C:\E0\UI.LOG
call %XC%:\E0NAP.BAT xxx
set XN=RDC2
set XK=HKEY_CURRENT_USER\Software\RDC
call %XC%:\K9EXP.BAT
set XS=2
call %XC%:\K9FILES.BAT
set XS=
if not "%XRC%"=="3" goto done
echo E0 RESTART trkey>COM1
goto off

:ph3
echo x>C:\E0\P4.ON
echo E0 PHASE 3 trkey-restart>COM1
set XS=3
call %XC%:\K9FILES.BAT
set XS=
:done
echo E0 END>COM1
goto off

:badTree
echo E0 TREE-FIXTURE copy-failed>COM1
goto done

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
