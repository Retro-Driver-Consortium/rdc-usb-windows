@echo off
rem PLEG.CMD - the guest side of the power reading on Windows 2000 to 7
rem (tests/guests/power/README.md). Put on the medium as E0LEG.CMD and run
rem by tests/guests/guest/E0POLL.CMD at every logon, %1 the medium's drive
rem letter. The guest only reports, on COM1; the host decides. The install
rem is the exit matrix's own phase 1 (tests/guests/matrix/guest/MLEG.CMD,
rem on the medium as E0MLEG.CMD); the helpers follow MLEG.CMD's.
rem
rem   phase 1  MLEG.CMD's phase 1: RDCUINST.EXE /list, then /yes
rem   phase 2  a keyboard, a mouse and a stick on root ports 1 to 3 (on
rem            QEMU's command line from the first start on, so that they are
rem            still there when the host starts QEMU again after a
rem            hibernation), each read; then standby (S3: hibernation off,
rem            SetSuspendState), the host waking the machine over QMP, each
rem            read again; then hibernation (S4: hibernation on, the same
rem            call; QEMU ends, the host starts it again), each read again;
rem            then selective suspend turned on for the next start
rem   phase 3  selective suspend: the values read, an empty hub plugged on
rem            root port 4, an idle time with no input, each device read
rem            again; END
rem Windows 2000 (its profile runs with ACPI off) is not put to sleep:
rem phase 2 says so and reads the devices once.
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XCM=%XC%:\E0CM.EXE"
set "XRK=HKLM\System\CurrentControlSet\Services\RdcUsb"
set "XHID=USB\VID_0627&PID_0001"
if exist %XL%\Q4.ON goto again
if exist %XL%\Q3.ON goto ph3
if exist %XL%\P2.ON goto ph2
if exist %XC%:\STANDBY.REG (
    regedit /s %XC%:\STANDBY.REG
    >COM1 echo E0 NOTE standby settings imported
)
call %XC%:\E0MLEG.CMD %XC%
goto end

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\Q3.ON
echo E0 PHASE 2 sleep>COM1
if exist %SystemRoot%\System32\drivers\rdcuxhci.sys (
    echo E0 CHECK driver-file PASS>COM1
) else (
    echo E0 CHECK driver-file FAIL no rdcuxhci.sys in System32\drivers>COM1
)
rem The devices were there from power-on: time for Windows to find them.
ping -n 61 127.0.0.1 >NUL 2>&1
call :snap base
call :devs base RAND1.BIN
if exist %XC%:\STANDBY.REG goto standby
set "XNT5=0"
ver | find "Version 5.00" >NUL
if not errorlevel 1 set "XNT5=1"
if "%XNT5%"=="1" (
    >COM1 echo E0 NOTE power not served: Windows 2000 runs with ACPI off here, no standby or hibernation
    goto ph2ss
)
call :power s3
call :snap s3
call :devs s3 RAND2.BIN
call :power s4
call :snap s4
call :devs s4 RAND3.BIN
:ph2ss
call :ssset
ping -n 11 127.0.0.1 >NUL 2>&1
goto off

rem Read the same BOT file open across standby, then reopen via :devs.
:standby
echo x>%XL%\Q4.ON
if exist %XC%:\ACPI2000.ON (
    cscript //nologo %XC%:\PSSET.VBS >%XL%\SETTINGS.TXT 2>&1
) else (
    reg query "%XRK%" >%XL%\SETTINGS.TXT 2>&1
)
call :send standby-settings %XL%\SETTINGS.TXT
set "XOPEN="
for %%d in (D E F G H I J K L M N O P) do if exist %%d:\TESTDATA.BIN set "XOPEN=%%d:\TESTDATA.BIN"
if not defined XOPEN (
    >COM1 echo E0 CHECK standby-file FAIL no drive with TESTDATA.BIN
    >COM1 echo E0 END standby fixture failed
    goto off
)
call :power s3
call :snap s3
call :devs s3 RAND2.BIN
>COM1 echo E0 END
goto off

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\Q4.ON
echo E0 PHASE 3 selective>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :ssread
echo E0 WANT plug hub>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :snap ss-start
rem The idle time: no key, no motion, no copy. The host marks its start
rem and end in QEMU's trace of the root ports' link states.
echo E0 WANT mark idle-start>COM1
ping -n 241 127.0.0.1 >NUL 2>&1
echo E0 WANT mark idle-end>COM1
call :devs ss RAND4.BIN
call :snap ss-end
rem The end of what the selective suspend reading counts: the shut down
rem that follows may suspend every port.
echo E0 WANT mark ss-done>COM1
ping -n 11 127.0.0.1 >NUL 2>&1
echo E0 END>COM1
goto off

