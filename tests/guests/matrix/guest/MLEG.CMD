@echo off
rem MLEG.CMD - the guest side of the exit matrix on Windows 2000 to 7
rem (tests/guests/matrix/README.md). Put on the medium as E0LEG.CMD and run
rem by the logon bootstrap, %1 the medium's drive
rem letter. One phase per Windows start, chosen by the marker files in
rem C:\E0; each phase ends by switching the machine off and the host starts
rem it again cold. The guest only reports, on COM1. The helpers follow
rem tests/guests/guest/E0LEG.CMD.
rem
rem   phase 1  RDCUINST.EXE /list, then /yes from the medium's package
rem   phase 2  root ports: keyboard, mouse, stick, composite audio device; a
rem            copy to the stick cut by an unplug, the stick plugged again
rem            and written; the controller disabled, enabled, removed and
rem            found again by a rescan, the devices read after each
rem   phase 3  a hub on root port 1 and behind it a keyboard, a mouse, the
rem            stick and the audio device; the hub's entry, the USB device
rem            interfaces, the property pages of the controller, root hub
rem            and hub; the stick moved from the hub to root port 3
rem   phase 4  the host starts the machine with the hub, keyboard, mouse and
rem            stick already plugged: each read; END, or with legs on the
rem            medium the first leg armed
rem   phase 5  the legs (README.md, "The legs"): the medium's E0DATA\LEGS.TXT
rem            lists them, one a line: name, kind, number, argument. One leg
rem            a Windows start: the start before sets the leg's values
rem            (E0DATA\L-<name>.REG, after E0DATA\LRESET.REG, which deletes
rem            every value a leg sets) and arms it in C:\E0\LEGARM.TXT; the
rem            start after runs it, marks it done (C:\E0\LD-<name>.ON) and
rem            arms the next. END when none is left. With E0DATA\LEGSONLY.ON
rem            phases 2 to 4 are left out: phase 1 arms the first leg.
rem Phase 0 adds the package's test certificate to Root and TrustedPublisher.
rem NT 5.x proceeds directly to phase 1. On later 64-bit Windows phase 0
rem also sets test-signing mode with bcdedit and switches off before phase 1.
rem On 64-bit Windows the controller's disable, enable and remove are
rem made with the medium's 64-bit RDCUDEV.EXE (a 32-bit program's are
rem refused there: tests/guests/rdcu-nt/build-rdcudev.cmd).
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XNT5="
ver | find " 5." >NUL
if not errorlevel 1 set "XNT5=1"
set "XCM=%XC%:\E0CM.EXE"
set "XT=%XC%:\RDCUDEV.EXE"
set "XHC=PCI\VEN_1B36&DEV_000D"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
rem 64-bit Windows: the installer refuses its 32-bit program there and names
rem RDCUIN64.EXE, which takes the same switches.
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" if exist %XC%:\PKG\tools\rdcuinst\RDCUIN64.EXE set "XP=%XC%:\PKG\tools\rdcuinst\RDCUIN64.EXE"
rem A 32-bit command processor on 64-bit Windows (Windows 8.1 starts the guest from one) reports x86 and
rem names the real architecture in PROCESSOR_ARCHITEW6432.
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" if exist %XC%:\PKG\tools\rdcuinst\RDCUIN64.EXE set "XP=%XC%:\PKG\tools\rdcuinst\RDCUIN64.EXE"
rem XA is the real architecture; bcdedit is 64-bit only, so a 32-bit command processor on 64-bit Windows
rem reaches it through sysnative.
set "XA=%PROCESSOR_ARCHITECTURE%"
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "XA=AMD64"
set "XBC=%SystemRoot%\system32\bcdedit.exe"
if exist %SystemRoot%\sysnative\bcdedit.exe set "XBC=%SystemRoot%\sysnative\bcdedit.exe"
rem The control reading (README.md, "The control reading"): with X98.TXT on the
rem medium, xHCI98's own console installer from the medium's X98 folder is run
rem in place of RDCUINST /yes, its driver is the one looked for, and its test
rem certificate is the one added on 64-bit Windows. Every other step is the same.
set "XCER=%XC%:\PKG\rdcutest.cer"
set "XSVC=rdcuxhci"
set "XDRV=rdcuxhci.sys"
if exist %XC%:\X98.TXT set "XCER=%XC%:\X98\nt-x64\xhci98-test.cer"
if exist %XC%:\X98.TXT set "XSVC=xhci98"
if exist %XC%:\X98.TXT set "XDRV=xhci98.sys"
if exist %XL%\P6.ON goto again
if exist %XL%\P5.ON goto ph5
if exist %XL%\P4.ON goto ph4
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2
if /i "%XA%"=="AMD64" goto signing
if not defined XNT5 goto ph1
if exist %XC%:\X98.TXT goto signing
if not exist "%XCER%" goto ph1
:signing
if exist %XL%\P1S.ON goto ph1
echo x>%XL%\P1S.ON
echo E0 PHASE 0 signing>COM1
if defined XNT5 goto signing_nt5
if not exist "%XBC%" goto signing_nt5
certutil -addstore -f Root %XCER% >%XL%\CERT.TXT 2>&1
set "XE1=%ERRORLEVEL%"
certutil -addstore -f TrustedPublisher %XCER% >>%XL%\CERT.TXT 2>&1
>COM1 echo E0 EXIT signing-cert %XE1% %ERRORLEVEL%
call :send signing-cert %XL%\CERT.TXT
"%XBC%" /set testsigning on >%XL%\BCD.TXT 2>&1
>COM1 echo E0 EXIT signing-bcdedit %ERRORLEVEL%
"%XBC%" /enum {current} >>%XL%\BCD.TXT 2>&1
call :send signing-bcdedit %XL%\BCD.TXT
goto off

