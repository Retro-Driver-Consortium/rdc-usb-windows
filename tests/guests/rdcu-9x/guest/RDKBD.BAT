@echo off
rem RDKBD.BAT token - typed into Start, Run with the USB keyboard alone; the
rem token arriving on COM1 is the reading of that keyboard.
echo RD KBD %1>COM1
cls
