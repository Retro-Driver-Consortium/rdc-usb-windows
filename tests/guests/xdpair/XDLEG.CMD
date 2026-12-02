@echo off
rem Run setup from the transfer disk. The other steps run from C:\.
mode COM1: BAUD=115200 PARITY=N DATA=8 STOP=1 >nul 2>&1
if "%1"=="setup" goto setup
if "%1"=="ready" goto ready
if "%1"=="ping" goto ping
if "%1"=="stop" goto stop
exit /b 1
:ready
if not exist "%~dp0RDCUDEV.EXE" goto failed
sc query rdcucm | findstr /R /C:"STATE *: *4 " >nul
if errorlevel 1 goto failed
sc qc rdcunet >nul
goto result
:ping
ping -n 3 -w 1500 10.99.0.1 | find /i "TTL=" >nul
goto result
:stop
"%~dp0RDCUDEV.EXE" disable "PCI\VEN_8086&DEV_15BF" >nul
:result
if errorlevel 1 goto failed
>COM1 echo XD %1 0
exit /b 0
:failed
>COM1 echo XD %1 1
exit /b 1

:setup
setlocal
set "MEDIUM=%~dp0"
set "OUT=%TEMP%\XDSETUP.TXT"
>COM1 echo XD setup begin
set "STEP=tools"
copy /y "%MEDIUM%XDLEG.CMD" C:\XDLEG.CMD >nul
if errorlevel 1 goto setup_failed
copy /y "%MEDIUM%RDCUDEV.EXE" C:\RDCUDEV.EXE >nul
if errorlevel 1 goto setup_failed

set "STEP=nhi"
call :install nhi havedisk rdcucm.inf "PCI\VEN_8086&DEV_15BF"
if errorlevel 3 goto setup_failed
if errorlevel 1 call :install nhi update rdcucm.inf "PCI\VEN_8086&DEV_15BF"
if errorlevel 1 goto setup_failed

set "STEP=ports"
call :install ports update rdcucmf.inf "PCI\VEN_8086&DEV_15C0"
if errorlevel 1 goto setup_failed

set "STEP=miniport"
rem The network PDO is enumerated asynchronously when the NHI starts.
for /L %%I in (1,1,20) do (
    call :install miniport havedisk rdcunet.inf "RDCUCM\TBNET"
    if not errorlevel 1 goto miniport_ready
    if errorlevel 2 goto setup_failed
    ping -n 3 127.0.0.1 >nul
)
goto setup_failed

:miniport_ready
set "STEP=adapter"
set "ADAPTER="
for /L %%I in (1,1,20) do (
    for /f "delims=" %%N in ('cscript //nologo "%MEDIUM%XDNET.VBS" name') do set "ADAPTER=%%N"
    if defined ADAPTER goto address
    ping -n 3 127.0.0.1 >nul
)
goto setup_failed

:address
set "STEP=address"
>COM1 echo XD setup adapter "%ADAPTER%"
netsh interface ip set address name="%ADAPTER%" source=static addr=10.99.0.2 mask=255.255.255.0 gateway=none >"%OUT%" 2>&1
set "RC=%errorlevel%"
type "%OUT%" >COM1
if not "%RC%"=="0" goto setup_failed
cscript //nologo "%MEDIUM%XDNET.VBS" verify >"%OUT%" 2>&1
set "RC=%errorlevel%"
type "%OUT%" >COM1
if not "%RC%"=="0" goto setup_failed
>COM1 echo XD setup address 10.99.0.2/24

set "STEP=icmp"
netsh firewall set icmpsetting type=8 mode=ENABLE interface="%ADAPTER%" >"%OUT%" 2>&1
set "RC=%errorlevel%"
type "%OUT%" >COM1
if not "%RC%"=="0" goto setup_failed
>COM1 echo XD setup icmp 0
>COM1 echo XD setup 0
exit /b 0

:setup_failed
>COM1 echo XD setup failed %STEP%
>COM1 echo XD setup 1
exit /b 1

:install
C:\RDCUDEV.EXE %2 "%MEDIUM%%3" "%~4" >"%OUT%" 2>&1
set "RC=%errorlevel%"
type "%OUT%" >COM1
>COM1 echo XD setup %1 %2 %RC%
rem An NHI restart request makes this boot unsuitable for scoring.
if "%1"=="nhi" exit /b %RC%
rem Ports and miniport still have to work during this boot's readiness checks.
if "%RC%"=="3" exit /b 0
exit /b %RC%
