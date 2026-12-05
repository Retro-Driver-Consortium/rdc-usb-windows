@echo off
rem RIGPREP.CMD - once per rig-ready base, on Windows 2000 to 10 (prepbase.py
rem types it into Start, Run; Vista and later elevated): AutoRun off for every
rem drive and, on Vista and later unless the build keeps them, the policy that
rem keeps the Found New Hardware dialog away. It finds the medium by its own
rem drive (%~d0), so the letter the guest gave the medium does not matter. The
rem unsigned-driver policy of 2000 and XP is set by the host through System
rem Properties: a value written by a script is not honoured there. regedit /s is
rem used throughout because 2000 has no reg.exe.
rem %1 (optional): "keepnewhw" leaves the new-hardware dialogs on.
setlocal
set "RP=%~d0"
if not exist %RP%\RIGNT.REG goto fail
regedit /s %RP%\RIGNT.REG
if errorlevel 1 goto fail
ver | findstr /c:" 6." /c:" 10." >NUL
if errorlevel 1 goto done
if /i "%~1"=="keepnewhw" goto done
regedit /s %RP%\RIGNT6.REG
if errorlevel 1 goto fail
:done
echo E0 SETUP RIGPREP OK nt %RP%>COM1
goto end
:fail
echo E0 SETUP RIGPREP FAIL nt>COM1
:end
