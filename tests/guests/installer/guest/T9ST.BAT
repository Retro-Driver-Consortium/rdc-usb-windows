@echo off
rem T9ST.BAT name - Windows 98 SE and ME (TLEG9.BAT; %XC% is the medium's
rem drive letter): the Thunderbolt parts as one log under tb-name, a
rem section each: XHCIPFW's static-VxD value and the step's values in
rem Services\VxD\RDCUPFW (E0VAL.VBS; StaticVxD and the dwords and version
rem alone: Start and the records are binary), followed by the line pfw-read
rem where the reader left its file (a value not there is a file with no
rem line), the install folder and the image files in SYSTEM and
rem SYSTEM\VMM32. A folder not there is sent as the line File Not Found:
rem dir prints its message to the screen, not the file; the test is on a
rem line of its own, apart from any redirect.
if exist C:\E0\T.TXT del C:\E0\T.TXT
echo --- pfw>>C:\E0\T.TXT
if exist C:\E0\V.TXT del C:\E0\V.TXT
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\V.TXT System\CurrentControlSet\Services\VxD\RDCUPFW StaticVxD RdcUsbPfwResult RdcUsbPfwClosed RdcUsbPfwRefused RdcUsbPfwParked RdcUsbPfwAcross RdcUsbPfwBarsInside RdcUsbPfwFunctions RdcUsbPfwXhciHigh RdcUsbPfwVersion
if exist C:\E0\V.TXT type C:\E0\V.TXT>>C:\E0\T.TXT
if exist C:\E0\V.TXT echo pfw-read>>C:\E0\T.TXT
echo --- install folder>>C:\E0\T.TXT
if exist C:\RDCUSB\NUL goto tbdir
echo File Not Found>>C:\E0\T.TXT
goto tbdone
:tbdir
dir /s /b C:\RDCUSB>>C:\E0\T.TXT
:tbdone
echo --- system>>C:\E0\T.TXT
dir /b C:\WINDOWS\SYSTEM\RDCU*.*>>C:\E0\T.TXT
dir /b C:\WINDOWS\SYSTEM\VMM32\RDCU*.*>>C:\E0\T.TXT
rem ME's dir /b says nothing on stdout where nothing matches (98 SE says File not found): the marker then
if not exist C:\WINDOWS\SYSTEM\RDCU*.* if not exist C:\WINDOWS\SYSTEM\VMM32\RDCU*.* echo File not found>>C:\E0\T.TXT
call %XC%:\E0SEND.BAT tb-%1 C:\E0\T.TXT
