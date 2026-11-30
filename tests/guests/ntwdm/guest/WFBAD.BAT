@echo off
rem WFBAD.BAT FILE ID - Windows 98: the test device ID removed with no
rem query, the copy D:\FILE put in place of the test driver's file, the root
rem enumerated again, so that Windows 98 loads that copy for the device
rem (wdm98fe.py); then the test driver's log and the configuration manager's
rem devnodes, on COM1 between RD lines. regedit is a Windows program, which
rem the box does not wait for unless started with START /W; the first dump
rem is only a wait (CHOICE /T did not time out in the first edition's box
rem under -icount).
echo RD STEP-BEGIN bad %1>COM1
C:\WINDOWS\RDCUWCTL.EXE cmr %2>COM1
copy D:\%1 C:\WINDOWS\SYSTEM32\DRIVERS\RDCUWTST.SYS > NUL
if errorlevel 1 echo RD copy failed>COM1
C:\WINDOWS\RDCUWCTL.EXE cmenum>COM1
start /w regedit /e C:\WFDYN0.REG "HKEY_DYN_DATA\Config Manager\Enum"
C:\WINDOWS\RDCUWCTL.EXE log>COM1
start /w regedit /e C:\WFDYN.REG "HKEY_DYN_DATA\Config Manager\Enum"
echo RD LOG-BEGIN dyn>COM1
type C:\WFDYN.REG>COM1
echo RD LOG-END dyn>COM1
echo RD STEP-END bad>COM1
