@echo off
rem ELEG.CMD - installer EHCI box, run as RLEG.CMD by the NT poller.
rem %1 is the medium letter. State and step outputs use the R protocol.
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
set "XHC=PCI\VEN_8086&DEV_293A"
if exist %XC%:\EALONE.TXT set "XHC=PCI\VEN_8086&DEV_24CD"
if exist %XL%\P9.ON goto again
if exist %XL%\P3.ON goto ph3
if exist %XL%\ETRIED.ON goto retryinterrupted
if exist %XL%\ERETRY.ON goto retryuninstall
if exist %XL%\P2.ON goto ph2
echo R PHASE 1 ehci-install>COM1
echo R WANT quiet>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :state before
call :run list /list
if exist %XC%:\EREFUSE.TXT goto refuse
if exist %XC%:\EXPBOOT.TXT (
    call :xpboot
    if errorlevel 1 goto diagnostic_fail
    rem A restart during Setup must boot into the reading, not run Setup twice.
    echo x>%XL%\P2.ON
    echo R NOTE ehci-install-started>COM1
)
call :run install /ehci /yes
echo x>%XL%\P2.ON
goto off
:xpboot
rem The XP RTM base has one Windows entry. Preserve its existing options.
bootcfg /raw "/sos /bootlog" /a /id 1 >%XL%\XPBOOT.TXT 2>&1
if errorlevel 1 goto xpboot_fail
call :send xp-boot-options %XL%\XPBOOT.TXT
echo R NOTE XP boot diagnostics enabled>COM1
exit /b 0
:xpboot_fail
call :send xp-boot-options %XL%\XPBOOT.TXT
echo R NOTE XP boot diagnostics failed>COM1
exit /b 1
:diagnostic_fail
echo x>%XL%\P9.ON
echo R END>COM1
goto off
:refuse
call :run refuse /ehci /yes
call :state refused
echo x>%XL%\P9.ON
echo R END>COM1
goto off
:ph2
echo R PHASE 2 ehci-devices>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :state boot
if exist %XC%:\EFIRST.TXT (
    echo R NOTE ehci-first-boot>COM1
    echo x>%XL%\P9.ON
    echo R END>COM1
    goto off
)
if exist %XC%:\EALONE.TXT goto hiddone
echo R WANT plug kbd>COM1
echo R WANT plug mouse>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd kbd
:hiddone
echo R WANT plug stick>COM1
call :stick stick-hs 300 RAND1.BIN
call :state devices
if not defined XS goto unplug
"%XT%" flush %XS% >%XL%\STEP.TXT 2>&1
>COM1 echo R EXIT flush %ERRORLEVEL%
call :send out-flush %XL%\STEP.TXT
ping -n 21 127.0.0.1 >NUL 2>&1
:unplug
echo R WANT unplug stick>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :state unplugged
echo R WANT plug stick>COM1
call :stick stick-replug 300 RAND2.BIN
call :state replugged
call :cycle disable
call :state disabled
if exist %XC%:\EALONE.TXT (
    echo R WANT ehci-port before-enable>COM1
    ping -n 31 127.0.0.1 >NUL 2>&1
)
if exist %XC%:\EALONE.TXT echo R NOTE enabling-ehci>COM1
call :cycle enable
if exist %XC%:\EALONE.TXT echo R WANT ehci-port after-enable>COM1
call :stick stick-enabled 300 RAND3.BIN
call :state enabled
call :run noehci /noehci /yes
call :state unticked
set "XU=uninstall"
goto uninstall
:retryuninstall
echo x>%XL%\ETRIED.ON
set "XU=uninstall-retry"
:uninstall
echo R WANT finish-pnp>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" waitpnp >%XL%\PNP.TXT 2>&1
>COM1 echo R EXIT pnp-%XU% %ERRORLEVEL%
call :send pnp-%XU% %XL%\PNP.TXT
call :run %XU% /uninstall /yes
if "%XE%"=="0" goto uninstalled
if "%XE%"=="3" goto uninstalled
if not "%XE%"=="4" goto uninstallblocked
if exist %XL%\ERETRY.ON goto uninstallblocked
find /i "Windows is still installing something after a minute" %XL%\RUN.LOG >NUL 2>&1
if errorlevel 1 goto uninstallblocked
echo x>%XL%\ERETRY.ON
echo R NOTE uninstall-retry>COM1
goto off
:retryinterrupted
echo R NOTE uninstall retry interrupted>COM1
goto blockedstate
:uninstallblocked
echo R NOTE uninstall blocked, exit %XE% >COM1
:blockedstate
call :state uninstall-blocked
goto done
:uninstalled
echo x>%XL%\P3.ON
echo R RESTART>COM1
"%XT%" restart
goto end
:ph3
echo R PHASE 3 ehci-afterrestart>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :state final
:done
echo x>%XL%\P9.ON
echo R END>COM1
goto off
:run
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
"%XP%" %2 %3 /nopause /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
set "XE=%ERRORLEVEL%"
>COM1 echo R EXIT %1 %XE%
call :send out-%1 %XL%\RUN.TXT
call :send log-%1 %XL%\RUN.LOG
goto :eof
:cycle
"%XT%" %1 "%XHC%" >%XL%\STEP.TXT 2>&1
>COM1 echo R EXIT %1 %ERRORLEVEL%
call :send out-%1 %XL%\STEP.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
goto :eof
:state
"%XT%" show PCI\ >%XL%\CTRL.TXT 2>&1
>COM1 echo R EXIT ctrl-%1 %ERRORLEVEL%
call :send ctrl-%1 %XL%\CTRL.TXT
"%XT%" snap >%XL%\SNAP.TXT 2>&1
>COM1 echo R EXIT snap-%1 %ERRORLEVEL%
call :send snap-%1 %XL%\SNAP.TXT
"%XT%" tree >%XL%\TREE.TXT 2>&1
>COM1 echo R EXIT tree-%1 %ERRORLEVEL%
call :send tree-%1 %XL%\TREE.TXT
goto :eof
:kbd
if exist %XL%\KBD.ON del %XL%\KBD.ON
>COM1 echo R WANT type %1 %XC%
set /a XW=0
:kbd1
if exist %XL%\KBD.ON goto kbd2
if %XW% GEQ 240 goto kbd3
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto kbd1
:kbd2
set /p XK=<%XL%\KBD.ON
>COM1 echo R CHECK %1 PASS token %XK% after %XW% s
goto :eof
:kbd3
>COM1 echo R CHECK %1 FAIL no line typed in 240 s
goto :eof

