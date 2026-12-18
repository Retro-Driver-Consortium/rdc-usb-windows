@echo off
rem Standby on the already mounted high-speed stick; the keyboard stays
rem on the same UHCI companion for the token after wake.
if "%XS%"=="" goto end
if not exist %XS%:\TESTDATA.BIN goto end
set UASFILE=
if not exist %XC%:\UAS9.ON goto sleep
call %XC%:\E0NAP.BAT xxxxxxxxxxxx
for %%d in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do if not %%d==%XC% if exist %%d:\UAS9.BIN set UASFILE=%%d:\UAS9.BIN
if "%UASFILE%"=="" goto nouas
%windir%\command\fc.exe /b %XC%:\UAS9.BIN %UASFILE%>C:\E0\UAS9.TXT
if errorlevel 1 goto nouas
echo E0 CHECK uas-before-s3 PASS %UASFILE%>COM1
:sleep
echo E0 WANT wake s3>COM1
call %XC%:\E0NAP.BAT x
if "%UASFILE%"=="" goto sleepbot
%XC%:\PSLEEP.EXE s3 %UASFILE%>C:\E0\S3.TXT
goto sleepdone
:sleepbot
%XC%:\PSLEEP.EXE s3 %XS%:\TESTDATA.BIN>C:\E0\S3.TXT
:sleepdone
call %XC%:\E0EXIT.BAT suspend-s3
call %XC%:\E0SEND.BAT psleep-s3 C:\E0\S3.TXT
call %XC%:\E0NAP.BAT xxx
if "%UASFILE%"=="" goto bot
%windir%\command\fc.exe /b %XC%:\UAS9.BIN %UASFILE%>C:\E0\UAS9.TXT
if errorlevel 1 goto uaslost
echo E0 CHECK uas-after-s3 PASS %UASFILE%>COM1
goto bot
:uaslost
echo E0 CHECK uas-after-s3 FAIL %UASFILE%>COM1
:bot
call %XC%:\E9ST.BAT wake
call %XC%:\E0WKBD.BAT kbd-s3
call %XC%:\E0STICK.BAT stick-s3 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx RAND2.BIN %XS%
goto end
:nouas
echo E0 CHECK uas-before-s3 FAIL no comparable UAS fixture>COM1
:end
