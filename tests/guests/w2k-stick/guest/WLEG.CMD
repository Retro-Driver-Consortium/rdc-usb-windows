@echo off
rem WLEG.CMD - the guest side of the Windows 2000 stick readings, run by
rem WPOLL.CMD from the reading's medium, %1 the medium's drive letter
rem (tests/guests/w2k-stick/README.md). The medium's MODE.TXT names what
rem this start does; the guest only reports, on COM1.
rem
rem   prep-rdcu      rdcuxhci installed from PKG\rdcuxhci.inf as Have Disk
rem                  does it (RDCUDEV havedisk), RDCUQ.REG merged first
rem   prep-xhci98    xHCI98's package installed (INSTALL.BAT /console)
rem   prep-ehci      nothing installed: Windows' own EHCI driver is left to
rem                  install itself
rem   warm           a stick plugged, its drive read, and left in at the
rem                  switch off, so that later starts find it installed
rem   session <how>  a stick plugged, a 1 MiB file copied to it and
rem                  compared, then <how>: u0 unplugged at once, u20 after
rem                  20 s, u120 after 120 s, flush FlushFileBuffers on the
rem                  volume then unplugged, eject CM_Request_Device_Eject
rem                  then unplugged, shut switched off with it in
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\WSTK"
set "XW=%XC%:\WSTK.EXE"
set "XT=%XC%:\RDCUDEV.EXE"
set "XM1="
set "XM2="
for /f "usebackq tokens=1,2" %%a in ("%XC%:\MODE.TXT") do (
    set "XM1=%%a"
    set "XM2=%%b"
)
echo R PHASE %XM1% %XM2%>COM1
if "%XM1%"=="prep-rdcu" goto prdcu
if "%XM1%"=="prep-xhci98" goto pxhci
if "%XM1%"=="prep-ehci" goto pehci
if "%XM1%"=="warm" goto warm
if "%XM1%"=="session" goto sess
echo R END unknown mode>COM1
goto off

:prdcu
"%XT%" tree >%XL%\T.TXT 2>&1
call :send tree-before %XL%\T.TXT
echo R WANT quiet>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
regedit /s %XC%:\RDCUQ.REG
>COM1 echo R EXIT regedit %ERRORLEVEL%
"%XT%" havedisk %XC%:\PKG\rdcuxhci.inf "PCI\VEN_1B36&DEV_000D" >%XL%\I.TXT 2>&1
>COM1 echo R EXIT install-havedisk %ERRORLEVEL%
call :send install %XL%\I.TXT
ping -n 61 127.0.0.1 >NUL 2>&1
"%XT%" show "PCI\VEN_1B36&DEV_000D" >%XL%\S.TXT 2>&1
call :send ctrl %XL%\S.TXT
echo R END>COM1
goto off

:pxhci
echo R WANT quiet>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
pushd %XC%:\PKG
call INSTALL.BAT /console /yes /nopause /log %XL%\INSTALL.LOG >%XL%\I.TXT 2>&1
>COM1 echo R EXIT install %ERRORLEVEL%
popd
call :send install %XL%\I.TXT
call :send install-log %XL%\INSTALL.LOG
ping -n 61 127.0.0.1 >NUL 2>&1
"%XT%" show "PCI\VEN_1B36&DEV_000D" >%XL%\S.TXT 2>&1
call :send ctrl %XL%\S.TXT
echo R END>COM1
goto off

