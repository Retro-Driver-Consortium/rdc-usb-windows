@echo off
rem BDVER.BAT file - the DriverVer lines of every INF in the INF folder's
rem OTHER folder (where 98 SE and ME keep a copy of an INF installed from
rem elsewhere) into file, for the host to compare before and after the
rem update. The INFs are joined into one file first (COPY with a wildcard
rem source and one target joins them), so that one FIND reads them all.
if exist C:\E0\DVALL.TXT del C:\E0\DVALL.TXT
if exist %1 del %1
copy C:\WINDOWS\INF\OTHER\*.INF C:\E0\DVALL.TXT>NUL
find /i "DriverVer" C:\E0\DVALL.TXT>%1
