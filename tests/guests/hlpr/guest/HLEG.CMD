@echo off
rem HLEG.CMD - the guest side of the helper's reading on Windows 2000 to 7
rem (tests/guests/hlpr/README.md). run_hlpr.py puts it on the medium as
rem RLEG.CMD, which tests/guests/rdcu-nt/guest/RPOLL.CMD runs at every
rem logon, %1 the medium's drive letter, and puts that folder's own
rem RLEG.CMD beside it as RLEGO.CMD. One case a Windows start:
rem
rem   first start  RLEGO.CMD's phase 1: the driver installed from
rem                PKG\rdcuxhci.inf, then switched off
rem   every later  the case set at the start before read: its values, the
rem                helper's service, the controller, a stick plugged and a
rem                1 MiB file written to it and compared (transfers, so a
rem                polled controller is active), 30 s let pass (the poller
rem                idle again), the USB Tree's /report; then the next case
rem                of CASES.TXT set (HSET.VBS) and a restart, or END
rem
rem Case 0 is the system as the install left it, nothing set. The values
rem a case sets are read by the driver at its start and by the helper when
rem it loads at boot, so each is set before the start it is read in. The
rem guest only reports: what it ran and saw goes to COM1.
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XH=cscript //nologo %XC%:\HSET.VBS"
set "XHC=PCI\VEN_1B36&DEV_000D"
if not exist %XL%\P2.ON goto first
if exist %XL%\HDONE.ON goto again

set "XN=0"
if exist %XL%\HN.TXT set /p XN=<%XL%\HN.TXT
set "XCASE=base"
if not "%XN%"=="0" call :pick %XN%
echo R CASE %XN% %XCASE%>COM1
%XH% show >%XL%\VAL.TXT 2>&1
call :send val-%XCASE% %XL%\VAL.TXT
"%XT%" svc rdcuhlpr >%XL%\SVC.TXT 2>&1
call :send svc-hlpr-%XCASE% %XL%\SVC.TXT
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-%XCASE% %XL%\SHOW.TXT
echo R WANT plug stick>COM1
call :stick stick-%XCASE% 300 R%XN%.BIN
ping -n 31 127.0.0.1 >NUL 2>&1
if exist %XL%\REP.TXT del %XL%\REP.TXT
%XH% tree %XC%:\RDCUTR32.EXE %XL%\REP.TXT >%XL%\TR.TXT 2>&1
call :send tree-code-%XCASE% %XL%\TR.TXT
call :send rep-%XCASE% %XL%\REP.TXT

rem The next case, set for the next start.
set /a XN+=1
set "XCASE="
call :pick %XN%
if not defined XCASE goto done
%XH% set %XM% %XF% %XI% >%XL%\VAL.TXT 2>&1
call :send set-%XCASE% %XL%\VAL.TXT
>%XL%\HN.TXT echo %XN%
echo R RESTART>COM1
goto restart
:done
echo x>%XL%\HDONE.ON
echo R END>COM1
goto off

rem :pick n - the n-th line of CASES.TXT ("name mode fine inject", "-" a
rem value deleted): XCASE, XM, XF, XI; XCASE left unset past the last.
:pick
set /a XK=0
for /f "usebackq tokens=1-4" %%a in ("%XC%:\CASES.TXT") do call :pick1 %1 %%a %%b %%c %%d
goto :eof
:pick1
set /a XK+=1
if not "%XK%"=="%1" goto :eof
set "XCASE=%2"
set "XM=%3"
set "XF=%4"
set "XI=%5"
goto :eof

rem :stick check seconds name - RLEG.CMD's: a drive with TESTDATA.BIN looked
rem for every 5 s, RAND.BIN copied to it under the name and compared byte
rem for byte.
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
goto :eof
:st9
>COM1 echo R CHECK %1-write FAIL no drive with TESTDATA.BIN in %2 s
goto :eof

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

:first
rem The install, by RLEGO.CMD's phase 1, which switches the guest off.
call %XC%:\RLEGO.CMD %XC%
goto end

:again
echo R PHASE again>COM1
echo R END already>COM1
:off
echo R POWEROFF>COM1
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -s -f -t 0
) else (
    "%XT%" off
)
goto end
:restart
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -r -f -t 0
) else (
    "%XT%" restart
)
:end