:signing_nt5
if /i "%XA%"=="AMD64" >COM1 echo E0 NOTE signing no bcdedit: test-signing mode not set
call :signing_cert_nt5
goto ph1

:ph1
echo x>%XL%\P2.ON
echo E0 PHASE 1 install>COM1
ver>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
cscript //nologo %XC%:\E0LIST.VBS os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
rem Vista to 10: no display, disk or sleep timeout, so that no question
rem waits behind a switched-off display.
ver | find " 6." >NUL
if not errorlevel 1 goto ph1p
ver | find " 10." >NUL
if errorlevel 1 goto ph1a
:ph1p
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
rem Windows 8.1 and 10 bind their own USBXHCI to the controller: the installer
rem leaves it alone unless /xhci is given.
set "XI="
ver | find " 10." >NUL
if not errorlevel 1 set "XI=/xhci"
ver | find " 6.3." >NUL
if not errorlevel 1 set "XI=/xhci"
if exist %XC%:\UAS.ON set "XI=%XI% /uas"
if exist %XC%:\X98.TXT goto ph1x
if exist %XC%:\QEMU.TXT goto ph1q
"%XP%" /yes %XI% /nopause /notray /log %XL%\INSTALL.LOG >%XL%\INSTALL.TXT 2>&1 <NUL
goto ph1y
:ph1q
call %XC%:\QINSTALL.CMD >%XL%\INSTALL.LOG 2>&1
goto ph1y
:ph1x
call %XC%:\X98\INSTALL.BAT /console /yes /nopause /log %XL%\INSTALL.LOG >%XL%\INSTALL.TXT 2>&1 <NUL
:ph1y
set "XIE=%ERRORLEVEL%"
>COM1 echo E0 EXIT install %XIE%
call :send install %XL%\INSTALL.LOG
if not exist %XC%:\QEMU.TXT call :send install-out %XL%\INSTALL.TXT
if exist %XC%:\QEMU.TXT if not "%XIE%"=="0" if not "%XIE%"=="3" (
    >COM1 echo E0 CHECK qemu-install FAIL RDCUDEV exit %XIE%
    >COM1 echo E0 END install failed
    goto off
)
ping -n 31 127.0.0.1 >NUL 2>&1
if not exist %XC%:\E0DATA\LEGSONLY.ON goto off
echo x>%XL%\P5.ON
call :legnext
if defined XLN goto off
echo x>%XL%\P6.ON
echo E0 END no legs>COM1
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\P3.ON
echo E0 PHASE 2 root>COM1
set "XDD=%SystemRoot%\System32\drivers"
if exist %SystemRoot%\sysnative\drivers set "XDD=%SystemRoot%\sysnative\drivers"
if exist %XDD%\%XDRV% (
    echo E0 CHECK driver-file PASS>COM1
) else (
    echo E0 CHECK driver-file FAIL no %XDRV% in System32\drivers>COM1
)
"%XP%" /list /nopause /log %XL%\LIST2.LOG >%XL%\LIST2.TXT 2>&1 <NUL
>COM1 echo E0 EXIT list-after %ERRORLEVEL%
call :send list-after %XL%\LIST2.TXT
call :snap start
call :report start
echo E0 WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd kbd
echo E0 WANT plug mouse>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :mouse mouse
echo E0 WANT plug stick>COM1
call :stick stick 300 RAND1.BIN
echo E0 WANT plug audio>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
cscript //nologo %XC%:\E0NORST.VBS 60 >%XL%\NORST.TXT 2>&1
call :send norst %XL%\NORST.TXT
call :snap devices

rem The cut copy: copies of a large file to the stick started in another
rem window, and the stick unplugged by the host 2 s into them (whether
rem they had ended by then is said: Windows' cache can end a copy before
rem its writes reach the stick); how they ended; then the stick plugged
rem again, written and compared.
call :big
echo E0 WANT plug stick>COM1
call :stick stick-cancel 420 RAND2.BIN
call :snap cancel

