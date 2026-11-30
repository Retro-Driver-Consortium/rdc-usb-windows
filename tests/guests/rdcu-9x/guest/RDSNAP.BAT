@echo off
rem RDSNAP.BAT drive name - what the guest holds now, on COM1 under the
rem given name: the system's version, the device registry (HKLM\Enum),
rem the USB class's driver keys, the configuration manager's devnodes with
rem their status and problem (HKEY_DYN_DATA), the driver folder, the INF
rem folders and the system's own USB files. %1 is the medium's letter.
if not exist C:\RDC\NUL md C:\RDC
echo RD SNAP %2 begin>COM1
ver>C:\RDC\VER.TXT
call %1:\RDSEND.BAT %2-ver C:\RDC\VER.TXT
rem Only named values are read, by Windows Scripting Host. The CurrentVersion
rem key holds the product key and is never exported. Windows 95 has no WSH:
rem there the version is the ver line above and the rest is not read.
if exist %windir%\cscript.exe goto wsh
if exist %windir%\command\cscript.exe goto wsh
echo not read: no Windows Scripting Host>C:\RDC\CURVER.TXT
goto curver
:wsh
start /w cscript //nologo %1:\RDVAL.VBS C:\RDC\CURVER.TXT Software\Microsoft\Windows\CurrentVersion VersionNumber ProductName SubVersionNumber
:curver
call %1:\RDSEND.BAT %2-curver C:\RDC\CURVER.TXT
start /w regedit /e C:\RDC\ENUMPCI.REG HKEY_LOCAL_MACHINE\Enum\PCI
call %1:\RDSEND.BAT %2-enum-pci C:\RDC\ENUMPCI.REG
start /w regedit /e C:\RDC\ENUMUSB.REG HKEY_LOCAL_MACHINE\Enum\USB
call %1:\RDSEND.BAT %2-enum-usb C:\RDC\ENUMUSB.REG
start /w regedit /e C:\RDC\ENUMSTO.REG HKEY_LOCAL_MACHINE\Enum\USBSTOR
call %1:\RDSEND.BAT %2-enum-usbstor C:\RDC\ENUMSTO.REG
start /w regedit /e C:\RDC\ENUMHID.REG HKEY_LOCAL_MACHINE\Enum\HID
call %1:\RDSEND.BAT %2-enum-hid C:\RDC\ENUMHID.REG
start /w regedit /e C:\RDC\CLSUSB.REG HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\USB
call %1:\RDSEND.BAT %2-class-usb C:\RDC\CLSUSB.REG
start /w regedit /e C:\RDC\DYN.REG "HKEY_DYN_DATA\Config Manager\Enum"
call %1:\RDSEND.BAT %2-dyn C:\RDC\DYN.REG
dir C:\WINDOWS\SYSTEM32\DRIVERS>C:\RDC\DRV.TXT
call %1:\RDSEND.BAT %2-drivers C:\RDC\DRV.TXT
dir C:\WINDOWS\INF\OTHER>C:\RDC\OTHER.TXT
call %1:\RDSEND.BAT %2-inf-other C:\RDC\OTHER.TXT
dir C:\WINDOWS\SYSTEM\*.VXD>C:\RDC\VXD.TXT
dir C:\WINDOWS\SYSTEM\IOSUBSYS>>C:\RDC\VXD.TXT
call %1:\RDSEND.BAT %2-system C:\RDC\VXD.TXT
echo RD SNAP %2 end>COM1
cls
