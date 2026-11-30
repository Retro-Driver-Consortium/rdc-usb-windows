@echo off
rem U9UP.BAT name - Windows 98 SE and ME: what the upgrade's first stage
rem writes and changes, to COM1 under the name (UPLEG9.BAT; %XC% is the
rem medium's drive letter). Named values only, by E0VAL.VBS: the journal's
rem head, the result, the trigger's RunServices value, the Tree's value at
rem login, xHCI98's uninstall entry, DevicePath, XHCIPFW.VXD's StaticVxD
rem (design record 0056, section 8, step 8); the boot marker; the
rem device tree (E0CM.EXE); and as exported by REGEDIT, HKLM\Enum\PCI and
rem the USB class's driver keys, which hold each controller's binding (the
rem device's Driver value, that key's NTMPDriver). C:\E0\TRIG.ON is left
rem where the trigger's value is there.
if exist C:\E0\U.TXT del C:\E0\U.TXT
if exist C:\E0\TRIG.ON del C:\E0\TRIG.ON
echo --- journal>>C:\E0\U.TXT
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\V.TXT Software\RdcUsb\Upgrade Head Why
type C:\E0\V.TXT>>C:\E0\U.TXT
echo --- result>>C:\E0\U.TXT
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\V.TXT Software\RdcUsb\UpgradeResult Result
type C:\E0\V.TXT>>C:\E0\U.TXT
echo --- marker>>C:\E0\U.TXT
if exist C:\WINDOWS\RDCUUPG.BOT echo present>>C:\E0\U.TXT
if not exist C:\WINDOWS\RDCUUPG.BOT echo absent>>C:\E0\U.TXT
echo --- trigger>>C:\E0\U.TXT
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\V.TXT Software\Microsoft\Windows\CurrentVersion\RunServices "RDC USB Upgrade"
type C:\E0\V.TXT>>C:\E0\U.TXT
find "RDC USB Upgrade" C:\E0\V.TXT>NUL
rem Not "if not errorlevel 1 echo x>TRIG.ON": COMMAND.COM makes the file
rem before it tests the IF (UPLEG9.BAT, phase 2).
if errorlevel 1 goto u9trig
echo x>C:\E0\TRIG.ON
:u9trig
echo --- run>>C:\E0\U.TXT
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\V.TXT Software\Microsoft\Windows\CurrentVersion\Run "xHCI98 USB Tree" "RDC USB Tree"
type C:\E0\V.TXT>>C:\E0\U.TXT
echo --- uninstall>>C:\E0\U.TXT
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\V.TXT Software\Microsoft\Windows\CurrentVersion\Uninstall\xhci98 DisplayName DisplayVersion UninstallString
type C:\E0\V.TXT>>C:\E0\U.TXT
echo --- devicepath>>C:\E0\U.TXT
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\V.TXT Software\Microsoft\Windows\CurrentVersion DevicePath
type C:\E0\V.TXT>>C:\E0\U.TXT
echo --- pfw>>C:\E0\U.TXT
rem The reader makes its output file whether or not a value is there, so
rem the earlier reading's file is removed first and the section says, on
rem its last line, that this run's reader made one (upg_eval.py reads no
rem absence without it).
if exist C:\E0\V.TXT del C:\E0\V.TXT
rem A file that could not be removed leaves the section with no marker.
if exist C:\E0\V.TXT goto u9nopfw
start /w cscript //nologo %XC%:\E0VAL.VBS C:\E0\V.TXT System\CurrentControlSet\Services\VxD\XHCIPFW StaticVxD
type C:\E0\V.TXT>>C:\E0\U.TXT
if exist C:\E0\V.TXT echo pfw-read>>C:\E0\U.TXT
:u9nopfw
echo --- files>>C:\E0\U.TXT
dir /b C:\WINDOWS\SYSTEM32\DRIVERS\XHCI*.* >>C:\E0\U.TXT
dir /b C:\WINDOWS\SYSTEM32\DRIVERS\RDCU*.* >>C:\E0\U.TXT
dir /b C:\WINDOWS\SYSTEM\RDCUF*.EXE >>C:\E0\U.TXT
call %XC%:\E0SEND.BAT up-%1 C:\E0\U.TXT
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-%1 C:\E0\TREE.TXT
if exist C:\E0\ENUM.REG del C:\E0\ENUM.REG
start /w regedit /e C:\E0\ENUM.REG HKEY_LOCAL_MACHINE\Enum\PCI
call %XC%:\E0SEND.BAT enum-%1 C:\E0\ENUM.REG
if exist C:\E0\CLS.REG del C:\E0\CLS.REG
start /w regedit /e C:\E0\CLS.REG HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\USB
call %XC%:\E0SEND.BAT class-%1 C:\E0\CLS.REG
