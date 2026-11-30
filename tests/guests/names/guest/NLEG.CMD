@echo off
rem NLEG.CMD - the guest side of the names reading on Windows 2000 to 7
rem (tests/guests/names/README.md). Put on the medium as E0LEG.CMD and run
rem by tests/guests/guest/E0POLL.CMD at every logon, %1 the medium's drive
rem letter. One phase per Windows start, chosen by the marker files in
rem C:\E0; each ends by switching the machine off. The guest only reports,
rem on COM1. Phase 1 is tests/guests/matrix/guest/MLEG.CMD's.
rem
rem   phase 1  RDCUINST.EXE /list, then /yes from the medium's package
rem   phase 2  QEMU's usb-serial plugged into root port 1; the device tree
rem            and the device's registry key read; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XCM=%XC%:\E0CM.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
if exist %XL%\P3.ON goto again
if exist %XL%\P2.ON goto ph2

echo x>%XL%\P2.ON
echo E0 PHASE 1 install>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
cscript //nologo %XC%:\E0LIST.VBS os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
ver | find " 6." >NUL
if errorlevel 1 goto ph1a
powercfg -change -monitor-timeout-ac 0 >NUL 2>&1
powercfg -change -disk-timeout-ac 0 >NUL 2>&1
powercfg -change -standby-timeout-ac 0 >NUL 2>&1
:ph1a
"%XP%" /list /nopause /log %XL%\LIST1.LOG >%XL%\LIST1.TXT 2>&1 <NUL
>COM1 echo E0 EXIT list-before %ERRORLEVEL%
call :send list-before %XL%\LIST1.TXT
"%XCM%" tree >%XL%\TREE0.TXT 2>&1
call :send tree-before %XL%\TREE0.TXT
rem A Found New Hardware wizard still open makes the install wait on it:
rem the host closes it during this pause.
echo E0 WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
>COM1 echo E0 RUN install
"%XP%" /yes /nopause /notray /log %XL%\INSTALL.LOG >%XL%\INSTALL.TXT 2>&1 <NUL
>COM1 echo E0 EXIT install %ERRORLEVEL%
call :send install %XL%\INSTALL.LOG
call :send install-out %XL%\INSTALL.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\P3.ON
echo E0 PHASE 2 names>COM1
if exist %SystemRoot%\System32\drivers\rdcuxhci.sys (
    echo E0 CHECK driver-file PASS>COM1
) else (
    echo E0 CHECK driver-file FAIL no rdcuxhci.sys in System32\drivers>COM1
)
call :snap start
rem No INF names the device: Windows raises its Found New Hardware wizard,
rem which the host walks to its end, and leaves the device with no driver.
echo E0 WANT plug serial>COM1
ping -n 121 127.0.0.1 >NUL 2>&1
call :snap names
if exist %XL%\NAMES.REG del %XL%\NAMES.REG
regedit /e %XL%\NAMES.REG "HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Enum\USB\VID_0403&PID_6001"
call :send reg-names %XL%\NAMES.REG
ping -n 11 127.0.0.1 >NUL 2>&1
echo E0 END>COM1
goto off

rem ---------------------------------------------------------------- helpers
:snap
"%XCM%" tree >%XL%\TREE.TXT 2>&1
call :send tree-%1 %XL%\TREE.TXT
cscript //nologo %XC%:\E0LIST.VBS >%XL%\PNP.TXT 2>&1
call :send pnp-%1 %XL%\PNP.TXT
goto :eof

:send
if not exist "%~2" (
    echo E0 LOG-MISSING %1 %2>COM1
    goto :eof
)
echo E0 LOG-BEGIN %1>COM1
type "%~2">COM1
echo.>COM1
echo E0 LOG-END %1>COM1
goto :eof

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -s -f -t 0
) else (
    cscript //nologo C:\E0\E0OFF.VBS
)
:end
