@echo off
rem NLEG.CMD - the guest side of a reading of the window's unattended mode,
rem the script installer and the run's guard on Windows 2000 to 10
rem (tests/guests/installer/README.md, inst_run.py --unattended; design
rem record 0002, section 9.3). Copied onto the medium as RLEG.CMD and run
rem there by tests/guests/rdcu-nt's poller at every logon, %1 the medium's
rem drive letter. One phase per Windows start, chosen by the marker files
rem in C:\RDCU. The guest only reports: what it ran and what it saw goes to
rem COM1.
rem
rem   phase 1  the script installer's /list; the window's unattended
rem            install (RDCUWIZ.EXE /unattended, started by NWAIT.CMD and
rem            waited for), and while it runs the script installer's
rem            install, which the run's guard is to refuse; switched off
rem   phase 2  after a cold start: the script installer again (the same
rem            version, kept), and with /force (replaced); the uninstall
rem            by the installed copy of the script installer; a restart
rem   phase 3  after the restart: what is left; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XHC=PCI\VEN_1B36&DEV_000D"
set "XS=%XC%:\PKG\tools\rdcuinst\RDCUSCR.EXE"
set "XWZ=%XC%:\PKG\tools\rdcuinst\RDCUWIZ.EXE"
set "XU=C:\RDCUSB\RDCUSCR.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XWZ=%XC%:\PKG\tools\rdcuinst\RDCUWZ64.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XU=C:\RDCUSB\RDCUSC64.EXE"
set XW=61
ver | find "Version 10." >NUL 2>&1
if not errorlevel 1 set XW=241
if exist %XL%\P4.ON goto again
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2

rem ---------------------------------------------------------------- phase 1
echo x>%XL%\P2.ON
echo R PHASE 1 list-unattended-guard>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state before
call :run list "%XS%" /list
rem The window, unattended, waited for by NWAIT.CMD in a window of its
rem own; the script installer started while it runs.
if exist %XL%\W.END del %XL%\W.END
if exist %XL%\W.EXIT del %XL%\W.EXIT
if exist %XL%\RUNW.LOG del %XL%\RUNW.LOG
>COM1 echo R RUN window-unattended
start "nwait" /min cmd /c %XC%:\NWAIT.CMD
ping -n 21 127.0.0.1 >NUL 2>&1
call :run second "%XS%" /notray
set XN=0
:wwait
if exist %XL%\W.END goto wdone
set /a XN=XN+1
if %XN% GEQ 180 goto wlate
ping -n 6 127.0.0.1 >NUL 2>&1
goto wwait
:wlate
>COM1 echo R WINDOW-NOT-ENDED after 900 s
:wdone
if exist %XL%\W.EXIT (
    >COM1 echo R LOG-BEGIN exit-window
    type %XL%\W.EXIT>COM1
    >COM1 echo R LOG-END exit-window
)
call :send log-window %XL%\RUNW.LOG
ping -n 31 127.0.0.1 >NUL 2>&1
call :state install
call :files install
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\P3.ON
echo R PHASE 2 same-version-force-uninstall>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :state boot
call :files boot
call :run same "%XS%" /notray
call :run force "%XS%" /force /notray
call :state force
call :run uninstall "%XU%" /uninstall
call :state uninstalled
call :files uninstalled
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\P4.ON
echo R PHASE 3 after-restart>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state afterrestart
call :files afterrestart
"%XT%" snap >%XL%\SNAP.TXT 2>&1
call :send snap-afterrestart %XL%\SNAP.TXT
echo R END>COM1
goto off

rem ---------------------------------------------------------------- parts
rem :run name program switches - the program run with its own log, its
rem exit code, what it printed and the log sent.
:run
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
>COM1 echo R RUN %1 %2 %3 %4
"%~2" %3 %4 /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT %1 %ERRORLEVEL%
call :send out-%1 %XL%\RUN.TXT
call :send log-%1 %XL%\RUN.LOG
goto :eof

rem :state name - the controller and the service.
:state
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-%1 %XL%\SHOW.TXT
"%XT%" svc rdcuxhci >%XL%\SVC.TXT 2>&1
call :send svc-%1 %XL%\SVC.TXT
goto :eof

rem :files name - the install folder and the driver files.
:files
if exist %XL%\FILES.TXT del %XL%\FILES.TXT
echo --- C:\RDCUSB>>%XL%\FILES.TXT
dir /a /b C:\RDCUSB >>%XL%\FILES.TXT 2>&1
echo --- drivers>>%XL%\FILES.TXT
dir /b %SystemRoot%\system32\drivers\rdcu*.* >>%XL%\FILES.TXT 2>&1
call :send files-%1 %XL%\FILES.TXT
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

:again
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
