@echo off
rem windows scratch medium tag: explicit paths, no assumed system folder.
dir /s %1\INF\OTHER >%2\OTHER.TXT
call %3\E0SEND.BAT other-%4 %2\OTHER.TXT
dir %1\SYSTEM\IOSUBSYS >%2\IOS.TXT
call %3\E0SEND.BAT ios-%4 %2\IOS.TXT
if exist %2\ENUM.REG del %2\ENUM.REG
start /w regedit /e %2\ENUM.REG HKEY_LOCAL_MACHINE\Enum
call %3\E0SEND.BAT enum-%4 %2\ENUM.REG
if exist %2\CLASS.REG del %2\CLASS.REG
start /w regedit /e %2\CLASS.REG HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class
call %3\E0SEND.BAT class-%4 %2\CLASS.REG
if exist %2\DYN.REG del %2\DYN.REG
start /w regedit /e %2\DYN.REG "HKEY_DYN_DATA\Config Manager\Enum"
call %3\E0SEND.BAT dyn-%4 %2\DYN.REG
