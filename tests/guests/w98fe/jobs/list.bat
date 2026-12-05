@echo off
echo RD JOB list>COM1
call D:\IRUN9.BAT D
call D:\RDSNAP.BAT D s1
echo RD DONE list>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
