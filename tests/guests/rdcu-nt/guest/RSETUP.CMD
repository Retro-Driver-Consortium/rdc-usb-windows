@echo off
rem RSETUP.CMD - once per guest (run_rdcu.py types it into Start, Run, or
rem into an elevated command prompt on Vista and later): the poller to
rem C:\RDCU, started at every logon with no window by RRUN.VBS (a Run value
rem on 2000 and XP, an elevated logon task on Vista and later, so that no
rem elevation prompt stops it), AutoRun off; on Vista and later the policy
rem that keeps the Found New Hardware dialog away, and the package's
rem throwaway test certificate (PKG\rdcutest.cer) added to Root and
rem TrustedPublisher; on 64-bit Windows test-signing mode set on with
rem bcdedit, taking effect at the next start. What bcdedit showed before
rem and after goes to COM1. %1 is the medium's drive letter.
rem Adapted from tests/guests/guest/E0SETUP.CMD.
setlocal
if "%~1"=="" goto usage
set "XL=C:\RDCU"
if not exist %XL%\NUL md %XL%
copy /y %1:\RPOLL.CMD %XL%\RPOLL.CMD >NUL
copy /y %1:\RRUN.VBS %XL%\RRUN.VBS >NUL
if not exist %XL%\RRUN.VBS goto fail
if exist %SystemRoot%\system32\reg.exe goto hasreg
regedit /s %1:\RSETNT.REG
if errorlevel 1 goto fail
rem Windows 2000 is switched off from here, so its driver signing policy is set to
rem Ignore here (the second argument "ignore"), not through System Properties.
if /i "%~2"=="ignore" regedit /s %1:\RSIGN.REG
if /i "%~2"=="ignore" if errorlevel 1 goto fail
goto said
:hasreg
ver | find " 5." >NUL
if not errorlevel 1 goto nt5
set "XD="
for /f "tokens=2" %%d in ('date /t') do set "XD=%%d"
rem A logon task is due from the moment it is made; it is made with the
rem clock set back for an instant so that a guest whose clock starts
rem earlier still runs it (as E0SETUP.CMD).
date 01-01-2020
schtasks /create /tn RDCULEG /tr "wscript.exe C:\RDCU\RRUN.VBS" /sc onlogon /rl highest /f >NUL
set "XE=%ERRORLEVEL%"
if defined XD date %XD%
if not "%XE%"=="0" goto fail
reg add "HKLM\Software\Policies\Microsoft\Windows\DeviceInstall\Settings" /v SuppressNewHWUI /t REG_DWORD /d 1 /f >NUL
certutil -addstore -f Root %1:\PKG\rdcutest.cer >%XL%\CERT.TXT 2>&1
set "XT1=%ERRORLEVEL%"
certutil -addstore -f TrustedPublisher %1:\PKG\rdcutest.cer >>%XL%\CERT.TXT 2>&1
set "XT2=%ERRORLEVEL%"
>COM1 echo R NOTE certutil Root exit %XT1%, TrustedPublisher exit %XT2%
bcdedit /enum {current} >%XL%\BCD0.TXT 2>&1
call :send bcd-before %XL%\BCD0.TXT
if /i not "%PROCESSOR_ARCHITECTURE%"=="AMD64" goto nt6done
bcdedit /set testsigning on >%XL%\BCDSET.TXT 2>&1
>COM1 echo R NOTE bcdedit /set testsigning on exit %ERRORLEVEL%
bcdedit /enum {current} >%XL%\BCD1.TXT 2>&1
call :send bcd-after %XL%\BCD1.TXT
:nt6done
goto ok
:nt5
reg add "HKLM\Software\Microsoft\Windows\CurrentVersion\Run" /v RDCULEG /t REG_SZ /d "wscript.exe C:\RDCU\RRUN.VBS" /f >NUL
if errorlevel 1 goto fail
if exist %1:\EXPBOOT.TXT (
    rem Set this before the install start so XP boots with auto-restart off.
    reg add HKLM\SYSTEM\CurrentControlSet\Control\CrashControl /v AutoReboot /t REG_DWORD /d 0 /f >%XL%\XPCRASH.TXT 2>&1
    if errorlevel 1 (
        call :send xp-crash-control %XL%\XPCRASH.TXT
        goto fail
    )
    >COM1 echo R NOTE XP CrashControl AutoReboot set to 0
)
:ok
reg add "HKLM\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer" /v NoDriveTypeAutoRun /t REG_DWORD /d 255 /f >NUL
:said
if exist %1:\YSAVER.VBS (
    cscript //nologo %1:\YSAVER.VBS >%XL%\YSAVER.TXT 2>&1
    if errorlevel 1 (
        call :send screen-saver %XL%\YSAVER.TXT
        goto fail
    )
    >COM1 echo R NOTE screen saver disabled for the next logon
)
echo R SETUP OK>COM1
rem 2000: switched off from here (RDCUDEV off: ExitWindowsEx, forced), as
rem it has no shutdown.exe.
if not exist %SystemRoot%\system32\reg.exe %1:\RDCUDEV.EXE off
goto end
:fail
echo R SETUP FAIL>COM1
goto end
:send
if not exist "%~2" goto :eof
>COM1 echo R LOG-BEGIN %1
type "%~2">COM1
echo.>COM1
>COM1 echo R LOG-END %1
goto :eof
:usage
echo usage: RSETUP.CMD drive-letter
:end
