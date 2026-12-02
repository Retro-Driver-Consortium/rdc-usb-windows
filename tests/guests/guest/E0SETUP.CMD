@echo off
rem E0SETUP.CMD - once per guest, on Windows 2000 to 7 (run_e0.py types it
rem into Start, Run): the poller to C:\E0, started at every logon with no
rem window by E0RUN.VBS (a Run value on 2000 and XP, an elevated logon task
rem on Vista and 7, so that no elevation prompt stops it), AutoRun off for
rem every drive, and on Vista and 7 the policy that keeps the Found New
rem Hardware dialog away. On Vista and 7 also, for the logged-on user: the
rem foreground lock off (ForegroundLockTimeout 0), so that a program of
rem the windowless, elevated poller may bring a box forward, where the
rem host's keys reach it (tests/guests/tree/guest/TRUN.VBS; on 7 a box
rem was still read without the focus); no screen saver; and the AC
rem display, sleep and hibernation timeouts of the active power scheme at never,
rem so that a box the host waits for is not on a blanked screen. These are
rem user and power settings, not the product's. 2000 has no reg.exe and no
rem shutdown.exe: there the
rem values come from E0SETNT.REG and E0OFF.VBS is copied for the shut down.
rem %1 is the medium's drive letter.
rem Adapted from xHCI98's scripts/vm-matrix/leg/XHSETUP.CMD.
setlocal
if "%~1"=="" goto usage
if not exist C:\E0\NUL md C:\E0
copy /y %1:\E0POLL.CMD C:\E0\E0POLL.CMD >NUL
if not exist C:\E0\E0POLL.CMD goto fail
copy /y %1:\E0OFF.VBS C:\E0\E0OFF.VBS >NUL
copy /y %1:\E0RUN.VBS C:\E0\E0RUN.VBS >NUL
if not exist C:\E0\E0RUN.VBS goto fail
if exist %SystemRoot%\system32\reg.exe goto hasreg
regedit /s %1:\E0SETNT.REG
if errorlevel 1 goto fail
goto said
:hasreg
ver | findstr /c:" 6." /c:" 10." >NUL
if not errorlevel 1 goto nt6
rem Windows 10 (the matrix's 1064pc) as Vista and 7.
ver | find " 10." >NUL
if not errorlevel 1 goto nt6
reg add "HKLM\Software\Microsoft\Windows\CurrentVersion\Run" /v E0LEG /t REG_SZ /d "wscript.exe C:\E0\E0RUN.VBS" /f >NUL
if errorlevel 1 goto fail
goto ok
:nt6
rem A logon task is due from the moment it is made; a guest whose clock
rem starts at a fixed time would log on before it at every later start, so
rem it is made with the clock set back for an instant.
set "XD="
for /f "tokens=2" %%d in ('date /t') do set "XD=%%d"
date 01-01-2020
schtasks /create /tn E0LEG /tr "wscript.exe C:\E0\E0RUN.VBS" /sc onlogon /rl highest /f >NUL
set "XE=%ERRORLEVEL%"
if defined XD date %XD%
if not "%XE%"=="0" goto fail
reg add "HKLM\Software\Policies\Microsoft\Windows\DeviceInstall\Settings" /v SuppressNewHWUI /t REG_DWORD /d 1 /f >NUL
reg add "HKCU\Control Panel\Desktop" /v ForegroundLockTimeout /t REG_DWORD /d 0 /f >NUL
if errorlevel 1 goto fail
reg add "HKCU\Control Panel\Desktop" /v ScreenSaveActive /t REG_SZ /d 0 /f >NUL
powercfg -change -monitor-timeout-ac 0 >NUL 2>&1
powercfg -change -standby-timeout-ac 0 >NUL 2>&1
powercfg -change -hibernate-timeout-ac 0 >NUL 2>&1
if exist "%~1:\QXL\qxl.inf" (
    call :stageqxl "%~1:\QXL\qxl.inf"
    if errorlevel 1 goto fail
)
:ok
reg add "HKLM\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer" /v NoDriveTypeAutoRun /t REG_DWORD /d 255 /f >NUL
:said
echo E0 SETUP OK nt>COM1
goto end
:fail
echo E0 SETUP FAIL nt>COM1
goto end
:usage
echo usage: E0SETUP.CMD drive-letter
goto end
:stageqxl
rem Stage the signed package before the power rig changes the VGA device.
pnputil.exe -a "%~1" >C:\E0\QXL.TXT 2>&1
set "QE=%ERRORLEVEL%"
>COM1 echo E0 QXL STAGE %QE%
type C:\E0\QXL.TXT >COM1
exit /b %QE%
:end
