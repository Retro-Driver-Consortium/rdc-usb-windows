@echo off
rem Run in the guest from the floppy (docs\testing\rdcu-nt-first-image.md).
rem   run 1   copies RDCUUSB.SYS to System32\drivers, installs the service
rem           rdcuusb with ntsvc.exe; merges A:\RDCUUSB.REG with regedit
rem           where the floppy holds it (NT 4.0) and exports the service's
rem           key to A:\PARAMS.REG; calls A:\REGSET.CMD and A:\SET.CMD
rem           where the floppy holds them (firstimage.py floppy); then
rem           writes RdcUsbDebugPort = 1016 (0x3F8, COM1, where the driver
rem           writes its log) and RdcUsbDebugLevel = 2 (LOG_INFO, WINUSB 1.4's
rem           default) under its Parameters key, and starts it with net start
rem   run 2   net stop, and the service's state again
rem Results go to A:\R1.TXT and A:\R2.TXT, each ending with a DONE line.
set NTSVC_LOG=A:\R%1.TXT
echo RUN %1 > A:\R%1.TXT
if "%1"=="2" goto two
ver >> A:\R1.TXT
copy A:\RDCUUSB.SYS %SystemRoot%\SYSTEM32\DRIVERS\RDCUUSB.SYS >> A:\R1.TXT
if errorlevel 1 echo COPY failed >> A:\R1.TXT
A:\NTSVC install rdcuusb \SystemRoot\System32\drivers\RDCUUSB.SYS
if exist A:\RDCUUSB.REG echo REGEDIT /s A:\RDCUUSB.REG >> A:\R1.TXT
if exist A:\RDCUUSB.REG start /wait regedit /s A:\RDCUUSB.REG
if exist A:\REGSET.CMD call A:\REGSET.CMD
if exist A:\SET.CMD call A:\SET.CMD
A:\NTSVC dword rdcuusb RdcUsbDebugPort 1016
A:\NTSVC dword rdcuusb RdcUsbDebugLevel 2
if exist A:\RDCUUSB.REG start /wait regedit /e A:\PARAMS.REG HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\rdcuusb
echo NET START rdcuusb >> A:\R1.TXT
net start rdcuusb >> A:\R1.TXT 2>&1
if errorlevel 1 echo NET START failed >> A:\R1.TXT
if not errorlevel 1 echo NET START ok >> A:\R1.TXT
A:\NTSVC query rdcuusb
goto end
:two
echo NET STOP rdcuusb >> A:\R2.TXT
net stop rdcuusb >> A:\R2.TXT 2>&1
if errorlevel 1 echo NET STOP failed >> A:\R2.TXT
if not errorlevel 1 echo NET STOP ok >> A:\R2.TXT
A:\NTSVC query rdcuusb
:end
echo DONE %1 >> A:\R%1.TXT