:pehci
rem The image has no usbd.sys (its USB 1.1 stack was never installed) and
rem usb.inf's EHCI sections do not copy it, while usbhub20.sys imports it:
rem without it Windows stops at the next start (STOP 0xC000026C, usbhub20.sys
rem not loaded). It is taken from the image's own sp4.cab.
if not exist %SystemRoot%\system32\drivers\usbd.sys expand "%SystemRoot%\Driver Cache\i386\sp4.cab" -F:usbd.sys %SystemRoot%\system32\drivers >%XL%\X.TXT 2>&1
if exist %SystemRoot%\system32\drivers\usbd.sys (echo R NOTE usbd.sys present>COM1) else (echo R NOTE usbd.sys missing>COM1)
call :send expand %XL%\X.TXT
echo R WANT quiet>COM1
ping -n 121 127.0.0.1 >NUL 2>&1
"%XT%" show "PCI\VEN_8086" >%XL%\S.TXT 2>&1
call :send ctrl %XL%\S.TXT
"%XT%" tree >%XL%\T.TXT 2>&1
call :send tree %XL%\T.TXT
echo R END>COM1
goto off

:warm
"%XT%" tree >%XL%\T.TXT 2>&1
call :send tree-boot %XL%\T.TXT
echo R WANT plug stick>COM1
call :drive 420
if not defined XS goto warmx
>COM1 echo R NOTE drive %XS%: after %XN% s
"%XW%" info %XS% >%XL%\INFO.TXT 2>&1
call :send info %XL%\INFO.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
:warmx
"%XT%" tree >%XL%\T.TXT 2>&1
call :send tree-stick %XL%\T.TXT
echo R END>COM1
goto off

:sess
echo R WANT plug stick>COM1
call :drive 300
if defined XS goto sess1
>COM1 echo R CHECK write FAIL no drive with TESTDATA.BIN in 300 s
echo R END>COM1
goto off
:sess1
>COM1 echo R NOTE drive %XS%: after %XN% s
"%XW%" info %XS% >%XL%\INFO.TXT 2>&1
call :send info %XL%\INFO.TXT
ping -n 21 127.0.0.1 >NUL 2>&1
echo R MARK copy-start>COM1
copy /y %XC%:\RDATA\RAND.BIN %XS%:\RANDS.BIN >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\RDATA\RAND.BIN %XS%:\RANDS.BIN >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR=PASS"
>COM1 echo R CHECK write %XR% %XS%:\RANDS.BIN
echo R MARK copied>COM1
if "%XM2%"=="u0" goto pu0
if "%XM2%"=="u20" goto pu20
if "%XM2%"=="u120" goto pu120
if "%XM2%"=="flush" goto pflush
if "%XM2%"=="eject" goto peject
if "%XM2%"=="shut" goto pshut
echo R NOTE unknown procedure %XM2%>COM1
goto pu0
:pu20
ping -n 21 127.0.0.1 >NUL 2>&1
goto pu0
:pu120
ping -n 121 127.0.0.1 >NUL 2>&1
goto pu0
:pflush
"%XW%" flush %XS% >%XL%\FL.TXT 2>&1
>COM1 echo R EXIT flush %ERRORLEVEL%
call :send flush %XL%\FL.TXT
goto pu0
:peject
"%XW%" eject "USB\VID_46F4&PID_0001" >%XL%\EJ.TXT 2>&1
>COM1 echo R EXIT eject %ERRORLEVEL%
call :send eject %XL%\EJ.TXT
ping -n 11 127.0.0.1 >NUL 2>&1
goto pu0
:pshut
echo R NOTE switched off with the stick in>COM1
echo R END>COM1
goto off
:pu0
echo R WANT unplug stick>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\T.TXT 2>&1
call :send tree-after %XL%\T.TXT
echo R END>COM1
goto off

rem ---------------------------------------------------------------- parts
rem :drive seconds - a drive whose root holds TESTDATA.BIN, looked for
rem every 5 s: its letter in XS, the seconds waited in XN.
:drive
set "XS="
set /a XN=0
:dr1
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if defined XS goto :eof
if %XN% GEQ %1 goto :eof
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XN+=5
goto dr1

:send
if not exist "%~2" (
    echo R LOG-MISSING %1 %2>COM1
    goto :eof
)
echo R LOG-BEGIN %1>COM1
type "%~2">COM1
echo.>COM1
echo R LOG-END %1>COM1
goto :eof

:off
echo R POWEROFF>COM1
"%XW%" off
