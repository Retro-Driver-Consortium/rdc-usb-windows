@echo off
rem WPOLL.CMD - the poller, started at every logon by WRUN.VBS: says BOOT
rem on COM1 and runs WLEG.CMD from the first drive whose root holds it.
rem After tests/guests/guest/E0POLL.CMD.
setlocal
mode COM1: BAUD=115200 PARITY=N DATA=8 STOP=1 >NUL 2>&1
echo R BOOT>COM1
:look
set "XC="
for %%d in (D E F G H I J K L M) do if exist %%d:\WLEG.CMD set "XC=%%d"
if not "%XC%"=="" goto run
ping -n 4 127.0.0.1 >NUL 2>&1
goto look
:run
call %XC%:\WLEG.CMD %XC%
