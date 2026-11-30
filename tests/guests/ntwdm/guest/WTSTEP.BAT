@echo off
rem WTSTEP.BAT step [args] - Windows 98 SE: one step of the reference
rem reading, rdcuwctl.exe's lines on COM1 between RD lines.
echo RD STEP-BEGIN %1 %2 %3>COM1
C:\WINDOWS\RDCUWCTL.EXE %1 %2 %3>COM1
echo RD STEP-END %1>COM1
