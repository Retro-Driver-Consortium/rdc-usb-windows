@echo off
rem TLEG.CMD - the guest side of a Thunderbolt and USB4 reading of the
rem installer on Windows 2000 to 10 (tests/guests/installer/README.md,
rem inst_run.py --tb; design record 0002, section 9.4). Copied onto the
rem medium as RLEG.CMD and run there by tests/guests/rdcu-nt's poller at
rem every logon, %1 the medium's drive letter. One phase per Windows
rem start, chosen by the marker files in C:\RDCU. The guest only reports:
rem what it ran and what it saw goes to COM1; tb_eval.py judges it.
rem
rem Where the medium holds TBPKG.TXT the reading is the package check
rem (phase 1 alone): RDCUSCR.EXE /list /thunderbolt from the medium's
rem package; then three copies of the package in C:\TBV, one without
rem XHCIPFW's file, one without tools\rdcumark, one without the family's
rem cm\ folder, each run with /yes /thunderbolt, which is to stop before
rem any change; what is there after; END.
rem
rem Otherwise the reading is the install (TB.TXT):
rem   phase 1  the system before; with TBNET.TXT, /list /thunderbolt
rem            without and with /tbnet; RDCUSCR.EXE /yes /thunderbolt
rem            (and /tbnet) from the medium's package; the state; off
rem   phase 2  the state after a cold start; the same install again (the
rem            update) and the state; the uninstall and the state; a
rem            restart
rem   phase 3  what the uninstall left, after the restart; END
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\RDCU"
set "XT=%XC%:\RDCUDEV.EXE"
set "XI=cscript //nologo %XC%:\RINFO.VBS"
set "XN=RDCUSCR.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XN=RDCUSC64.EXE"
set "XP=%XC%:\PKG\tools\rdcuinst\%XN%"
set "XF=nt-x86"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XF=nt-x64"
set "XNT=6"
ver | find " 5." >NUL
if not errorlevel 1 set "XNT=5"
set "XSL=%SystemRoot%\inf\setupapi.dev.log"
if "%XNT%"=="5" set "XSL=%SystemRoot%\setupapi.log"
set "XS=/thunderbolt"
if exist %XC%:\TBNET.TXT set "XS=/thunderbolt /tbnet"
set XW=61
ver | find "Version 10." >NUL 2>&1
if not errorlevel 1 set XW=241
if exist %XL%\P5.ON goto again
if exist %XL%\P3.ON goto ph3
if exist %XL%\P2.ON goto ph2
if exist %XC%:\TBPKG.TXT goto pkg

rem ---------------------------------------------------------------- phase 1
echo x>%XL%\P2.ON
echo R PHASE 1 tb-install>COM1
call :ver
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-before %XL%\TREE.TXT
call :tb before
call :list whole /thunderbolt
if not exist %XC%:\TBNET.TXT goto ph1a
call :list e2-plain /thunderbolt
call :list e2-tbnet /thunderbolt /tbnet
:ph1a
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
call :inst install /notray %XS%
ping -n 61 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-install %XL%\SETUPAPI.TXT
call :tb install
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-install %XL%\TREE.TXT
goto off

rem ---------------------------------------------------------------- phase 2
:ph2
echo x>%XL%\P3.ON
echo R PHASE 2 tb-update-uninstall>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :tb boot
call :selftest
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-boot %XL%\TREE.TXT
call :inst update /notray %XS%
ping -n 61 127.0.0.1 >NUL 2>&1
call :tb update
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-update %XL%\TREE.TXT
set "XSZ=0"
for /f %%s in ('%XI% size "%XSL%"') do set "XSZ=%%s"
if "%XSZ%"=="-1" set "XSZ=0"
call :inst uninstall /uninstall
echo R WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL 2>&1
%XI% tail "%XSL%" %XSZ% >%XL%\SETUPAPI.TXT 2>&1
call :send setupapi-uninstall %XL%\SETUPAPI.TXT
call :tb uninstalled
echo R RESTART>COM1
goto restart

