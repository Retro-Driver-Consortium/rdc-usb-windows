@echo off
rem XRUN9.BAT drive name [switches] - Windows 98 SE and ME: RDCUINST.EXE
rem /nopause with the switches (up to five) from the medium's package
rem (tests/guests/installer/README.md); its exit code, what it printed and
rem its log sent to COM1 between RD LOG-BEGIN and RD LOG-END lines, then
rem RD DONE name. The command line is split by COMMAND.COM: no commas or
rem equals signs.
if not exist C:\RDC\NUL md C:\RDC
if exist C:\RDC\%2.TXT del C:\RDC\%2.TXT
if exist C:\RDC\%2.LOG del C:\RDC\%2.LOG
echo RD START %2 %3 %4 %5 %6 %7>COM1
%1:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /nopause %3 %4 %5 %6 %7 /log C:\RDC\%2.LOG >C:\RDC\%2.TXT
set XE=0
if errorlevel 1 set XE=1
if errorlevel 2 set XE=2
if errorlevel 3 set XE=3
if errorlevel 4 set XE=4
if errorlevel 5 set XE=5
if errorlevel 6 set XE=6+
echo RD EXIT %2 %XE% >COM1
echo RD LOG-BEGIN out-%2>COM1
type C:\RDC\%2.TXT>COM1
echo RD LOG-END out-%2>COM1
echo RD LOG-BEGIN log-%2>COM1
type C:\RDC\%2.LOG>COM1
echo RD LOG-END log-%2>COM1
echo RD DONE %2>COM1
