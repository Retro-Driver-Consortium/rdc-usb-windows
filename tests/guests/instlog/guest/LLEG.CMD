@echo off
rem LLEG.CMD - the guest side of the install log's leg on Windows 2000 and
rem XP (README.md). Put on the medium as E0LEG.CMD and run by
rem tests/guests/guest/E0POLL.CMD at every logon, %1 the medium's drive
rem letter. One phase a start, by the marker files in C:\E0. No run of
rem this leg names /log but the two that read it.
rem
rem   phase 1  RDCUINST.EXE /yes from the medium's package, no /log
rem   phase 2  the script installer's update, the window's unattended
rem            update, a /log path, the root's file made read-only, made
rem            writable again, a /log path that cannot be written; after
rem            each run the root's file and the temp folder's copied; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
set "XW=%XL%\W"
set "XR=C:\RDCUINST.LOG"
set "XP=%XC%:\PKG\tools\rdcuinst\RDCUINST.EXE"
set "XS=%XC%:\PKG\tools\rdcuinst\RDCUSCR.EXE"
set "XZ=%XC%:\PKG\tools\rdcuinst\RDCUWIZ.EXE"
if exist %XL%\P3.ON goto again
if exist %XL%\P2.ON goto ph2

echo x>%XL%\P2.ON
echo E0 PHASE 1 install>COM1
md %XW%
cscript //nologo %XC%:\E0LIST.VBS os >%XL%\OS.TXT 2>&1
call :send os %XL%\OS.TXT
rem A root file the image already held would be read as this run's.
if exist %XR% echo E0 NOTE root log there before the install, deleted>COM1
if exist %XR% attrib -r %XR%
if exist %XR% del /f /q %XR%
if exist "%TEMP%\RDCUINST.LOG" echo E0 NOTE temp log there before the install, deleted>COM1
if exist "%TEMP%\RDCUINST.LOG" attrib -r "%TEMP%\RDCUINST.LOG"
if exist "%TEMP%\RDCUINST.LOG" del /f /q "%TEMP%\RDCUINST.LOG"
echo E0 WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
>COM1 echo E0 RUN install
"%XP%" /yes /nopause /notray >%XW%\I1.TXT 2>&1 <NUL
>COM1 echo E0 EXIT install %ERRORLEVEL%
call :keep L1
call :send i1 %XW%\I1.TXT
ping -n 31 127.0.0.1 >NUL 2>&1
goto off

:ph2
echo x>%XL%\P3.ON
echo E0 PHASE 2 logs>COM1
set "XO="
for %%d in (D E F G H I J K L M N) do if exist %%d:\OUTDISK.TAG set "XO=%%d"
echo E0 NOTE out disk %XO%>COM1
echo %TEMP%>%XW%\TEMP.TXT
call :send temp %XW%\TEMP.TXT
cd /d %XW%

rem The script installer's update, no /log: appended to the root's file.
"%XS%" /notray >%XW%\S2.TXT 2>&1 <NUL
>COM1 echo E0 EXIT s-upd %ERRORLEVEL%
call :keep L2
call :send s2 %XW%\S2.TXT

rem The window's unattended update, no /log: appended there too.
>COM1 echo E0 RUN w-una
start "" /wait "%XZ%" /unattended /notray
>COM1 echo E0 EXIT w-una %ERRORLEVEL%
call :keep L3

rem A /log path: the run's log there, the root's file not touched.
"%XS%" /notray /log %XW%\GIVEN.LOG >%XW%\S4.TXT 2>&1 <NUL
>COM1 echo E0 EXIT s-given %ERRORLEVEL%
call :keep L4
call :send s4 %XW%\S4.TXT
call :send given %XW%\GIVEN.LOG

rem The root's file read-only: on 2000 to 10 no other place is tried.
attrib +r %XR%
"%XS%" /notray >%XW%\S5.TXT 2>&1 <NUL
>COM1 echo E0 EXIT s-ro %ERRORLEVEL%
attrib -r %XR%
call :keep L5
call :send s5 %XW%\S5.TXT

rem Writable again: appended once more.
"%XS%" /notray >%XW%\S6.TXT 2>&1 <NUL
>COM1 echo E0 EXIT s-back %ERRORLEVEL%
call :keep L6
call :send s6 %XW%\S6.TXT

rem A /log path in a folder that is not there: no log at all.
if exist C:\E0NODIR rd /s /q C:\E0NODIR
"%XS%" /notray /log C:\E0NODIR\X.LOG >%XW%\S7.TXT 2>&1 <NUL
>COM1 echo E0 EXIT s-bad %ERRORLEVEL%
call :keep L7
call :send s7 %XW%\S7.TXT
if exist C:\E0NODIR\X.LOG echo E0 NOTE C:\E0NODIR\X.LOG exists>COM1

copy /y %XW%\*.* %XO%:\ >NUL 2>&1
ping -n 31 127.0.0.1 >NUL 2>&1
echo E0 END>COM1
goto off

rem :keep name - the root's file as name.LOG and the temp folder's as
rem T<n>.LOG, each where it is there, in the work folder; their sizes on
rem COM1.
:keep
set "XN=%1"
if exist %XR% copy /y %XR% %XW%\%XN%.LOG >NUL
if exist %XR% for %%f in (%XR%) do >COM1 echo E0 NOTE %XN% root %%~zf
if not exist %XR% >COM1 echo E0 NOTE %XN% root none
if exist "%TEMP%\RDCUINST.LOG" copy /y "%TEMP%\RDCUINST.LOG" %XW%\T%XN:~1%.LOG >NUL
if exist "%TEMP%\RDCUINST.LOG" >COM1 echo E0 NOTE %XN% temp there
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
