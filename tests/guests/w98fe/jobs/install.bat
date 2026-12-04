@echo off
rem install.bat - the first edition's install reading (design record 0226):
rem what the system holds before, RDCUINST.EXE /yes /usb /ehci from the
rem package on the medium, its exit, its screen text and log, what the
rem system holds after, then Windows is shut down for the next start.
echo RD JOB install>COM1
if not exist C:\RDDET\NUL md C:\RDDET
if exist C:\RDDET\INST.LOG del C:\RDDET\INST.LOG
call D:\RDSNAP.BAT D pre
echo RD START install>COM1
echo RD WATCH on>COM1
D:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /usb /ehci /nopause /log C:\RDDET\INST.LOG >C:\RDDET\INST.TXT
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
echo RD WATCH off>COM1
call D:\RDSEND.BAT inst-text C:\RDDET\INST.TXT
call D:\RDSEND.BAT inst-log C:\RDDET\INST.LOG
call D:\RDSNAP.BAT D post
echo RD DONE install>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
