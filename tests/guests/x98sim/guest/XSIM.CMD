rem XSIM.CMD - the x98sim legs' guest steps (tests/guests/x98sim/README.md).
rem run_x98sim.py appends this file to the medium's E0LEG.CMD (the matrix's
rem MLEG.CMD), so :lk-xsim is the helper of the legs of kind xsim and the
rem matrix's own :stick, :kbd, :cm, :gone, :snap and :send are used as they
rem are. The host acts on each "E0 WANT xsim <verb> <leg>" line (it sets or
rem clears the leg's model switches); the guest only waits for it.

:lk-xsim
call :xs-%XLN%
goto :eof

rem :xsw verb seconds - the host asked to act, then the wait.
:xsw
echo E0 WANT xsim %1 %XLN%>COM1
ping -n %2 127.0.0.1 >NUL 2>&1
goto :eof

rem :xsrep - the Tree's report (RDCUTR32 /report), at most 60 s; its
rem driver log lines of the leg's area sent as <leg>-ring. The ring is extra
rem evidence; no verdict needs it.
:xsrep
set "XTR=%XC%:\PKG\tools\rdcutree\RDCUTR32.EXE"
if not exist "%XTR%" (
    >COM1 echo E0 NOTE %XLN% report unavailable: no RDCUTR32.EXE
    goto :eof
)
del /q %XL%\XSREP.TXT >NUL 2>&1
start "" /b "%XTR%" /report %XL%\XSREP.TXT
set /a XRW=0
:xsrw
if exist %XL%\XSREP.TXT (
    findstr /b /c:"End of the report." %XL%\XSREP.TXT >NUL 2>&1 && goto xsrd
)
if %XRW% GEQ 120 goto xsrt
ping -n 2 127.0.0.1 >NUL 2>&1
set /a XRW+=1
goto xsrw
:xsrt
taskkill /f /im RDCUTR32.EXE >NUL 2>&1
>COM1 echo E0 EXIT %XLN%-report timeout
goto :eof
:xsrd
findstr /i /l /c:"cmd." /c:"link.flap" /c:"hold" /c:"cfg.stop" /c:"qemu.inj" /c:"tol." /c:"ctrl." %XL%\XSREP.TXT >%XL%\XSRING.TXT
>COM1 echo E0 EXIT %XLN%-report 0
call :send %XLN%-ring %XL%\XSRING.TXT
goto :eof

rem x2: the stick read, the model armed, the Stop Endpoint fired by
rem RdcUsbQemuInject (XHCI_INJ_BULK_STOP) with a copy to the stick running,
rem 150 s for the watchdog's abort and reset, the stick read again.
:xs-x2abort
:xs-x2reset
:xs-x2ageab
:xs-x2agers
:xs-x2pcfrz
echo E0 WANT plug stick>COM1
call :stick %XLN%-before 300 L%XLI%.BIN
call :xsw arm 11
regedit /s %XC%:\E0DATA\F-%XLN%.REG
>COM1 echo E0 NOTE %XLN% fired
if defined XS start "" /min cmd /c copy /y %XC%:\E0DATA\RAND.BIN %XS%:\XFIRE.BIN
ping -n 151 127.0.0.1 >NUL 2>&1
call :snap %XLN%-fired
call :stick %XLN%-after 300 L%XLI%.BIN
call :xsw end 6
call :xsrep
goto :eof

rem x2ppcsc: use the checked storage device on root port 1. Its devnode
rem is stopped while the USB device stays attached across the PP write.
:xs-x2ppcsc
echo E0 WANT plug stick>COM1
call :stick %XLN%-before 300 L%XLI%.BIN
if not defined XS goto xs-ppcsc-report
if not "%XR%"=="PASS" goto xs-ppcsc-report
if not "%XCE%"=="0" goto xs-ppcsc-report
find "no differences" %XL%\FC.TXT >NUL
if errorlevel 1 goto xs-ppcsc-report
set "XFIX=USB\VID_46F4&PID_0001"
set "XFIXTOOL=%XT%"
if not exist "%XT%" if /i not "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XFIXTOOL=%XCM%"
if "%XFIXTOOL%"=="%XCM%" (
    "%XCM%" find "%XFIX%" >%XL%\FIXID.TXT
    if errorlevel 1 goto xs-ppcsc-report
    set /p XFIX=<%XL%\FIXID.TXT
)
call :xs-ppcsc-show >%XL%\FIXSTAT.TXT 2>&1
call :send cm-fixture-before %XL%\FIXSTAT.TXT
"%XFIXTOOL%" disable "%XFIX%" >%XL%\FIXDIS.TXT 2>&1
set "XFD=%ERRORLEVEL%"
if not "%XFD%"=="0" goto xs-ppcsc-disabled
call :xs-ppcsc-show >%XL%\FIXSTAT.TXT 2>&1
call :send cm-fixture-stopped %XL%\FIXSTAT.TXT
if "%XFIXTOOL%"=="%XCM%" (
    findstr /l /c:"problem=22 |" %XL%\FIXSTAT.TXT >NUL
) else (
    findstr /l /c:"problem = 22 (not started)" %XL%\FIXSTAT.TXT >NUL
)
if not errorlevel 1 goto xs-ppcsc-disabled
set "XFD=2"
echo port 1 storage devnode did not reach problem 22 ^(disabled^)>>%XL%\FIXDIS.TXT
:xs-ppcsc-disabled
>COM1 echo E0 EXIT cm-fixture-disable %XFD%
call :send cm-fixture-disable %XL%\FIXDIS.TXT
if not "%XFD%"=="0" goto xs-ppcsc-enable
call :xsw arm 11
call :cm disable
set "XSTOP=%XCMEXIT%"
if not "%XSTOP%"=="0" goto xs-ppcsc-enable
ping -n 21 127.0.0.1 >NUL 2>&1
call :cm enable
:xs-ppcsc-enable
"%XFIXTOOL%" enable "%XFIX%" >%XL%\FIXEN.TXT 2>&1
set "XFE=%ERRORLEVEL%"
>COM1 echo E0 EXIT cm-fixture-enable %XFE%
call :send cm-fixture-enable %XL%\FIXEN.TXT
if not "%XFD%"=="0" goto xs-ppcsc-report
if not "%XSTOP%"=="0" goto xs-ppcsc-report
if not "%XCMEXIT%"=="0" goto xs-ppcsc-report
if not "%XFE%"=="0" goto xs-ppcsc-report
call :stick %XLN%-after 360 L%XLI%.BIN
:xs-ppcsc-report
call :xsw end 6
call :xsrep
goto :eof

:xs-ppcsc-show
if "%XFIXTOOL%"=="%XCM%" (
    "%XCM%" tree | findstr /i /l /c:" | %XFIX% | "
) else (
    "%XT%" show "%XFIX%"
)
goto :eof

rem x2noprc: PRC suppressed on root port 3, the stick plugged there, the
rem keyboard typed on meanwhile; then the switch cleared and the stick
rem plugged again.
:xs-x2noprc
echo E0 WANT plug kbd>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :xsw arm 11
echo E0 WANT plug stick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :gone %XLN%-fault
call :kbd %XLN%-kbd
call :xsw clear 11
echo E0 WANT unplug stick>COM1
ping -n 16 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
call :stick %XLN%-after 300 L%XLI%.BIN
call :xsw end 6
call :xsrep
goto :eof

rem x2noprb: the stick attached from power-on, PRC suppressed by the host
rem 10 s after QEMU started (before the driver loads).
:xs-x2noprb
ping -n 31 127.0.0.1 >NUL 2>&1
call :gone %XLN%-fault
echo E0 WANT plug kbd>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :kbd %XLN%-kbd
call :xsw clear 11
echo E0 WANT unplug stick>COM1
ping -n 16 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
call :stick %XLN%-after 300 L%XLI%.BIN
call :xsw end 6
call :xsrep
goto :eof

rem xl7keep: the package's UAS driver put on the usb-uas drive behind the
rem USB 3 hub; once it has started, the hub port's link dropped once (the
rem host's x-link-fault); the link keep's readdress is read from the trace.
:xs-xl7keep
set "XUA=nt-x86"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XUA=nt-x64"
set "XINF=%XC%:\PKG\%XUA%\rdcuas.inf"
if not exist "%XINF%" set "XINF=%XC%:\PKG\USBDRV\uas\%XUA%\rdcuas.inf"
cscript //nologo "%XC%:\XUAS.VBS" stage "%XINF%" "%XT%" >%XL%\UASSTAGE.TXT 2>&1
set "XSTAGE=%ERRORLEVEL%"
>COM1 echo E0 EXIT %XLN%-stage %XSTAGE%
call :send %XLN%-stage %XL%\UASSTAGE.TXT
if not "%XSTAGE%"=="0" goto xs-keep-end
call :xsw attach 6
cscript //nologo "%XC%:\XUAS.VBS" start "%XINF%" "%XT%" >%XL%\UAS.TXT 2>&1
set "XUPDATE=%ERRORLEVEL%"
>COM1 echo E0 EXIT %XLN%-update %XUPDATE%
call :send %XLN%-update %XL%\UAS.TXT
cscript //nologo "%XC%:\XUAS.VBS" state "%XINF%" "%XT%" >%XL%\UASPNP.TXT 2>&1
call :send %XLN%-pnp %XL%\UASPNP.TXT
if not "%XUPDATE%"=="0" goto xs-keep-end
>COM1 echo E0 CHECK %XLN%-started PASS rdcuas on USB 4.1
call :snap %XLN%-started
call :stick %XLN%-before 300 L%XLI%.BIN
call :xsw arm 91
call :snap %XLN%-after
call :stick %XLN%-after 300 L%XLI%.BIN
:xs-keep-end
call :xsw end 6
call :xsrep
goto :eof

rem x29r: the SuperSpeed stick on the failing root port; the leg then
rem waits 120 s more, so a further warm reset would be seen.
:xs-x29r1f
:xs-x29r0f
:xs-x29r1i
:xs-x29r0i
echo E0 WANT plug stick>COM1
call :stick %XLN%-stick 300 L%XLI%.BIN
ping -n 121 127.0.0.1 >NUL 2>&1
call :xsrep
goto :eof

rem x29hub: the stick behind the USB 3 hub read at SuperSpeed; the link
rem fault armed; the host moves the stick to the hub's USB 2.0 half once
rem SS.Disabled is carried out; the stick read again.
:xs-x29hub
:xs-x29hd1
:xs-x29hd3
echo E0 WANT plug stick>COM1
call :stick %XLN%-ss 300 L%XLI%.BIN
call :xsw arm 91
call :stick %XLN%-usb2 300 L%XLI%.BIN
ping -n 31 127.0.0.1 >NUL 2>&1
call :xsw end 6
call :xsrep
goto :eof

rem x29ones: the stick sent to USB 2.0 by the root fallback, the held
rem SuperSpeed port made to read all ones, the stick unplugged (its
rem companion's departure asks the hold's release), then the switch
rem cleared and the stick plugged again.
:xs-x29ones
echo E0 WANT plug stick>COM1
call :stick %XLN%-fb 300 L%XLI%.BIN
if not defined XS goto xs-ones-end
call :xsw arm 11
echo E0 WANT unplug stick>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
call :xsw clear 11
echo E0 WANT plug stick>COM1
call :stick %XLN%-back 360 L%XLI%.BIN
:xs-ones-end
call :xsw end 6
call :xsrep
goto :eof

rem s1stop: the S1 fix's test driver s1uas.sys put on usb-uas (it parks a stream IN,
rem sees fault 1A in the key and sends ABORT_PIPE 15 s later); the host
rem arms the failing Stops once the IN is parked; then a stick is plugged.
:xs-s1stop
if not exist "%XT%" (
    >COM1 echo E0 CHECK %XLN% FAIL no RDCUDEV.EXE on the medium
    goto :eof
)
if not exist %XC%:\S1\s1uas.sys (
    >COM1 echo E0 CHECK %XLN% FAIL no S1\s1uas.sys on the medium
    goto :eof
)
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" update %XC%:\S1\s1uas.inf "USB\VID_46F4&PID_0003" >%XL%\S1U.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-update %ERRORLEVEL%
call :send %XLN%-update %XL%\S1U.TXT
ping -n 121 127.0.0.1 >NUL 2>&1
call :snap %XLN%-after
echo E0 WANT plug stick>COM1
call :stick %XLN%-stick 300 L%XLI%.BIN
call :xsw end 6
call :xsrep
goto :eof

