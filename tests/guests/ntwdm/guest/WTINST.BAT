@echo off
rem WTINST.BAT - Windows 98 SE: the test program copied where the reading's
rem steps run it. The test driver itself is installed from its INF with the
rem Add New Hardware wizard (wdm98.py). Reports on COM1.
copy D:\RDCUWCTL.EXE C:\WINDOWS\RDCUWCTL.EXE > NUL
if exist C:\WINDOWS\RDCUWCTL.EXE echo RD WTINST copied>COM1
echo RD WTINST done>COM1
