@echo off
rem Medium, scratch, serial, and XS from the preceding stick check.
set NXEJ=
if "%XS%"=="" goto end
if not exist %XS%:\TESTDATA.BIN goto end
echo E0 WANT tree eject box>COM1
if exist %2\EJECT.TXT del %2\EJECT.TXT
%1\E0CM.EXE nusbmx-tree-eject-serial %1\PKG\TOOLS\RDCUTREE\RDCUTR32.EXE %2\EJECT.TXT %3 >COM1
call %1\E0EXIT.BAT eject save
call %1\E0SEND.BAT eject %2\EJECT.TXT
if not "%XRC%"=="0" goto end
rem The Tree's 79-column wrap can split the sentence but cannot split both phrases.
find "You can now unplug" %2\EJECT.TXT >NUL
if not errorlevel 1 goto confirm
find "unplug the device." %2\EJECT.TXT >NUL
if errorlevel 1 goto end
:confirm
set XN=
:wait
if not exist %XS%:\TESTDATA.BIN goto gone
if "%XN%"=="xxxxxx" goto present
choice /c:x /t:x,10 /n >NUL
set XN=%XN%x
goto wait
:present
echo E0 CHECK eject-gone FAIL>COM1
goto end
:gone
echo E0 CHECK eject-gone PASS>COM1
set NXEJ=ok
:end
set XN=
