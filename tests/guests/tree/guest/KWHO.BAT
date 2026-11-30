@echo off
rem Use TYPE to send a fresh trace on both Windows families.
if exist C:\E0\KWHO.TXT del C:\E0\KWHO.TXT
if exist C:\E0\KWHO.TXT goto done
start /w cscript //nologo %XC%:\KWHO.VBS %1 %2
if exist C:\E0\KWHO.TXT type C:\E0\KWHO.TXT>COM1
:done
