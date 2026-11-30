@echo off
rem E0EXIT.BAT step - the exit code the last program left, said on COM1 as
rem "E0 EXIT step code" (COMMAND.COM has no %ERRORLEVEL%).
rem With a second argument of save, also keep the code in XRC.
rem Taken from xHCI98's scripts/vm-matrix/leg/XHEXIT.BAT.
if errorlevel 6 goto e6
if errorlevel 5 goto e5
if errorlevel 4 goto e4
if errorlevel 3 goto e3
if errorlevel 2 goto e2
if errorlevel 1 goto e1
if "%2"=="save" set XRC=0
echo E0 EXIT %1 0 >COM1
goto end
:e1
if "%2"=="save" set XRC=1
echo E0 EXIT %1 1 >COM1
goto end
:e2
if "%2"=="save" set XRC=2
echo E0 EXIT %1 2 >COM1
goto end
:e3
if "%2"=="save" set XRC=3
echo E0 EXIT %1 3 >COM1
goto end
:e4
if "%2"=="save" set XRC=4
echo E0 EXIT %1 4 >COM1
goto end
:e5
if "%2"=="save" set XRC=5
echo E0 EXIT %1 5 >COM1
goto end
:e6
if "%2"=="save" set XRC=6-or-more
echo E0 EXIT %1 6-or-more >COM1
:end
