@echo off
rem Run in the guest from the check floppy: remove N writes A:\RN.TXT.
rem remove 1 removes WINUSB 1.4 with the release's own usbinst /remove; remove 2,
rem after the restart, reads what is left: the service, the driver file.
set R=A:\R%1.TXT
echo REMOVE %1 > %R%
if "%1"=="1" usbinst /remove >> %R%
if "%1"=="1" goto end
if exist C:\USBNT\usbinst.exe C:\USBNT\usbinst /status >> %R%
if exist %SystemRoot%\System32\drivers\usbnt.sys echo USBNT.SYS PRESENT >> %R%
if not exist %SystemRoot%\System32\drivers\usbnt.sys echo USBNT.SYS ABSENT >> %R%
:end
echo REMOVEDONE >> %R%
