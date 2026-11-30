@echo off
rem TV9.BAT name file - the devices read after a step on 98 SE and ME: the
rem keyboard, the mouse behind the hub, the device tree, and with a file
rem name the stick written and compared.
set XV=%1
set XF=%2
call %XC%:\E0WKBD.BAT kbd-%XV%
echo E0 WANT move mouse-%XV%>COM1
call %XC%:\E0NAP.BAT xxxxx
call %XC%:\M9SNAP.BAT %XV%
if not "%XF%"=="" call %XC%:\E0STICK.BAT stick-%XV% xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx %XF%
set XV=
set XF=
