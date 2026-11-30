@echo off
rem UPLEG.CMD - the guest side of the upgrade reading on Windows 2000 to 10
rem (tests/guests/installer/README.md, inst_run.py --upgrade; design record
rem 0002, section 6.9, items 1 and 2). Copied onto the medium as RLEG.CMD
rem and run there by tests/guests/rdcu-nt's poller at every logon, %1 the
rem medium's drive letter. One phase per Windows start, chosen by the
rem marker files in C:\RDCU. The guest only reports: what it ran and what
rem it saw goes to COM1; the host reads it (inst_run.py, upgrade_checks).
rem The medium's HOW.TXT says which reading: switch, noswitch or ref.
rem With X98TB.TXT on the medium xHCI98 is installed with /thunderbolt,
rem and each reading adds every filter list (RDCUDEV filters); with
rem X98MARK.TXT too, at phase 2's start, before any reading, a mark naming
rem xhcicm is planted in the pci-bridge's LowerFilters and in a critical
rem device entry's beside another name (design record 0056, section 8).
rem
rem   phase 1  the system before; on 64-bit Windows xHCI98's test
rem            certificate added to Root and TrustedPublisher; xHCI98's
rem            own install from the medium's X98 folder (INSTALL.BAT
rem            /console /yes /nopause); a restart
rem   phase 2  xHCI98 serving the controller: its binding, a USB keyboard
rem            typed on and a stick written and compared (both there from
rem            power-on); then
rem              switch    the script installer with /upgrade /yes; what
rem                        stage 1 left (the journal, the boot marker, the
rem                        trigger, the controller's binding, the helpers'
rem                        starts, the Tree's value at login, the uninstall
rem                        entry); a restart
rem              noswitch  the script installer with /yes alone (it is to
rem                        stop, exit 5, before any change); the same
rem                        reading; END
rem              ref       xHCI98's own uninstall; a restart
rem   phase 3  switch: the first start after stage 1, at which the
rem            finishing program has run before the logon: the same
rem            reading, the controller and its root hub, xHCI98's service,
rem            the finishing program's lines in C:\RDCUINST.LOG, the
rem            keyboard and the stick; a restart, up to five such starts,
rem            END once the trigger is gone or after the fifth
rem            ref: this package's install by the script installer (/yes);
rem            a restart; at the next start the snapshot; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XI=cscript //nologo %XC%:\RINFO.VBS"
set "XHC=PCI\VEN_1B36&DEV_000D"
set "XX=%XC%:\X98\INSTALL.BAT"
set "XS=%XC%:\PKG\tools\rdcuinst\RDCUSCR.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XS=%XC%:\PKG\tools\rdcuinst\RDCUSC64.EXE"
set "XNT=6"
ver | find " 5." >NUL
if not errorlevel 1 set "XNT=5"
set XW=61
ver | find "Version 10." >NUL 2>&1
if not errorlevel 1 set XW=241
set "XHOW=switch"
if exist %XC%:\HOW.TXT set /p XHOW=<%XC%:\HOW.TXT
set "XTB="
if exist %XC%:\X98TB.TXT set "XTB=/thunderbolt"
if exist %XL%\P9.ON goto again
if exist %XL%\R3.ON goto ref3
if exist %XL%\R2.ON goto ref2
if exist %XL%\F5.ON goto fin5
if exist %XL%\F4.ON goto fin4
if exist %XL%\F3.ON goto fin3
if exist %XL%\F2.ON goto fin2
if exist %XL%\F1.ON goto fin1
if exist %XL%\P2.ON goto ph2

