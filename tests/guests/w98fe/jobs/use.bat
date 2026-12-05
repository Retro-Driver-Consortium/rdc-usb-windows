@echo off
rem use.bat - the devices on the RDC xHCI driver (design record 0226): the
rem system as the install left it, then a USB keyboard and mouse (the key a
rem job asks the host to type reaches the console only through the USB
rem keyboard, once its wizard is done), a Bulk-Only stick written and
rem compared, then a UAS disk written and compared.
echo RD JOB use >COM1
if not exist C:\RDC\NUL md C:\RDC
call D:\RDSNAP.BAT D u0
echo RD WANT plug kbd >COM1
echo RD WANT plug mouse >COM1
echo RD WATCH on >COM1
D:\RDSLEEP.EXE 480
echo RD WATCH off >COM1
call D:\RDSNAP.BAT D u1
echo RD WANT shot hid-a >COM1
echo RD WANT move 60 40 >COM1
D:\RDSLEEP.EXE 30
echo RD WANT shot hid-b >COM1
start /w D:\KBDCHK.BAT
echo RD WANT plug stick >COM1
echo RD WATCH on >COM1
D:\RDSLEEP.EXE 480
echo RD WATCH off >COM1
call D:\RDSNAP.BAT D u2
call D:\RDSTICK.BAT D stick RAND1.BIN BOT.TAG
echo RD WANT unplug stick >COM1
D:\RDSLEEP.EXE 60
echo RD WANT plug uas >COM1
echo RD WATCH on >COM1
D:\RDSLEEP.EXE 480
echo RD WATCH off >COM1
call D:\RDSNAP.BAT D u3
call D:\RDSTICK.BAT D uas RAND2.BIN UAS.TAG
echo RD DONE use >COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
