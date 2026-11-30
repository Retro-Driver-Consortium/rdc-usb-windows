@echo off
rem LR9.BAT name - the log of a start at one setting on 98 SE and ME
rem (LLEG.CMD's :read): DebugView started with a log file; the stick plugged
rem and written; the Tree's report to the out disk (XO); DebugView closed
rem and its log copied to the out disk.
set XK=%1
start /m C:\E0\DBGVIEW.EXE /l C:\E0\DV%XK%.LOG
call %XC%:\E0NAP.BAT xxx
echo E0 WANT shot dv-%XK%>COM1
call %XC%:\E0NAP.BAT x
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT stick-%XK% xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx R%XK%.BIN
call %XC%:\E0NAP.BAT xxx
call %XC%:\TR9.BAT report-%XK% none /report %XO%:\REP%XK%.TXT
call %XC%:\E0NAP.BAT x
start /w cscript //nologo %XC%:\LDVQ.VBS
call %XC%:\E0NAP.BAT x
if exist C:\E0\DV%XK%.LOG copy C:\E0\DV%XK%.LOG %XO%:\DV%XK%.LOG>NUL
if exist C:\E0\DV%XK%.LOG echo E0 NOTE debugview log DV%XK% kept>COM1
if not exist C:\E0\DV%XK%.LOG echo E0 NOTE debugview log DV%XK% not there>COM1
set XK=
