@echo off
rem WTDIAG.BAT - Windows 98 SE: the configuration manager's devnodes and the
rem test device's registry entries on COM1, to read why a driver did not load.
regedit /e C:\WTDYN.REG "HKEY_DYN_DATA\Config Manager\Enum"
regedit /e C:\WTENUM.REG "HKEY_LOCAL_MACHINE\Enum\Root\RDCUWTST"
regedit /e C:\WTCLS.REG "HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\RdcuTest"
echo RD LOG-BEGIN diag>COM1
type C:\WTENUM.REG>COM1
type C:\WTCLS.REG>COM1
type C:\WTDYN.REG>COM1
echo RD LOG-END diag>COM1
