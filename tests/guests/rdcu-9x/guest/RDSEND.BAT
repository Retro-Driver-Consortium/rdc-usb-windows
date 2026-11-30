@echo off
rem RDSEND.BAT name file - a file on COM1 between RD LOG lines (the form of
rem tests/guests/guest/E0SEND.BAT).
if not exist %2 goto none
echo RD LOG-BEGIN %1>COM1
type %2>COM1
echo.>COM1
echo RD LOG-END %1>COM1
goto end
:none
echo RD LOG-MISSING %1 %2>COM1
:end
