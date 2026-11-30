@echo off
rem E0SNAP.BAT name - the device tree (E0CM) and the driver's own report
rem (XHCITR /report) to COM1 under the given name.
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-%1 C:\E0\TREE.TXT
if exist C:\E0\TR.TXT del C:\E0\TR.TXT
start /w %XC%:\PKG\TOOLS\XHCITR\XHCITR.EXE /report C:\E0\TR.TXT
call %XC%:\E0EXIT.BAT xhcitr-%1
call %XC%:\E0SEND.BAT xhcitr-%1 C:\E0\TR.TXT
