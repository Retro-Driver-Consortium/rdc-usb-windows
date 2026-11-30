@echo off
rem YV9.BAT point [ps] - on 98 SE and ME, the two Run values (YVAL.VBS),
rem or with ps the Tree's processes (YPS.VBS), sent on COM1 and kept as
rem C:\E0\W\<point>.TXT (COMMAND.COM sends no program's output to COM1).
if exist C:\E0\V.TXT del C:\E0\V.TXT
if "%2"=="ps" start /w cscript //nologo %XC%:\YPS.VBS %1 C:\E0\V.TXT
if not "%2"=="ps" start /w cscript //nologo %XC%:\YVAL.VBS %1 C:\E0\V.TXT
if not exist C:\E0\V.TXT goto none
type C:\E0\V.TXT>COM1
if exist C:\E0\W\NUL copy C:\E0\V.TXT C:\E0\W\%1.TXT>NUL
del C:\E0\V.TXT
goto end
:none
echo E0 NOTE %1 no value file written>COM1
:end
