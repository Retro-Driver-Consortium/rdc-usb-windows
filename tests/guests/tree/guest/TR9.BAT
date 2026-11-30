@echo off
rem TR9.BAT name mode argument ... - one run of the USB Tree on 98 SE and ME
rem (README.md): the host told first, with how its boxes are answered (mode),
rem and the exit code on COM1 after it.
set XT=%1
set XM=%2
shift
shift
echo E0 WANT tree %XT% %XM%>COM1
choice /c:x /t:x,8 /n >NUL
start /w wscript.exe //nologo C:\E0\TRUN.VBS %XT% %1 %2 %3 %4 %5 %6
if exist C:\E0\X.TXT type C:\E0\X.TXT>COM1
if exist C:\E0\X.TXT del C:\E0\X.TXT
set XT=
set XM=
