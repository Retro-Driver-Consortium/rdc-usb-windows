@echo off
rem E0KBD.CMD token - typed into Start, Run by the host through the USB
rem keyboard alone: says the token on COM1 and leaves C:\E0\KBD.ON, so the
rem leg knows the line arrived.
echo E0 KBD %1>COM1
echo %1>C:\E0\KBD.ON
