@echo off
rem E0STICK.BAT check xxx name - a drive with TESTDATA.BIN looked for every
rem 10 s, once for each x; then 30 s for Windows to finish with the volume;
rem RAND.BIN copied to it under the name and compared byte for byte (FC's
rem "no differences", as COMMAND.COM gives no exit code for COPY); then
rem TESTDATA.BIN compared with the medium's copy. An optional fourth
rem argument is the drive letter already read by the readiness gate.
rem Follows xHCI98's
rem scripts/vm-matrix/leg/LEG9X.BAT.
set XS=%4
set XN=
if not "%4"=="" goto gated
:look
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set XS=%%d
if not "%XS%"=="" goto got
if "%XN%"=="%2" goto none
choice /c:x /t:x,10 /n >NUL
set XN=%XN%x
goto look
:none
echo E0 CHECK %1-write FAIL no drive with TESTDATA.BIN>COM1
echo E0 CHECK %1-read FAIL no drive>COM1
goto end
:got
echo E0 NOTE %1 drive %XS%: after %XN% tens of seconds>COM1
choice /c:x /t:x,30 /n >NUL
goto copy
:gated
if not exist %XS%:\TESTDATA.BIN goto none
:copy
if exist %XS%:\%3 del %XS%:\%3
copy %XC%:\E0DATA\RAND.BIN %XS%:\%3>NUL
fc /b %XC%:\E0DATA\RAND.BIN %XS%:\%3>C:\E0\FC.TXT
find "no differences" C:\E0\FC.TXT>NUL
if errorlevel 1 goto wfail
echo E0 CHECK %1-write PASS %XS%:\%3>COM1
goto read
:wfail
echo E0 CHECK %1-write FAIL %XS%:\%3>COM1
call %XC%:\E0SEND.BAT fc C:\E0\FC.TXT
:read
fc /b %XC%:\E0DATA\TESTDATA.BIN %XS%:\TESTDATA.BIN>C:\E0\FC2.TXT
find "no differences" C:\E0\FC2.TXT>NUL
if errorlevel 1 goto rfail
echo E0 CHECK %1-read PASS>COM1
goto end
:rfail
echo E0 CHECK %1-read FAIL>COM1
call %XC%:\E0SEND.BAT fc2 C:\E0\FC2.TXT
:end
set XN=