rem ---------------------------------------------------------------- phase 1
echo x>%XL%\P2.ON
echo R PHASE 1 xhci98 %XHOW%>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state before
call :up before
call :snap before
if /i not "%PROCESSOR_ARCHITECTURE%"=="AMD64" goto ph1i
certutil -addstore -f Root %XC%:\X98\nt-x64\xhci98-test.cer >%XL%\CERT.TXT 2>&1
>COM1 echo R EXIT cert-root %ERRORLEVEL%
certutil -addstore -f TrustedPublisher %XC%:\X98\nt-x64\xhci98-test.cer >>%XL%\CERT.TXT 2>&1
>COM1 echo R EXIT cert-publisher %ERRORLEVEL%
:ph1i
if exist %XL%\X98.LOG del %XL%\X98.LOG
>COM1 echo R RUN install-xhci98 %XTB%
call %XX% /console %XTB% /yes /nopause /log %XL%\X98.LOG >%XL%\X98.TXT 2>&1 <NUL
>COM1 echo R EXIT install-xhci98 %ERRORLEVEL%
call :send out-install-xhci98 %XL%\X98.TXT
call :send log-install-xhci98 %XL%\X98.LOG
ping -n 31 127.0.0.1 >NUL 2>&1
call :up x98-installed
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 2
:ph2
if /i "%XHOW%"=="ref" (echo x>%XL%\R2.ON) else (echo x>%XL%\F1.ON)
echo R PHASE 2 upgrade %XHOW%>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
if exist %XC%:\X98MARK.TXT call :plant
call :state x98
call :up x98
call :kbd kbd-x98
call :stick stick-x98 300 RAND1.BIN
call :snap x98
if /i "%XHOW%"=="ref" goto ph2ref
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
if /i "%XHOW%"=="noswitch" goto ph2n
>COM1 echo R RUN upgrade /upgrade /yes
"%XS%" /upgrade /yes /nopause /notray /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT upgrade %ERRORLEVEL%
goto ph2r
:ph2n
>COM1 echo R RUN noswitch /yes
"%XS%" /yes /nopause /notray /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT noswitch %ERRORLEVEL%
:ph2r
call :send out-run %XL%\RUN.TXT
call :send log-run %XL%\RUN.LOG
ping -n 31 127.0.0.1 >NUL 2>&1
call :state after-run
call :up after-run
call :snap after-run
if /i "%XHOW%"=="noswitch" goto done
echo R RESTART>COM1
goto restart
:ph2ref
>COM1 echo R RUN uninstall-xhci98
call %XX% /console /uninstall /yes /nopause >%XL%\X98U.TXT 2>&1 <NUL
>COM1 echo R EXIT uninstall-xhci98 %ERRORLEVEL%
call :send out-uninstall-xhci98 %XL%\X98U.TXT
call :up x98-uninstalled
echo R RESTART>COM1
goto restart

rem ------------------------------------------------- ref: the fresh install
:ref2
echo x>%XL%\R3.ON
echo R PHASE 3 ref-install>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state x98-gone
call :up x98-gone
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
>COM1 echo R RUN ref-install /yes /xhci
"%XS%" /yes /xhci /nopause /notray /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT ref-install %ERRORLEVEL%
call :send out-run %XL%\RUN.TXT
call :send log-run %XL%\RUN.LOG
echo R RESTART>COM1
goto restart
:ref3
echo R PHASE 4 ref-read>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :state end
call :up end
call :kbd kbd-end
call :stick stick-end 300 RAND2.BIN
call :snap end
goto done

rem --------------------------------------------- the starts after stage 1
:fin1
echo x>%XL%\F2.ON
set "XN=1"
set "XR=RAND2.BIN"
goto fin
:fin2
echo x>%XL%\F3.ON
set "XN=2"
set "XR="
goto fin
:fin3
echo x>%XL%\F4.ON
set "XN=3"
set "XR="
goto fin
:fin4
echo x>%XL%\F5.ON
set "XN=4"
set "XR="
goto fin
:fin5
echo x>%XL%\P9.ON
set "XN=5"
set "XR="
:fin
>COM1 echo R PHASE 3 finish %XN%
ping -n %XW% 127.0.0.1 >NUL 2>&1
rem The finishing program's check settles within 60 s of its start.
ping -n 61 127.0.0.1 >NUL 2>&1
call :state fin%XN%
call :up fin%XN%
call :send finlog-%XN% C:\RDCUINST.LOG
if not defined XR goto fin9
call :kbd kbd-fin%XN%
call :stick stick-fin%XN% 300 %XR%
call :snap fin%XN%
:fin9
reg query HKLM\SYSTEM\CurrentControlSet\Services\rdcufin >NUL 2>&1
if errorlevel 1 goto fingone
if "%XN%"=="5" goto finlast
echo R RESTART>COM1
goto restart
:fingone
>COM1 echo R NOTE the trigger is gone after finish start %XN%
:finlast
call :kbd kbd-last
call :stick stick-last 300 RAND3.BIN
call :snap last
goto done

