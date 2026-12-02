@echo off
rem UWLEG.CMD - the guest side of the Windows 8.1 and 10 x64 Thunderbolt and
rem USB4 reading (tests/guests/usb4w8/README.md, run_usb4w8.py). Copied onto
rem the medium as RLEG.CMD and run there by tests/guests/rdcu-nt's poller at
rem every logon, %1 the medium's drive letter. One phase per Windows start,
rem chosen by the marker files in C:\RDCU. The guest only reports: what it
rem ran and what it saw goes to COM1; uw_eval.py judges it.
rem
rem   phase 1  the system before; RDCUSC64.EXE /yes /thunderbolt /tbnet (the
rem            xHCI box is not ticked: no /xhci); the state; with VERIFY.TXT
rem            Driver Verifier on the connection manager and the miniport;
rem            switched off
rem   phase 2  after a cold start: the state, the installed images' SHA-256,
rem            the network adapter given 10.99.0.2/24; then SNAP lines (the
rem            peer's ping, the adapter, the service) for XSN rounds while the
rem            host unplugs and replugs the far end; the uninstall; a restart
rem   phase 3  what the uninstall left, the System log's bugcheck evidence; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XI=cscript //nologo %XC%:\RINFO.VBS"
set "XN=RDCUSC64.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\%XN%"
set "XF=nt-x64"
set "XSL=%SystemRoot%\inf\setupapi.dev.log"
set "XS=/thunderbolt /tbnet"
set XW=61
ver | find "Version 10." >NUL 2>&1
if not errorlevel 1 set XW=241
set XSN=40
if exist %XC%:\SNAPS.TXT for /f %%n in (%XC%:\SNAPS.TXT) do set XSN=%%n
if exist %XL%\P5.ON goto again
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2

rem ---------------------------------------------------------------- phase 1
echo x>%XL%\P2.ON
echo R PHASE 1 uw-install>COM1
call :ver
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-before %XL%\TREE.TXT
call :tb before
call :list whole %XS%
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
call :inst install /notray %XS%
ping -n 61 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-install %XL%\SETUPAPI.TXT
call :tb install
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-install %XL%\TREE.TXT
if not exist %XC%:\VERIFY.TXT goto off
verifier /standard /driver rdcucm.sys rdcunet6.sys >%XL%\VER1.TXT 2>&1
>COM1 echo R EXIT verifier-on %ERRORLEVEL%
call :send verifier-on %XL%\VER1.TXT
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\P3.ON
echo R PHASE 2 uw-xdomain>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :tb boot
call :hashes
if exist %XC%:\VERIFY.TXT call :vbegin
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-boot %XL%\TREE.TXT
call :netup
echo R WANT xd-up>COM1
call :snaps
call :tb final
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-final %XL%\TREE.TXT
call :events phase2
if exist %XC%:\VERIFY.TXT call :vend
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
call :inst uninstall /uninstall
echo R WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-uninstall %XL%\SETUPAPI.TXT
call :tb uninstalled
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\P5.ON
echo R PHASE 3 uw-afterrestart>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :tb afterrestart
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-afterrestart %XL%\TREE.TXT
call :events phase3
echo R END>COM1
goto off

rem ---------------------------------------------------------------- parts
:ver
ver>%XL%\VER.TXT
echo arch %PROCESSOR_ARCHITECTURE%>>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
goto :eof

rem :inst name switches - the script installer /yes /nopause (the switches
rem given); its exit code, what it printed and its log.
:inst
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
>COM1 echo R RUN %1 %2 %3 %4
if /i "%1"=="uninstall" (
    "%XP%" /uninstall /yes /nopause /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
) else (
    "%XP%" /yes /nopause %2 %3 %4 %5 /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
)
>COM1 echo R EXIT %1 %ERRORLEVEL%
call :send out-%1 %XL%\RUN.TXT
call :send log-%1 %XL%\RUN.LOG
goto :eof

rem :list name switches - the script installer /list.
:list
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
"%XP%" /list /nopause %2 %3 /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT list-%1 %ERRORLEVEL%
call :send out-list-%1 %XL%\RUN.TXT
call :send log-list-%1 %XL%\RUN.LOG
goto :eof

rem :tb name - the state as one log, a section each: the services, the NHI
rem and the tunnel ports (RDCUDEV show), the staged INFs, the driver files,
rem the driver store's network package and the install folder.
:tb
if exist %XL%\TB.TXT del %XL%\TB.TXT
for %%s in (rdcucm rdcunet rdcuxhci) do call :svc %%s
echo --- nhi>>%XL%\TB.TXT
"%XT%" show "PCI\VEN_8086&DEV_15BF" >>%XL%\TB.TXT 2>&1
echo --- ports>>%XL%\TB.TXT
"%XT%" show "PCI\VEN_8086&DEV_15C0" >>%XL%\TB.TXT 2>&1
echo --- net>>%XL%\TB.TXT
"%XT%" show "RDCUCM\TBNET" >>%XL%\TB.TXT 2>&1
echo --- oem>>%XL%\TB.TXT
dir /b %SystemRoot%\inf\oem*.inf >>%XL%\TB.TXT 2>&1
echo --- drivers>>%XL%\TB.TXT
dir /b %SystemRoot%\system32\drivers\rdcu*.* >>%XL%\TB.TXT 2>&1
echo --- store rdcunet>>%XL%\TB.TXT
dir /s /b %SystemRoot%\System32\DriverStore\FileRepository\rdcunet* >>%XL%\TB.TXT 2>&1
echo --- store rdcucm>>%XL%\TB.TXT
dir /s /b %SystemRoot%\System32\DriverStore\FileRepository\rdcucm* >>%XL%\TB.TXT 2>&1
echo --- install folder>>%XL%\TB.TXT
if exist C:\RDCUSB (dir /s /b C:\RDCUSB >>%XL%\TB.TXT 2>&1) else (echo File Not Found>>%XL%\TB.TXT)
echo --- install folder exists>>%XL%\TB.TXT
if exist C:\RDCUSB (echo EXISTS>>%XL%\TB.TXT) else (echo ABSENT>>%XL%\TB.TXT)
echo --- log folder>>%XL%\TB.TXT
dir /b %SystemRoot%\System32\LogFiles\RdcUsb >>%XL%\TB.TXT 2>&1
call :send tb-%1 %XL%\TB.TXT
goto :eof

:svc
echo --- svc %1>>%XL%\TB.TXT
"%XT%" svc %1 >>%XL%\TB.TXT 2>&1
goto :eof

rem :hashes - the SHA-256 of the installed images, as the host compares them
rem with the package's.
:hashes
if exist %XL%\HASH.TXT del %XL%\HASH.TXT
for %%f in (rdcucm.sys rdcunet6.sys) do (
    echo --- %%f>>%XL%\HASH.TXT
    certutil -hashfile %SystemRoot%\system32\drivers\%%f SHA256 >>%XL%\HASH.TXT 2>&1
)
call :send hashes %XL%\HASH.TXT
goto :eof

rem :vend - Driver Verifier read at the end of the cable cycles, then reset
rem (a label of its own: ERRORLEVEL inside an IF block is read at parse time).
:vend
verifier /query >%XL%\VQ.TXT 2>&1
call :send verifier-query-end %XL%\VQ.TXT
verifier /reset >%XL%\VR.TXT 2>&1
>COM1 echo R EXIT verifier-reset %ERRORLEVEL%
goto :eof

rem :vbegin - Driver Verifier read after the cold start.
:vbegin
verifier /query >%XL%\VQ.TXT 2>&1
call :send verifier-query %XL%\VQ.TXT
goto :eof

rem :netup - the Thunderbolt network adapter found by the helper's WMI query
rem (RDCUCM\TBNET), given 10.99.0.2/24 and an inbound echo rule.
:netup
set "ADAPTER="
for /L %%I in (1,1,30) do (
    for /f "delims=" %%N in ('cscript //nologo %XC%:\XDNET.VBS name') do set "ADAPTER=%%N"
    if defined ADAPTER goto netgo
    ping -n 3 127.0.0.1 >NUL
)
>COM1 echo R EXIT netup 1
goto :eof
:netgo
>COM1 echo R NOTE adapter "%ADAPTER%"
netsh interface ip set address name="%ADAPTER%" source=static addr=10.99.0.2 mask=255.255.255.0 >%XL%\NET.TXT 2>&1
>COM1 echo R EXIT netaddr %ERRORLEVEL%
netsh advfirewall firewall add rule name="rdcu-xd-icmp" dir=in action=allow protocol=icmpv4:8,any localip=10.99.0.2 >>%XL%\NET.TXT 2>&1
>COM1 echo R EXIT netfw %ERRORLEVEL%
call :send net %XL%\NET.TXT
>COM1 echo R EXIT netup 0
goto :eof

rem :snaps - XSN rounds, about 13 s each: the far end's address pinged (one
rem echo), whether the adapter is listed, whether the connection manager runs.
:snaps
set N=0
:snap
set /a N+=1
set P=0
ping -n 1 -w 1500 10.99.0.1 | find /i "TTL=" >NUL
if not errorlevel 1 set P=1
set A=0
cscript //nologo %XC%:\XDNET.VBS name >%XL%\ADP.TXT 2>&1
if not errorlevel 1 set A=1
set S=0
sc query rdcucm | find "RUNNING" >NUL
if not errorlevel 1 set S=1
>COM1 echo R SNAP %N% ping=%P% adapter=%A% rdcucm=%S%
if %N% GEQ %XSN% goto :eof
ping -n 9 127.0.0.1 >NUL
goto snap

rem :events name - the System log's bugcheck evidence: event 1001
rem (BugCheck), Kernel-Power 41 (restart without a clean shutdown), the dump
rem folder.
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
goto end
:restart
shutdown -r -f -t 0
:end
