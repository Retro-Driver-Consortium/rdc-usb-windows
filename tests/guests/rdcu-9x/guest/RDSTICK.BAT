@echo off
rem RDSTICK.BAT drive check name - the stick's drive looked for (the one
rem whose root holds TESTDATA.BIN), RAND.BIN copied to it under the name and
rem compared byte for byte with FC, then TESTDATA.BIN compared with the
rem medium's copy; the lines on COM1 (the checks of
rem tests/guests/guest/E0STICK.BAT, run once, without waiting).
set XS=
for %%d in (E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set XS=%%d
if not "%XS%"=="" goto got
echo RD CHECK %2 FAIL no drive with TESTDATA.BIN>COM1
goto end
:got
echo RD NOTE %2 stick at %XS%:>COM1
dir %XS%:\>C:\RDC\SDIR.TXT
call %1:\RDSEND.BAT %2-dir C:\RDC\SDIR.TXT
if exist %XS%:\%3 del %XS%:\%3
copy %1:\RDDATA\RAND.BIN %XS%:\%3>NUL
fc /b %1:\RDDATA\RAND.BIN %XS%:\%3>C:\RDC\FC.TXT
find "no differences" C:\RDC\FC.TXT>NUL
if errorlevel 1 goto wfail
echo RD CHECK %2-write PASS %XS%:\%3>COM1
goto read
:wfail
echo RD CHECK %2-write FAIL %XS%:\%3>COM1
call %1:\RDSEND.BAT %2-fc C:\RDC\FC.TXT
:read
fc /b %1:\RDDATA\TESTDATA.BIN %XS%:\TESTDATA.BIN>C:\RDC\FC2.TXT
find "no differences" C:\RDC\FC2.TXT>NUL
if errorlevel 1 goto rfail
echo RD CHECK %2-read PASS>COM1
goto end
:rfail
echo RD CHECK %2-read FAIL>COM1
call %1:\RDSEND.BAT %2-fc2 C:\RDC\FC2.TXT
:end
set XS=
cls
