@echo off
rem E0KBD.BAT token - the same as E0KBD.CMD, on 98 SE and ME, where COM1
rem belongs to the poller's own MS-DOS box: the line for COM1 goes into
rem C:\E0\KBD.ON, and the leg (E0WKBD.BAT) sends it.
echo E0 KBD %1>C:\E0\KBD.ON
cls