rem Disable, enable, remove, rescan, as tests/guests/guest/E0LEG.CMD.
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
call :stick stick-enable 360 RAND3.BIN
call :kbd kbd-enable
call :mouse mouse-enable
ping -n 31 127.0.0.1 >NUL 2>&1
call :snap enabled
call :regsnap before-remove
call :cm remove
call :regsnap after-remove
ping -n 21 127.0.0.1 >NUL 2>&1
call :gone stick-removed
call :snap removed
call :veto removed
"%XCM%" rescan >%XL%\CMS.TXT 2>&1
set "XRE=%ERRORLEVEL%"
call :regsnap after-rescan
>COM1 echo E0 EXIT cm-rescan %XRE%
call :send cm-rescan %XL%\CMS.TXT
call :rescanfix
call :stick stick-rescan 420 RAND4.BIN
call :kbd kbd-rescan
call :mouse mouse-rescan
ping -n 61 127.0.0.1 >NUL 2>&1
call :regsnap settled
call :snap rescanned
rem The driver ranking and search after rescan, Vista and later.
if not defined XNT5 (
    if exist %SystemRoot%\inf\setupapi.dev.log findstr /i /c:"Rank" /c:"Signer Score" /c:"Selected driver" /c:"Driver Node" /c:"Section start" /c:"rdcuxhci" /c:"usbxhci" %SystemRoot%\inf\setupapi.dev.log >%XL%\SETUPAPI-RANK.TXT 2>&1
    call :send setupapi-rank %XL%\SETUPAPI-RANK.TXT
    call :send setupapi-full %SystemRoot%\inf\setupapi.dev.log
)
ping -n 31 127.0.0.1 >NUL 2>&1
if defined XNT5 call :nt5-evidence boot2 setupapi-full
goto off

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\P4.ON
echo E0 PHASE 3 hub>COM1
rem The setupapi log at the start of the next boot: the driver search for the controller the rescan re-detected (the
rem first log was read right after the rescan and held no install section for it).
if defined XNT5 (
    call :nt5-evidence boot3 setupapi-boot3
) else (
    call :send setupapi-boot3 %SystemRoot%\inf\setupapi.dev.log
)
call :bind boot3
if not defined XBOUND call :rebind
call :snap boot3
echo E0 WANT plug hub>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
echo E0 WANT plug hkbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd hkbd
echo E0 WANT plug hmouse>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :mouse hmouse
echo E0 WANT plug hstick>COM1
call :stick hstick 420 RAND5.BIN
echo E0 WANT plug haudio>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
cscript //nologo %XC%:\E0NORST.VBS 60 >%XL%\NORST.TXT 2>&1
call :send norst-hub %XL%\NORST.TXT
call :snap hub
call :iface hub
call :props controller "%XHC%"
call :props roothub "USB\RDCUXHCI_ROOT_HUB"
call :props hub "USB\RDCUXHCI_HUB"
rem Windows 2000 writes a copied file's directory entry and FAT some
rem seconds after the copy returns (docs/testing/
rem w2k-highspeed-stick-directory-loss.md): time for it before the unplug.
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT unplug hstick>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
call :stick stick-moved 420 RAND6.BIN
call :snap moved
ping -n 31 127.0.0.1 >NUL 2>&1
goto off

rem ---------------------------------------------------------------- phase 4
:ph4
echo x>%XL%\P5.ON
echo E0 PHASE 4 cold>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :bind cold
call :snap cold
call :report cold
call :kbd ckbd
call :mouse cmouse
call :stick stick-cold 420 RAND7.BIN
call :snap cold2
ping -n 31 127.0.0.1 >NUL 2>&1
call :legnext
if defined XLN goto off
echo x>%XL%\P6.ON
echo E0 END>COM1
goto off

rem ---------------------------------------------------------------- phase 5
:ph5
echo E0 PHASE 5 legs>COM1
if exist %XL%\LEGARM.TXT call :legrun
call :legnext
if defined XLN goto off
echo x>%XL%\P6.ON
echo E0 END>COM1
goto off

rem :legnext - the first leg of LEGS.TXT not yet done armed: the values of
rem every leg deleted, this leg's set, its line kept in LEGARM.TXT. XLN is
rem left empty when every leg is done or there are none (the values then
rem deleted all the same).
:legnext
set "XLN="
if not exist %XC%:\E0DATA\LEGS.TXT goto :eof
for /f "usebackq tokens=1-4" %%a in ("%XC%:\E0DATA\LEGS.TXT") do if not defined XLN if not exist %XL%\LD-%%a.ON (
    set "XLN=%%a"
    >%XL%\LEGARM.TXT echo %%a %%b %%c %%d
)
if exist %XC%:\E0DATA\LRESET.REG regedit /s %XC%:\E0DATA\LRESET.REG
if not defined XLN goto :eof
if exist %XC%:\E0DATA\L-%XLN%.REG regedit /s %XC%:\E0DATA\L-%XLN%.REG
>COM1 echo E0 LEG %XLN% armed
goto :eof

