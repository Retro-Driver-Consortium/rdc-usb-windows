@echo off
rem E0WKBD.BAT check - asks the host to type a line with the USB keyboard
rem and waits up to 660 s (the host first waits out any Add New
rem Hardware wizard) for E0KBD.BAT's C:\E0\KBD.ON.
if exist C:\E0\KBD.ON del C:\E0\KBD.ON
echo E0 WANT type %1 %XC%>COM1
set XN=
:loop
if exist C:\E0\KBD.ON goto ok
if "%XN%"=="xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx" goto no
choice /c:x /t:x,10 /n >NUL
set XN=%XN%x
goto loop
:ok
type C:\E0\KBD.ON>COM1
echo E0 CHECK %1 PASS seen>COM1
goto end
:no
echo E0 CHECK %1 FAIL no line typed in 660 s>COM1
:end
set XN=
