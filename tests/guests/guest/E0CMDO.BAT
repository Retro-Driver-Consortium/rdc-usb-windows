@echo off
rem E0CMDO.BAT op - E0CM's change on the xHCI controller, its output and
rem exit code to COM1.
%XC%:\E0CM.EXE %1 PCI\VEN_1B36&DEV_000D>C:\E0\CM.TXT
call %XC%:\E0EXIT.BAT cm-%1
call %XC%:\E0SEND.BAT cm-%1 C:\E0\CM.TXT
