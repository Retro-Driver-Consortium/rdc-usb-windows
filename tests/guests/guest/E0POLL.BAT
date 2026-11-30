@echo off
rem E0POLL.BAT - the poller on Windows 98 SE and ME. E0SETUP.BAT copies it
rem to C:\E0 and starts it minimised at every Windows start. It says BOOT
rem on COM1, then runs E0LEG.BAT from the first drive whose root holds it,
rem with that drive's letter. The host reads COM1; nothing here decides.
rem Adapted from xHCI98's scripts/vm-matrix/leg/XHPOLL.BAT.
echo E0 BOOT 9x>COM1
set XC=
:look
for %%d in (D E F G H I J K L M) do if exist %%d:\E0LEG.BAT set XC=%%d
if not "%XC%"=="" goto run
choice /c:x /t:x,3 /n >NUL
goto look
:run
%XC%:\E0LEG.BAT %XC%
