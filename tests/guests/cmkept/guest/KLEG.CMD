@echo off
rem KLEG.CMD - the guest side of the Windows 8.1 x64 kept-child reading
rem (tests/guests/cmkept/README.md, run_cmkept.py). Copied onto the medium as
rem RLEG.CMD and run there by tests/guests/rdcu-nt's poller at every logon, %1
rem the medium's drive letter. One phase per Windows start, chosen by the marker
rem files in C:\RDCU. The guest only reports on COM1; kept_eval.py judges.
rem
rem   phase 1  the system before; the log values set under Services\RdcUsb; the
rem            connection manager (the qemu flavour, test-signed) installed on the
rem            controller by Have Disk and on its switch ports by Update; with
rem            VERIFY.TXT Driver Verifier switched on for rdcucm.sys; switched off
rem   phase 2  after a cold start: the state, the installed image's SHA-256, the
rem            verifier's query; then R WANT cycles (the host plugs and pulls the
rem            enclosure over QMP), SNAP lines for XSN rounds; the tree, the
rem            verifier's query and the System log's bugcheck evidence; R END;
rem            switched off
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XP=%XC%:\PKG"
set XW=61
set XSN=60
if exist %XC%:\SNAPS.TXT for /f %%n in (%XC%:\SNAPS.TXT) do set XSN=%%n
set XFD=0
if exist %XC%:\FAULTWAIT.TXT for /f %%n in (%XC%:\FAULTWAIT.TXT) do set XFD=%%n
if exist %XL%\P5.ON goto again
if exist %XL%\P2.ON goto ph2

rem ---------------------------------------------------------------- phase 1
echo x>%XL%\P2.ON
echo R PHASE 1 kept-install>COM1
call :ver
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-before %XL%\TREE.TXT
call :tb before
reg add HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb /v RdcUsbCmLogDebugView /t REG_DWORD /d 1 /f >NUL 2>&1
>COM1 echo R EXIT logview %ERRORLEVEL%
reg add HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb /v RdcUsbCmLogVerbosity /t REG_DWORD /d 2 /f >NUL 2>&1
>COM1 echo R EXIT loglevel %ERRORLEVEL%
if exist %XC%:\FORCEQ.TXT reg add HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb /v RdcUsbCmQemuForceQueuedRelease /t REG_DWORD /d 1 /f >NUL 2>&1
if exist %XC%:\FORCEQ.TXT >COM1 echo R EXIT forcequeued %ERRORLEVEL%
if exist %XC%:\FAILALLOC.TXT for /f %%n in (%XC%:\FAILALLOC.TXT) do reg add HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb /v RdcUsbCmQemuFailWorkItemAlloc /t REG_DWORD /d %%n /f >NUL 2>&1
if exist %XC%:\FAILALLOC.TXT >COM1 echo R EXIT failalloc %ERRORLEVEL%
call :regq reg-set
"%XT%" havedisk %XP%\rdcucm.inf PCI\VEN_8086^&DEV_15BF >%XL%\I1.TXT 2>&1
set NE=%ERRORLEVEL%
>COM1 echo R EXIT nhi-havedisk %NE%
call :send out-nhi-havedisk %XL%\I1.TXT
if "%NE%"=="0" goto nhidone
if "%NE%"=="3" goto nhidone
"%XT%" update %XP%\rdcucm.inf PCI\VEN_8086^&DEV_15BF >%XL%\I1.TXT 2>&1
set NE=%ERRORLEVEL%
call :send out-nhi-update %XL%\I1.TXT
:nhidone
>COM1 echo R EXIT nhi %NE%
"%XT%" update %XP%\rdcucmf.inf PCI\VEN_8086^&DEV_15C0 >%XL%\I2.TXT 2>&1
>COM1 echo R EXIT ports %ERRORLEVEL%
call :send out-ports %XL%\I2.TXT
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :tb install
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-install %XL%\TREE.TXT
if not exist %XC%:\VERIFY.TXT goto off
call :vset
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\P5.ON
echo R PHASE 2 kept-cycles>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :tb boot
call :regq reg-boot
call :hashes
if exist %XC%:\VERIFY.TXT call :vbegin
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-boot %XL%\TREE.TXT
if not "%XFD%"=="0" ping -n %XFD% 127.0.0.1 >NUL 2>&1
echo R WANT cycles>COM1
call :snaps
call :tb final
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-final %XL%\TREE.TXT
if exist %XC%:\VERIFY.TXT call :vend
call :events final
echo R END>COM1
goto off

