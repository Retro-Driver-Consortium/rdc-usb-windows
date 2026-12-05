@echo off
rem CMLEG9.BAT drive step - one step of a connection manager leg on Windows 98 SE and ME.
rem Typed into Start, Run as D:\CMLEG9.BAT D copy (the medium is drive D, or E).
rem   copy   the INF and the image copied to C:\RDCUCM, the INF also into the system INF folder
rem   snap   the configuration manager devnodes on COM1 between CM SNAP BEGIN and CM SNAP END
rem   off    shut down
rem Every line the host reads begins with "CM ". Windows 9x has no errorlevel variable.
if "%2"=="stageg3" goto stageg3
if "%2"=="line" goto line
if "%2"=="diag" goto diag
if "%2"=="copy" goto copy
if "%2"=="nhidel" goto nhidel
if "%2"=="image" goto image
if "%2"=="nvdrv" goto nvdrv
if "%2"=="nvchk" goto nvchk
if "%2"=="snap" goto snap
if "%2"=="snapu" goto snapu
if "%2"=="off" goto off
echo CM ERROR unknown step %2 >COM1
goto end
:stageg3
rem Prepare the package INF and the 98 SE static VxD for the next boot.
echo CM COPY BEGIN >COM1
if not exist C:\RDCUCM\NUL md C:\RDCUCM
xcopy %1:\CM\*.* C:\RDCUCM\ /y
if errorlevel 1 goto cfail
copy %1:\CM\RDCUCM.INF %windir%\INF\
if errorlevel 1 goto cfail
copy %1:\CM\RDCUXHCI.INF %windir%\INF\
if errorlevel 1 goto cfail
if not exist %1:\PFW.REG goto g3done
copy %1:\RDCUPFWQ.VXD %windir%\SYSTEM\RDCUPFW.VXD
if errorlevel 1 goto cfail
start /w regedit /s %1:\PFW.REG
:g3done
echo CM INST copy errorlevel 0 >COM1
goto cdone
:line
echo CM REG line BEGIN >COM1
if exist C:\RDCUCM\PFW.REG del C:\RDCUCM\PFW.REG
start /w regedit /e C:\RDCUCM\PFW.REG "HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\VxD\RDCUPFW"
if exist C:\RDCUCM\PFW.REG type C:\RDCUCM\PFW.REG>COM1
echo CM REG line END >COM1
call %1:\CMLEG9.BAT %1 snapu line
goto end
:diag
echo CM REG %3 BEGIN >COM1
if exist C:\RDCUCM\BRDIAG.REG del C:\RDCUCM\BRDIAG.REG
start /w regedit /e C:\RDCUCM\BRDIAG.REG "HKEY_LOCAL_MACHINE\Enum\PCI"
if exist C:\RDCUCM\BRDIAG.REG type C:\RDCUCM\BRDIAG.REG>COM1
echo CM REG %3 END >COM1
goto end
:copy
echo CM COPY BEGIN >COM1
if not exist C:\RDCUCM\NUL md C:\RDCUCM
xcopy %1:\CM\*.* C:\RDCUCM\ /y
if errorlevel 1 goto cfail
if exist %windir%\INF\RDCUCM.INF del %windir%\INF\RDCUCM.INF
copy %1:\CM\RDCUCM.INF %windir%\INF\RDCUCM.INF
if not exist %windir%\INF\RDCUCM.INF goto cfail
rem X18: the endpoints' driverless test INF, so PCI.VXD starts them and places their BARs.
if exist %1:\CM\X18EP.INF copy %1:\CM\X18EP.INF %windir%\INF\X18EP.INF
if "%3"=="nhidel" if not exist %windir%\INF\X18EP.INF goto cfail
if exist %1:\CM\NVMEW9X.INF copy %1:\CM\NVMEW9X.INF %windir%\INF\NVMEW9X.INF
if exist %1:\CM\NVMEW9X.INF copy %1:\CM\NVMEW9X.MPD %windir%\INF\NVMEW9X.MPD
if exist %1:\CM\NVMEW9X.INF copy %1:\CM\NVMEWVSD.VXD %windir%\INF\NVMEWVSD.VXD
echo CM INST copy errorlevel 0 >COM1
rem X18: "copy nhidel" also forgets the NHI devnode (the :nhidel step below).
if "%3"=="nhidel" call %1:\CMLEG9.BAT %1 nhidel
goto cdone
:cfail
echo CM INST copy errorlevel 1 >COM1
:cdone
echo CM COPY END >COM1
goto end
:nvdrv
vol %3: | find "NV34DATA" >NUL
if errorlevel 1 goto end
echo CM NVCHK data drive %3 >COM1
if exist %3:\NVT.BIN del %3:\NVT.BIN
if exist %3:\NVT2.BIN del %3:\NVT2.BIN
copy %windir%\SYSTEM\IOSUBSYS\NVMEW9X.MPD %3:\NVT.BIN >NUL
fc /b %windir%\SYSTEM\IOSUBSYS\NVMEW9X.MPD %3:\NVT.BIN >COM1
copy %windir%\SYSTEM\IOSUBSYS\NVMEW9X.MPD %3:\NVT2.BIN >NUL
fc /b %3:\NVT.BIN %3:\NVT2.BIN >COM1
dir %3: >COM1
goto end
:nvchk
echo CM NVCHK BEGIN %3 >COM1
for %%d in (C D E F G H I J K L) do vol %%d: >COM1
for %%d in (E F G H I J K L) do call %1:\CMLEG9.BAT %1 nvdrv %%d
if exist %windir%\SYSTEM\IOSUBSYS\NVMEW9X.MPD echo CM NVCHK mpd-in-iosubsys >COM1
echo CM NVCHK END %3 >COM1
goto end
:nhidel
rem X18 only: forget the ASM4242 NHI devnode that a first boot left without a driver (Problem 28;
rem Windows 98 does not offer the wizard again for a node it already holds), so that the next
rem boot finds the device new and the wizard installs from the staged INF.
echo CM NHIDEL BEGIN >COM1
if not exist C:\RDCUCM\NUL md C:\RDCUCM
echo REGEDIT4>C:\RDCUCM\NHIDEL.REG
echo.>>C:\RDCUCM\NHIDEL.REG
echo [-HKEY_LOCAL_MACHINE\Enum\PCI\VEN_1B21&DEV_2425&SUBSYS_24211B21&REV_01]>>C:\RDCUCM\NHIDEL.REG
echo.>>C:\RDCUCM\NHIDEL.REG
start /w regedit /s C:\RDCUCM\NHIDEL.REG
echo CM NHIDEL END >COM1
goto end
:image
echo CM IMAGE BEGIN >COM1
if not exist %windir%\SYSTEM32\DRIVERS\RDCUCM.SYS goto imagefail
fc /b %1:\CM\RDCUCM.SYS %windir%\SYSTEM32\DRIVERS\RDCUCM.SYS >NUL
if errorlevel 1 goto imagefail
echo CM INST image errorlevel 0 >COM1
goto imagedone
:imagefail
echo CM INST image errorlevel 1 >COM1
:imagedone
echo CM IMAGE END >COM1
goto end
:snap
echo CM SNAP BEGIN >COM1
if not exist C:\RDCUCM\NUL md C:\RDCUCM
if exist C:\RDCUCM\DYN.REG del C:\RDCUCM\DYN.REG
start /w regedit /e C:\RDCUCM\DYN.REG "HKEY_DYN_DATA\Config Manager\Enum"
type C:\RDCUCM\DYN.REG>COM1
echo CM SNAP END >COM1
goto end
:snapu
rem snapu TAG - the same snapshot with a tag in its markers, for a leg that reads the devnodes more
rem than once (the plug and the re-plug of the USB4 legs); the marker is "CM SNAPU TAG BEGIN/END".
echo CM SNAPU %3 BEGIN >COM1
if not exist C:\RDCUCM\NUL md C:\RDCUCM
if exist C:\RDCUCM\DYN%3.REG del C:\RDCUCM\DYN%3.REG
start /w regedit /e C:\RDCUCM\DYN%3.REG "HKEY_DYN_DATA\Config Manager\Enum"
if not exist C:\RDCUCM\DYN%3.REG goto snapufail
type C:\RDCUCM\DYN%3.REG>COM1
echo CM SNAPU %3 END >COM1
goto end
:snapufail
echo CM ERROR devnode export %3 was not created >COM1
goto end
:off
rundll32.exe shell32.dll,SHExitWindowsEx 1
:end
