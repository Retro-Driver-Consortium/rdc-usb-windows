@echo off
set K=HKLM\Software\RdcUsb
set J=%K%\Class\Drivers\rdcuflpn
reg.exe query "%K%" /v InstallDir
if errorlevel 1 (echo WFJ InstallDir absent) else (echo WFJ InstallDir present)
reg.exe query "%J%" /v Selection
reg.exe query "%J%" /v Intent
if errorlevel 1 (echo WFJ Intent absent) else (echo WFJ Intent present)
