@echo off
rem KLEG.CMD - the guest side of the Tree's settings key reading on Windows
rem 2000 and XP (README.md, "The settings key"). Put on the medium as
rem E0LEG.CMD and run by tests/guests/guest/E0POLL.CMD at every logon, %1
rem the medium's drive letter. One phase a start, by the marker files in
rem C:\E0.
rem
rem   phase 1  RDCUINST.EXE /yes from the medium's package
rem   phase 2  the key of an earlier build planted (RDCUTREE.REG: View,
rem            Splitter, Window, QuickSaveKey) and a copy of the Tree's
rem            earlier file name (RDCUTREE.EXE) in the tool folder; both
rem            keys exported; the Tree run once (/report); keys exported;
rem            the old key planted again; keys exported before and after
rem            /uninstall /list; /uninstall /yes; keys
rem            exported and the earlier file looked for.
rem   phase 3  after exit 3, look for the earlier file on the next boot.
rem Each completed export is saved to the OUT disk with a serial byte
rem count. COM1 also carries the /list and uninstall logs, the user, and
rem "E0 FILE <stage> present|absent" for RDCUTREE.EXE.
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XCM=%XC%:\E0CM.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
set "XK=HKEY_CURRENT_USER\Software\RDC"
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

:ph2
echo x>%XL%\P3.ON
echo E0 PHASE 2 trkey>COM1
copy %XC%:\TRUN.VBS %XL%\TRUN.VBS >NUL
set "XO="
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set "XO=%%d"
md %XL%\W
cd /d %XL%\W
call %XC%:\KWHO.BAT plant
start "" /w regedit /s %XC%:\RDCUTREE.REG
if not exist %XC%:\TREEFOR.NAM goto ownTree
copy /y %XCM% C:\RDCUSB\RDCUTREE.EXE >NUL
if errorlevel 1 goto badTree
echo E0 TREE-FIXTURE foreign>COM1
goto gotTree
:ownTree
copy %XC%:\PKG\TOOLS\RDCUTREE\RDCUTR32.EXE C:\RDCUSB\RDCUTREE.EXE>NUL
if errorlevel 1 goto badTree
echo E0 TREE-FIXTURE genuine>COM1
:gotTree
call :files 0
call :export RDC0 "%XK%"
call :tree start1 none /report %XL%\REP1.TXT
ping -n 11 127.0.0.1 >NUL 2>&1
call :export RDC1 "%XK%"
rem Plant the earlier key again so /list and uninstall see both keys.
call %XC%:\KWHO.BAT replant
start "" /w regedit /s %XC%:\RDCUTREE.REG
call :export RDCBLIST "%XK%"
call %XC%:\KWHO.BAT uninstall-list
"%XP%" /uninstall /list /nopause /log %XL%\UL.LOG >%XL%\UL.TXT 2>&1 <NUL
>COM1 echo E0 EXIT uninstall-list %ERRORLEVEL%
copy /b %XL%\UL.TXT+%XL%\UL.LOG %XL%\ULL.TXT >NUL
call :send list %XL%\ULL.TXT
call :export RDCALIST "%XK%"
call :files list
call %XC%:\KWHO.BAT uninstall
"%XP%" /uninstall /yes /nopause /notray /log %XL%\UI.LOG >%XL%\UI.TXT 2>&1 <NUL
set "XRC=%ERRORLEVEL%"
>COM1 echo E0 EXIT uninstall %XRC%
call :send uninstall %XL%\UI.LOG
ping -n 31 127.0.0.1 >NUL 2>&1
call :export RDC2 "%XK%"
call :files 2
if not "%XRC%"=="3" goto done
echo E0 RESTART trkey>COM1
goto off

:ph3
echo x>%XL%\P4.ON
echo E0 PHASE 3 trkey-restart>COM1
call :files 3
:done
echo E0 END>COM1
goto off

:badTree
echo E0 TREE-FIXTURE copy-failed>COM1
goto done

rem :files stage - whether the Tree's earlier file name is in the tool folder.
:files
if exist C:\RDCUSB\RDCUTREE.EXE (
    >COM1 echo E0 FILE %1 present
) else (
    >COM1 echo E0 FILE %1 absent
)
goto :eof

rem :export name key - a fresh 8.3 export on the OUT disk.
:export
call %XC%:\KWHO.BAT export-%1
if not defined XO goto :eof
if exist %XL%\EXP.REG del %XL%\EXP.REG
if exist %XL%\EXP.REG goto :eof
start "" /w regedit /e %XL%\EXP.REG %2
call %XC%:\KWHO.BAT %1 %XO%
goto :eof

rem :tree name mode argument ... - one run of the USB Tree (TLEG.CMD's).
:tree
echo E0 WANT tree %1 %2>COM1
ping -n 9 127.0.0.1 >NUL 2>&1
wscript //nologo %XL%\TRUN.VBS %1 %3 %4 %5 %6
if exist %XL%\X.TXT type %XL%\X.TXT>COM1
if exist %XL%\X.TXT del %XL%\X.TXT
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