rem ---------------------------------------------------------------- parts
:ver
ver>%XL%\VER.TXT
echo arch %PROCESSOR_ARCHITECTURE%>>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
goto :eof

rem :tb name - the state as one log: the service, the controller and its ports.
:tb
if exist %XL%\TB.TXT del %XL%\TB.TXT
echo --- svc rdcucm>>%XL%\TB.TXT
"%XT%" svc rdcucm >>%XL%\TB.TXT 2>&1
echo --- nhi>>%XL%\TB.TXT
"%XT%" show "PCI\VEN_8086&DEV_15BF" >>%XL%\TB.TXT 2>&1
echo --- ports>>%XL%\TB.TXT
"%XT%" show "PCI\VEN_8086&DEV_15C0" >>%XL%\TB.TXT 2>&1
echo --- drivers>>%XL%\TB.TXT
dir /b %SystemRoot%\system32\drivers\rdcu*.* >>%XL%\TB.TXT 2>&1
call :send tb-%1 %XL%\TB.TXT
goto :eof

:regq
reg query HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb >%XL%\RQ.TXT 2>&1
call :send %1 %XL%\RQ.TXT
goto :eof

:hashes
if exist %XL%\HASH.TXT del %XL%\HASH.TXT
echo --- rdcucm.sys>>%XL%\HASH.TXT
certutil -hashfile %SystemRoot%\system32\drivers\rdcucm.sys SHA256 >>%XL%\HASH.TXT 2>&1
call :send hashes %XL%\HASH.TXT
goto :eof

rem :vset - Driver Verifier on rdcucm.sys: the standard flags (0x209BB) and the
rem randomized and systematic low resources simulations (0x4, 0x40000), flags
rem 0x609BF, set with /flags alone: verifier /faults after it clears the flags.
:vset
verifier /flags 0x609BF /driver rdcucm.sys >%XL%\VS1.TXT 2>&1
set VE=%ERRORLEVEL%
>COM1 echo R EXIT verifier-flags %VE%
call :send verifier-on %XL%\VS1.TXT
verifier /querysettings >%XL%\VS2.TXT 2>&1
call :send verifier-settings %XL%\VS2.TXT
goto :eof

:vbegin
verifier /query >%XL%\VQ.TXT 2>&1
call :send verifier-query %XL%\VQ.TXT
goto :eof

:vend
verifier /query >%XL%\VQ.TXT 2>&1
call :send verifier-query-end %XL%\VQ.TXT
goto :eof

rem :snaps - XSN rounds, about 3.5 s each: whether the NVMe is in the tree, whether
rem the connection manager runs.
:snaps
set N=0
:snap
set /a N+=1
set V=0
"%XT%" tree >%XL%\T.TXT 2>&1
find "VEN_1B36&DEV_0010" %XL%\T.TXT >NUL 2>&1
if not errorlevel 1 set V=1
set S=0
sc query rdcucm | find "RUNNING" >NUL
if not errorlevel 1 set S=1
>COM1 echo R SNAP %N% nvme=%V% rdcucm=%S%
if %N% GEQ %XSN% goto :eof
ping -n 4 127.0.0.1 >NUL
goto snap

rem :events name - the System log's bugcheck evidence: event 1001 (BugCheck),
rem Kernel-Power 41, the dump folder.
:events
if exist %XL%\EV.TXT del %XL%\EV.TXT
echo --- bugcheck 1001>>%XL%\EV.TXT
wevtutil qe System "/q:*[System[Provider[@Name='Microsoft-Windows-WER-SystemErrorReporting'] and (EventID=1001)]]" /c:5 /f:text >>%XL%\EV.TXT 2>&1
echo --- kernel-power 41>>%XL%\EV.TXT
wevtutil qe System "/q:*[System[Provider[@Name='Microsoft-Windows-Kernel-Power'] and (EventID=41)]]" /c:5 /f:text >>%XL%\EV.TXT 2>&1
echo --- dumps>>%XL%\EV.TXT
dir /b %SystemRoot%\Minidump %SystemRoot%\MEMORY.DMP >>%XL%\EV.TXT 2>&1
call :send events-%1 %XL%\EV.TXT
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
shutdown -s -f -t 0
