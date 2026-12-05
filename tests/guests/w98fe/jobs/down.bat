@echo off
rem down.bat - nothing read: the start is for the hardware wizards, then
rem Windows is shut down so that the next start finds the devices known.
echo RD JOB down>COM1
call D:\RDSNAP.BAT D down
echo RD DONE down>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
