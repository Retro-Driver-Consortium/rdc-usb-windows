@echo off
rem XSWR.CMD drive - the x98sim leg g269wr's writer: the medium's 1 MiB RAND.BIN written
rem to the drive every 5 s for 6 minutes, each outcome said on COM1. Reads
rem are held on the drive meanwhile; writes are not.
setlocal
set /a XN=0
:loop
copy /y %~d0\E0DATA\RAND.BIN %1:\XWRITE.BIN >NUL 2>&1
if errorlevel 1 (
    >COM1 echo E0 NOTE g269wr write fail %XN%
) else (
    >COM1 echo E0 NOTE g269wr write ok %XN%
)
set /a XN+=1
ping -n 6 127.0.0.1 >NUL 2>&1
if %XN% LSS 72 goto loop
