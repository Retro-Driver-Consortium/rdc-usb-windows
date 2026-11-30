@echo off
rem TLEG.CMD - the guest side of the USB Tree's readings on Windows 2000 and
rem XP, Vista and 7 (README.md). Put on the medium as E0LEG.CMD and run by
rem tests/guests/guest/E0POLL.CMD at every logon, %1 the medium's drive
rem letter. One phase a start, by the marker files in C:\E0. The :kbd and
rem :stick helpers are tests/guests/matrix/guest/MLEG.CMD's.
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XCM=%XC%:\E0CM.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
if exist %XL%\P4.ON goto again
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2

echo x>%XL%\P2.ON
echo E0 PHASE 1 install>COM1
cscript //nologo %XC%:\E0LIST.VBS os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
echo E0 WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
>COM1 echo E0 RUN install
"%XP%" /yes /nopause /notray /log %XL%\INSTALL.LOG >%XL%\INSTALL.TXT 2>&1 <NUL
>COM1 echo E0 EXIT install %ERRORLEVEL%
call :send install %XL%\INSTALL.LOG
ping -n 31 127.0.0.1 >NUL 2>&1
goto off

rem The devices' first plug: Windows installs each one's driver.
:ph2
echo x>%XL%\P3.ON
echo E0 PHASE 2 devices>COM1
echo E0 WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hub>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hmouse>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :ver first RAND1.BIN
ping -n 31 127.0.0.1 >NUL 2>&1
goto off

:ph3
echo x>%XL%\P4.ON
echo E0 PHASE 3 treewin>COM1
copy /y %XC%:\TRUN.VBS %XL%\TRUN.VBS >NUL
set "XO="
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set "XO=%%d"
echo E0 NOTE out disk %XO%>COM1
rem 7 keeps the out disk offline: with no out disk found, each disk
rem diskpart lists as offline is brought online and the out disk looked
rem for again (as tests/guests/cmdline/guest/CLEG.CMD).
if defined XO goto haveout
echo list disk>%XL%\DP.TXT
diskpart /s %XL%\DP.TXT >%XL%\DISKS.LST 2>&1
del %XL%\DP.TXT
for /f "tokens=1-3" %%a in ('findstr /r /c:"^ *Disk [0-9]* *Offline" "%XL%\DISKS.LST"') do (
  >>%XL%\DP.TXT echo select disk %%b
  >>%XL%\DP.TXT echo online disk
  >>%XL%\DP.TXT echo attributes disk clear readonly
)
if not exist %XL%\DP.TXT goto haveout
diskpart /s %XL%\DP.TXT >%XL%\ONLINE.LST 2>&1
for /f "usebackq delims=" %%l in ("%XL%\ONLINE.LST") do >COM1 echo E0 NOTE online %%l
ping -n 11 127.0.0.1 >NUL 2>&1
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set "XO=%%d"
echo E0 NOTE out disk %XO%>COM1
:haveout
md %XL%\W
md %XL%\A1
cd /d %XL%\W
echo E0 WANT plug kbd>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hub>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hmouse>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :ver before RAND2.BIN
"%XCM%" find "PCI\VEN_1B36&DEV_000D" >%XL%\CTL.TXT
"%XCM%" find "USB\VID_46F4&PID_0001" >%XL%\STK.TXT
"%XCM%" find "PCI\VEN_8086&DEV_7000" >%XL%\ISA.TXT
call :send ctl %XL%\CTL.TXT
call :send stk %XL%\STK.TXT
call :send isa %XL%\ISA.TXT

rem cli: the Tree command line, before any window changes.
echo E0 NOTE cli Vista/7 poller is elevated; read retained boxes for any administrator-rights request and its outcome>COM1
call :tree cli-lv2 box /setlevel rdcuxhci~2
cscript //nologo %XC%:\WCLI.VBS cli-lv2 level 2 0 %XC%
type C:\E0\CR.TXT>COM1
call :tree cli-lv1 box /setlevel rdcuxhci~1
cscript //nologo %XC%:\WCLI.VBS cli-lv1 level 1 0 %XC%
type C:\E0\CR.TXT>COM1
call :tree cli-on box /set RdcUsbLogDebugView~1 /yes
cscript //nologo %XC%:\WCLI.VBS cli-on machine 1 3 %XC%
type C:\E0\CR.TXT>COM1
call :tree cli-def box /set RdcUsbLogDebugView~default /yes
cscript //nologo %XC%:\WCLI.VBS cli-def machine default 3 %XC%
type C:\E0\CR.TXT>COM1
call :tree cli-bad box /set RdcUsbLogDebugView~5 /yes
cscript //nologo %XC%:\WCLI.VBS cli-bad machine cli-def 1 %XC%
type C:\E0\CR.TXT>COM1
call :tree cli-lv9 box /setlevel rdcuxhci~9
cscript //nologo %XC%:\WCLI.VBS cli-lv9 level cli-lv1 1 %XC%
type C:\E0\CR.TXT>COM1

