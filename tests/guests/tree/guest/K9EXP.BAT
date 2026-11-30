@echo off
rem XK exported by regedit /e. XN names the fresh 8.3 file on the OUT disk.
call %XC%:\KWHO.BAT export-%XN%
if "%XO%"=="" goto done
if exist C:\E0\EXP.REG del C:\E0\EXP.REG
if exist C:\E0\EXP.REG goto done
start /w regedit /e C:\E0\EXP.REG "%XK%"
call %XC%:\KWHO.BAT %XN% %XO%
:done