rem :legrun - the armed leg run: marked done first, so that a leg that
rem stops the machine is not run again; then its kind's helper (:lk-<kind>)
rem with XLN its name, XLI its number and XLA its argument.
:legrun
set "XLN="
for /f "usebackq tokens=1-4" %%a in ("%XL%\LEGARM.TXT") do (
    set "XLN=%%a"
    set "XLK=%%b"
    set "XLI=%%c"
    set "XLA=%%d"
)
del %XL%\LEGARM.TXT
if not defined XLN goto :eof
echo x>%XL%\LD-%XLN%.ON
>COM1 echo E0 LEG %XLN% begin %XLK% %XLI% %XLA%
call :snap leg-%XLN%
call :lk-%XLK%
ping -n 11 127.0.0.1 >NUL 2>&1
>COM1 echo E0 LEG %XLN% end
goto :eof

rem dev: the keyboard and the stick read under the leg's values; with the
rem argument "big" also the 32 MiB file written, the stick unplugged and
rem plugged again, and the file compared from the stick.
:lk-dev
echo E0 WANT plug kbd>COM1
ping -n 61 127.0.0.1 >NUL 2>&1
call :kbd %XLN%-kbd
echo E0 WANT plug stick>COM1
call :stick %XLN%-stick 300 L%XLI%.BIN
if /i "%XLA%"=="big" call :bigcmp %XLN%
call :snap %XLN%
goto :eof

rem audio: the audio device plugged and the medium's tone played on it
rem (MPLAY.VBS); the host keeps what reaches the device's output.
:lk-audio
echo E0 WANT plug audio>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
call :snap %XLN%-plugged
>COM1 echo E0 NOTE %XLN% play begins
cscript //nologo %XC%:\MPLAY.VBS %XC%:\E0DATA\TONE.WAV 8 >%XL%\PLAY.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-play %ERRORLEVEL%
call :send %XLN%-play %XL%\PLAY.TXT
ping -n 6 127.0.0.1 >NUL 2>&1
goto :eof

rem ftdi: QEMU's usb-serial (an FTDI FT232) plugged and the medium's FTDI
rem driver put on it with RDCUDEV update, the bus INF, then the port INF;
rem a line with a token written to the port it made; the host reads what
rem the device puts out.
:lk-ftdi
if not exist "%XT%" (
    >COM1 echo E0 CHECK %XLN% FAIL no RDCUDEV.EXE on the medium
    goto :eof
)
if not exist %XC%:\FTDI\ftdibus.inf (
    >COM1 echo E0 CHECK %XLN% FAIL no FTDI\ftdibus.inf on the medium
    goto :eof
)
echo E0 WANT plug serial>COM1
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" update %XC%:\FTDI\ftdibus.inf "USB\VID_0403&PID_6001" >%XL%\FT.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-bus %ERRORLEVEL%
call :send %XLN%-bus %XL%\FT.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
"%XT%" update %XC%:\FTDI\ftdiport.inf "FTDIBUS\COMPORT&VID_0403&PID_6001" >%XL%\FT.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-port %ERRORLEVEL%
call :send %XLN%-port %XL%\FT.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
call :snap %XLN%
"%XT%" show "USB\VID_0403&PID_6001" >%XL%\FT.TXT 2>&1
call :send %XLN%-show %XL%\FT.TXT
cscript //nologo %XC%:\MSER.VBS >%XL%\SER.TXT 2>&1
call :send %XLN%-serialcomm %XL%\SER.TXT
set "XCOM="
for /f "usebackq tokens=1,2" %%a in ("%XL%\SER.TXT") do if /i "%%a"=="VCP" set "XCOM=%%b"
if not defined XCOM (
    >COM1 echo E0 CHECK %XLN% FAIL no VCP port in SERIALCOMM
    goto :eof
)
set "XTK=S%RANDOM%%RANDOM%"
mode %XCOM%: BAUD=9600 PARITY=N DATA=8 STOP=1 >NUL 2>&1
>COM1 echo E0 NOTE %XLN% token %XTK% to %XCOM%
echo E0SER %XTK%>%XCOM%
>COM1 echo E0 EXIT %XLN%-write %ERRORLEVEL%
ping -n 6 127.0.0.1 >NUL 2>&1
goto :eof

