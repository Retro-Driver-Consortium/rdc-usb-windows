@echo off
rem usehs.bat - a USB 2.0 disk on the RDC EHCI driver (design record 0226):
rem the system as the install left it, a high-speed stick on the EHCI
rem controller, written and compared.
echo RD JOB usehs >COM1
if not exist C:\RDC\NUL md C:\RDC
call D:\RDSNAP.BAT D h0
echo RD WANT plug stick-hs >COM1
echo RD WATCH on >COM1
D:\RDSLEEP.EXE 480
echo RD WATCH off >COM1
call D:\RDSNAP.BAT D h1
call D:\RDSTICK.BAT D stickhs RAND3.BIN HS.TAG
echo RD DONE usehs >COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
