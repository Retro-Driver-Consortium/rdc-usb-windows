@echo off
rem LLEG.BAT - the guest side of the install log's leg on Windows 98 SE and
rem ME (README.md). Put on the medium as E0LEG.BAT and run by
rem tests/guests/guest/E0POLL.BAT at every Windows start, %1 the medium's
rem drive letter. One phase a start, by the marker files in C:\E0. No run
rem of this leg names /log but the two that read it.
rem
rem   phase 1  RDCUINST.EXE /yes from the medium's package, no /log
rem   phase 2  the script installer's update, the window's unattended
rem            update, a /log path, the root's file made read-only (the
rem            temp folder's file taken), made writable again, a /log path
rem            that cannot be written; after each run the root's file and
rem            the temp folder's copied (LKEEP.BAT); END
set XC=%1
if exist C:\E0\P3.ON goto again
if exist C:\E0\P2.ON goto ph2

echo x>C:\E0\P2.ON
echo E0 PHASE 1 install>COM1
md C:\E0\W
start /w cscript //nologo %XC%:\M9VER.VBS C:\E0\CURVER.TXT
call %XC%:\E0SEND.BAT os C:\E0\CURVER.TXT
rem A file the image already held would be read as this run's.
if exist C:\RDCUINST.LOG echo E0 NOTE root log there before the install, deleted>COM1
if exist C:\RDCUINST.LOG attrib -r C:\RDCUINST.LOG
if exist C:\RDCUINST.LOG del C:\RDCUINST.LOG
if exist %TEMP%\RDCUINST.LOG echo E0 NOTE temp log there before the install, deleted>COM1
if exist %TEMP%\RDCUINST.LOG attrib -r %TEMP%\RDCUINST.LOG
if exist %TEMP%\RDCUINST.LOG del %TEMP%\RDCUINST.LOG
echo E0 RUN install>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /notray>C:\E0\W\I1.TXT
call %XC%:\E0EXIT.BAT install
call %XC%:\LKEEP.BAT L1 1
call %XC%:\E0SEND.BAT i1 C:\E0\W\I1.TXT
call %XC%:\E0NAP.BAT xxx
goto off

:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 logs>COM1
set XO=
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set XO=%%d
echo E0 NOTE out disk %XO%>COM1
echo TEMP=%TEMP%>C:\E0\W\TEMP.TXT
echo TMP=%TMP%>>C:\E0\W\TEMP.TXT
call %XC%:\E0SEND.BAT temp C:\E0\W\TEMP.TXT
C:
cd \E0\W

rem The script installer's update, no /log: appended to the root's file.
%XC%:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray>C:\E0\W\S2.TXT
call %XC%:\E0EXIT.BAT s-upd
call %XC%:\LKEEP.BAT L2 2
call %XC%:\E0SEND.BAT s2 C:\E0\W\S2.TXT

rem The window's unattended update, no /log: appended there too.
echo E0 RUN w-una>COM1
start /w %XC%:\PKG\TOOLS\RDCUINST\RDCUWIZ.EXE /unattended /notray
call %XC%:\E0EXIT.BAT w-una
call %XC%:\LKEEP.BAT L3 3

rem A /log path: the run's log there, the root's file not touched.
%XC%:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray /log C:\E0\W\GIVEN.LOG>C:\E0\W\S4.TXT
call %XC%:\E0EXIT.BAT s-given
call %XC%:\LKEEP.BAT L4 4
call %XC%:\E0SEND.BAT s4 C:\E0\W\S4.TXT
call %XC%:\E0SEND.BAT given C:\E0\W\GIVEN.LOG

rem The root's file read-only: on 98 SE and ME the temp folder's is taken.
attrib +r C:\RDCUINST.LOG
%XC%:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray>C:\E0\W\S5.TXT
call %XC%:\E0EXIT.BAT s-ro
attrib -r C:\RDCUINST.LOG
call %XC%:\LKEEP.BAT L5 5
call %XC%:\E0SEND.BAT s5 C:\E0\W\S5.TXT

rem Writable again: appended once more, naming the temp folder's file.
%XC%:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray>C:\E0\W\S6.TXT
call %XC%:\E0EXIT.BAT s-back
call %XC%:\LKEEP.BAT L6 6
call %XC%:\E0SEND.BAT s6 C:\E0\W\S6.TXT

rem A /log path in a folder that is not there: no log at all.
%XC%:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray /log C:\E0NODIR\X.LOG>C:\E0\W\S7.TXT
call %XC%:\E0EXIT.BAT s-bad
call %XC%:\LKEEP.BAT L7 7
call %XC%:\E0SEND.BAT s7 C:\E0\W\S7.TXT
if exist C:\E0NODIR\X.LOG echo E0 NOTE C:\E0NODIR\X.LOG exists>COM1

copy C:\E0\W\*.* %XO%:\>NUL
call %XC%:\E0NAP.BAT xxx
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