rem cancel: QEMU's usb-ccid plugged on a root port and ctllen.sys put on
rem it (its cancel program writes to port 0xE9); the device unplugged
rem while its last IN waits (the host holds the unplug until the program's
rem trace says so, at most 240 s, then waits for the program's end); then
rem the same on the UHCI controller the host adds for this leg, under
rem Windows' own UHCI driver. The guest goes on only once the reader has
rem gone from the device tree (:ccgone), so it waits for the host.
:lk-cancel
if not exist "%XT%" (
    >COM1 echo E0 CHECK %XLN% FAIL no RDCUDEV.EXE on the medium
    goto :eof
)
if not exist %XC%:\CTL\ctllen.sys (
    >COM1 echo E0 CHECK %XLN% FAIL no CTL\ctllen.sys on the medium
    goto :eof
)
echo E0 WANT plug ccid>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
"%XT%" update %XC%:\CTL\ctllen.inf "USB\VID_08E6&PID_4433" >%XL%\CT.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-update %ERRORLEVEL%
call :send %XLN%-update %XL%\CT.TXT
ping -n 61 127.0.0.1 >NUL 2>&1
call :snap %XLN%-xhci
echo E0 WANT unplug ccid>COM1
call :ccgone %XLN%-xhci
echo E0 WANT plug uccid>COM1
ping -n 21 127.0.0.1 >NUL 2>&1
rem The new reader is given ctllen.sys again: Windows 7 put its own signed
rem CCID driver on it rather than the unsigned one already installed.
"%XT%" update %XC%:\CTL\ctllen.inf "USB\VID_08E6&PID_4433" >%XL%\CT.TXT 2>&1
>COM1 echo E0 EXIT %XLN%-update-uhci %ERRORLEVEL%
call :send %XLN%-update-uhci %XL%\CT.TXT
ping -n 91 127.0.0.1 >NUL 2>&1
call :snap %XLN%-uhci
echo E0 WANT unplug uccid>COM1
call :ccgone %XLN%-uhci
goto :eof

rem :ccgone name - waits, at most 900 s, until no usb-ccid is in the device
rem tree; says how long.
:ccgone
set /a XW=0
:ccg1
ping -n 11 127.0.0.1 >NUL 2>&1
set /a XW+=10
set "XID="
for /f "delims=" %%i in ('%XCM% find "USB\VID_08E6&PID_4433"') do set "XID=%%i"
if not defined XID goto ccg2
if %XW% LSS 900 goto ccg1
>COM1 echo E0 NOTE %1 reader still in the tree after %XW% s
goto :eof
:ccg2
>COM1 echo E0 NOTE %1 reader gone after %XW% s
ping -n 6 127.0.0.1 >NUL 2>&1
goto :eof

rem dbgview: DebugView from the medium capturing the kernel's output to a
rem file while the stick is plugged and written; the file sent.
:lk-dbgview
if not exist %XC%:\DBGV\Dbgview.exe (
    >COM1 echo E0 CHECK %XLN% FAIL no DBGV\Dbgview.exe on the medium
    goto :eof
)
copy /y %XC%:\DBGV\Dbgview.exe %XL%\Dbgview.exe >NUL
if exist %XL%\DBGV.LOG del %XL%\DBGV.LOG
start "" %XL%\Dbgview.exe /accepteula /t /k /l %XL%\DBGV.LOG
ping -n 21 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
call :stick %XLN%-stick 300 L%XLI%.BIN
ping -n 21 127.0.0.1 >NUL 2>&1
copy /y %XL%\DBGV.LOG %XL%\DBGV2.LOG >NUL 2>&1
>COM1 echo E0 EXIT %XLN%-copy %ERRORLEVEL%
dir %XL% >%XL%\DBGD.TXT 2>&1
tasklist >>%XL%\DBGD.TXT 2>&1
call :send %XLN%-state %XL%\DBGD.TXT
call :send %XLN%-log %XL%\DBGV2.LOG
goto :eof

rem inject: the stick written, then the leg's fault fired at run time by
rem writing RdcUsbQemuInject (E0DATA\F-<name>.REG; the test build reads it
rem about once a second), and the stick read again.
:lk-inject
echo E0 WANT plug stick>COM1
call :stick %XLN%-before 300 L%XLI%.BIN
ping -n 11 127.0.0.1 >NUL 2>&1
regedit /s %XC%:\E0DATA\F-%XLN%.REG
>COM1 echo E0 NOTE %XLN% fired %XLA%
ping -n 61 127.0.0.1 >NUL 2>&1
call :snap %XLN%-fired
call :stick %XLN%-after 240 L%XLI%.BIN
goto :eof

rem :bigcmp name - the 32 MiB file to the stick, the stick unplugged and
rem plugged again (so that the compare reads the stick, not Windows'
rem cache), compared, deleted.
:bigcmp
set "XS="
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if not defined XS (
    >COM1 echo E0 CHECK %1-big FAIL no stick drive
    goto :eof
)
copy /y %XC%:\E0DATA\BIG.BIN %XS%:\LBIG.BIN >%XL%\CP.TXT 2>&1
>COM1 echo E0 EXIT %1-big-copy %ERRORLEVEL%
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 WANT unplug stick>COM1
ping -n 11 127.0.0.1 >NUL 2>&1
echo E0 WANT plug stick>COM1
set "XS="
set /a XW=0
:bc1
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if defined XS goto bc2
if %XW% GEQ 300 goto bc9
ping -n 6 127.0.0.1 >NUL 2>&1
set /a XW+=5
goto bc1
:bc2
ping -n 11 127.0.0.1 >NUL 2>&1
fc /b %XC%:\E0DATA\BIG.BIN %XS%:\LBIG.BIN >%XL%\FC.TXT 2>&1
set "XFE=%ERRORLEVEL%"
set "XR=FAIL fc exit %XFE%"
if "%XFE%"=="0" find "no differences" %XL%\FC.TXT >NUL 2>&1
if "%XFE%"=="0" if not errorlevel 1 set "XR=PASS"
>COM1 echo E0 CHECK %1-big %XR%
del /f /q %XS%:\LBIG.BIN >NUL 2>&1
goto :eof
:bc9
>COM1 echo E0 CHECK %1-big FAIL no drive after the plug in 300 s
goto :eof

rem ---------------------------------------------------------------- helpers
rem :report name - the USB Tree's report (RDCUTR32 /report, the package's
rem copy on the medium), which holds the driver's log ring under "RDC USB
rem driver log", the notes plat.facts and plat.wdm among it (design record
rem 0025, section 6): the ring leaves the driver by that report or by
rem DbgPrint, not by port 0xE9.
:report
if exist %XL%\REP.TXT del %XL%\REP.TXT
start "" /wait %XC%:\PKG\tools\rdcutree\RDCUTR32.EXE /report %XL%\REP.TXT
>COM1 echo E0 EXIT report-%1 %ERRORLEVEL%
call :send report-%1 %XL%\REP.TXT
goto :eof

