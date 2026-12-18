@echo off
rem PLEG.CMD - the guest side of the power reading on Windows 2000 to 7
rem (tests/guests/power/README.md). Put on the medium as E0LEG.CMD and run
rem by E0HELP.EXE at logon, %1 the medium's drive
rem letter. The guest only reports, on COM1; the host decides. The install
rem is the exit matrix's own phase 1 (tests/guests/matrix/guest/MLEG.CMD,
rem on the medium as E0MLEG.CMD); the helpers follow MLEG.CMD's.
rem
rem   phase 1  MLEG.CMD's phase 1: RDCUINST.EXE /list, then /yes
rem   phase 2  a keyboard, a mouse and a stick on root ports 1 to 3 (on
rem            QEMU's command line from the first start on, so that they are
rem            still there when the host starts QEMU again after a
rem            hibernation; on Windows 7 standby the USB mouse starts
rem            with phase 2), each read; then standby (S3: hibernation off,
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
if exist %XC%:\UAS.ON (
    >COM1 echo E0 NOTE guest architecture %PROCESSOR_ARCHITECTURE%
    if /i not "%PROCESSOR_ARCHITECTURE%"=="x86" goto badarch
    if defined PROCESSOR_ARCHITEW6432 goto badarch
)
if exist %XC%:\STANDBY.REG (
    regedit /s %XC%:\STANDBY.REG
    >COM1 echo E0 NOTE standby settings imported
)
if exist %XC%:\XPQXL.ON (
    call :xpqxl
    if errorlevel 1 goto fixturefail
)
call %XC%:\E0MLEG.CMD %XC%
goto end

:xpqxl
rem The XP setup boot has already set driver signing policy and shut down.
%XC%:\RDCUDEV.EXE update %XC%:\QXL\qxl.inf "PCI\VEN_1B36&DEV_0100&SUBSYS_11001AF4" >%XL%\XPQXL.TXT 2>&1
set "XQE=%ERRORLEVEL%"
>COM1 echo E0 EXIT xp-qxl %XQE%
call :send xp-qxl %XL%\XPQXL.TXT
if "%XQE%"=="3" exit /b 0
exit /b %XQE%

rem ---------------------------------------------------------------- phase 2
:ph2
if not exist %XL%\STBYCFG.ON (
    if exist %XC%:\KEEPBOT.ABS goto standbyconfig
    if exist %SystemRoot%\system32\reg.exe if exist %XC%:\SS-0.ON goto standbyconfig
    if exist %SystemRoot%\system32\reg.exe if exist %XC%:\SS-1.ON goto standbyconfig
)
echo x>%XL%\Q3.ON
set "XNT5=0"
ver | find "Version 5.00" >NUL
if not errorlevel 1 set "XNT5=1"
set "XPHASE=sleep"
if "%XNT5%"=="1" if not exist %XC%:\STANDBY.REG set "XPHASE=devices"
>COM1 echo E0 PHASE 2 %XPHASE%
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
if "%XNT5%"=="1" (
    if exist %XC%:\UAS.ON (
        call :uasbefore
        if errorlevel 1 goto fixturefail
        call :uasfresh uas-read
    )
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
if exist %XC%:\UAS.ON (
    call :uasbefore
    if errorlevel 1 goto fixturefail
)
call :power s3
if exist %XC%:\UAS.ON if not defined XPID goto fixturefail
call :snap s3
call :devs s3 RAND2.BIN
if exist %XC%:\UAS.ON (
    call :uasfresh uas-s3-read
    call :prunstop
)
>COM1 echo E0 WANT mark s3-done
ping -n 6 127.0.0.1 >NUL 2>&1
if exist %XC%:\UAS.ON call :wakereport
>COM1 echo E0 END
goto off

rem Set the installed devices' overrides before a cold start reads them.
:standbyconfig
>COM1 echo E0 PHASE standby settings
ping -n 61 127.0.0.1 >NUL 2>&1
if exist %XC%:\KEEPBOT.ABS (
    call :keepbotabs
    if errorlevel 1 goto fixturefail
)
if exist %XC%:\SS-0.ON call :standbyss 0
if exist %XC%:\SS-1.ON call :standbyss 1
echo x>%XL%\STBYCFG.ON
goto off

rem The INF also writes this value in the controller's software key.
:keepbotabs
set "XHC=PCI\VEN_1B36&DEV_000D"
for /f "delims=" %%i in ('%XCM% find "%XHC%"') do set "XHCIID=%%i"
if not defined XHCIID (
    >COM1 echo E0 CHECK keepbot-delete FAIL no qemu-xhci controller instance
    exit /b 1
)
cscript //nologo %XC%:\PKDELETE.VBS "%XHCIID%" >%XL%\PKDELETE.TXT 2>&1
set "XDE=%ERRORLEVEL%"
call :send keepbot-delete %XL%\PKDELETE.TXT
>COM1 echo E0 EXIT keepbot-delete %XDE%
exit /b %XDE%

:badarch
>COM1 echo E0 CHECK guest-arch FAIL UAS fixture requires 32-bit Windows
:fixturefail
>COM1 echo E0 END UAS fixture failed
goto off

:uasbefore
cscript //nologo %XC%:\E0LIST.VBS >%XL%\UASBIND.TXT 2>&1
findstr /i /l /c:"USB\VID_46F4&PID_0003\UAS0001" %XL%\UASBIND.TXT >%XL%\UASDEV.TXT
call :send uas-binding %XL%\UASDEV.TXT
findstr /i /l /b /c:"code=0 | service=rdcuas |" %XL%\UASDEV.TXT >NUL
if errorlevel 1 (
    >COM1 echo E0 CHECK uas-binding FAIL USB UAS0001 is missing, has a PnP problem or is not running rdcuas
    exit /b 1
)
>COM1 echo E0 CHECK uas-binding PASS UAS0001 service rdcuas
call :uasdrive
if not defined XUAS (
    >COM1 echo E0 CHECK uas-volume FAIL UAS0001 has no drive with UASHOLD.BIN
    exit /b 1
)
exit /b 0

:uasdrive
set "XUAS="
for %%d in (D E F G H I J K L M N O P) do if exist %%d:\UASHOLD.BIN set "XUAS=%%d:"
goto :eof

:uasfresh
set /a XUW=0
:uasfreshwait
call :uasdrive
if defined XUAS goto uasfreshread
if %XUW% GEQ 120 (
    >COM1 echo E0 CHECK %1 FAIL UAS drive did not mount within 120 s
    goto :eof
)
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XUW+=5
goto uasfreshwait
:uasfreshread
fc /b %XC%:\E0DATA\UASHOLD.BIN %XUAS%\UASHOLD.BIN >%XL%\UASFRESH.TXT 2>&1
if errorlevel 1 (
    >COM1 echo E0 CHECK %1 FAIL fresh file open, read or comparison on %XUAS%
) else (
    >COM1 echo E0 CHECK %1 PASS %XUAS%
)
call :send uas-fresh %XL%\UASFRESH.TXT
goto :eof

:prunstart
set "XPID="
del /q %XL%\PRUN.TMP %XL%\PRUN.READY %XL%\PRUN.WAKE %XL%\PRUN.STOP %XL%\PRUN.EXIT %XL%\PRUN.LOG >NUL 2>&1
start "" /b "%ComSpec%" /d /c %XC%:\PRUNWRAP.CMD %XUAS%
set /a XUW=0
:prunready
if exist %XL%\PRUN.EXIT goto prunfailed
if exist %XL%\PRUN.READY set /p XPID=<%XL%\PRUN.READY
if defined XPID (
    >COM1 echo E0 CHECK prun-ready PASS PID %XPID%
    exit /b 0
)
if %XUW% GEQ 60 goto prunfailed
ping -n 2 127.0.0.1 >NUL 2>&1
set /a XUW+=1
goto prunready
:prunfailed
>COM1 echo E0 CHECK prun-ready FAIL no initial probe pass
call :prunstop
exit /b 1

:prunstop
echo x>%XL%\PRUN.STOP
set /a XUW=0
:prunwait
if exist %XL%\PRUN.EXIT goto prunexit
if %XUW% GEQ 30 goto prunmissing
ping -n 2 127.0.0.1 >NUL 2>&1
set /a XUW+=1
goto prunwait
:prunexit
set /p XPR=<%XL%\PRUN.EXIT
if not defined XPR goto prunmissing
>COM1 echo E0 EXIT prun %XPR%
goto prunlog
:prunmissing
if not defined XPID goto prundied
tasklist /nh /fi "IMAGENAME eq PRUN.EXE" /fi "PID eq %XPID%" >%XL%\PRUNTASK.TXT 2>&1
findstr /i /l /b /c:"PRUN.EXE " %XL%\PRUNTASK.TXT >NUL
if errorlevel 1 goto prundied
>COM1 echo E0 EXIT prun timeout
goto prunlog
:prundied
>COM1 echo E0 EXIT prun died
:prunlog
call :send prun %XL%\PRUN.LOG
goto :eof

:wakereport
set "XTR=%XC%:\PKG\tools\rdcutree\RDCUTR32.EXE"
if not exist "%XTR%" (
    >COM1 echo E0 NOTE wake report unavailable: no RDCUTR32.EXE
    goto :eof
)
del /q %XL%\WAKEREP.TXT >NUL 2>&1
start "" /b "%XTR%" /report %XL%\WAKEREP.TXT
set /a XRW=0
:wakereportwait
rem The Tree shares the file for reading while it writes, so only its end line says finished.
if exist %XL%\WAKEREP.TXT (
    findstr /b /c:"End of the report." %XL%\WAKEREP.TXT >NUL 2>&1 && goto wakereportdone
)
if %XRW% GEQ 120 goto wakereporttimeout
ping -n 2 127.0.0.1 >NUL 2>&1
set /a XRW+=1
goto wakereportwait
:wakereporttimeout
taskkill /f /im RDCUTR32.EXE >NUL 2>&1
>COM1 echo E0 EXIT wake-report timeout
goto :eof
:wakereportdone
rem Send the section boundaries with the matches so the host can scope the notes.
findstr /i /l /c:"USB host controllers" /c:"Setup's log" /c:"resume.keep" /c:"pnp.pdo" %XL%\WAKEREP.TXT >%XL%\WAKERING.TXT
>COM1 echo E0 EXIT wake-report 0
call :send wake-ring %XL%\WAKERING.TXT
goto :eof

:standbyss
if not exist %SystemRoot%\system32\reg.exe goto :eof
set "XSEL=%1"
set "XSELHEX=0%1"
for /f "delims=" %%i in ('%XCM% find "%XHID%"') do call :ssdev "%%i"
call :send ss-set %XL%\SS.TXT
goto :eof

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
if exist %XC%:\XPQXL.ON (
    powercfg /a >%XL%\SLEEPST.TXT 2>&1
    call :send sleep-states %XL%\SLEEPST.TXT
    sc query qxl >%XL%\QXLSTATE.TXT 2>&1
    call :send xp-qxl-state %XL%\QXLSTATE.TXT
)
if exist %XC%:\UAS.ON (
    powercfg /a >%XL%\SLEEPST.TXT 2>&1
    call :send sleep-states %XL%\SLEEPST.TXT
    call :prunstart
    if errorlevel 1 exit /b 1
)
if "%1"=="s3" echo E0 WANT wake s3>COM1
if "%1"=="s4" echo E0 NOTE s4 hibernating>COM1
ping -n 6 127.0.0.1 >NUL 2>&1
set "XARG="
if defined XOPEN set XARG="%XOPEN%"
if defined XPID set XARG="%XOPEN%" "%XUAS%\UASHOLD.BIN" %XPID%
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
if defined XPID goto :eof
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
set "XSEL=1"
set "XSELHEX=01"
for /f "delims=" %%i in ('%XCM% find "%XHID%"') do call :ssdev "%%i"
call :send ss-set %XL%\SS.TXT
goto :eof
:ssdev
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\%~1\Device Parameters" /v SelectiveSuspendEnabled /t REG_BINARY /d %XSELHEX% /f >>%XL%\SS.TXT 2>&1
>COM1 echo E0 EXIT ss-dev-sel %ERRORLEVEL% "%~1"
reg add "HKLM\SYSTEM\CurrentControlSet\Enum\%~1\Device Parameters" /v EnhancedPowerManagementEnabled /t REG_DWORD /d %XSEL% /f >>%XL%\SS.TXT 2>&1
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
