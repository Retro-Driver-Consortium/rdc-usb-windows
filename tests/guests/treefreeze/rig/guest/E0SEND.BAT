@echo off
rem E0SEND.BAT name file - a file on COM1 between E0 LOG lines.
rem Taken from xHCI98's scripts/vm-matrix/leg/XHSEND.BAT.
if not exist %2 goto none
echo E0 LOG-BEGIN %1>COM1
type %2>COM1
echo.>COM1
echo E0 LOG-END %1>COM1
goto end
:none
echo E0 LOG-MISSING %1 %2>COM1
:end