rem ---------------------------------------------------------------- phase 3
:ph3
echo x>%XL%\P5.ON
echo R PHASE 3 tb-afterrestart>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
call :tb afterrestart
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-afterrestart %XL%\TREE.TXT
echo R END>COM1
goto off

rem ---------------------------------------------------------------- pkg
rem The package check: the whole package by /list, then three copies each
rem missing a part, each run as an install that is to stop before any
rem change (exit 1), the file it names in its line.
:pkg
echo x>%XL%\P5.ON
echo R PHASE 1 tb-pkg>COM1
call :ver
echo R WANT quiet>COM1
ping -n %XW% 127.0.0.1 >NUL 2>&1
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-before %XL%\TREE.TXT
call :list whole /thunderbolt
rem nt-x64\ has no XHCIPFW file (inst_part_tb_file): no copy without it.
if "%XF%"=="nt-x64" goto pkg2
call :copy nopfw
if exist C:\TBV\nopfw\%XF%\cm\RDCUPFW.SYS del /f /q C:\TBV\nopfw\%XF%\cm\RDCUPFW.SYS
:pkg2
call :copy nomark
if exist C:\TBV\nomark\tools\rdcumark rd /s /q C:\TBV\nomark\tools\rdcumark
call :copy nocm
if exist C:\TBV\nocm\%XF%\cm rd /s /q C:\TBV\nocm\%XF%\cm
if not "%XF%"=="nt-x64" call :pkgrun nopfw
call :pkgrun nomark
call :pkgrun nocm
call :tb after
"%XT%" tree >%XL%\TREE.TXT 2>&1
call :send tree-after %XL%\TREE.TXT
dir /s /b C:\TBV\nopfw\%XF%\cm C:\TBV\nomark\tools C:\TBV\nocm\%XF% >%XL%\TBV.TXT 2>&1
call :send tbv %XL%\TBV.TXT
echo R END>COM1
goto off

rem :copy name - the medium's package copied to C:\TBV\name.
:copy
if exist C:\TBV\%1 rd /s /q C:\TBV\%1
xcopy %XC%:\PKG C:\TBV\%1\ /e /i /q /y >%XL%\XC.TXT 2>&1
>COM1 echo R EXIT copy-%1 %ERRORLEVEL%
goto :eof

rem :pkgrun name - the copy's own program with /yes /thunderbolt.
:pkgrun
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
>COM1 echo R RUN pkg-%1 /yes /thunderbolt
"C:\TBV\%1\tools\rdcuinst\%XN%" /yes /nopause /notray /thunderbolt /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT pkg-%1 %ERRORLEVEL%
call :send out-pkg-%1 %XL%\RUN.TXT
call :send log-pkg-%1 %XL%\RUN.LOG
goto :eof

rem ---------------------------------------------------------------- parts
:ver
ver>%XL%\VER.TXT
echo arch %PROCESSOR_ARCHITECTURE%>>%XL%\VER.TXT
call :send ver %XL%\VER.TXT
goto :eof

rem :inst name switches - the script installer (RDCUSCR.EXE, RDCUSC64.EXE
rem on x64; the programs every package carries) /yes /nopause with the
rem switches;
rem its exit code, what it printed and its log.
:inst
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
>COM1 echo R RUN %1 %2 %3 %4
"%XP%" /yes /nopause %2 %3 %4 %5 /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT %1 %ERRORLEVEL%
call :send out-%1 %XL%\RUN.TXT
call :send log-%1 %XL%\RUN.LOG
goto :eof

rem :list name switches - the script installer /list.
:list
if exist %XL%\RUN.TXT del %XL%\RUN.TXT
if exist %XL%\RUN.LOG del %XL%\RUN.LOG
"%XP%" /list /nopause %2 %3 /log %XL%\RUN.LOG >%XL%\RUN.TXT 2>&1 <NUL
>COM1 echo R EXIT list-%1 %ERRORLEVEL%
call :send out-list-%1 %XL%\RUN.TXT
call :send log-list-%1 %XL%\RUN.LOG
goto :eof

