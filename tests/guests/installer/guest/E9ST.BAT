@echo off
rem E9ST.BAT tag - binding exports and tree, using the matrix's readers.
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0EXIT.BAT tree-%1
call %XC%:\E0SEND.BAT tree-%1 C:\E0\TREE.TXT
if exist C:\E0\ENUM.REG del C:\E0\ENUM.REG
start /w regedit /e C:\E0\ENUM.REG HKEY_LOCAL_MACHINE\Enum\PCI
call %XC%:\E0SEND.BAT enum-%1 C:\E0\ENUM.REG
if exist C:\E0\CLS.REG del C:\E0\CLS.REG
start /w regedit /e C:\E0\CLS.REG HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\USB
call %XC%:\E0SEND.BAT class-%1 C:\E0\CLS.REG
echo --- inf>C:\E0\FILES.TXT
dir /s /b %windir%\INF>>C:\E0\FILES.TXT
echo --- drivers>>C:\E0\FILES.TXT
dir /b %windir%\SYSTEM32\DRIVERS>>C:\E0\FILES.TXT
echo --- install folder>>C:\E0\FILES.TXT
if exist C:\RDCUSB\NUL goto folder
echo absent>>C:\E0\FILES.TXT
goto done
:folder
dir /s /b C:\RDCUSB>>C:\E0\FILES.TXT
:done
call %XC%:\E0SEND.BAT files-%1 C:\E0\FILES.TXT
