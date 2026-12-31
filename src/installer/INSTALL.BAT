@echo off
rem INSTALL.BAT - install, update or uninstall this package's drivers.
rem To install or update, double-click SETUP.EXE
rem beside this file: it opens the installer's window with no console
rem behind it (to uninstall: Add/Remove Programs, or SETUP /uninstall).
rem INSTALL.BAT is for the command line and scripts
rem (INSTALL /console ...); run with no arguments it opens the same window,
rem and waits for it. With no /console it opens the installer's
rem window, tools\rdcuinst\RDCUWIZ.EXE (32-bit Windows) or RDCUWZ64.EXE
rem (64-bit Windows); with /console as its first word it runs the console
rem tool, RDCUINST.EXE or RDCUIN64.EXE, on this package's folder for this
rem Windows (98-me, nt-x86 or nt-x64), and passes every other argument on:
rem
rem   INSTALL            the installer's window: install or update
rem   INSTALL /uninstall the window's uninstall (as Add/Remove Programs)
rem @SCOPE:console:full@
rem   INSTALL /console   the console tool, for scripts and the F6 floppy:
rem @SCOPE:console:98-up@
rem   INSTALL /console   the console tool, for scripts:
rem @SCOPE:console:end@
rem   INSTALL /console /list       show what would be done; change nothing
rem   INSTALL /console /uninstall  remove the drivers (the word REMOVE)
rem   INSTALL /console /yes /nopause /set RdcUsbInterruptMode=2   unattended
rem   INSTALL /console /devices    the connected Thunderbolt and USB4
rem                                devices; /eject removes one safely
rem
rem Driver choices: /basic /nobasic /class /noclass /mfr /nomfr.
rem /drv:NAME selects one function driver; /nodrv:NAME clears it.
rem Setup refuses /ext, /noext and the retired /wdmfree and /wdmnonfree switches.
rem /uas /nouas set the Function drivers UAS choice.
rem /allclass selects all eligible USBDRV driver offers.
rem /storage and /nostorage set the storage choice where offered.
rem Setup logs and ignores both switches when complete NUSB storage is kept.
rem /allclass takes precedence for the offers it covers.
rem Other choices apply in order, last applicable wins; /defaults keeps them.
rem @SCOPE:boot-systems:full@
rem Boot operations run on their own. Use /boot:convert or /boot:disk.
rem /boot:disk takes /bootsys:SYSTEM /bootmedia:floppy or :folder,
rem /bootdst:PATH and optionally /bootcd:I386-PATH. Unattended use
rem requires /yes. Use /list for the plan, or /boot:none for ordinary Setup.
rem NT Setup systems: nt31, nt35, nt351, nt4 (EHCI), or
rem nt31-xhci, nt35-xhci, nt351-xhci, nt4-xhci (xHCI).
rem @SCOPE:boot-systems:98-up@
rem USB boot will be available in release 2.
rem @SCOPE:boot-systems:end@
rem COMMAND.COM: use at most eight words, /console included; colon ids stay
rem in one word. A ninth word is refused with exit 1 to prevent truncation.
rem
rem No angle brackets in these remarks: COMMAND.COM takes them for a
rem redirection even here and prints "File not found".
rem tools\rdcuinst\readme.txt has the rest. ASCII, CRLF line endings: MS-DOS
rem 7.1's COMMAND.COM loses goto labels in a file with LF endings.
if "%OS%"=="Windows_NT" goto nt

rem Windows 98 SE and ME. COMMAND.COM has no %~dp0 and no %*: the tools are
rem found from the current directory, which is this file's own when it is
rem started from Explorer, and check their own location themselves.
if not exist TOOLS\RDCUINST\RDCUINST.EXE goto nodir
rem COMMAND.COM passes nine arguments at most (and splits Name=Value in two),
rem so a ninth argument may mean a tenth was lost: refuse rather than run
rem a shortened command.
if not "%9"=="" goto toomany
set XDIR=98-me
rem COMMAND.COM compares case for case (no if /i): these three spellings.
if "%1"=="/console" goto console98
if "%1"=="/Console" goto console98
if "%1"=="/CONSOLE" goto console98
if not exist TOOLS\RDCUINST\RDCUWIZ.EXE goto nodir
rem COMMAND.COM does not wait for a Windows program: its ERRORLEVEL would
rem be its own, 0, while the window is still open. START /W waits for the
rem window and passes its exit code on.
start /w TOOLS\RDCUINST\RDCUWIZ.EXE %1 %2 %3 %4 %5 %6 %7 %8 %9
set XDIR=
goto end

