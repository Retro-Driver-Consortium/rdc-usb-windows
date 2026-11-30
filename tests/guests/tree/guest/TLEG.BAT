@echo off
rem TLEG.BAT - the guest side of the USB Tree's readings on Windows 98 SE
rem and ME (README.md). Put on the medium as E0LEG.BAT and run by
rem tests/guests/guest/E0POLL.BAT at every Windows start, %1 the medium's
rem drive letter. One phase a start, by the marker files in C:\E0.
set XC=%1
if exist C:\E0\P4.ON goto again
if exist C:\E0\P3.ON goto ph3
if exist C:\E0\P2.ON goto ph2

echo x>C:\E0\P2.ON
echo E0 PHASE 1 install>COM1
start /w cscript //nologo %XC%:\M9VER.VBS C:\E0\CURVER.TXT
call %XC%:\E0SEND.BAT os C:\E0\CURVER.TXT
echo E0 RUN install>COM1
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /notray /log C:\E0\INSTALL.LOG>C:\E0\INSTALL.TXT
call %XC%:\E0EXIT.BAT install
call %XC%:\E0SEND.BAT install C:\E0\INSTALL.LOG
call %XC%:\E0NAP.BAT xxx
goto off

rem The devices' first plug: Windows installs each one's driver.
:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 devices>COM1
echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
echo E0 WANT plug hub>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
echo E0 WANT plug hmouse>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\TV9.BAT first RAND1.BIN
goto off

:ph3
echo x>C:\E0\P4.ON
echo E0 PHASE 3 tree>COM1
if exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUXHCI.SYS echo E0 CHECK driver-file PASS>COM1
if not exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUXHCI.SYS echo E0 CHECK driver-file FAIL no RDCUXHCI.SYS in SYSTEM32\DRIVERS>COM1
copy %XC%:\TRUN.VBS C:\E0\TRUN.VBS>NUL
set XO=
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set XO=%%d
echo E0 NOTE out disk %XO%>COM1
md C:\E0\W
md C:\E0\A1
md C:\E0\A2
C:
cd \E0\W
echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug hub>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug hmouse>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\TV9.BAT before RAND2.BIN
%XC%:\E0CM.EXE find PCI\VEN_1B36&DEV_000D>C:\E0\CTL.TXT
%XC%:\E0CM.EXE find USB\VID_46F4&PID_0001>C:\E0\STK.TXT
%XC%:\E0CM.EXE find PCI\VEN_8086&DEV_7000>C:\E0\ISA.TXT
call %XC%:\E0SEND.BAT ctl C:\E0\CTL.TXT
call %XC%:\E0SEND.BAT stk C:\E0\STK.TXT
call %XC%:\E0SEND.BAT isa C:\E0\ISA.TXT
start /w regedit /e C:\E0\CTLREG.REG "HKEY_LOCAL_MACHINE\Enum\PCI"
call %XC%:\E0SEND.BAT ctlreg C:\E0\CTLREG.REG

call %XC%:\TR9.BAT report1 none /report %XO%:\REP1.TXT
call %XC%:\TR9.BAT snapshot1 box /snapshot TS1
call %XC%:\TR9.BAT probe box /probe
call %XC%:\TR9.BAT counters box /snaptest -selftest-counters
call %XC%:\TR9.BAT acpi1 box /acpi C:\E0\A1
copy C:\E0\A1\*.* %XO%:\>NUL

call %XC%:\TR9.BAT rst-noid box /restart id~PCI\VEN_FFFF
call %XC%:\TR9.BAT rst-notours box /restart id~@ISA
call %XC%:\TR9.BAT rst-stick box /restart id~@CTL
call %XC%:\TV9.BAT refused RAND3.BIN
call %XC%:\TR9.BAT eject1 box /eject id~@STK
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xxx
call %XC%:\TR9.BAT rst-cancel cancel /restart id~@CTL
call %XC%:\TR9.BAT rst-1 confirm /restart id~@CTL
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\TV9.BAT rst1 RAND4.BIN
call %XC%:\TR9.BAT report2 none /report %XO%:\REP2.TXT
call %XC%:\TR9.BAT snapshot2 box /snapshot TS2

call %XC%:\TR9.BAT eject2 box /eject id~@STK
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xxx
call %XC%:\TR9.BAT set-acpi-0 box /set RdcUsbAcpiTables~0
call %XC%:\TR9.BAT rst-2 confirm /restart id~@CTL
call %XC%:\E0NAP.BAT xxx
call %XC%:\TR9.BAT acpi2 box /acpi C:\E0\A2
dir C:\E0\A2>C:\E0\DIR.TXT
call %XC%:\E0SEND.BAT acpi2-folder C:\E0\DIR.TXT
call %XC%:\TR9.BAT set-acpi-d box /set RdcUsbAcpiTables~default
call %XC%:\TV9.BAT rst2

regedit /s %XC%:\TQS.REG
start C:\RDCUSB\RDCUTR32.EXE
call %XC%:\E0NAP.BAT xxxxxx
echo E0 WANT winrestart win>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
echo E0 WANT plug stick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\TV9.BAT win RAND5.BIN
echo E0 WANT quicksave qs>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
start /w cscript //nologo %XC%:\TQS.VBS %XO%
call %XC%:\E0SEND.BAT quicksave C:\E0\QS.TXT
echo E0 WANT pmem all>COM1
call %XC%:\E0NAP.BAT xx
copy C:\E0\W\*.* %XO%:\>NUL
%XC%:\E0CM.EXE tree>%XO%:\TREE.TXT
call %XC%:\E0NAP.BAT xxx
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
