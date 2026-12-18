@echo off
rem E0HELP supplies the medium's drive letter. Report the finite leg on COM1.
setlocal EnableExtensions
set "M=%~1:"
set "L=C:\E0"
set "TOOL=%M%\RDCUDEV.EXE"
set /p HW=<%M%\CTL.ID
set /p HUB=<%M%\HUB.ID
if exist "%L%\SLEEP.ON" goto read

echo E0 PHASE 1 install>COM1
echo E0 WANT quiet>COM1
ping -n 16 127.0.0.1 >NUL
"%TOOL%" update "%M%\QXL\qxl.inf" "PCI\VEN_1B36&DEV_0100&SUBSYS_11001AF4" >"%L%\QXL.TXT" 2>&1
>COM1 echo E0 EXIT xp-qxl %ERRORLEVEL%
call :send qxl "%L%\QXL.TXT"
"%TOOL%" havedisk "%M%\PKG\rdcuehci.inf" "%HW%" >"%L%\HAVE.TXT" 2>&1
>COM1 echo E0 EXIT install-havedisk %ERRORLEVEL%
call :send install "%L%\HAVE.TXT"
rem Let XP finish installing the controller's child devices before shutdown.
ping -n 31 127.0.0.1 >NUL
call :hub install
echo x>"%L%\SLEEP.ON"
goto off

:read
echo E0 PHASE 2 sleep>COM1
call :hub read
call :findstick
if not defined STICK goto nodrive
call :state before
call :write RAND.BIN BEFORE.BIN write-before
if errorlevel 1 goto done
call :compare RAND.BIN BEFORE.BIN read-before
if errorlevel 1 goto done
if exist "%M%\PLAYUSB.EXE" call :audio
powercfg /globalpowerflag off /option resumepassword >"%L%\POWER.TXT" 2>&1
powercfg /hibernate off >>"%L%\POWER.TXT" 2>&1
powercfg /a >>"%L%\POWER.TXT" 2>&1
call :send power "%L%\POWER.TXT"
echo E0 WANT wake s3>COM1
ping -n 6 127.0.0.1 >NUL
"%M%\PSLEEP.EXE" s3 >"%L%\S3.TXT" 2>&1
set "RC=%ERRORLEVEL%"
rem The serial device can still be settling when SetSuspendState returns.
ping -n 6 127.0.0.1 >NUL
>COM1 echo E0 EXIT suspend-s3 %RC%
call :send psleep-s3 "%L%\S3.TXT"
if not "%RC%"=="0" goto done
call :findstick
if not defined STICK goto nodrive
call :state after
call :compare RAND.BIN BEFORE.BIN read-after
call :write TESTDATA.BIN AFTER.BIN write-after
goto done

:nodrive
echo E0 CHECK stick-drive FAIL TESTDATA.BIN absent>COM1
:done
echo E0 NOTE s3-complete>COM1
ping -n 6 127.0.0.1 >NUL
echo E0 END>COM1
:off
echo E0 POWEROFF>COM1
shutdown -s -f -t 0
goto :eof

:findstick
set "STICK="
for /l %%n in (1,1,36) do (
    for %%d in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do (
        if exist %%d:\TESTDATA.BIN set "STICK=%%d:"
    )
    if defined STICK goto found
    ping -n 6 127.0.0.1 >NUL
)
goto :eof
:found
echo E0 NOTE stick is %STICK%>COM1
goto :eof

:hub
"%TOOL%" show "%HUB%" >"%L%\HUB.TXT" 2>&1
call :send hub-%1 "%L%\HUB.TXT"
goto :eof

:state
"%TOOL%" show "%HW%" >"%L%\CTL.TXT" 2>&1
call :send controller-%1 "%L%\CTL.TXT"
"%TOOL%" show "USB\VID_46F4&PID_0001\SLSTICK0001" >"%L%\STICK.TXT" 2>&1
call :send stick-%1 "%L%\STICK.TXT"
"%TOOL%" svc rdcuehci >"%L%\SVC.TXT" 2>&1
call :send service-%1 "%L%\SVC.TXT"
goto :eof

:audio
rem Give the guest's USB audio class driver time to bind.
for /l %%n in (1,1,12) do (
    "%TOOL%" show "USB\VID_46F4&PID_0002" >"%L%\USBWAVE.TXT" 2>&1
    findstr /i /c:"service = usbaudio" "%L%\USBWAVE.TXT" >NUL
    if not errorlevel 1 goto playback
    ping -n 6 127.0.0.1 >NUL
)
:playback
call :send audio-device "%L%\USBWAVE.TXT"
"%M%\PLAYUSB.EXE" >"%L%\WAVE.TXT" 2>&1
>COM1 echo E0 EXIT audio %ERRORLEVEL%
call :send audio "%L%\WAVE.TXT"
goto :eof

:write
copy /b /y "%M%\E0DATA\%1" "%STICK%\%2" >"%L%\COPY.TXT" 2>&1
if errorlevel 1 (
    echo E0 CHECK %3 FAIL copy to %STICK%\%2>COM1
    call :send copy-%3 "%L%\COPY.TXT"
    exit /b 1
)
call :compare %1 %2 %3
exit /b %ERRORLEVEL%

:compare
fc /b "%M%\E0DATA\%1" "%STICK%\%2" >"%L%\CMP.TXT" 2>&1
if errorlevel 1 (
    echo E0 CHECK %3 FAIL compare %STICK%\%2>COM1
    call :send compare-%3 "%L%\CMP.TXT"
    exit /b 1
)
echo E0 CHECK %3 PASS %STICK%\%2>COM1
exit /b 0

:send
echo E0 LOG-BEGIN %1>COM1
type "%~2">COM1
echo.>COM1
echo E0 LOG-END %1>COM1
goto :eof