rem ---------------------------------------------------------------- G2
rem The G2 legs: QEMU's usb-uas-storejet at SuperSpeed (its own FAT image,
rem TESTDATA.BIN and XREAD1..6.BIN), the package's rdcuas.sys put on it.

rem :g2up - the UAS driver installed, the drive read and written once.
:g2up
set "XS="
set "XTREE="
if not exist "%XT%" (
    >COM1 echo E0 CHECK %XLN% FAIL no RDCUDEV.EXE on the medium
    exit /b 1
)
set "XUA=nt-x86"
set "XTREE=%XC%:\PKG\tools\rdcutree\RDCUTR32.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XUA=nt-x64"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" if exist %XC%:\PKG\tools\rdcutree\RDCUTR64.EXE set "XTREE=%XC%:\PKG\tools\rdcutree\RDCUTR64.EXE"
ping -n 31 127.0.0.1 >NUL 2>&1
set "XINF=%XC%:\PKG\%XUA%\rdcuas.inf"
if not exist "%XINF%" set "XINF=%XC%:\PKG\USBDRV\uas\%XUA%\rdcuas.inf"
"%XT%" update "%XINF%" "USB\Class_08&SubClass_06&Prot_62" >%XL%\UAS.TXT 2>&1
set "XUPDATE=%ERRORLEVEL%"
>COM1 echo E0 EXIT %XLN%-update %XUPDATE%
call :send %XLN%-update %XL%\UAS.TXT
if not "%XUPDATE%"=="0" exit /b 1
ping -n 91 127.0.0.1 >NUL 2>&1
call :snap %XLN%-started
call :stick %XLN%-before 300 L%XLI%.BIN
if not defined XS exit /b 1
exit /b 0

