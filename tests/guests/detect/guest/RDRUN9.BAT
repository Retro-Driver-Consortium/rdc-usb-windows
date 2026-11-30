@echo off
rem RDRUN9.BAT drive name - Windows 98 SE and ME: RDDET's report written to
rem C:\RDDET\name.TXT and sent to COM1 between RD LOG-BEGIN and RD LOG-END
rem lines, then RD DONE name (tests/guests/detect/README.md).
if not exist C:\RDDET\NUL md C:\RDDET
if exist C:\RDDET\%2.TXT del C:\RDDET\%2.TXT
%1:\RDDET.EXE C:\RDDET\%2.TXT
echo RD LOG-BEGIN det-%2>COM1
type C:\RDDET\%2.TXT>COM1
echo RD LOG-END det-%2>COM1
echo RD DONE %2>COM1
