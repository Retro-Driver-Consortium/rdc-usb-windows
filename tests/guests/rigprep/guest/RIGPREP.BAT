@echo off
rem RIGPREP.BAT - once per rig-ready base, on Windows 98 SE and ME (prepbase.py
rem types it into Start, Run): AutoRun off for every drive. Windows 9x has no
rem supported way to keep its Add New Hardware wizard away, so a leg that meets
rem it answers it (rigcore catalogue). %1 is the medium's drive letter.
if "%1"=="" goto fail
if not exist %1:\RIG9X.REG goto fail
regedit /s %1:\RIG9X.REG
if errorlevel 1 goto fail
echo E0 SETUP RIGPREP OK 9x %1>COM1
goto end
:fail
echo E0 SETUP RIGPREP FAIL 9x>COM1
:end
