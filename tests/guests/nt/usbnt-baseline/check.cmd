@echo off
rem Run in the guest from the check floppy: check N writes A:\CN.TXT.
rem The driver's state (usbinst /status), the drive letters D: to M:, and
rem on the stick (the drive that holds KNOWN.BIN): its root listed,
rem KNOWN.BIN copied to C: and compared with A:\KNOWN.BIN, the floppy's
rem reference copy; with W as the second argument A:\WRITE.BIN written to
rem the stick; WRITE.BIN, where the stick holds it, compared with A:'s.
rem BIG.BIN (8 MB) is copied to the stick as BIGCOPY.BIN with W, for the
rem host to compare once the guest has stopped.
set R=A:\C%1.TXT
echo CHECK %1 > %R%
usbinst /status >> %R%
set S=
for %%d in (D E F G H I J K L M) do if exist %%d:\KNOWN.BIN set S=%%d:
for %%d in (D E F G H I J K L M) do if exist %%d:\NUL echo LETTER %%d >> %R%
echo STICK %S% >> %R%
if "%S%"=="" goto end
dir %S%\ >> %R%
copy %S%\KNOWN.BIN C:\KNOWN.BIN >> %R%
fc /b C:\KNOWN.BIN A:\KNOWN.BIN >> %R%
if not "%2"=="W" goto nowrite
copy A:\WRITE.BIN %S%\WRITE.BIN >> %R%
copy %S%\BIG.BIN %S%\BIGCOPY.BIN >> %R%
:nowrite
if exist %S%\WRITE.BIN fc /b %S%\WRITE.BIN A:\WRITE.BIN >> %R%
:end
echo CHECKDONE >> %R%
