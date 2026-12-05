@echo off
copy D:\VXD.BIN C:\WINDOWS\SYSTEM\RDCUMSBV.VXD
rundll32.exe setupx.dll,InstallHinfSection DefaultInstall 132 D:\MSBV.INF
echo INSTALLED>COM1