rem ---------------------------------------------------------------- helpers
rem :devs name file - the keyboard (a token typed through it), the mouse
rem (moved by the host) and the stick (written and compared) read.
:devs
call :kbd kbd-%1
call :mouse mouse-%1
call :stick stick-%1 300 %2
goto :eof

rem :power s3|s4 - hibernation turned off (s3) or on (s4) with powercfg,
rem then PSLEEP.EXE (guest\psleep.c): SetSuspendState(FALSE, ...) for
rem standby, SetSuspendState(TRUE, ...) for hibernation, which returns
rem after the wake. For s3 the host waits for QEMU's status "suspended"
rem and wakes the machine (QMP system_wakeup); for s4 the machine switches
rem itself off, QEMU ends and the host starts it again on the same disk.
rem A powercfg that fails leaves the sleep out. First, no password asked at
rem the wake: Windows XP came back from hibernation at its Welcome screen,
rem where the host's keys reach no Run box. XP takes powercfg's global flag,
rem Vista and 7 the CONSOLELOCK value; the one a system does not know
rem fails, and the exits of all three calls are said.
:power
if exist %XC%:\ACPI2000.ON goto suspend
powercfg /globalpowerflag off /option resumepassword >%XL%\PCFG.TXT 2>&1
>COM1 echo E0 EXIT resumepassword-%1 %ERRORLEVEL%
powercfg /setacvalueindex SCHEME_CURRENT SUB_NONE CONSOLELOCK 0 >>%XL%\PCFG.TXT 2>&1
>COM1 echo E0 EXIT consolelock-%1 %ERRORLEVEL%
powercfg /setactive SCHEME_CURRENT >>%XL%\PCFG.TXT 2>&1
>COM1 echo E0 EXIT setactive-%1 %ERRORLEVEL%
call :send resumepassword-%1 %XL%\PCFG.TXT
if "%1"=="s4" goto pw4
powercfg /hibernate off >%XL%\PCFG.TXT 2>&1
goto pw5
:pw4
powercfg /hibernate on >%XL%\PCFG.TXT 2>&1
:pw5
set "XPE=%ERRORLEVEL%"
>COM1 echo E0 EXIT powercfg-%1 %XPE%
call :send powercfg-%1 %XL%\PCFG.TXT
if not defined XOPEN if not "%XPE%"=="0" (
    >COM1 echo E0 NOTE %1 not tried: powercfg exit %XPE%
    goto :eof
)
:suspend
if "%1"=="s3" echo E0 WANT wake s3>COM1
if "%1"=="s4" echo E0 NOTE s4 hibernating>COM1
ping -n 6 127.0.0.1 >NUL 2>&1
set "XARG="
if defined XOPEN set XARG="%XOPEN%"
%XC%:\PSLEEP.EXE %1 %XARG% >%XL%\PSLEEP.TXT 2>&1
set "XSE=%ERRORLEVEL%"
rem After a hibernation the EXIT line and this one are the first of the
rem new QEMU start: the host counts the start as running at this BOOT
rem line, and the poller's own BOOT line, absent, shows it was a resume and
rem not a cold start.
if "%1"=="s4" echo E0 BOOT RESUMED s4>COM1
>COM1 echo E0 EXIT suspend-%1 %XSE%
call :send psleep-%1 %XL%\PSLEEP.TXT
>COM1 echo E0 NOTE %1 returned
ping -n 61 127.0.0.1 >NUL 2>&1
goto :eof

