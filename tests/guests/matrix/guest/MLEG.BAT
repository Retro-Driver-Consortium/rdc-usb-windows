@echo off
rem MLEG.BAT - the guest side of the exit matrix on Windows 98 SE and ME
rem (tests/guests/matrix/README.md). Put on the medium as E0LEG.BAT and run
rem by tests/guests/guest/E0POLL.BAT at every Windows start, %1 the medium's
rem drive letter. The phases are MLEG.CMD's, without the property pages
rem (98 SE and ME have no command that opens one device's sheet); the
rem helpers are tests/guests/guest's E0*.BAT.
rem The control reading (README.md, "The control reading"): with X98.TXT on the
rem medium, xHCI98's own console installer from the medium's X98 folder is run
rem in place of RDCUINST /yes, and its driver is the one looked for. Every
rem other step is the same.
set XC=%1
for %%d in (D E F G H I J K L M) do if not "%%d"=="%XC%" if exist %%d:\WIN98\PRECOPY1.CAB echo E0 CD %%d>COM1
if exist C:\E0\P5.ON goto again
if exist C:\E0\P4.ON goto ph4
if exist C:\E0\P3.ON goto ph3
if exist C:\E0\P2.ON goto ph2

echo x>C:\E0\P2.ON
echo E0 PHASE 1 install>COM1
ver>C:\E0\VER.TXT
call %XC%:\E0SEND.BAT ver C:\E0\VER.TXT
rem The version and name by their four values alone (M9VER.VBS): the key
rem also holds the product key, so it is never exported whole.
start /w cscript //nologo %XC%:\M9VER.VBS C:\E0\CURVER.TXT
call %XC%:\E0SEND.BAT os C:\E0\CURVER.TXT
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /list /nopause /log C:\E0\LIST1.LOG>C:\E0\LIST1.TXT
call %XC%:\E0EXIT.BAT list-before
call %XC%:\E0SEND.BAT list-before C:\E0\LIST1.TXT
%XC%:\E0CM.EXE tree>C:\E0\TREE0.TXT
call %XC%:\E0SEND.BAT tree-before C:\E0\TREE0.TXT
set XUSBD=no
if exist "%windir%\SYSTEM\USBD.SYS" set XUSBD=yes
if exist "%windir%\SYSTEM32\DRIVERS\USBD.SYS" set XUSBD=yes
echo E0 USBD BEFORE %XUSBD%>COM1
set XUSBD=
echo E0 RUN install>COM1
if exist %XC%:\X98.TXT goto ph1x
set UASOPT=
if exist %XC%:\UASCOPY.VBS set UASOPT=/uas
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE %UASOPT% /yes /nopause /notray /log C:\E0\INSTALL.LOG>C:\E0\INSTALL.TXT
goto ph1y
:ph1x
%XC%:
cd \X98
call INSTALL.BAT /console /yes /nopause /log C:\E0\INSTALL.LOG>C:\E0\INSTALL.TXT
C:
cd \
:ph1y
call %XC%:\E0EXIT.BAT install
call %XC%:\E0SEND.BAT install C:\E0\INSTALL.LOG
call %XC%:\E0SEND.BAT install-out C:\E0\INSTALL.TXT
call %XC%:\E0NAP.BAT xxx
goto off

:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 root>COM1
if exist %XC%:\X98.TXT goto ph2x
if exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUXHCI.SYS echo E0 CHECK driver-file PASS>COM1
if not exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUXHCI.SYS echo E0 CHECK driver-file FAIL no RDCUXHCI.SYS in SYSTEM32\DRIVERS>COM1
goto ph2y
:ph2x
if exist C:\WINDOWS\SYSTEM32\DRIVERS\XHCI98.SYS echo E0 CHECK driver-file PASS>COM1
if not exist C:\WINDOWS\SYSTEM32\DRIVERS\XHCI98.SYS echo E0 CHECK driver-file FAIL no XHCI98.SYS in SYSTEM32\DRIVERS>COM1
:ph2y
%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /list /nopause /log C:\E0\LIST2.LOG>C:\E0\LIST2.TXT
call %XC%:\E0EXIT.BAT list-after
call %XC%:\E0SEND.BAT list-after C:\E0\LIST2.TXT
call %XC%:\M9SNAP.BAT start
rem The USB Tree's report, with the driver's log notes (MLEG.CMD's :report).
call %XC%:\M9REP.BAT start
rem 98 SE: the test uac1 staged for the audio device plugged below (a
rem no-op where the host put none on the medium).
call %XC%:\E0UAC1.BAT stage

echo E0 WANT plug kbd>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
call %XC%:\E0WKBD.BAT kbd
echo E0 WANT plug mouse>COM1
call %XC%:\E0NAP.BAT xxxxxxxxx
echo E0 WANT move mouse>COM1
call %XC%:\E0NAP.BAT xxxxx
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT stick xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND1.BIN
echo E0 WANT plug audio>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxx
if not exist %XC%:\UAC1\RDCUUAC1.INF goto cycle
set XP=pre-cycle
goto audstart

:audstart
rem One x is 10 seconds in E0NAP; allow 120 seconds of waits per check.
set XL=xxxxxxxxxxxx
if exist C:\E0\AUDREADY.ON del C:\E0\AUDREADY.ON
if exist C:\E0\AUDSTAT.TXT del C:\E0\AUDSTAT.TXT
set XA=
:audwait
%XC%:\E0CM.EXE tree>C:\E0\AUDTREE.TXT
start /w cscript //nologo %XC%:\M9AUDIO.VBS C:\E0 C:\WINDOWS\SYSTEM32\DRIVERS\KS.SYS %XP%
if exist C:\E0\AUDREADY.ON goto audready
if "%XA%"=="%XL%" goto audpending
call %XC%:\E0NAP.BAT x
set XA=%XA%x
goto audwait
:audpending
call %XC%:\E0SEND.BAT tree-audio-%XP% C:\E0\AUDTREE.TXT
if exist C:\E0\AUDSTAT.TXT type C:\E0\AUDSTAT.TXT>COM1
if not exist C:\E0\AUDSTAT.TXT echo E0 NOTE audio-setup %XP% pending status unavailable>COM1
goto audnext
:audready
echo E0 NOTE audio-setup %XP% ready>COM1
:audnext
if "%XP%"=="post-rescan" goto cutcopy
rem Re-enumeration can be what makes Windows ask for the audio files.
goto cycle

:cycle
call %XC%:\M9SNAP.BAT devices
call %XC%:\E0CMDO.BAT disable
call %XC%:\E0NAP.BAT xxx
call %XC%:\E0GONE.BAT stick-disabled
call %XC%:\M9SNAP.BAT disabled
call %XC%:\E0CMDO.BAT enable
call %XC%:\E0STICK.BAT stick-enable xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND3.BIN
call %XC%:\E0WKBD.BAT kbd-enable
echo E0 WANT move mouse-enable>COM1
call %XC%:\E0NAP.BAT xxxxx
call %XC%:\M9SNAP.BAT enabled
rem Check that the staged driver is still installed after enable.
call %XC%:\E0UAC1.BAT check
call %XC%:\E0CMDO.BAT remove
call %XC%:\E0NAP.BAT xxx
call %XC%:\E0GONE.BAT stick-removed
call %XC%:\M9SNAP.BAT removed
%XC%:\E0CM.EXE rescan>C:\E0\CMS.TXT
call %XC%:\E0EXIT.BAT cm-rescan
call %XC%:\E0SEND.BAT cm-rescan C:\E0\CMS.TXT
call %XC%:\E0STICK.BAT stick-rescan xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND4.BIN
call %XC%:\E0WKBD.BAT kbd-rescan
echo E0 WANT move mouse-rescan>COM1
call %XC%:\E0NAP.BAT xxxxx
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\M9SNAP.BAT rescanned
if not exist %XC%:\UAC1\RDCUUAC1.INF goto cutcopy
set XP=post-rescan
echo E0 NOTE audio-setup post-rescan waiting>COM1
goto audstart

:cutcopy

rem The cut copy, as MLEG.CMD's, here at the end of the phase, and the
rem phase ends after it without the stick plugged again: after it 98 SE
rem and ME raise one system message after another (answered by the host);
rem ME once restarted among them, and on 98 SE the poller's own box,
rem looking for the stick's drive, ended. The stick is read again behind
rem the hub after the next cold start (phase 3).
set XS=
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set XS=%%d
if "%XS%"=="" goto nobig
if exist C:\E0\BIG.ON del C:\E0\BIG.ON
if exist C:\E0\BIG.TXT del C:\E0\BIG.TXT
start /m %XC%:\M9BIG.BAT %XC% %XS%
choice /c:x /t:x,2 /n >NUL
if exist C:\E0\BIG.ON echo E0 NOTE big-copy at the unplug: ended>COM1
if not exist C:\E0\BIG.ON echo E0 NOTE big-copy at the unplug: running>COM1
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xxxxx
call %XC%:\E0SEND.BAT big-copy C:\E0\BIG.TXT
if exist C:\E0\BIG.ON echo E0 NOTE big-copy ended after the unplug>COM1
if not exist C:\E0\BIG.ON echo E0 NOTE big-copy still running 50 s after the unplug>COM1
goto big2
:nobig
echo E0 NOTE big-copy no stick drive>COM1
echo E0 WANT unplug stick>COM1
call %XC%:\E0NAP.BAT xx
:big2
call %XC%:\M9SNAP.BAT cancel
goto off

:ph3
echo x>C:\E0\P4.ON
echo E0 PHASE 3 hub>COM1
call %XC%:\M9SNAP.BAT boot3
echo E0 WANT plug hub>COM1
call %XC%:\E0NAP.BAT xxxxxx
echo E0 WANT plug hkbd>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\E0WKBD.BAT hkbd
echo E0 WANT plug hmouse>COM1
call %XC%:\E0NAP.BAT xxxxxx
echo E0 WANT move hmouse>COM1
call %XC%:\E0NAP.BAT xxxxx
echo E0 WANT plug hstick>COM1
call %XC%:\E0STICK.BAT hstick xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND5.BIN
echo E0 WANT plug haudio>COM1
call %XC%:\E0NAP.BAT xxxxxxxxxxxx
call %XC%:\M9SNAP.BAT hub
if exist C:\E0\IFACE.REG del C:\E0\IFACE.REG
start /w regedit /e C:\E0\IFACE.REG "HKEY_LOCAL_MACHINE\System\CurrentControlSet\Control\DeviceClasses\{a5dcbf10-6530-11d2-901f-00c04fb951ed}"
call %XC%:\E0SEND.BAT iface-hub C:\E0\IFACE.REG
call %XC%:\E0NAP.BAT xxx
echo E0 WANT unplug hstick>COM1
call %XC%:\E0NAP.BAT xxx
echo E0 WANT plug stick>COM1
call %XC%:\E0STICK.BAT stick-moved xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND6.BIN
call %XC%:\M9SNAP.BAT moved
goto off

:ph4
echo x>C:\E0\P5.ON
echo E0 PHASE 4 cold>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\M9SNAP.BAT cold
call %XC%:\M9REP.BAT cold
call %XC%:\E0WKBD.BAT ckbd
echo E0 WANT move cmouse>COM1
call %XC%:\E0NAP.BAT xxxxx
call %XC%:\E0STICK.BAT stick-cold xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND7.BIN
if not exist %XC%:\UASCOPY.VBS goto coldend
echo E0 WANT install-uas>COM1
cscript //nologo %XC%:\UASCOPY.VBS %XC%: E0 E0DATA 98-ME >COM1
:coldend
call %XC%:\M9SNAP.BAT cold2
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
:end
