@echo off
rem M9SNAP.BAT name - the device tree (E0CM) to COM1 under the given name.
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-%1 C:\E0\TREE.TXT
