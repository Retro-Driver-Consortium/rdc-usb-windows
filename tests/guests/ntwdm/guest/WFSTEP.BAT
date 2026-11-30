@echo off
rem WFSTEP.BAT step [args] - Windows 98: one step of wt98ctl.exe, the test
rem driver's power requests and the stress of removals
rem (wdm98fe.py), its lines on COM1 between RD lines.
if not exist C:\WINDOWS\WT98CTL.EXE copy D:\WT98CTL.EXE C:\WINDOWS\WT98CTL.EXE > NUL
echo RD STEP-BEGIN %1 %2 %3 %4>COM1
C:\WINDOWS\WT98CTL.EXE %1 %2 %3 %4>COM1
echo RD STEP-END %1>COM1
