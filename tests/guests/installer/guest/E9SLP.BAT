@echo off
rem Standby on the already mounted high-speed stick; the keyboard stays
rem on the same UHCI companion for the token after wake.
if "%XS%"=="" goto end
if not exist %XS%:\TESTDATA.BIN goto end
echo E0 WANT wake s3>COM1
call %XC%:\E0NAP.BAT x
%XC%:\PSLEEP.EXE s3 %XS%:\TESTDATA.BIN>C:\E0\S3.TXT
call %XC%:\E0EXIT.BAT suspend-s3
call %XC%:\E0SEND.BAT psleep-s3 C:\E0\S3.TXT
call %XC%:\E0NAP.BAT xxx
call %XC%:\E9ST.BAT wake
call %XC%:\E0WKBD.BAT kbd-s3
call %XC%:\E0STICK.BAT stick-s3 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND2.BIN %XS%
:end
