@echo off
rem BREAD.BAT name - the driver file and the driver named in the USB class's
rem driver keys, as E0 CHECK lines, then the device tree (COMMAND.COM has no
rem call to a label, so BLEG9.BAT calls this file).
if exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUXHCI.SYS echo E0 CHECK driver-file-%1 PASS>COM1
if not exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUXHCI.SYS echo E0 CHECK driver-file-%1 FAIL no RDCUXHCI.SYS in SYSTEM32\DRIVERS>COM1
if exist C:\E0\CLS.REG del C:\E0\CLS.REG
start /w regedit /e C:\E0\CLS.REG "HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\USB"
find /i "rdcuxhci" C:\E0\CLS.REG>NUL
if errorlevel 1 echo E0 CHECK class-key-%1 FAIL no rdcuxhci in the USB class keys>COM1
if not errorlevel 1 echo E0 CHECK class-key-%1 PASS>COM1
call %XC%:\M9SNAP.BAT %1
