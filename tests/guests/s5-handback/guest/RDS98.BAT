@echo off
copy D:\RDCU\RDCUMSC.INF C:\WINDOWS\INF\RDCUMSC.INF >NUL
if errorlevel 1 goto failed
copy D:\RDCU\RDCUMSIO.INF C:\WINDOWS\INF\RDCUMSIO.INF >NUL
if errorlevel 1 goto failed
copy D:\RDCU\RDCUMSC.SYS C:\WINDOWS\SYSTEM32\DRIVERS\RDCUMSC.SYS >NUL
if errorlevel 1 goto failed
copy D:\RDCU\RDCUMSIO.PDR C:\WINDOWS\SYSTEM\IOSUBSYS\RDCUMSIO.PDR >NUL
if errorlevel 1 goto failed
echo RD STORAGE98 staged>COM1
goto done
:failed
echo RD STORAGE98 failed>COM1
:done