label %XO%: TREEOUT
regedit /s %XC%:\TQS.REG
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
start "" C:\RDCUSB\RDCUTR32.EXE
ping -n 51 127.0.0.1 >NUL 2>&1
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win tree 1800>COM1
ping -n 1801 127.0.0.1 >NUL 2>&1
echo E0 EXIT tree 0 >COM1
C:\RDCUSB\RDCUTR32.EXE /report %XO%:\REP1.TXT
>COM1 echo E0 EXIT report-evidence %ERRORLEVEL%
%XC%:\E0CM.EXE tree>%XO%:\TREE.TXT
cscript //nologo %XC%:\WREAD.VBS present eject
type C:\E0\WR.TXT>COM1
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win eject 600>COM1
ping -n 601 127.0.0.1 >NUL 2>&1
echo E0 EXIT eject 0 >COM1
call :gone eject-gone 60
cscript //nologo %XC%:\WREAD.VBS devices eject %XC%
type C:\E0\WR.TXT>COM1
cscript //nologo %XC%:\WKEEP.VBS off
type C:\E0\WR.TXT>COM1
echo E0 WANT win close 60>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo E0 EXIT close 0 >COM1
echo E0 WANT unplug stick>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
call :stick stick-back 420 RAND3.BIN
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
start "" C:\RDCUSB\RDCUTR32.EXE
ping -n 51 127.0.0.1 >NUL 2>&1
cscript //nologo %XC%:\WREAD.VBS present eject-menu
type C:\E0\WR.TXT>COM1
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win eject-menu 600>COM1
ping -n 601 127.0.0.1 >NUL 2>&1
echo E0 EXIT eject-menu 0 >COM1
call :gone eject-menu-gone 60
cscript //nologo %XC%:\WREAD.VBS devices eject-menu %XC%
type C:\E0\WR.TXT>COM1
cscript //nologo %XC%:\WKEEP.VBS off
type C:\E0\WR.TXT>COM1
echo E0 WANT win close 60>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo E0 EXIT close 0 >COM1
echo E0 WANT unplug stick>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
call :stick stick-back 420 RAND3.BIN
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
start "" C:\RDCUSB\RDCUTR32.EXE
ping -n 51 127.0.0.1 >NUL 2>&1
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win settings 600>COM1
ping -n 601 127.0.0.1 >NUL 2>&1
echo E0 EXIT settings 0 >COM1
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win level2 180>COM1
ping -n 181 127.0.0.1 >NUL 2>&1
echo E0 EXIT level2 0 >COM1
cscript //nologo %XC%:\WVAL.VBS level2
type C:\E0\WR.TXT>COM1
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win level1 180>COM1
ping -n 181 127.0.0.1 >NUL 2>&1
echo E0 EXIT level1 0 >COM1
cscript //nologo %XC%:\WVAL.VBS level1
type C:\E0\WR.TXT>COM1
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win save 900>COM1
ping -n 901 127.0.0.1 >NUL 2>&1
echo E0 EXIT save 0 >COM1
cscript //nologo %XC%:\WREAD.VBS files %XO%
type C:\E0\WR.TXT>COM1
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
echo E0 WANT win quick-key 240>COM1
ping -n 241 127.0.0.1 >NUL 2>&1
echo E0 EXIT quick-key 0 >COM1
cscript //nologo %XC%:\TQS.VBS %XO%
cscript //nologo %XC%:\WREAD.VBS quick quick-key %XO%
type C:\E0\WR.TXT>COM1
cscript //nologo %XC%:\WKEEP.VBS off
type C:\E0\WR.TXT>COM1
echo E0 WANT win close 60>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo E0 EXIT close 0 >COM1
cscript //nologo %XC%:\WKEEP.VBS on
type C:\E0\WR.TXT>COM1
start "" C:\RDCUSB\RDCUTR32.EXE /tray
ping -n 51 127.0.0.1 >NUL 2>&1
cscript //nologo %XC%:\WKEEP.VBS off
type C:\E0\WR.TXT>COM1
echo E0 WANT win icon-open 180>COM1
ping -n 181 127.0.0.1 >NUL 2>&1
echo E0 EXIT icon-open 0 >COM1
cscript //nologo %XC%:\WREAD.VBS present icon
type C:\E0\WR.TXT>COM1
echo E0 WANT win icon 300>COM1
ping -n 301 127.0.0.1 >NUL 2>&1
echo E0 EXIT icon 0 >COM1
call :gone icon-gone 60
cscript //nologo %XC%:\WREAD.VBS devices icon %XC%
type C:\E0\WR.TXT>COM1
echo E0 WANT win quick-icon 240>COM1
ping -n 241 127.0.0.1 >NUL 2>&1
echo E0 EXIT quick-icon 0 >COM1
cscript //nologo %XC%:\TQS.VBS %XO%
cscript //nologo %XC%:\WREAD.VBS quick quick-icon %XO%
type C:\E0\WR.TXT>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 END>COM1
goto off

rem :tree name mode argument ... - one run of the USB Tree (TR9.BAT's).
:tree
if exist %XL%\CX.TXT del %XL%\CX.TXT
echo E0 WANT tree %1 %2>COM1
ping -n 9 127.0.0.1 >NUL 2>&1
wscript //nologo %XL%\TRUN.VBS %1 %3 %4 %5 %6
if exist %XL%\X.TXT copy /y %XL%\X.TXT %XL%\CX.TXT >NUL
if exist %XL%\X.TXT type %XL%\X.TXT>COM1
if exist %XL%\X.TXT del %XL%\X.TXT
goto :eof

rem :ver name file - the devices read after a step (TV9.BAT's).
:ver
call :kbd kbd-%1
echo E0 WANT move mouse-%1>COM1
ping -n 46 127.0.0.1 >NUL 2>&1
"%XCM%" tree >%XL%\TREE.TXT 2>&1
call :send tree-%1 %XL%\TREE.TXT
call :stick stick-%1 420 %2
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

rem :gone name seconds - no drive holds the stick's TESTDATA.BIN any more
rem within the time.
:gone
set /a XW=0
:gn1
set "XD="
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XD=%%d"
if not defined XD goto gn2
if %XW% GEQ %2 goto gn3
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto gn1
:gn2
>COM1 echo E0 CHECK %1 PASS no drive with TESTDATA.BIN after %XW% s
goto :eof
:gn3
>COM1 echo E0 CHECK %1 FAIL drive %XD%: still holds TESTDATA.BIN after %2 s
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
