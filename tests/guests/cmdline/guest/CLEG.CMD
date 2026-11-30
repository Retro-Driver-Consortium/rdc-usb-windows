@echo off
rem CLEG.CMD - the guest side of the command-line leg on Windows 2000 to 7
rem (README.md). Put on the medium as E0LEG.CMD and run by
rem tests/guests/guest/E0POLL.CMD at every logon, %1 the medium's drive
rem letter. One phase a start, by the marker files in C:\E0. Phases 1 and
rem 2 and the :stick, :tree and :send helpers are
rem tests/guests/tree/guest/TLEG.CMD's.
rem
rem   phase 1  RDCUINST.EXE /yes from the medium's package
rem   phase 2  the keyboard and the stick plugged for the first time
rem   phase 3  the script installer: /set /show (all, a search, no match),
rem            /list /set, two /set it refuses, /set and back, its refusal
rem            of /devices and /eject; the USB Tree: /devices redirected
rem            and in a box, /devices with /report, /eject with an id no
rem            device has, /eject "id=..." with the list's id, /devices
rem            again; the stick unplugged and plugged again; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XCM=%XC%:\E0CM.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
set "XS=%XC%:\PKG\tools\rdcuinst\RDCUSCR.EXE"
set "XT=C:\RDCUSB\RDCUTR32.EXE"
set "XV=RdcUsbLogDebugView"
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
echo E0 WANT plug stick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :stick stick-first 420 RAND1.BIN
ping -n 31 127.0.0.1 >NUL 2>&1
goto off

:ph3
echo x>%XL%\P4.ON
echo E0 PHASE 3 cmdline>COM1
copy /y %XC%:\TRUN.VBS %XL%\TRUN.VBS >NUL
set "XO="
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set "XO=%%d"
echo E0 NOTE out disk %XO%>COM1
rem With no out disk found, the disks as diskpart lists them, each line on
rem COM1 (diskpart is on XP to 7 and needs an administrator).
if defined XO goto haveout
echo list disk>%XL%\DP.TXT
echo list volume>>%XL%\DP.TXT
diskpart /s %XL%\DP.TXT >%XL%\DISKS.LST 2>&1
for /f "usebackq delims=" %%l in ("%XL%\DISKS.LST") do >COM1 echo E0 NOTE disks %%l
rem 7 keeps the out disk offline (diskpart: "Disk 2 Offline"): each disk
rem listed as offline is brought online and the out disk looked for again.
if exist %XL%\DP.TXT del %XL%\DP.TXT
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
cd /d %XL%\W
echo E0 WANT plug kbd>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :stick stick-before 420 RAND2.BIN
"%XCM%" find "USB\VID_46F4&PID_0001" >%XL%\W\STK0.TXT
call :send stk0 %XL%\W\STK0.TXT

rem The script installer (design record 0002, section 9.3; task 11.14).
"%XS%" /set /show >%XL%\W\SHOW1.TXT
>COM1 echo E0 EXIT s-show %ERRORLEVEL%
call :send show1 %XL%\W\SHOW1.TXT
"%XS%" /set /show DebugView >%XL%\W\SHOW2.TXT
>COM1 echo E0 EXIT s-find %ERRORLEVEL%
call :send show2 %XL%\W\SHOW2.TXT
"%XS%" /set /show zzqxnomatch >%XL%\W\SHOW3.TXT
>COM1 echo E0 EXIT s-none %ERRORLEVEL%
call :send show3 %XL%\W\SHOW3.TXT
cscript //nologo %XC%:\CVAL.VBS s0 %XV% >COM1
"%XS%" /list /set %XV%=1 >%XL%\W\LIST1.TXT
>COM1 echo E0 EXIT s-list %ERRORLEVEL%
call :send list1 %XL%\W\LIST1.TXT
cscript //nologo %XC%:\CVAL.VBS s1 %XV% >COM1
"%XS%" /set %XV%=5 >%XL%\W\BAD.TXT
>COM1 echo E0 EXIT s-bad %ERRORLEVEL%
call :send bad %XL%\W\BAD.TXT
"%XS%" /set RdcUsbNoSuchValue=1 >%XL%\W\UNK.TXT
>COM1 echo E0 EXIT s-unk %ERRORLEVEL%
call :send unk %XL%\W\UNK.TXT
"%XS%" /notray /set %XV%=1 >%XL%\W\SET1.TXT
>COM1 echo E0 EXIT s-set %ERRORLEVEL%
call :send set1 %XL%\W\SET1.TXT
cscript //nologo %XC%:\CVAL.VBS s2 %XV% >COM1
"%XS%" /set /show %XV% >%XL%\W\SHOW4.TXT
>COM1 echo E0 EXIT s-show1 %ERRORLEVEL%
call :send show4 %XL%\W\SHOW4.TXT
"%XS%" /notray /set %XV%=0 >%XL%\W\SET0.TXT
>COM1 echo E0 EXIT s-back %ERRORLEVEL%
call :send set0 %XL%\W\SET0.TXT
cscript //nologo %XC%:\CVAL.VBS s3 %XV% >COM1
"%XS%" /devices >%XL%\W\SDEV.TXT
>COM1 echo E0 EXIT s-dev %ERRORLEVEL%
call :send sdev %XL%\W\SDEV.TXT
"%XS%" /eject "id=USB\VID_FFFF&PID_FFFF\E0NONE" >%XL%\W\SEJ.TXT
>COM1 echo E0 EXIT s-ej %ERRORLEVEL%
call :send sej %XL%\W\SEJ.TXT