rem :bind name - whether the controller runs on rdcuxhci, from the same
rem listing as :snap's; XBOUND set when it does.
:bind
set "XBOUND="
cscript //nologo %XC%:\E0LIST.VBS >%XL%\BIND.TXT 2>&1
findstr /c:"VEN_1B36&DEV_000D" %XL%\BIND.TXT | findstr /c:"service=%XSVC% " >NUL
if errorlevel 1 (
    >COM1 echo E0 CHECK bind-%1 FAIL the controller is not on %XSVC%
) else (
    set "XBOUND=1"
    >COM1 echo E0 CHECK bind-%1 PASS
)
goto :eof

rem :rebind - Windows 8.1 and 10 only. A removal that asked for a restart (the
rem remove of phase 2) lets Windows install the controller again at the
rem next start, and there its own USBXHCI may take the controller instead of
rem this project's package: the package is installed again with /xhci, as in
rem phase 1, so that the hub is read on this project's driver.
:rebind
rem The control reading has no reinstall: xHCI98's own driver is not put on the
rem controller again (the control is for the systems 2000 to 7 and 98 SE).
if exist %XC%:\X98.TXT goto :eof
ver | find " 10." >NUL
if not errorlevel 1 goto rebind1
ver | find " 6.3." >NUL
if errorlevel 1 goto :eof
:rebind1
>COM1 echo E0 RUN reinstall%1
if exist %XC%:\QEMU.TXT goto rebindq
"%XP%" /yes /xhci /nopause /notray /log %XL%\INSTALL3.LOG >%XL%\INSTALL3.TXT 2>&1 <NUL
goto rebindy
:rebindq
call %XC%:\QINSTALL.CMD >%XL%\INSTALL3.LOG 2>&1
:rebindy
>COM1 echo E0 EXIT reinstall%1 %ERRORLEVEL%
call :send reinstall%1 %XL%\INSTALL3.LOG
ping -n 61 127.0.0.1 >NUL 2>&1
call :bind reinstall%1
goto :eof

rem :rescanfix - Windows 8.1 and 10 only (documented, issue 0030: not an RDC fault). A remove and rescan of the
rem controller returns it to Windows' own USBXHCI. The rescan is checked for that (rescan-inbox), then the
rem package is put back with Setup /xhci (reinstall-rescan, bind-reinstall-rescan), so that the stick, the
rem keyboard and the mouse are read after the rescan on this project's driver. No fault is counted for the return.
:rescanfix
if exist %XC%:\X98.TXT goto :eof
ver | find " 10." >NUL
if not errorlevel 1 goto rescanfix1
ver | find " 6.3." >NUL
if errorlevel 1 goto :eof
:rescanfix1
cscript //nologo %XC%:\E0LIST.VBS >%XL%\BIND.TXT 2>&1
findstr /c:"VEN_1B36&DEV_000D" %XL%\BIND.TXT | findstr /i /c:"service=usbxhci " >NUL
if not errorlevel 1 (
    >COM1 echo E0 CHECK rescan-inbox PASS the controller is on USBXHCI after the rescan, as documented
    call :rebind -rescan
    goto :eof
)
findstr /c:"VEN_1B36&DEV_000D" %XL%\BIND.TXT | findstr /c:"service=%XSVC% " >NUL
if not errorlevel 1 (
    >COM1 echo E0 NOTE rescan-inbox the controller stayed on %XSVC% after the rescan, no reinstall needed
    goto :eof
)
>COM1 echo E0 CHECK rescan-inbox FAIL the controller is on neither USBXHCI nor %XSVC% after the rescan
call :rebind -rescan
goto :eof

