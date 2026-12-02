@echo off
rem XG2D9.BAT - the g2div leg on Windows 98 SE (README.md, "S98 on Windows
rem 98 SE"). The test package's UAS parent and IOS child are placed where
rem 0.1.2.0 Setup puts them, the model adds the StoreJet, the guest reads
rem and writes the drive, the model is armed (Invalid Stream Type on the
rem status stream with a ring pointer), two more reads and a write follow,
rem and the USB Tree's report carries the driver log ring back on COM1.
rem COMMAND.COM has no exit code for COPY: FC against the medium's copy is
rem the check, as E0STICK.BAT does.
copy %XC%:\UAS98\rdcuas.inf %windir%\INF\rdcuas.inf>NUL
copy %XC%:\UAS98\rdcuasio.inf %windir%\INF\rdcuasio.inf>NUL
copy %XC%:\UAS98\rdcuas.sys %windir%\SYSTEM32\DRIVERS\rdcuas.sys>NUL
copy %XC%:\UAS98\rdcuasio.pdr %windir%\SYSTEM\IOSUBSYS\RDCUASIO.PDR>NUL
fc /b %XC%:\UAS98\rdcuas.inf %windir%\INF\rdcuas.inf>C:\E0\XU3.TXT
find "no differences" C:\E0\XU3.TXT>NUL
if errorlevel 1 goto upfail
fc /b %XC%:\UAS98\rdcuasio.inf %windir%\INF\rdcuasio.inf>C:\E0\XU4.TXT
find "no differences" C:\E0\XU4.TXT>NUL
if errorlevel 1 goto upfail
fc /b %XC%:\UAS98\rdcuas.sys %windir%\SYSTEM32\DRIVERS\rdcuas.sys>C:\E0\XU1.TXT
find "no differences" C:\E0\XU1.TXT>NUL
if errorlevel 1 goto upfail
fc /b %XC%:\UAS98\rdcuasio.pdr %windir%\SYSTEM\IOSUBSYS\RDCUASIO.PDR>C:\E0\XU2.TXT
find "no differences" C:\E0\XU2.TXT>NUL
if errorlevel 1 goto upfail
echo E0 CHECK %XLN%-uas-files PASS>COM1
goto attach
:upfail
echo E0 CHECK %XLN%-uas-files FAIL>COM1
goto end
:attach
set XS=
echo E0 WANT xsim attach %XLN%>COM1
call %XC%:\E0STICK.BAT %XLN%-before xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx L%XLI%.BIN
if "%XS%"=="" goto report
echo E0 WANT xsim arm %XLN%>COM1
call %XC%:\E0NAP.BAT xx
set XRN=1
:xread
if exist C:\E0\XR.BIN del C:\E0\XR.BIN
copy %XS%:\XREAD%XRN%.BIN C:\E0\XR.BIN>NUL
fc /b %XC%:\E0DATA\XREAD%XRN%.BIN C:\E0\XR.BIN>C:\E0\XRF.TXT
find "no differences" C:\E0\XRF.TXT>NUL
if errorlevel 1 goto xrfail
echo E0 CHECK %XLN%-xread%XRN% PASS>COM1
goto xrnext
:xrfail
echo E0 CHECK %XLN%-xread%XRN% FAIL>COM1
call %XC%:\E0SEND.BAT %XLN%-xread%XRN% C:\E0\XRF.TXT
:xrnext
if "%XRN%"=="2" goto after
set XRN=2
call %XC%:\E0NAP.BAT xxxxxx
goto xread
:after
call %XC%:\E0STICK.BAT %XLN%-after xxxxxx L%XLI%.BIN %XS%
:report
if not exist %XC%:\UAS98\RDCUTR32.EXE goto end
if exist C:\E0\XSREP.TXT del C:\E0\XSREP.TXT
start /w %XC%:\UAS98\RDCUTR32.EXE /report C:\E0\XSREP.TXT
call %XC%:\E0SEND.BAT %XLN%-report C:\E0\XSREP.TXT
:end
set XRN=
