@echo off
rem MV9.BAT drive name folders... - Windows 98 SE and ME: dir of up to four
rem folders with what is below them, to COM1 under the name
rem (tests/guests/installer/README.md). The copies' folders around a move.
if not exist C:\RDC\NUL md C:\RDC
dir %3 /s /a >C:\RDC\LS.TXT
if not "%4"=="" dir %4 /s /a >>C:\RDC\LS.TXT
if not "%5"=="" dir %5 /s /a >>C:\RDC\LS.TXT
if not "%6"=="" dir %6 /s /a >>C:\RDC\LS.TXT
echo RD LOG-BEGIN ls-%2>COM1
type C:\RDC\LS.TXT>COM1
echo RD LOG-END ls-%2>COM1
echo RD DONE ls-%2>COM1
