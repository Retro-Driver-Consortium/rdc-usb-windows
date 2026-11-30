@echo off
rem LKEEP.BAT name n - after a run on 98 SE and ME (LLEG.BAT): the root's
rem RDCUINST.LOG copied as C:\E0\W\<name>.LOG and the temp folder's as
rem C:\E0\W\T<n>.LOG, each where it is there; which were there said on
rem COM1.
if exist C:\RDCUINST.LOG copy C:\RDCUINST.LOG C:\E0\W\%1.LOG>NUL
if exist C:\RDCUINST.LOG echo E0 NOTE %1 root there>COM1
if not exist C:\RDCUINST.LOG echo E0 NOTE %1 root none>COM1
if exist %TEMP%\RDCUINST.LOG copy %TEMP%\RDCUINST.LOG C:\E0\W\T%2.LOG>NUL
if exist %TEMP%\RDCUINST.LOG echo E0 NOTE %1 temp there>COM1