rem The USB Tree's list and eject (design record 0036; tasks 12.7, 11.14).
"%XT%" /devices >%XL%\W\DEV1.TXT
>COM1 echo E0 EXIT t-dev1 %ERRORLEVEL%
call :send dev1 %XL%\W\DEV1.TXT
"%XT%" /devices /report %XL%\W\NOREP.TXT >%XL%\W\DEVX.TXT
>COM1 echo E0 EXIT t-devx %ERRORLEVEL%
call :send devx %XL%\W\DEVX.TXT
"%XT%" /eject "id=USB\VID_FFFF&PID_FFFF\E0NONE" >%XL%\W\EJX.TXT
>COM1 echo E0 EXIT t-ejx %ERRORLEVEL%
call :send ejx %XL%\W\EJX.TXT
call :tree t-devbox box /devices
cscript //nologo %XC%:\CID.VBS %XL%\W\DEV1.TXT %XL%\STK.TXT %XL%\W\DID.TXT >COM1
call :tree t-eject box /eject id~@STK
call :gone eject-gone 60
"%XT%" /devices >%XL%\W\DEV2.TXT
>COM1 echo E0 EXIT t-dev2 %ERRORLEVEL%
call :send dev2 %XL%\W\DEV2.TXT
echo E0 WANT unplug stick>COM1
ping -n 16 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :stick stick-back 420 RAND3.BIN
copy /y %XL%\W\*.* %XO%:\ >NUL 2>&1
"%XCM%" tree >%XO%:\TREE.TXT 2>&1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 END>COM1
goto off

rem :tree name mode argument ... - one run of the USB Tree in its own boxes,
rem the host answering them (TRUN.VBS, TLEG.CMD's).
:tree
echo E0 WANT tree %1 %2>COM1
ping -n 9 127.0.0.1 >NUL 2>&1
wscript //nologo %XL%\TRUN.VBS %1 %3 %4 %5 %6
if exist %XL%\X.TXT type %XL%\X.TXT>COM1
if exist %XL%\X.TXT del %XL%\X.TXT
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

:stick
set "XD="
set /a XW=0
:st1
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XD=%%d"
if defined XD goto st2
if %XW% GEQ %2 goto st9
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto st1
:st2
>COM1 echo E0 NOTE %1 drive %XD%: after %XW% s
ping -n 31 127.0.0.1 >NUL 2>&1
if exist %XD%:\%3 del /f /q %XD%:\%3 >NUL 2>&1
copy /y %XC%:\E0DATA\RAND.BIN %XD%:\%3 >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\E0DATA\RAND.BIN %XD%:\%3 >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR=PASS"
>COM1 echo E0 CHECK %1-write %XR% %XD%:\%3
fc /b %XC%:\E0DATA\TESTDATA.BIN %XD%:\TESTDATA.BIN >%XL%\FC2.TXT 2>&1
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
