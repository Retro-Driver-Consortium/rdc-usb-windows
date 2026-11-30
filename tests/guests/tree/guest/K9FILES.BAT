@echo off
rem K9FILES.BAT - "E0 FILE <XS> present|absent" on COM1 for the Tree's earlier
rem file name in the tool folder (KLEG.BAT's).
if exist C:\RDCUSB\RDCUTREE.EXE echo E0 FILE %XS% present>COM1
if not exist C:\RDCUSB\RDCUTREE.EXE echo E0 FILE %XS% absent>COM1
