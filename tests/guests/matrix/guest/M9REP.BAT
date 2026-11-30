@echo off
rem M9REP.BAT name - the USB Tree's report (RDCUTR32 /report, the
rem package's copy on the medium) to COM1 as report-<name>, its exit
rem code first (98 SE and ME; MLEG.CMD's :report on 2000 to 10). The
rem report holds the driver's log ring, the notes plat.facts and plat.wdm
rem among it.
if exist C:\E0\REP.TXT del C:\E0\REP.TXT
start /w %XC%:\PKG\TOOLS\RDCUTREE\RDCUTR32.EXE /report C:\E0\REP.TXT
call %XC%:\E0EXIT.BAT report-%1
call %XC%:\E0SEND.BAT report-%1 C:\E0\REP.TXT