rem ------------------------------------------------------------------ parts
rem :state name - the controller, its root hub, the services.
:state
"%XT%" show "%XHC%" >%XL%\SHOW.TXT 2>&1
call :send ctrl-%1 %XL%\SHOW.TXT
"%XT%" show "USB\RDCUXHCI_ROOT_HUB" >%XL%\SHOW.TXT 2>&1
>COM1 echo R EXIT roothub-%1 %ERRORLEVEL%
call :send roothub-%1 %XL%\SHOW.TXT
"%XT%" svc rdcuxhci >%XL%\SVC.TXT 2>&1
call :send svc-%1 %XL%\SVC.TXT
"%XT%" svc xhci98 >%XL%\SVC.TXT 2>&1
call :send svc-x98-%1 %XL%\SVC.TXT
goto :eof

rem :up name - what the upgrade's first stage writes and changes, each
rem section headed "--- <section>": the journal, the result, the boot
rem marker, the trigger, the controllers' Service values, the helpers'
rem starts, the Tree's value at login and xHCI98's uninstall entry.
:up
if exist %XL%\U.TXT del %XL%\U.TXT
echo --- journal>>%XL%\U.TXT
reg query HKLM\Software\RdcUsb\Upgrade >>%XL%\U.TXT 2>&1
echo --- result>>%XL%\U.TXT
reg query HKLM\Software\RdcUsb\UpgradeResult >>%XL%\U.TXT 2>&1
echo --- marker>>%XL%\U.TXT
if exist %SystemRoot%\RDCUUPG.BOT (echo present>>%XL%\U.TXT) else (echo absent>>%XL%\U.TXT)
echo --- trigger>>%XL%\U.TXT
reg query HKLM\SYSTEM\CurrentControlSet\Services\rdcufin >>%XL%\U.TXT 2>&1
sc query rdcufin >>%XL%\U.TXT 2>&1
echo --- binding>>%XL%\U.TXT
echo see enum-%1>>%XL%\U.TXT
reg query "HKLM\SYSTEM\CurrentControlSet\Enum\PCI" /v Service /s >%XL%\U2.TXT 2>&1
call :send enum-%1 %XL%\U2.TXT
echo --- start xhci98>>%XL%\U.TXT
reg query HKLM\SYSTEM\CurrentControlSet\Services\xhci98 /v Start >>%XL%\U.TXT 2>&1
echo --- start xhcihlpr>>%XL%\U.TXT
reg query HKLM\SYSTEM\CurrentControlSet\Services\xhcihlpr /v Start >>%XL%\U.TXT 2>&1
echo --- start xhcimsi>>%XL%\U.TXT
reg query HKLM\SYSTEM\CurrentControlSet\Services\xhcimsi /v Start >>%XL%\U.TXT 2>&1
echo --- running xhci98>>%XL%\U.TXT
sc query xhci98 >>%XL%\U.TXT 2>&1
for %%s in (xhcicm xhcimark xhcipfw xhcipff) do (
    echo --- start %%s>>%XL%\U.TXT
    reg query HKLM\SYSTEM\CurrentControlSet\Services\%%s /v Start >>%XL%\U.TXT 2>&1
    echo --- key %%s>>%XL%\U.TXT
    reg query HKLM\SYSTEM\CurrentControlSet\Services\%%s >%XL%\K.TXT 2>&1
    if errorlevel 1 (
        find /i "unable to find the specified registry key" %XL%\K.TXT >NUL 2>&1
        if errorlevel 1 (echo unreadable>>%XL%\U.TXT) else (echo absent>>%XL%\U.TXT)
    ) else (echo present>>%XL%\U.TXT)
)
echo --- running xhcimark>>%XL%\U.TXT
sc query xhcimark >>%XL%\U.TXT 2>&1
echo --- run>>%XL%\U.TXT
reg query HKLM\Software\Microsoft\Windows\CurrentVersion\Run >>%XL%\U.TXT 2>&1
echo --- uninstall>>%XL%\U.TXT
reg query HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\xhci98 >>%XL%\U.TXT 2>&1
echo --- files>>%XL%\U.TXT
dir /b %SystemRoot%\system32\drivers\xhci*.* %SystemRoot%\system32\drivers\rdcu*.* >>%XL%\U.TXT 2>&1
dir /b %SystemRoot%\system32\RDCUF*.EXE >>%XL%\U.TXT 2>&1
call :send up-%1 %XL%\U.TXT
if not exist %XC%:\X98TB.TXT goto :eof
"%XT%" filters >%XL%\FILT.TXT 2>&1
>COM1 echo R EXIT filters-%1 %ERRORLEVEL%
call :send filt-%1 %XL%\FILT.TXT
goto :eof

