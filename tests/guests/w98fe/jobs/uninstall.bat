@echo off
rem uninstall.bat - the uninstall (design record 0226): RDCUINST.EXE
rem /uninstall /yes from the package, its exit, screen text and log, and
rem what the system holds after.
echo RD JOB uninstall >COM1
if not exist C:\RDDET\NUL md C:\RDDET
if exist C:\RDDET\UNINST.LOG del C:\RDDET\UNINST.LOG
call D:\RDSNAP.BAT D un0
echo RD START uninstall >COM1
D:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /uninstall /yes /nopause /log C:\RDDET\UNINST.LOG >C:\RDDET\UNINST.TXT
if errorlevel 5 goto ex5
if errorlevel 4 goto ex4
if errorlevel 3 goto ex3
if errorlevel 2 goto ex2
if errorlevel 1 goto ex1
echo RD EXIT 0>COM1
goto exdone
:ex5
echo RD EXIT 5>COM1
goto exdone
:ex4
echo RD EXIT 4>COM1
goto exdone
:ex3
echo RD EXIT 3>COM1
goto exdone
:ex2
echo RD EXIT 2>COM1
goto exdone
:ex1
echo RD EXIT 1>COM1
:exdone
call D:\RDSEND.BAT uninst-text C:\RDDET\UNINST.TXT
call D:\RDSEND.BAT uninst-log C:\RDDET\UNINST.LOG
call D:\RDSNAP.BAT D un1
echo RD DONE uninstall >COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
