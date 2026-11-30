@echo off
regedit /e C:\PFWDYN.REG "HKEY_DYN_DATA\Config Manager\Enum"
regedit /e C:\PFWPCI.REG "HKEY_LOCAL_MACHINE\Enum\PCI"
regedit /e C:\PFWKEY.REG "HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\VxD\RDCUPFW"
echo BEGIN DYN>COM1
type C:\PFWDYN.REG>COM1
echo BEGIN PCI>COM1
type C:\PFWPCI.REG>COM1
echo BEGIN KEY>COM1
if exist C:\PFWKEY.REG type C:\PFWKEY.REG>COM1
echo END>COM1
