@echo off
rem E0LEG.CMD - the guest side of a reading on Windows 2000 to 7, run by
rem E0POLL.CMD from the reading's medium, %1 the medium's drive letter
rem (tests/guests/README.md). One phase per Windows start, chosen by the
rem marker files in C:\E0; each phase ends by switching the machine off and
rem the host starts it again cold. The guest only reports: what it ran and
rem what it saw goes to COM1, and the host reads the record from there.
rem The phase structure, the COM1 lines and the copy check follow xHCI98's
rem scripts/vm-matrix/leg/LEGNT.CMD and XHCOPY.CMD.
rem
rem   phase 1  the package installed: INSTALL /console /yes /nopause
rem   phase 2  the controller and the devices read; the controller disabled,
rem            enabled, removed and found again, the devices read after each
rem   phase 3  END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XCM=%XC%:\E0CM.EXE"
set "XHC=PCI\VEN_1B36&DEV_000D"
if exist %XL%\P3.ON goto again
if exist %XL%\P2.ON goto ph2

echo x>%XL%\P2.ON
echo E0 PHASE 1 install>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
call :sysinfo
rem What was there before: the package's own list (an earlier xHCI98 shows
rem as installed, with its version) and the device tree.
pushd %XC%:\PKG
call INSTALL.BAT /console /list >%XL%\LIST1.TXT 2>&1
>COM1 echo E0 EXIT list-before %ERRORLEVEL%
popd
call :send list-before %XL%\LIST1.TXT
"%XCM%" tree >%XL%\TREE0.TXT 2>&1
call :send tree-before %XL%\TREE0.TXT
rem A Found New Hardware wizard the host has not closed yet makes the
rem install wait on it: the host closes it during this pause.
echo E0 WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
pushd %XC%:\PKG
call INSTALL.BAT /console /yes /nopause /log %XL%\INSTALL.LOG >%XL%\INSTALL.TXT 2>&1
>COM1 echo E0 EXIT install %ERRORLEVEL%
popd
call :send install %XL%\INSTALL.LOG
call :send install-out %XL%\INSTALL.TXT
goto off

:ph2
echo x>%XL%\P3.ON
echo E0 PHASE 2 read>COM1
if exist %SystemRoot%\System32\drivers\xhci98.sys (
    echo E0 CHECK driver-file PASS>COM1
) else (
    echo E0 CHECK driver-file FAIL no xhci98.sys in System32\drivers>COM1
)
pushd %XC%:\PKG
call INSTALL.BAT /console /list >%XL%\LIST2.TXT 2>&1
>COM1 echo E0 EXIT list-after %ERRORLEVEL%
popd
call :send list-after %XL%\LIST2.TXT
call :snap start

rem The keyboard: plugged, then the host types a line into Start, Run with
rem it alone; the line runs E0KBD.CMD, which says the host's token.
echo E0 WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd kbd

rem The mouse: plugged; the host moves it and reads the screen.
echo E0 WANT plug mouse>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :mouse mouse

rem The stick: written, compared, and its own file read and compared.
echo E0 WANT plug stick>COM1
call :stick stick 300 RAND1.BIN

rem The composite audio device: plugged; its functions are read from the
rem device tree. On 2000 the restart question its install raises is
rem answered No (E0NORST.VBS).
echo E0 WANT plug audio>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
cscript //nologo %XC%:\E0NORST.VBS 60 >%XL%\NORST.TXT 2>&1
call :send norst %XL%\NORST.TXT
call :snap devices

rem Disable, enable, remove, scan: the controller, as Device Manager does it.
rem Where Windows refuses to disable the controller (the refusal is
rem recorded), the stick is unplugged and the disable made once more; if
rem it is refused again, the keyboard and the mouse are unplugged too and
rem the disable made a third time. What was unplugged is plugged again
rem after the enable.
set "XUNP="
set "XUNH="
call :cm disable
if "%XCMEXIT%"=="0" goto dis2
set "XUNP=1"
echo E0 WANT unplug stick>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :cm disable-nostick
if "%XCMEXIT%"=="0" goto dis2
set "XUNH=1"
echo E0 WANT unplug kbd>COM1
echo E0 WANT unplug mouse>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
call :cm disable-nohid
:dis2
ping -n 21 127.0.0.1 >NUL 2>&1
call :gone stick-disabled
call :snap disabled
call :cm enable
if defined XUNP echo E0 WANT plug stick>COM1
if defined XUNH echo E0 WANT plug kbd>COM1
if defined XUNH echo E0 WANT plug mouse>COM1
if defined XUNH ping -n 61 127.0.0.1 >NUL 2>&1
call :stick stick-enable 360 RAND2.BIN
call :kbd kbd-enable
call :mouse mouse-enable
ping -n 31 127.0.0.1 >NUL 2>&1
call :snap enabled
call :cm remove
ping -n 21 127.0.0.1 >NUL 2>&1
call :gone stick-removed
call :snap removed
"%XCM%" rescan >%XL%\CMS.TXT 2>&1
>COM1 echo E0 EXIT cm-rescan %ERRORLEVEL%
call :send cm-rescan %XL%\CMS.TXT
call :stick stick-rescan 420 RAND3.BIN
call :kbd kbd-rescan
call :mouse mouse-rescan
ping -n 61 127.0.0.1 >NUL 2>&1
call :snap rescanned
echo E0 END>COM1
goto off

