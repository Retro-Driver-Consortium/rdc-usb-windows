@echo off
rem tree.bat - the RDC USB Tree on the first edition (design record 0226): a
rem Bulk-Only stick is plugged and the controller driver has bound it. Then
rem RDCUTR32 /devices runs with its output not redirected: the Tree shows the
rem list in a box and waits for a click, and the host takes screens of it
rem (redirected, the file stays held by the Tree and a reader of it stops on a
rem sharing violation). Then /eject stops the stick by its instance id (the
rem USB device's: Enum\USB\VID_46F4&PID_0001\RDSTICK0001), asks for its
rem confirmation, and the host takes screens of each box and clicks its OK
rem (an Enter key does not reach these boxes on the first edition).
echo RD JOB tree>COM1
if not exist C:\RDC\NUL md C:\RDC
echo RD WANT plug stick>COM1
echo RD WATCH on>COM1
D:\RDSLEEP.EXE 480
echo RD WATCH off>COM1
call D:\RDSNAP.BAT D t0
echo RD START devices>COM1
C:\RDCUSB\RDCUTR32.EXE /devices
D:\RDSLEEP.EXE 90
echo RD WANT shot devices-a>COM1
D:\RDSLEEP.EXE 60
echo RD WANT click 321 311>COM1
D:\RDSLEEP.EXE 90
echo RD WANT shot devices-b>COM1
D:\RDSLEEP.EXE 30
echo RD START eject>COM1
C:\RDCUSB\RDCUTR32.EXE /eject "id=USB\VID_46F4&PID_0001\RDSTICK0001"
D:\RDSLEEP.EXE 120
echo RD WANT shot eject-a>COM1
D:\RDSLEEP.EXE 30
echo RD WANT click 279 317>COM1
D:\RDSLEEP.EXE 120
echo RD WANT shot eject-b>COM1
D:\RDSLEEP.EXE 30
echo RD WANT pskey ret>COM1
D:\RDSLEEP.EXE 60
echo RD WANT shot eject-c>COM1
call D:\RDSNAP.BAT D e1
echo RD DONE tree>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
