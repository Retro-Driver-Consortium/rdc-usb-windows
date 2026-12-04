@echo off
rem botcold.bat - control for uas.bat: a Bulk-Only stick present from the start on the EHCI
rem controller, the host answers the wizards, then a file is written and compared on
rem the disk found by its marker file BOT.TAG.
echo RD JOB botcold>COM1
if not exist C:\RDC\NUL md C:\RDC
call D:\RDSNAP.BAT D a0
echo RD WATCH on>COM1
D:\RDSLEEP.EXE 600
echo RD WATCH off>COM1
call D:\RDSNAP.BAT D a1
call D:\RDSTICK.BAT D botcold RAND1.BIN BOT.TAG
echo RD DONE botcold>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