rem :ssset - selective suspend on for the next start: RdcUsbSelectiveSuspend
rem 1 in the machine-wide key, and in each QEMU HID device's Device
rem Parameters key the device's own selective suspend values
rem (SelectiveSuspendEnabled, binary 01; EnhancedPowerManagementEnabled,
rem dword 1). 2000 has no reg.exe: the machine-wide value only, from
rem PSS.REG.
:ssset
if exist %XL%\SS.TXT del %XL%\SS.TXT
if exist %SystemRoot%\system32\reg.exe goto ssset2
regedit /s %XC%:\PSS.REG
>COM1 echo E0 EXIT ss-machine-regedit %ERRORLEVEL%
>COM1 echo E0 NOTE ss-dev not set: no reg.exe
goto :eof
:ssset2
reg add "%XRK%" /v RdcUsbSelectiveSuspend /t REG_DWORD /d 1 /f >>%XL%\SS.TXT 2>&1
>COM1 echo E0 EXIT ss-machine %ERRORLEVEL%
for /f "delims=" %%i in ('%XCM% find "%XHID%"') do call :ssdev "%%i"
call :send ss-set %XL%\SS.TXT
goto :eof
:ssdev
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\%~1\Device Parameters" /v SelectiveSuspendEnabled /t REG_BINARY /d 01 /f >>%XL%\SS.TXT 2>&1
>COM1 echo E0 EXIT ss-dev-sel %ERRORLEVEL% "%~1"
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\%~1\Device Parameters" /v EnhancedPowerManagementEnabled /t REG_DWORD /d 1 /f >>%XL%\SS.TXT 2>&1
>COM1 echo E0 EXIT ss-dev-epm %ERRORLEVEL% "%~1"
goto :eof

rem :ssread - the values :ssset wrote, read back by name.
:ssread
if not exist %SystemRoot%\system32\reg.exe goto :eof
reg query "%XRK%" /v RdcUsbSelectiveSuspend >%XL%\SSR.TXT 2>&1
for /f "delims=" %%i in ('%XCM% find "%XHID%"') do call :ssread1 "%%i"
call :send ss-read %XL%\SSR.TXT
goto :eof
:ssread1
reg query "HKLM\SYSTEM\CurrentControlSet\Enum\%~1\Device Parameters" /v SelectiveSuspendEnabled >>%XL%\SSR.TXT 2>&1
reg query "HKLM\SYSTEM\CurrentControlSet\Enum\%~1\Device Parameters" /v EnhancedPowerManagementEnabled >>%XL%\SSR.TXT 2>&1
goto :eof

:snap
"%XCM%" tree >%XL%\TREE.TXT 2>&1
call :send tree-%1 %XL%\TREE.TXT
goto :eof

:kbd
if exist %XL%\KBD.ON del %XL%\KBD.ON
echo E0 WANT type %1 %XC%>COM1
set /a XW=0
:kbd1
if exist %XL%\KBD.ON goto kbd2
if %XW% GEQ 240 goto kbd3
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto kbd1
:kbd2
set /p XT=<%XL%\KBD.ON
>COM1 echo E0 CHECK %1 PASS token %XT% after %XW% s
goto :eof
:kbd3
>COM1 echo E0 CHECK %1 FAIL no line typed in 240 s
goto :eof

:mouse
echo E0 WANT move %1>COM1
ping -n 46 127.0.0.1 >NUL 2>&1
goto :eof

:stick
set "XS="
set /a XW=0
:st1
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if defined XS goto st2
if %XW% GEQ %2 goto st9
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto st1
:st2
>COM1 echo E0 NOTE %1 drive %XS%: after %XW% s
ping -n 21 127.0.0.1 >NUL 2>&1
if exist %XS%:\%3 del /f /q %XS%:\%3 >NUL 2>&1
copy /y %XC%:\E0DATA\RAND.BIN %XS%:\%3 >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\E0DATA\RAND.BIN %XS%:\%3 >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR=PASS"
>COM1 echo E0 CHECK %1-write %XR% %XS%:\%3
fc /b %XC%:\E0DATA\TESTDATA.BIN %XS%:\TESTDATA.BIN >%XL%\FC2.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL fc exit %XFE%"
if "%XFE%"=="0" find "no differences" %XL%\FC2.TXT >NUL 2>&1
if "%XFE%"=="0" if not errorlevel 1 set "XR=PASS"
>COM1 echo E0 CHECK %1-read %XR%
goto :eof
:st9
>COM1 echo E0 CHECK %1-write FAIL no drive with TESTDATA.BIN in %2 s
>COM1 echo E0 CHECK %1-read FAIL no drive
goto :eof

:send
if not exist "%~2" (
    echo E0 LOG-MISSING %1 %2>COM1
    goto :eof
)
echo E0 LOG-BEGIN %1>COM1
type "%~2">COM1
echo.>COM1
echo E0 LOG-END %1>COM1
goto :eof

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -s -f -t 0
) else (
    cscript //nologo C:\E0\E0OFF.VBS
)
:end
