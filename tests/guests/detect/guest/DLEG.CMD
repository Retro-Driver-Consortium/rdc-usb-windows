@echo off
rem DLEG.CMD - the guest side of a detection reading on Windows 2000 to 7
rem (tests/guests/detect/README.md). Copied onto the medium as RLEG.CMD
rem and run there by tests/guests/rdcu-nt's poller (RSETUP.CMD, RPOLL.CMD,
rem RRUN.VBS) at every logon, %1 the medium's drive letter. One phase per
rem start, chosen by marker files in C:\RDCU. Every reading is RDDET.EXE's
rem report, sent to COM1 between R LOG-BEGIN and R LOG-END lines; the only
rem changes made are those each phase names.
rem
rem   phase 1  the controllers with the system's own drivers as installed;
rem            then the standalone EHCI (PCI\VEN_8086&DEV_24CD) disabled as
rem            Device Manager disables it (RDCUDEV disable) and read again
rem   phase 2  read after a cold start with it disabled; enabled again and
rem            read; the OHCI driver's service (usbohci; on 2000 openhci)
rem            set to Start 4 (disabled)
rem   phase 3  read after a cold start with that service disabled; Start 3
rem            put back
rem   phase 4  read after a cold start with three controllers taken away
rem            by the host (the standalone EHCI, the second OHCI and the
rem            NEC xHCI): their entries left behind; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XD=%XC%:\RDDET.EXE"
set "XE=PCI\VEN_8086&DEV_24CD"
if exist %XL%\P5.ON goto again
if exist %XL%\P4.ON goto ph4
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2

echo x>%XL%\P2.ON
echo R PHASE 1 own>COM1
echo R WANT quiet>COM1
ping -n 181 127.0.0.1 >NUL 2>&1
call :det own
"%XT%" disable "%XE%" >%XL%\ACT.TXT 2>&1
>COM1 echo R EXIT disable %ERRORLEVEL%
call :send act-disable %XL%\ACT.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
call :det disabled-live
goto off

:ph2
echo x>%XL%\P3.ON
echo R PHASE 2 disabled>COM1
echo R WANT quiet>COM1
ping -n 121 127.0.0.1 >NUL 2>&1
call :det disabled-boot
"%XT%" enable "%XE%" >%XL%\ACT.TXT 2>&1
>COM1 echo R EXIT enable %ERRORLEVEL%
call :send act-enable %XL%\ACT.TXT
ping -n 61 127.0.0.1 >NUL 2>&1
call :det enabled-live
rem 2000 names its OHCI driver openhci (openhci.sys); XP and later usbohci.
set "XO=OHCI"
if not exist %SystemRoot%\system32\drivers\usbohci.sys set "XO=OPENHCI"
regedit /s %XC%:\%XO%OFF.REG
>COM1 echo R EXIT ohci-start4 %XO% %ERRORLEVEL%
goto off

:ph3
echo x>%XL%\P4.ON
echo R PHASE 3 service-disabled>COM1
echo R WANT quiet>COM1
ping -n 121 127.0.0.1 >NUL 2>&1
call :det svcoff
set "XO=OHCI"
if not exist %SystemRoot%\system32\drivers\usbohci.sys set "XO=OPENHCI"
regedit /s %XC%:\%XO%ON.REG
>COM1 echo R EXIT ohci-start3 %XO% %ERRORLEVEL%
goto off

:ph4
echo x>%XL%\P5.ON
echo R PHASE 4 stale>COM1
echo R WANT quiet>COM1
ping -n 121 127.0.0.1 >NUL 2>&1
call :det stale
echo R END>COM1
goto off

:det
if exist %XL%\DET.TXT del %XL%\DET.TXT
"%XD%" %XL%\DET.TXT
>COM1 echo R EXIT rddet-%1 %ERRORLEVEL%
call :send det-%1 %XL%\DET.TXT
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
