@echo off
rem BLEG9.BAT - the guest side of the install and the update by hand on
rem Windows 98 SE and ME (tests/guests/byhand9x/README.md). Put on the
rem medium as E0LEG.BAT and run by tests/guests/guest/E0POLL.BAT at every
rem Windows start, %1 the medium's drive letter. The family folder is the
rem medium's PKG, the update folder PKG2. The host drives the hardware
rem wizard by keys; this file only reports, on COM1.
rem
rem   phase 1  after the wizard from PKG (the poller starts once the wizard
rem            has ended): the driver file and the registry read
rem   phase 2  cold start: the same read, a keyboard and a stick; then
rem            "E0 WANT update" and a wait while the host updates the driver
rem            from PKG2 by Device Manager's own wizard; the INF folder
rem            listed, and its INFs' DriverVer lines sent, before and after
rem   phase 3  cold start after the update: the same read, a keyboard and a
rem            stick; END
set XC=%1
if exist C:\E0\P5.ON goto again
if exist C:\E0\P4.ON goto ph4
if exist C:\E0\P3.ON goto ph3
if exist C:\E0\P2.ON goto ph2

echo x>C:\E0\P2.ON
echo E0 PHASE 1 install by hand>COM1
ver>C:\E0\VER.TXT
call %XC%:\E0SEND.BAT ver C:\E0\VER.TXT
start /w cscript //nologo %XC%:\M9VER.VBS C:\E0\CURVER.TXT
call %XC%:\E0SEND.BAT os C:\E0\CURVER.TXT
dir %XC%:\PKG>C:\E0\PKG.TXT
call %XC%:\E0SEND.BAT pkg-folder C:\E0\PKG.TXT
call %XC%:\BREAD.BAT install
call %XC%:\RDSNAP.BAT %XC% installed
goto off

:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 read>COM1
call %XC%:\BREAD.BAT first
call %XC%:\RDSNAP.BAT %XC% boot1
if exist %XC%:\ROLLBACK.ON call %XC%:\E0SEND.BAT boot1-enum-pci C:\RDC\ENUMPCI.REG
if exist %XC%:\ROLLBACK.ON call %XC%:\E0SEND.BAT boot1-class-usb C:\RDC\CLSUSB.REG
echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E0WKBD.BAT kbd
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT stick xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND1.BIN
dir C:\WINDOWS\INF\OTHER>C:\E0\OTHER1.TXT
call %XC%:\E0SEND.BAT inf-other-before C:\E0\OTHER1.TXT
call %XC%:\BDVER.BAT C:\E0\DV1.TXT
call %XC%:\E0SEND.BAT inf-driverver-before C:\E0\DV1.TXT
echo E0 WANT update>COM1
rem Ten minutes for the host to open Device Manager and walk the update
rem wizard from PKG2 (the host says so in host.log; the poller goes on).
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
dir C:\WINDOWS\INF\OTHER>C:\E0\OTHER2.TXT
call %XC%:\E0SEND.BAT inf-other-after C:\E0\OTHER2.TXT
rem The host decides whether the INF changed, from the DriverVer lines.
call %XC%:\BDVER.BAT C:\E0\DV2.TXT
call %XC%:\E0SEND.BAT inf-driverver-after C:\E0\DV2.TXT
call %XC%:\BREAD.BAT update
call %XC%:\RDSNAP.BAT %XC% updated
goto off

:ph3
echo x>C:\E0\P4.ON
echo E0 PHASE 3 after the update>COM1
call %XC%:\BREAD.BAT second
call %XC%:\RDSNAP.BAT %XC% boot2
if exist %XC%:\ROLLBACK.ON call %XC%:\E0SEND.BAT boot2-enum-pci C:\RDC\ENUMPCI.REG
if exist %XC%:\ROLLBACK.ON call %XC%:\E0SEND.BAT boot2-class-usb C:\RDC\CLSUSB.REG
echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E0WKBD.BAT kbd2
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT stick2 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND2.BIN
if not exist %XC%:\ROLLBACK.ON goto endread
echo E0 WANT rollback>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
goto off

:ph4
echo x>C:\E0\P5.ON
if not exist %XC%:\ROLLBACK.ON goto again
echo E0 PHASE 4 after manual rollback>COM1
call %XC%:\BREAD.BAT rollback
call %XC%:\RDSNAP.BAT %XC% boot3
if exist %XC%:\ROLLBACK.ON call %XC%:\E0SEND.BAT boot3-enum-pci C:\RDC\ENUMPCI.REG
if exist %XC%:\ROLLBACK.ON call %XC%:\E0SEND.BAT boot3-class-usb C:\RDC\CLSUSB.REG
echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E0WKBD.BAT kbd3
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT stick3 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND1.BIN
:endread
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
:end