rem :veto name - Vista and later: the newest Kernel-PnP events of the
rem System log, which name what stopped a removal (event 225).
:veto
ver | findstr /c:" 6." /c:" 10." >NUL
if errorlevel 1 goto :eof
wevtutil qe System /q:"*[System[Provider[@Name='Microsoft-Windows-Kernel-PnP']]]" /f:text /rd:true /c:8 >%XL%\VETO.TXT 2>&1
call :send veto-%1 %XL%\VETO.TXT
goto :eof

:snap
"%XCM%" tree >%XL%\TREE.TXT 2>&1
call :send tree-%1 %XL%\TREE.TXT
cscript //nologo %XC%:\E0LIST.VBS >%XL%\PNP.TXT 2>&1
call :send pnp-%1 %XL%\PNP.TXT
goto :eof

rem :iface name - the registrations of the USB device interface
rem (GUID_DEVINTERFACE_USB_DEVICE), the hub interface
rem (GUID_DEVINTERFACE_USB_HUB) and the host controller interface
rem (GUID_DEVINTERFACE_USB_HOST_CONTROLLER), as regedit exports them
rem (design record 0014, section 1.5).
:iface
call :ifkey iface-%1 {a5dcbf10-6530-11d2-901f-00c04fb951ed}
call :ifkey ifhub-%1 {f18a0e88-c30c-11d0-8815-00a0c906bed8}
call :ifkey ifhc-%1 {3abf6f2d-71c4-462a-8a92-1e6861e6af27}
goto :eof
:ifkey
if exist %XL%\IFACE.REG del %XL%\IFACE.REG
regedit /e %XL%\IFACE.REG "HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\DeviceClasses\%2"
call :send %1 %XL%\IFACE.REG
goto :eof

rem :props name prefix - the device's property sheet opened as Device
rem Manager opens it; the host takes a screen dump of it, and of each next
rem tab after MTAB.VBS has brought the sheet forward and sent Ctrl+PgDn;
rem then the sheet is closed with Escape.
:props
set "XID="
rem The tool's path is not quoted inside FOR's command: cmd /c would take
rem off its first and last quote and split the id at its ampersand.
for /f "delims=" %%i in ('%XCM% find "%~2"') do set "XID=%%i"
if not defined XID (
    >COM1 echo E0 NOTE props-%1 no device "%~2"
    goto :eof
)
>COM1 echo E0 NOTE props-%1 "%XID%"
start "" rundll32.exe devmgr.dll,DeviceProperties_RunDLL /DeviceID "%XID%"
ping -n 21 127.0.0.1 >NUL 2>&1
for %%n in (0 1 2 3 4) do call :tab %1 %%n
cscript //nologo %XC%:\MTAB.VBS "Properties" "{ESC}" >%XL%\TAB.TXT 2>&1
call :send tab-%1-close %XL%\TAB.TXT
ping -n 6 127.0.0.1 >NUL 2>&1
goto :eof
:tab
cscript //nologo %XC%:\MTAB.VBS "Properties" "" >%XL%\TAB.TXT 2>&1
ping -n 3 127.0.0.1 >NUL 2>&1
>COM1 echo E0 WANT shot props-%1-%2
ping -n 6 127.0.0.1 >NUL 2>&1
call :send tab-%1-%2 %XL%\TAB.TXT
cscript //nologo %XC%:\MTAB.VBS "Properties" "^{PGDN}" >%XL%\TAB.TXT 2>&1
ping -n 4 127.0.0.1 >NUL 2>&1
goto :eof

rem :big - the cut copy (phase 2).
:big
set "XS="
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if not defined XS (
    >COM1 echo E0 NOTE big-copy no stick drive
    echo E0 WANT unplug stick>COM1
    ping -n 21 127.0.0.1 >NUL 2>&1
    goto :eof
)
if exist %XL%\BIG.ON del %XL%\BIG.ON
if exist %XL%\BIG.TXT del %XL%\BIG.TXT
start "" /min cmd /c %XC%:\MBIG.CMD %XC% %XS%
ping -n 3 127.0.0.1 >NUL 2>&1
set "XB=running"
if exist %XL%\BIG.ON set "XB=ended"
>COM1 echo E0 NOTE big-copy at the unplug: %XB%
echo E0 WANT unplug stick>COM1
ping -n 46 127.0.0.1 >NUL 2>&1
call :send big-copy %XL%\BIG.TXT
if exist %XL%\BIG.ON (
    >COM1 echo E0 NOTE big-copy ended after the unplug
) else (
    >COM1 echo E0 NOTE big-copy still running 45 s after the unplug
)
goto :eof