rem :g2read n - XREAD<n>.BIN copied from the drive: a read the drive serves.
:g2read
if not defined XS (
    >COM1 echo E0 EXIT %XLN%-read%1 nodrive
    goto :eof
)
copy /y %XS%:\XREAD%1.BIN %XL%\XR.BIN >NUL 2>&1
>COM1 echo E0 EXIT %XLN%-read%1 %ERRORLEVEL%
goto :eof

rem :g2rep - the USB Tree's whole report, at most 90 s, sent as
rem <leg>-report: the driver log ring and the UAS drive's records are in it.
:g2rep
set "XRNAME=%~1"
if not defined XRNAME set "XRNAME=report"
if not defined XTREE set "XTREE=%XC%:\PKG\tools\rdcutree\RDCUTR32.EXE"
if not exist "%XTREE%" (
    >COM1 echo E0 NOTE %XLN% report unavailable: no %XTREE%
    goto :eof
)
del /q %XL%\G2REP.TXT >NUL 2>&1
start "" /b "%XTREE%" /report %XL%\G2REP.TXT
set /a XRW=0
:g2rw
if exist %XL%\G2REP.TXT (
    findstr /b /c:"End of the report." %XL%\G2REP.TXT >NUL 2>&1 && goto g2rd
)
if %XRW% GEQ 180 goto g2rt
ping -n 2 127.0.0.1 >NUL 2>&1
set /a XRW+=1
goto g2rw
:g2rt
taskkill /f /im RDCUTR32.EXE >NUL 2>&1
taskkill /f /im RDCUTR64.EXE >NUL 2>&1
>COM1 echo E0 EXIT %XLN%-%XRNAME% timeout
goto :eof
:g2rd
ping -n 6 127.0.0.1 >NUL 2>&1
>COM1 echo E0 EXIT %XLN%-%XRNAME% 0
call :send %XLN%-%XRNAME% %XL%\G2REP.TXT
goto :eof

