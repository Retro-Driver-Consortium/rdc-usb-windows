@echo off
rem CMLEG9.BAT drive step - one step of a connection manager leg on Windows 98 SE and ME.
rem Typed into Start, Run as D:\CMLEG9.BAT D copy (the medium is drive D, or E).
rem   copy   the INF and the image copied to C:\RDCUCM, the INF also into the system INF folder
rem   snap   the configuration manager devnodes on COM1 between CM SNAP BEGIN and CM SNAP END
rem   off    shut down
rem Every line the host reads begins with "CM ". Windows 9x has no errorlevel variable.
if "%2"=="copy" goto copy
if "%2"=="snap" goto snap
if "%2"=="snapu" goto snapu
if "%2"=="off" goto off
echo CM ERROR unknown step %2 >COM1
goto end
:copy
echo CM COPY BEGIN >COM1
if not exist C:\RDCUCM\NUL md C:\RDCUCM
xcopy %1:\CM\*.* C:\RDCUCM\ /y
if errorlevel 1 goto cfail
copy %1:\CM\RDCUCM.INF %windir%\INF\
if not exist %windir%\INF\RDCUCM.INF goto cfail
echo CM INST copy errorlevel 0 >COM1
goto cdone
:cfail
echo CM INST copy errorlevel 1 >COM1
:cdone
echo CM COPY END >COM1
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
type C:\RDCUCM\DYN%3.REG>COM1
echo CM SNAPU %3 END >COM1
goto end
:off
rundll32.exe shell32.dll,SHExitWindowsEx 1
:end
