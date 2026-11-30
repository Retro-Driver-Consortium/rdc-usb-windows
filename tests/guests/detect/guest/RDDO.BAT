@echo off
rem RDDO.BAT drive name command [arguments] - Windows 98 SE and ME: one
rem command run, its output sent to COM1 under the name, then RD DONE name.
rem The command line is split by COMMAND.COM: no commas or equals signs.
if not exist C:\RDDET\NUL md C:\RDDET
%3 %4 %5 %6 %7 %8 %9 >C:\RDDET\%2.TXT
echo RD LOG-BEGIN act-%2>COM1
type C:\RDDET\%2.TXT>COM1
echo RD LOG-END act-%2>COM1
echo RD DONE %2>COM1