rem g2io: the switch armed, then reads the drive serves, then the drive
rem read and written again.
:xs-g221ring
:xs-g222hi
:xs-g241s34
:xs-g241s10
:xs-g241r10
:xs-g243deq
:xs-g2612rp
:xs-g2612r0
:xs-g268gd
call :g2up
if errorlevel 1 goto xs-g2-end
call :xsw arm 6
call :g2read 1
ping -n 61 127.0.0.1 >NUL 2>&1
call :g2read 2
call :stick %XLN%-after 300 L%XLI%.BIN
goto xs-g2-end

rem g2fast: RdcUsbUasFastReset 1 set by the Tree (a drive setting, read at
rem the drive's start), the drive plugged again by the host, then the
rem rebind probe and a fresh read under the switch.
:xs-g266abt
:xs-g266can
call :g2up
if errorlevel 1 goto xs-g2-end
if not exist "%XTREE%" goto xs-g2-end
"%XTREE%" /set RdcUsbUasFastReset=1 /yes >%XL%\SET.TXT 2>&1
set "XSET=%ERRORLEVEL%"
>COM1 echo E0 EXIT %XLN%-set %XSET%
call :send %XLN%-set %XL%\SET.TXT
if not "%XSET%"=="0" if not "%XSET%"=="3" if not "%XSET%"=="4" goto xs-g2-end
call :xsw unplug 6
for /L %%i in (1,1,12) do (
    call :gone %XLN%-unplug
    if not defined XS goto xs-g2-replug
    ping -n 6 127.0.0.1 >NUL 2>&1
)
>COM1 echo E0 RIG %XLN% StoreJet drive stayed visible after unplug
goto xs-g2-end

:xs-g2-replug
call :xsw replug 16
call :stick %XLN%-mid 600 L%XLI%.BIN
if not defined XS goto xs-g2-rebind-failed
if not "%XR%"=="PASS" goto xs-g2-rebind-failed
call :xsw arm 6
call :g2read 3
ping -n 121 127.0.0.1 >NUL 2>&1
call :stick %XLN%-after 600 L%XLI%.BIN
goto xs-g2-end

:xs-g2-rebind-failed
>COM1 echo E0 RIG %XLN% StoreJet did not rebind with working guest I/O
goto xs-g2-end

rem g2stick: reads held after every reset until the drive is given up
rem (g269wr with a writer running beside them).
:xs-g269st
:xs-g269wr
call :g2up
if errorlevel 1 goto xs-g2-end
call :xsw arm 6
if /i "%XLN%"=="g269wr" if defined XS start "" /min cmd /c %XC%:\XSWR.CMD %XS%
call :g2read 4
ping -n 31 127.0.0.1 >NUL 2>&1
call :g2read 5
goto xs-g2-end

rem g2ata: ATA PASS-THROUGH asked twice through Windows' failure prediction
rem query (disk.sys sends SMART through the port driver, which the class
rem driver plans into ATA PASS-THROUGH (16)).
:xs-g2610at
call :g2up
if errorlevel 1 goto xs-g2-end
call :xsw arm 6
cscript //nologo %XC%:\XATA.VBS >%XL%\ATA.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-ata1 %ERRORLEVEL%
call :send %XLN%-ata1 %XL%\ATA.TXT
call :xsw mark 11
cscript //nologo %XC%:\XATA.VBS >%XL%\ATA.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-ata2 %ERRORLEVEL%
call :send %XLN%-ata2 %XL%\ATA.TXT
ping -n 11 127.0.0.1 >NUL 2>&1
call :stick %XLN%-after 300 L%XLI%.BIN
:xs-g2-end
call :xsw end 6
call :g2rep
goto :eof

rem XL.12: take the log baseline after the audio device binds.
:xs-xl12
echo E0 WANT plug audio>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
call :g2rep before
cscript //nologo %XC%:\XISO.VBS %XC%:\E0DATA\ISO1.WAV %XLN% >%XL%\ISO.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-tone1 %ERRORLEVEL%
if errorlevel 1 goto xl12-report
rem Let the host sample the WAV after the first player closes.
ping -n 5 127.0.0.1 >NUL 2>&1
>COM1 echo E0 NOTE %XLN%-tone2 begin
cscript //nologo %XC%:\MPLAY.VBS %XC%:\E0DATA\ISO2.WAV 5 >%XL%\PLAY.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-tone2 %ERRORLEVEL%
call :send %XLN%-play %XL%\PLAY.TXT
:xl12-report
call :xsw end 3
call :g2rep
goto :eof
