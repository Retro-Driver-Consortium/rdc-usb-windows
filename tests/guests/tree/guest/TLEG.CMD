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
echo E0 PHASE 3 tree>COM1
if exist %SystemRoot%\System32\drivers\rdcuxhci.sys (
    echo E0 CHECK driver-file PASS>COM1
) else (
    echo E0 CHECK driver-file FAIL no rdcuxhci.sys in System32\drivers>COM1
)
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
cscript //nologo %XC%:\E0LIST.VBS >%XL%\PNP.TXT 2>&1
call :send pnp-ctl %XL%\PNP.TXT
start "" /w regedit /e %XL%\CTLREG.REG "HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Enum\PCI"
call :send ctlreg %XL%\CTLREG.REG

call :tree report1 none /report %XO%:\REP1.TXT
call :tree snapshot1 box /snapshot TS1
call :tree probe box /probe
C:\RDCUSB\RDCUTR32.EXE /snaptest -selftest-counters >%XO%:\CTR.TXT
>COM1 echo E0 EXIT counters %ERRORLEVEL%
call :tree acpi1 box /acpi C:\E0\A1
copy /y %XL%\A1\*.* %XO%:\ >NUL 2>&1

call :tree rst-noid box /restart id~PCI\VEN_FFFF
call :tree rst-notours box /restart id~@ISA
call :tree rst-cancel cancel /restart id~@CTL
set "XS="
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
start "" /b cmd /c "ping -n 300 127.0.0.1 >%XS%:\HOLD.TXT"
ping -n 11 127.0.0.1 >NUL 2>&1
call :tree rst-open confirm /restart id~@CTL
>COM1 echo E0 NOTE open file: waiting for it to close
ping -n 301 127.0.0.1 >NUL 2>&1
call :ver refused RAND3.BIN
ping -n 31 127.0.0.1 >NUL 2>&1
call :tree rst-1 confirm /restart id~@CTL
ping -n 31 127.0.0.1 >NUL 2>&1
call :ver rst1 RAND4.BIN
call :tree report2 none /report %XO%:\REP2.TXT
call :tree snapshot2 box /snapshot TS2

rem The same version test as TRUN.VBS; the poller itself is elevated.
set "XNT6="
for /f "tokens=3" %%v in ('reg query "HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion" /v CurrentVersion 2^>NUL') do set "XNT6=%%v"
if "%XNT6%"=="6.0" call :limited
if "%XNT6%"=="6.1" call :limited

regedit /s %XC%:\TQS.REG
start "" C:\RDCUSB\RDCUTR32.EXE
ping -n 46 127.0.0.1 >NUL 2>&1
echo E0 WANT winrestart win>COM1
ping -n 301 127.0.0.1 >NUL 2>&1
call :ver win RAND5.BIN
echo E0 WANT quicksave qs>COM1
ping -n 301 127.0.0.1 >NUL 2>&1
cscript //nologo %XC%:\TQS.VBS %XO% >NUL 2>&1
call :send quicksave %XL%\QS.TXT
copy /y %XL%\W\*.* %XO%:\ >NUL 2>&1
"%XCM%" tree >%XO%:\TREE.TXT 2>&1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 END>COM1
goto off

rem The task is interactive with the current user's limited token.
:limited
copy /y %XC%:\TLIM.VBS %XL%\TLIM.VBS >NUL
call :limrun rst-lim
call :ver rst-lim RAND6.BIN
call :limrun rst-lim-no
call :ver rst-lim-no RAND7.BIN
goto :eof

:limrun
wscript //nologo %XL%\TLIM.VBS %1
if exist %XL%\X.TXT type %XL%\X.TXT>COM1
if exist %XL%\X.TXT del %XL%\X.TXT
call :send %1-task %XL%\LIMTASK.TXT
call :send %1-token %XL%\LIMTOK.TXT
goto :eof

rem :tree name mode argument ... - one run of the USB Tree (TR9.BAT's).
:tree
echo E0 WANT tree %1 %2>COM1
ping -n 9 127.0.0.1 >NUL 2>&1
wscript //nologo %XL%\TRUN.VBS %1 %3 %4 %5 %6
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