:console98
TOOLS\RDCUINST\RDCUINST.EXE /dir %XDIR% %2 %3 %4 %5 %6 %7 %8 %9
set XDIR=
goto end

:toomany
rem The console tool says it and exits with 1: COMMAND.COM sets an
rem errorlevel only from a program, and a script reads that one.
TOOLS\RDCUINST\RDCUINST.EXE /toomany
set XDIR=
goto end

:nodir
echo INSTALL.BAT must be run from the package's top directory, the one that
echo holds 98-me and tools. Change to that directory and run it again,
echo or double-click it in Explorer.
goto end

:nt
rem Windows NT 3.1 to 4.0: their CMD has no if /i, no path forms of arguments and no
rem exit /b, so this file takes them there with the syntax COMMAND.COM
rem knows, from the current directory, which is this file's own, and with that
rem branch's limits: /console in its three spellings, eight words at most.
rem Started from another directory it says so at :nodir.
rem VER names them "Version 3.x" or "Version 4.x"; later Windows names 5 or more.
ver | %SystemRoot%\system32\find "Version 3." >nul
if not errorlevel 1 goto oldnt
ver | %SystemRoot%\system32\find "Version 4." >nul
if not errorlevel 1 goto oldnt
setlocal
set "XEXE=RDCUINST.EXE"
set "XWIZ=RDCUWIZ.EXE"
set "XARCH=x86"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XEXE=RDCUIN64.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XWIZ=RDCUWZ64.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XARCH=x64"
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "XEXE=RDCUIN64.EXE"
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "XWIZ=RDCUWZ64.EXE"
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "XARCH=x64"
set "XDIR=nt-%XARCH%"
if /i "%~1"=="/console" goto consolent
if not exist "%~dp0tools\rdcuinst\%XWIZ%" (
    echo %~dp0tools\rdcuinst\%XWIZ% is missing. Unzip the whole package and
    echo run INSTALL.BAT from its top directory.
    exit /b 1
)
rem A batch file waits for the window to close, so its exit code is passed on.
"%~dp0tools\rdcuinst\%XWIZ%" %*
exit /b %ERRORLEVEL%

:consolent
if not exist "%~dp0tools\rdcuinst\%XEXE%" (
    echo %~dp0tools\rdcuinst\%XEXE% is missing. Unzip the whole package and
    echo run INSTALL.BAT from its top directory.
    exit /b 1
)
rem The console tool takes the word /console and goes on with the rest.
"%~dp0tools\rdcuinst\%XEXE%" /dir %XDIR% %*
exit /b %ERRORLEVEL%

:oldnt
if not exist TOOLS\RDCUINST\RDCUINST.EXE goto nodir
if not "%9"=="" goto toomany
if "%1"=="/console" goto consoleold
if "%1"=="/Console" goto consoleold
if "%1"=="/CONSOLE" goto consoleold
if not exist TOOLS\RDCUINST\RDCUWIZ.EXE goto nodir
rem A batch file waits for the window; the program's exit code is the
rem last one set, which goto keeps.
TOOLS\RDCUINST\RDCUWIZ.EXE %1 %2 %3 %4 %5 %6 %7 %8 %9
goto end

rem Nothing may run after this program, a goto included: cmd /c INSTALL.BAT
rem then ends with its exit code, not 0.
:consoleold
TOOLS\RDCUINST\RDCUINST.EXE /dir nt-x86 %2 %3 %4 %5 %6 %7 %8 %9

:end
