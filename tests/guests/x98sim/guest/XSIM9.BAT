@echo off
rem XSIM9.BAT supplies the S98 phases after the matrix install. The
rem matrix set XC to the medium letter. E0STICK reports FC's results
rem on COM1. Numbered batches and LA/LD markers follow matrix9x.
:xrelease
if exist C:\E0\XSQ.ON goto xverify
echo E0 PHASE 2 release and swap>COM1
if not exist %windir%\WININIT.INI goto xready
:xdrain
call %XC%:\E0SEND.BAT wininit-pending %windir%\WININIT.INI
if exist C:\E0\XWAIT.ON goto xpending
echo x>C:\E0\XWAIT.ON
echo E0 NEXT drain WININIT>COM1
goto off

:xready
call %XC%:\E0SEND.BAT wininit-before %windir%\WININIT.BAK
call %XC%:\E0SEND.BAT setupapi-release %windir%\SETUPAPI.LOG
set XD=%windir%\SYSTEM32\DRIVERS\RDCUXHCI.SYS
fc /b %XC%:\PKG\98-ME\RDCUXHCI.SYS %XD% >C:\E0\XIMG.TXT
call %XC%:\E0SEND.BAT release-image C:\E0\XIMG.TXT
find "no differences" C:\E0\XIMG.TXT >NUL
if errorlevel 1 goto xrelimg
echo E0 CHECK s98-release-image PASS>COM1
call %XC%:\XBIND.BAT %XC%
find "RDC xHCI binding verified" C:\E0\XBIND.TXT >NUL
if errorlevel 1 goto xrelbind
echo E0 CHECK s98-release-bind PASS>COM1
rem Setup may have queued new work during detection. Leave its file intact.
if exist %windir%\WININIT.INI goto xdrain
copy /b %XC%:\XHQ.SYS C:\E0\XHQ.SYS >NUL
if errorlevel 1 goto xqueuefail
fc /b %XC%:\XHQ.SYS C:\E0\XHQ.SYS >C:\E0\XCOPY.TXT
find "no differences" C:\E0\XCOPY.TXT >NUL
if errorlevel 1 goto xqueuefail
echo [Rename]>%windir%\WININIT.INI
echo %XD%=C:\E0\XHQ.SYS>>%windir%\WININIT.INI
find "%XD%=C:\E0\XHQ.SYS" %windir%\WININIT.INI >NUL
if errorlevel 1 goto xqueuefail
call %XC%:\E0SEND.BAT wininit-queued %windir%\WININIT.INI
echo x>C:\E0\XSQ.ON
echo E0 CHECK s98-swap-queued PASS>COM1
echo E0 NEXT verify swapped image>COM1
goto off

:xverify
echo E0 PHASE 2 verify swapped image>COM1
if not exist C:\E0\XSVER.ON call %XC%:\E0SEND.BAT wininit-after %windir%\WININIT.BAK
if not exist C:\E0\XSVER.ON call %XC%:\E0SEND.BAT setupapi-test %windir%\SETUPAPI.LOG
if exist %windir%\WININIT.INI goto xpending
if exist C:\E0\XHQ.SYS goto xtestimg
set XD=%windir%\SYSTEM32\DRIVERS\RDCUXHCI.SYS
fc /b %XC%:\XHQ.SYS %XD% >C:\E0\XIMG.TXT
call %XC%:\E0SEND.BAT test-image C:\E0\XIMG.TXT
find "no differences" C:\E0\XIMG.TXT >NUL
if errorlevel 1 goto xtestimg
echo E0 CHECK s98-test-image PASS>COM1
call %XC%:\XBIND.BAT %XC%
find "RDC xHCI binding verified" C:\E0\XBIND.TXT >NUL
if errorlevel 1 goto xtestbind
echo E0 CHECK s98-test-bind PASS>COM1
echo x>C:\E0\XSVER.ON
goto ph5

:xpending
echo E0 CHECK s98-wininit FAIL Setup renames still pending>COM1
goto xfailed
:xqueuefail
echo E0 CHECK s98-swap-queued FAIL>COM1
goto xfailed
:xrelimg
echo E0 CHECK s98-release-image FAIL>COM1
goto xfailed
:xrelbind
echo E0 CHECK s98-release-bind FAIL>COM1
goto xfailed
:xtestimg
echo E0 CHECK s98-test-image FAIL>COM1
goto xfailed
:xtestbind
echo E0 CHECK s98-test-bind FAIL>COM1
:xfailed
echo E0 END>COM1
goto off

:ph5
if exist C:\E0\P6.ON goto again
echo E0 PHASE 5 legs>COM1
set XLI=
for %%n in (01 02 03 04 05 06 07 08 09 10 11 12) do call %XC%:\LFIND2.BAT %%n
if "%XLI%"=="" goto armnext
call %XC%:\E0DATA\L%XLI%.BAT
echo x>C:\E0\LD%XLI%.ON
echo E0 LEG %XLN% begin %XLK% %XLI% %XLA%>COM1
if "%XLA%"=="x29hub" goto x29hub
if "%XLA%"=="x29r" goto x29r
if "%XLA%"=="x29ones" goto x29ones
if "%XLA%"=="g2div" goto g2div
goto done

:x29r
echo E0 WANT plug stick>COM1
if "%XLN%"=="x29r0i" goto rootwait
call %XC%:\E0STICK.BAT %XLN%-stick xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx L%XLI%.BIN
:rootwait
rem Observe any later reset even when fallback is off.
call %XC%:\E0NAP.BAT xxxxxxxxxxxx
goto done

:x29hub
echo E0 WANT xsim attach %XLN%>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug stick>COM1
if "%XLN%"=="x29hd3" goto hubcontrol
call %XC%:\E0STICK.BAT %XLN%-ss xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx S%XLI%.BIN
goto hubarm
:hubcontrol
call %XC%:\E0STICK.BAT %XLN%-ss xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx L%XLI%.BIN
:hubarm
echo E0 WANT xsim arm %XLN%>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
if "%XLN%"=="x29hd3" goto done
call %XC%:\E0STICK.BAT %XLN%-usb2 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx L%XLI%.BIN
call %XC%:\E0NAP.BAT xxx
goto done

:x29ones
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT %XLN%-fb xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx F%XLI%.BIN
if "%XS%"=="" goto done
echo E0 WANT xsim arm %XLN%>COM1
call %XC%:\E0NAP.BAT x
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
echo E0 WANT xsim clear %XLN%>COM1
call %XC%:\E0NAP.BAT x
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT %XLN%-back xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx L%XLI%.BIN
goto done

:g2div
call %XC%:\XG2D9.BAT
goto done

:done
echo E0 WANT xsim end %XLN%>COM1
echo E0 LEG %XLN% end>COM1

:armnext
set XLI=
for %%n in (01 02 03 04 05 06 07 08 09 10 11 12) do call %XC%:\LFIND1.BAT %%n
if "%XLI%"=="" goto finish
call %XC%:\E0DATA\L%XLI%.BAT
start /w regedit /s %XC%:\E0DATA\LRESET.REG
start /w regedit /s %XC%:\E0DATA\L%XLI%.REG
echo x>C:\E0\LA%XLI%.ON
echo E0 LEG %XLN% armed>COM1
goto off
:finish
echo x>C:\E0\P6.ON
echo E0 END>COM1
goto off
:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