rem :tb name - the Thunderbolt parts as one log, a section each: the
rem services (the connection manager, which is also the bridges' filter,
rem XHCIPFW in either role, the mark service, the network miniport), the
rem emulator's bridges, the staged INFs, the driver files, the driver
rem store's network package (6.0 and later) and the install folder.
:tb
if exist %XL%\TB.TXT del %XL%\TB.TXT
for %%s in (rdcucm rdcupfw rdcupff rdcumark rdcunet) do call :svc %%s
echo --- bridge>>%XL%\TB.TXT
"%XT%" show "PCI\VEN_1B36&DEV_0001" >>%XL%\TB.TXT 2>&1
"%XT%" show "PCI\VEN_1B36&DEV_000C" >>%XL%\TB.TXT 2>&1
echo --- oem>>%XL%\TB.TXT
dir /b %SystemRoot%\inf\oem*.inf >>%XL%\TB.TXT 2>&1
echo --- drivers>>%XL%\TB.TXT
dir /b %SystemRoot%\system32\drivers\rdcu*.* >>%XL%\TB.TXT 2>&1
if "%XNT%"=="5" goto tb2
echo --- store rdcunet>>%XL%\TB.TXT
dir /s /b %SystemRoot%\System32\DriverStore\FileRepository\rdcunet* >>%XL%\TB.TXT 2>&1
:tb2
echo --- install folder>>%XL%\TB.TXT
dir /s /b C:\RDCUSB >>%XL%\TB.TXT 2>&1
echo --- local copy>>%XL%\TB.TXT
dir /s /b %SystemRoot%\RDCUSB>>%XL%\TB.TXT 2>&1
echo --- mk>>%XL%\TB.TXT
rem The redirect leads its echo: trailing, a one-digit exit code (0 or 1)
rem would be read as the handle to redirect (0> and 1>), and be lost.
rem Both keys are read whole: a query of one value answers "not found" for
rem a key left behind without that value, which at the uninstall would read
rem as the key gone (E5).
if not exist %SystemRoot%\system32\reg.exe goto mknoreg
reg query "HKLM\SYSTEM\CurrentControlSet\Services\rdcumark\Marks" /s >>%XL%\TB.TXT 2>&1
>>%XL%\TB.TXT echo marks-exit %ERRORLEVEL%
reg query "HKLM\SYSTEM\CurrentControlSet\Services\rdcumark\Parameters" >>%XL%\TB.TXT 2>&1
>>%XL%\TB.TXT echo params-exit %ERRORLEVEL%
goto mklog
:mknoreg
echo reg-not-there>>%XL%\TB.TXT
:mklog
echo --- marklog>>%XL%\TB.TXT
set "XMKSZ=-1"
for /f %%s in ('%XI% size "%SystemRoot%\System32\LogFiles\RdcUsb\RDCUMARK.LOG"') do set "XMKSZ=%%s"
echo mark-log-size %XMKSZ%>>%XL%\TB.TXT
call :send tb-%1 %XL%\TB.TXT
goto :eof

rem :selftest - the installed mark service's own -selftest, which touches
rem no device, service or registry; its exit code and what it printed.
:selftest
if exist %XL%\SELF.TXT del %XL%\SELF.TXT
set "XMK=%SystemRoot%\system32\RDCUMARK.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XMK=%SystemRoot%\system32\RDCUMK64.EXE"
rem The redirect leads its echo, as at --- mk: the exit code may be one digit.
echo R RUN selftest>COM1
"%XMK%" -selftest >%XL%\SELF.TXT 2>&1
>COM1 echo R EXIT selftest %ERRORLEVEL%
call :send out-selftest %XL%\SELF.TXT
goto :eof

:svc
echo --- svc %1>>%XL%\TB.TXT
"%XT%" svc %1 >>%XL%\TB.TXT 2>&1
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
