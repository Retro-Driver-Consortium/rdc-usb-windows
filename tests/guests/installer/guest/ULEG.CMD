@echo off
rem ULEG.CMD - the guest side of a reading of the uninstall run from the
rem installed copy on Windows 2000 to 10 (tests/guests/installer/README.md,
rem inst_run.py --installed-uninstall). Copied onto the medium as RLEG.CMD
rem and run there by tests/guests/rdcu-nt's poller at every logon, %1 the
rem medium's drive letter. One phase per Windows start, chosen by the
rem marker files in C:\RDCU. The guest only reports: what it ran and what
rem it saw goes to COM1.
rem
rem   phase 1  RDCUINST.EXE /yes from the medium's package (the install);
rem            switched off
rem   phase 2  after a cold start: the installed copy's console program,
rem            C:\RDCUSB\RDCUINST.EXE (RDCUIN64.EXE on 64-bit Windows),
rem            /uninstall /yes /nopause: its exit code, what it printed and
rem            the log, which the copy it starts writes too; while it runs,
rem            every folder RDCU* under TEMP and its access list, read
rem            once a second by UWATCH.CMD; after it, TEMP and the install
rem            folder; a restart
rem   phase 3  after the restart: TEMP, the install folder, what is left;
rem            END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XHC=PCI\VEN_1B36&DEV_000D"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
set "XU=C:\RDCUSB\RDCUINST.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XP=%XC%:\PKG\tools\rdcuinst\RDCUIN64.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XU=C:\RDCUSB\RDCUIN64.EXE"
set XW=61
ver | find "Version 10." >NUL 2>&1
if not errorlevel 1 set XW=241
if exist %XL%\P4.ON goto again
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2

rem ---------------------------------------------------------------- phase 1
echo x>%XL%\P2.ON
echo R PHASE 1 install>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state before
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
>COM1 echo R RUN install
"%XP%" /yes /nopause /notray /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT install %ERRORLEVEL%
call :send out-install %XL%\RUN.TXT
call :send log-install %XL%\RUN.LOG
ping -n 61 127.0.0.1 >NUL 2>&1
call :state install
call :files install
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\P3.ON
echo R PHASE 2 uninstall-installed-copy>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :state boot
call :files boot
call :temp before
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
if exist %XL%\WATCH.TXT del %XL%\WATCH.TXT
if exist %XL%\WSTOP.ON del %XL%\WSTOP.ON
start "uwatch" /min cmd /c %XC%:\UWATCH.CMD
>COM1 echo R RUN uninstall %XU%
"%XU%" /uninstall /yes /nopause /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT uninstall %ERRORLEVEL%
echo x>%XL%\WSTOP.ON
ping -n 6 127.0.0.1 >NUL 2>&1
call :send out-uninstall %XL%\RUN.TXT
call :send log-uninstall %XL%\RUN.LOG
call :send watch %XL%\WATCH.TXT
call :temp uninstalled
call :state uninstalled
call :files uninstalled
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\P4.ON
echo R PHASE 3 after-restart>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :temp afterrestart
call :state afterrestart
call :files afterrestart
"%XT%" snap >%XL%\SNAP.TXT 2>&1
call :send snap-afterrestart %XL%\SNAP.TXT
echo R END>COM1
goto off

rem ---------------------------------------------------------------- parts
rem :temp name - the folders RDCU* under TEMP, and every file in them.
:temp
if exist %XL%\TEMP.TXT del %XL%\TEMP.TXT
echo --- TEMP %TEMP%>>%XL%\TEMP.TXT
dir /ad /b "%TEMP%\RDCU*" >>%XL%\TEMP.TXT 2>&1
dir /s /b "%TEMP%\RDCU*" >>%XL%\TEMP.TXT 2>&1
call :send temp-%1 %XL%\TEMP.TXT
goto :eof

rem :state name - the controller and the service.
:state
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-%1 %XL%\SHOW.TXT
"%XT%" svc rdcuxhci >%XL%\SVC.TXT 2>&1
call :send svc-%1 %XL%\SVC.TXT
goto :eof

rem :files name - the install folder, the folder of the local copies, the
rem driver files, and the registry's list of files to be renamed or
rem deleted at the next start.
:files
if exist %XL%\FILES.TXT del %XL%\FILES.TXT
echo --- C:\RDCUSB>>%XL%\FILES.TXT
dir /a /b C:\RDCUSB >>%XL%\FILES.TXT 2>&1
echo --- %SystemRoot%\RDCUSB>>%XL%\FILES.TXT
dir /s /b %SystemRoot%\RDCUSB >>%XL%\FILES.TXT 2>&1
echo --- drivers>>%XL%\FILES.TXT
dir /b %SystemRoot%\system32\drivers\rdcu*.* >>%XL%\FILES.TXT 2>&1
echo --- PendingFileRenameOperations>>%XL%\FILES.TXT
reg query "HKLM\SYSTEM\CurrentControlSet\Control\Session Manager" /v PendingFileRenameOperations >>%XL%\FILES.TXT 2>&1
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
