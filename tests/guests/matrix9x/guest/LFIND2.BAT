@echo off
rem LFIND2.BAT nn - sets XLI to nn when the leg is armed (C:\E0\LAnn.ON)
rem and not yet begun (C:\E0\LDnn.ON), the leg phase 5 runs.
if not "%XLI%"=="" goto end
if not exist C:\E0\LA%1.ON goto end
if exist C:\E0\LD%1.ON goto end
set XLI=%1
:end