:cm
set "XOP=%1"
if "%1"=="disable-nostick" set "XOP=disable"
if "%1"=="disable-nohid" set "XOP=disable"
set "XTOOL=%XCM%"
if /i "%XA%"=="AMD64" if exist "%XT%" set "XTOOL=%XT%"
"%XTOOL%" %XOP% "%XHC%" >%XL%\CM.TXT 2>&1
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
set /p XKT=<%XL%\KBD.ON
>COM1 echo E0 CHECK %1 PASS token %XKT% after %XW% s
goto :eof
:kbd3
>COM1 echo E0 CHECK %1 FAIL no line typed in 240 s
goto :eof

:mouse
echo E0 WANT move %1>COM1
ping -n 46 127.0.0.1 >NUL 2>&1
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

:gone
set "XS="
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set "XS=%%d"
if defined XS (
    >COM1 echo E0 NOTE %1 drive %XS%: still there
) else (
    >COM1 echo E0 NOTE %1 no drive with TESTDATA.BIN
)
goto :eof

:regsnap
rem The controller's Enum key (Service, Driver, ConfigFlags, filters) and the class key it names, at this point
rem (8.1 and 10 return the controller to the inbox driver after a remove and rescan).
reg query "HKLM\SYSTEM\CurrentControlSet\Enum\PCI\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01" /s >%XL%\REGSNAP.TXT 2>&1
call :send regsnap-%1 %XL%\REGSNAP.TXT
goto :eof

:nt5-evidence
dir /b /a-d "%SystemRoot%\inf\oem*.inf" >%XL%\OEMINF.TXT 2>&1
dir /b /a-d /s "%SystemRoot%\system32\CatRoot2" >%XL%\CATROOT2.TXT 2>&1
if exist "%SystemRoot%\system32\reg.exe" (
    reg query "HKLM\SOFTWARE\Microsoft\Driver Signing" /v Policy >%XL%\DRVSIGN.TXT 2>&1
) else (
    rem Windows 2000 has no inbox reg.exe.
    cscript //nologo "%XC%:\E0LIST.VBS" signing >%XL%\DRVSIGN.TXT 2>&1
)
call :send oem-inf-%1 %XL%\OEMINF.TXT
call :send catroot2-%1 %XL%\CATROOT2.TXT
call :send driver-signing-%1 %XL%\DRVSIGN.TXT
call :send %2 "%SystemRoot%\setupapi.log"
if exist "%SystemRoot%\setupapi.app.log" call :send setupapi-app-%1 "%SystemRoot%\setupapi.app.log"
goto :eof

:signing_cert_nt5
rem XP x64 has no Sysnative. The native logon script must start this shell.
if defined PROCESSOR_ARCHITEW6432 (
    >%XL%\CERT.TXT echo Certificate import requires a native command shell.
    set "XE1=1"
    set "XE2=1"
    goto signing_cert_report
)
if not exist "%XCER%" (
    >%XL%\CERT.TXT echo Selected test certificate is missing: "%XCER%"
    set "XE1=1"
    set "XE2=1"
    goto signing_cert_report
)
if exist "%SystemRoot%\system32\certutil.exe" (
    call :signing_cert_util
    goto signing_cert_report
)
set "XREG=%XC%:\E0DATA\CERT.REG"
if not exist "%XREG%" (
    >%XL%\CERT.TXT echo Staged certificate registry file is missing.
    set "XE1=1"
    set "XE2=1"
    goto signing_cert_report
)
>%XL%\CERT.TXT echo Importing "%XREG%" with native regedit.
start "" /wait "%SystemRoot%\regedit.exe" /s "%XREG%" >>%XL%\CERT.TXT 2>&1
>>%XL%\CERT.TXT echo START /WAIT status %ERRORLEVEL%
rem MCERT.VBS determines the result for each store.
"%SystemRoot%\system32\cscript.exe" //nologo "%XC%:\MCERT.VBS" "%XREG%" Root >>%XL%\CERT.TXT 2>&1
set "XE1=%ERRORLEVEL%"
"%SystemRoot%\system32\cscript.exe" //nologo "%XC%:\MCERT.VBS" "%XREG%" TrustedPublisher >>%XL%\CERT.TXT 2>&1
set "XE2=%ERRORLEVEL%"
goto signing_cert_report

:signing_cert_util
"%SystemRoot%\system32\certutil.exe" -addstore -f Root "%XCER%" >%XL%\CERT.TXT 2>&1
set "XE1=%ERRORLEVEL%"
"%SystemRoot%\system32\certutil.exe" -addstore -f TrustedPublisher "%XCER%" >>%XL%\CERT.TXT 2>&1
set "XE2=%ERRORLEVEL%"
goto :eof

:signing_cert_report
>COM1 echo E0 EXIT signing-cert %XE1% %XE2%
call :send signing-cert %XL%\CERT.TXT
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