rem :plant - the marks of the xp-tb-mark reading: xhcicm alone in the
rem pci-bridge's LowerFilters (set by the device installer, as the Enum
rem keys are not the administrators' to write), and a critical device
rem entry of the test's own whose LowerFilters names e0keep, then xhcicm.
:plant
"%XT%" setfilt "PCI\VEN_1B36&DEV_0001" L xhcicm >%XL%\PLANT.TXT 2>&1
>COM1 echo R EXIT plant-dev %ERRORLEVEL%
reg add "HKLM\SYSTEM\CurrentControlSet\Control\CriticalDeviceDatabase\rdcutest#plant" /v LowerFilters /t REG_MULTI_SZ /d "e0keep\0xhcicm" /f >>%XL%\PLANT.TXT 2>&1
>COM1 echo R EXIT plant-cddb %ERRORLEVEL%
call :send plant %XL%\PLANT.TXT
goto :eof

:kbd
if exist %XL%\KBD.ON del %XL%\KBD.ON
echo R WANT type %1 %XC%>COM1
set /a XW2=0
:kbd1
if exist %XL%\KBD.ON goto kbd2
if %XW2% GEQ 240 goto kbd3
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW2+=5
goto kbd1
:kbd2
set /p XK=<%XL%\KBD.ON
>COM1 echo R CHECK %1 PASS token %XK% after %XW2% s
goto :eof
:kbd3
>COM1 echo R CHECK %1 FAIL no line typed in 240 s
goto :eof

rem :stick check seconds name - as XLEG.CMD's.
:stick
set "XS2="
set /a XW2=0
:st1
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS2=%%d"
if defined XS2 goto st2
if %XW2% GEQ %2 goto st9
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW2+=5
goto st1
:st2
>COM1 echo R NOTE %1 drive %XS2%: after %XW2% s
ping -n 21 127.0.0.1 >NUL 2>&1
if exist %XS2%:\%3 del /f /q %XS2%:\%3 >NUL 2>&1
copy /y %XC%:\RDATA\RAND.BIN %XS2%:\%3 >%XL%\CP.TXT 2>&1
set "XCE=%ERRORLEVEL%"
fc /b %XC%:\RDATA\RAND.BIN %XS2%:\%3 >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR2=FAIL copy exit %XCE%, fc exit %XFE%"
if "%XCE%%XFE%"=="00" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XCE%%XFE%"=="00" if not errorlevel 1 set "XR2=PASS"
>COM1 echo R CHECK %1-write %XR2% %XS2%:\%3
fc /b %XC%:\RDATA\TESTDATA.BIN %XS2%:\TESTDATA.BIN >%XL%\FC2.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR2=FAIL fc exit %XFE%"
if "%XFE%"=="0" find "no differences" %XL%\FC2.TXT >NUL 2>&1
if "%XFE%"=="0" if not errorlevel 1 set "XR2=PASS"
>COM1 echo R CHECK %1-read %XR2%
"%XT%" flush %XS2% >%XL%\FLUSH.TXT 2>&1
goto :eof
:st9
>COM1 echo R CHECK %1-write FAIL no drive with TESTDATA.BIN in %2 s
>COM1 echo R CHECK %1-read FAIL no drive
goto :eof

:snap
"%XT%" snap >%XL%\SNAP.TXT 2>&1
call :send snap-%1 %XL%\SNAP.TXT
if not "%XNT%"=="6" goto :eof
pnputil -e >%XL%\PNPU.TXT 2>&1
call :send pnputil-%1 %XL%\PNPU.TXT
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

:done
echo x>%XL%\P9.ON
echo R END>COM1
goto off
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
