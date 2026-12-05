@echo off
rem kbd.bat - the USB keyboard alone (design record 0226): the keyboard is
rem plugged, the controller driver binds it and Windows' own HID drivers start
rem it (the host answers the wizards), then the host sends one key to the
rem display's console, to which only the USB keyboard is bound. KBDCHK.BAT
rem passes only if CHOICE received that key. Nothing is typed by hand.
echo RD JOB kbd>COM1
if not exist C:\RDC\NUL md C:\RDC
echo RD WANT plug kbd>COM1
echo RD WATCH on>COM1
D:\RDSLEEP.EXE 600
echo RD WATCH off>COM1
call D:\RDSNAP.BAT D k1
start /w D:\KBDCHK.BAT
echo RD DONE kbd>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 2
