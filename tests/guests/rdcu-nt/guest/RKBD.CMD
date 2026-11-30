@echo off
rem RKBD.CMD token - typed into Start, Run by the host through the USB
rem keyboard alone: says the token on COM1 and leaves C:\RDCU\KBD.ON.
>COM1 echo R KBD %1
echo %1>C:\RDCU\KBD.ON
