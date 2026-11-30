@echo off
setlocal
if "%~1"=="install" goto install
if "%~1"=="read" goto read
exit /b

:install
rem A delayed command can arrive after the host has retried.
mkdir "%TEMP%\PCIHP-INSTALL.LCK" 2>NUL || exit /b 1
echo PCIHP INSTALLING>COM1
pnputil -i -a "%~dp0PKG\rdcuxhci.inf" >C:\PCIHP-INST.TXT 2>&1
set "RC=%ERRORLEVEL%"
type C:\PCIHP-INST.TXT >COM1
>COM1 echo PCIHP PNPUTIL %RC%
rem 3010 requests a restart. The next boot is cold and the port is empty.
if not "%RC%"=="0" if not "%RC%"=="3010" exit /b 1
echo PCIHP INSTALLED>COM1
shutdown /s /t 0
exit /b

:read
mkdir "%TEMP%\PCIHP-READ.LCK" 2>NUL || exit /b 1
rem Check the final name once Windows has applied any pending file rename.
fc /b "%~dp0PKG\rdcuxhci.sys" "%SystemRoot%\System32\drivers\rdcuxhci.sys" >COM1 2>&1
if errorlevel 1 (
    echo PCIHP IMAGE MISMATCH>COM1
    exit /b 1
)
echo PCIHP IMAGE VERIFIED>COM1
"%~dp0PCIPROBE.EXE" >COM1
if not errorlevel 1 shutdown /s /t 0
