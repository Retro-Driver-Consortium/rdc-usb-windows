@echo off
rem WSETUP.CMD - once per guest (the host types it into Start, Run): the
rem poller onto C:\WSTK, started at every logon with no window by WRUN.VBS
rem (a Run value, by WSET.REG: Windows 2000 has no reg.exe), AutoRun off;
rem then switched off. %1 is the medium's drive letter.
setlocal
if "%~1"=="" goto end
if not exist C:\WSTK\NUL md C:\WSTK
copy /y %1:\WPOLL.CMD C:\WSTK\WPOLL.CMD >NUL
copy /y %1:\WRUN.VBS C:\WSTK\WRUN.VBS >NUL
if not exist C:\WSTK\WRUN.VBS goto fail
regedit /s %1:\WSET.REG
if errorlevel 1 goto fail
echo R SETUP OK>COM1
%1:\WSTK.EXE off
goto end
:fail
echo R SETUP FAIL>COM1
:end
