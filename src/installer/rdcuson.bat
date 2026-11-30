@echo off
rem silent-on.bat - turns the xhci98 silent install on: merges SILENT.REG,
rem checks that the list reads back as its six values, and only then sets
rem XhciSilentInstall to 1 machine-wide through silent.vbs,
rem which is beside it in the download's tools\silent directory (roadmap-hcd
rem task 38.2, design record 13 section 6.11.8), in
rem HKLM\System\CurrentControlSet\Services\RdcUsb, which every controller
rem reads first; the controllers' own values are left alone (roadmap-usb4
rem task 42-A.17).
rem
rem Windows 98 SE and ME only: double-click it, or run it at a prompt in
rem this directory, then restart Windows. With no wizard, 98 SE may ask
rem for its CD for a missing driver file.
rem
rem One file for COMMAND.COM and cmd.exe. COMMAND.COM never runs the lines
rem after the nt label: the goto run before them jumps over them. Every line
rem from the run label on is COMMAND.COM syntax. ASCII, CRLF line endings.
if "%OS%"=="Windows_NT" goto nt
goto run
:nt
echo rdcuson.bat: Windows 98 SE and ME only; nothing was changed.
goto end
:run
echo rdcuson.bat: the silent install on, RdcUsbSilentInstall 1, with the
echo list of RDCUSIL.REG.
if not exist rdcusil.vbs goto nofile
if not exist rdcusil.reg goto nofile
echo Now:
cscript //nologo rdcusil.vbs show
if errorlevel 1 goto nochange
echo Merging RDCUSIL.REG:
regedit /s rdcusil.reg
echo Checking the list, then setting the switch to 1:
cscript //nologo rdcusil.vbs 1
if errorlevel 5 goto unverified
if errorlevel 4 goto nolist
if errorlevel 1 goto notset
goto end
:unverified
echo The machine-wide switch may have changed and could not be read
echo back; the lines above say so. Run rdcusoff.bat to set it back to
echo 0, or check RdcUsbSilentInstall in regedit. Restart only once it reads
echo right.
goto end
:nolist
echo The list did not read back as RDCUSIL.REG's six values; the lines
echo above say what was found. The switch was not changed on any
echo controller. The list may be merged in part. A controller whose switch
echo was already on (the lines under Now say so) stays on over that list:
echo run rdcusoff.bat if the silent install must stop.
goto end
:notset
echo The switch was not set.
goto end
:nochange
echo Nothing was changed: no RDC USB controller was found, or this is not
echo Windows 98 SE or ME. The list was not merged and the switch not set.
goto end
:nofile
echo rdcusil.vbs or rdcusil.reg was not found in this directory. Run
echo rdcuson.bat from the download's TOOLS\SILENT directory, beside them:
echo double-click it there, or change to that directory at the prompt first.
:end
echo.
pause
