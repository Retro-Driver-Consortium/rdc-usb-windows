@echo off
rem LFIND1.BAT nn - sets XLI to nn when nothing is chosen yet, the medium
rem has the leg's batch file and the leg is not done (LARM.BAT).
if not "%XLI%"=="" goto end
if not exist %XC%:\E0DATA\L%1.BAT goto end
if exist C:\E0\LD%1.ON goto end
set XLI=%1
:end
