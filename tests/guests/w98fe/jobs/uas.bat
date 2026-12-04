@echo off
rem uas.bat - a UAS disk on the RDC EHCI driver (design record 0226): only the
rem UAS bridge is on the machine from the start (a usb-uas device with one disk
rem behind it, on the EHCI controller: the hot-plugged one came up at 12 Mb/s and
rem never enumerated), the host answers
rem the wizards, then a file is written and compared on the disk found by its
rem own marker file, UAS.TAG, which no other disk carries.
echo RD JOB uas>COM1
if not exist C:\RDC\NUL md C:\RDC
call D:\RDSNAP.BAT D a0
echo RD WATCH on>COM1
D:\RDSLEEP.EXE 600
echo RD WATCH off>COM1
call D:\RDSNAP.BAT D a1
call D:\RDSTICK.BAT D uas RAND2.BIN UAS.TAG
echo RD DONE uas>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
