@echo off
rem E0NAP.BAT xxx - waits 10 s for each x given (COMMAND.COM has no
rem arithmetic).
set XN=
:loop
if "%XN%"=="%1" goto end
choice /c:x /t:x,10 /n >NUL
set XN=%XN%x
goto loop
:end
set XN=
