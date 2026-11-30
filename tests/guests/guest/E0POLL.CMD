@echo off
rem E0POLL.CMD - the poller on Windows 2000 to 7. E0SETUP.CMD copies it to
rem C:\E0 and starts it at every logon. It says BOOT on COM1 (on Vista and
rem 7 then whether it runs elevated), then runs
rem E0LEG.CMD from the first drive whose root holds it, with that drive's
rem letter. The host reads COM1; nothing here decides.
rem Adapted from xHCI98's scripts/vm-matrix/leg/XHPOLL.CMD.
setlocal
mode COM1: BAUD=115200 PARITY=N DATA=8 STOP=1 >NUL 2>&1
echo E0 BOOT nt>COM1
rem Vista and 7: whether the poller runs elevated (the High Mandatory
rem Level, S-1-16-12288, among its token's groups), as E0SETUP.CMD's
rem logon task starts it: every program the legs start inherits it, so
rem an administrator's program asks for no consent.
ver | find " 6." >NUL
if errorlevel 1 goto look
whoami /groups | find "S-1-16-12288" >NUL
if errorlevel 1 goto lowil
echo E0 NOTE elevation high>COM1
goto look
:lowil
echo E0 NOTE elevation not-high>COM1
:look
set "XC="
for %%d in (D E F G H I J K L M) do if exist %%d:\E0LEG.CMD set "XC=%%d"
if not "%XC%"=="" goto run
ping -n 4 127.0.0.1 >NUL 2>&1
goto look
:run
call %XC%:\E0LEG.CMD %XC%
