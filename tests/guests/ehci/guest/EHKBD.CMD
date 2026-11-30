@echo off
rem EHKBD.CMD token - typed into Start, Run through the USB keyboard alone
rem by the host of an rdcuehci reading (tests/guests/ehci/README.md). The
rem token on COM1 and the flag file are what EHLEG.CMD's read start waits
rem for; the token arriving is the reading of the keyboard.
set "XL=C:\EHCI"
if not exist "%XL%" mkdir "%XL%"
>COM1 echo EH KBD %1
>%XL%\KBD.ON echo %1
