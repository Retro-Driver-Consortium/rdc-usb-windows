@echo off
rem Use the live tree and the class key of the controller in that tree.
set XBW=
:xsample
%1:\E0CM.EXE tree>C:\E0\XTREE.TXT
if exist C:\E0\XBIND.TXT del C:\E0\XBIND.TXT
start /w cscript //nologo %1:\XBIND.VBS C:\E0\XTREE.TXT C:\E0\XBIND.TXT
find "RDC xHCI binding verified" C:\E0\XBIND.TXT >NUL
if not errorlevel 1 goto xreport
if "%XBW%"=="xxx" goto xreport
call %1:\E0NAP.BAT x
set XBW=%XBW%x
goto xsample
:xreport
call %1:\E0SEND.BAT xhci-tree C:\E0\XTREE.TXT
call %1:\E0SEND.BAT xhci-binding C:\E0\XBIND.TXT
set XBW=