rem :stick check seconds name - as E0LEG.CMD's: a drive with TESTDATA.BIN
rem looked for every 5 s, RAND.BIN copied to it under the name and compared
rem byte for byte, TESTDATA.BIN compared with the medium's copy.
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
>COM1 echo R NOTE %1 drive %XS%: after %XW% s
ping -n 21 127.0.0.1 >NUL 2>&1
if exist %XS%:\%3 del /f /q %XS%:\%3 >NUL 2>&1
copy /y %XC%:\RDATA\RAND.BIN %XS%:\%3 >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\RDATA\RAND.BIN %XS%:\%3 >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR=PASS"
>COM1 echo R CHECK %1-write %XR% %XS%:\%3
fc /b %XC%:\RDATA\TESTDATA.BIN %XS%:\TESTDATA.BIN >%XL%\FC2.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL fc exit %XFE%"
if "%XFE%"=="0" find "no differences" %XL%\FC2.TXT >NUL 2>&1
if "%XFE%"=="0" if not errorlevel 1 set "XR=PASS"
>COM1 echo R CHECK %1-read %XR%
goto :eof
:st9
>COM1 echo R CHECK %1-write FAIL no drive with TESTDATA.BIN in %2 s
>COM1 echo R CHECK %1-read FAIL no drive
goto :eof

:send
if not exist "%~2" (
    >COM1 echo R LOG-MISSING %1 %2
    goto :eof
)
>COM1 echo R LOG-BEGIN %1
type "%~2">COM1
echo.>COM1
>COM1 echo R LOG-END %1
goto :eof

:again
echo R END already>COM1
:off
echo R POWEROFF>COM1
"%XT%" off
:end