rem The device tree (E0CM), WMI's device list and the driver's own report
rem (XHCITR /report), each to COM1 under the given name.
:snap
"%XCM%" tree >%XL%\TREE.TXT 2>&1
call :send tree-%1 %XL%\TREE.TXT
cscript //nologo %XC%:\E0LIST.VBS >%XL%\PNP.TXT 2>&1
call :send pnp-%1 %XL%\PNP.TXT
if exist %XL%\TR.TXT del %XL%\TR.TXT
start "" /wait %XC%:\PKG\tools\xhcitr\XHCITR.EXE /report %XL%\TR.TXT
>COM1 echo E0 EXIT xhcitr-%1 %ERRORLEVEL%
call :send xhcitr-%1 %XL%\TR.TXT
goto :eof

:cm
set "XOP=%1"
if "%1"=="disable-nostick" set "XOP=disable"
if "%1"=="disable-nohid" set "XOP=disable"
"%XCM%" %XOP% "%XHC%" >%XL%\CM.TXT 2>&1
set "XCMEXIT=%ERRORLEVEL%"
>COM1 echo E0 EXIT cm-%1 %XCMEXIT%
call :send cm-%1 %XL%\CM.TXT
goto :eof

:kbd
if exist %XL%\KBD.ON del %XL%\KBD.ON
echo E0 WANT type %1 %XC%>COM1
set /a XW=0
:kbd1
if exist %XL%\KBD.ON goto kbd2
if %XW% GEQ 240 goto kbd3
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto kbd1
:kbd2
set /p XT=<%XL%\KBD.ON
>COM1 echo E0 CHECK %1 PASS token %XT% after %XW% s
goto :eof
:kbd3
>COM1 echo E0 CHECK %1 FAIL no line typed in 240 s
goto :eof

:mouse
echo E0 WANT move %1>COM1
ping -n 46 127.0.0.1 >NUL 2>&1
goto :eof

rem :stick check seconds name - a drive with TESTDATA.BIN looked for every
rem 5 s for up to the given seconds, then left 30 s for Windows to finish
rem with the new volume; RAND.BIN copied to it under the name and compared
rem byte for byte; TESTDATA.BIN compared with the medium's copy.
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
>COM1 echo E0 NOTE %1 drive %XS%: after %XW% s
ping -n 31 127.0.0.1 >NUL 2>&1
if exist %XS%:\%3 del /f /q %XS%:\%3 >NUL 2>&1
copy /y %XC%:\E0DATA\RAND.BIN %XS%:\%3 >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\E0DATA\RAND.BIN %XS%:\%3 >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR=PASS"
>COM1 echo E0 CHECK %1-write %XR% %XS%:\%3
if not "%XR%"=="PASS" call :send fc %XL%\FC.TXT
fc /b %XC%:\E0DATA\TESTDATA.BIN %XS%:\TESTDATA.BIN >%XL%\FC2.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL fc exit %XFE%"
if "%XFE%"=="0" find "no differences" %XL%\FC2.TXT >NUL 2>&1
if "%XFE%"=="0" if not errorlevel 1 set "XR=PASS"
>COM1 echo E0 CHECK %1-read %XR%
goto :eof
:st9
>COM1 echo E0 CHECK %1-write FAIL no drive with TESTDATA.BIN in %2 s
>COM1 echo E0 CHECK %1-read FAIL no drive
goto :eof

:gone
set "XS="
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if defined XS (
    >COM1 echo E0 NOTE %1 drive %XS%: still there
) else (
    >COM1 echo E0 NOTE %1 no drive with TESTDATA.BIN
)
goto :eof

:sysinfo
cscript //nologo %XC%:\E0LIST.VBS os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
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
