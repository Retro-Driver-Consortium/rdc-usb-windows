@echo off
rem E0SETUP.BAT - once per guest, on Windows 98 SE and ME (run_e0.py types
rem it into Start, Run): E0HELP.EXE to C:\E0 and a Run value that starts it at every Windows start. %1 is the medium's drive letter.
rem Adapted from xHCI98's scripts/vm-matrix/leg/XHSETUP.BAT.
if "%1"=="" goto usage
if not exist C:\E0\NUL md C:\E0
copy %1:\E0HELP.EXE C:\E0\E0HELP.EXE >NUL
if errorlevel 1 goto fail
if not exist C:\E0\E0HELP.EXE goto fail
%1:\E0HASH.EXE C:\E0\E0HELP.EXE %1:\E0HELP.SHA >COM1
if errorlevel 1 goto fail
regedit /s %1:\E0SETUP.REG
echo E0 SETUP OK 9x>COM1
goto end
:fail
echo E0 SETUP FAIL 9x copy>COM1
goto end
:usage
echo usage: E0SETUP.BAT drive-letter
:end
cls
