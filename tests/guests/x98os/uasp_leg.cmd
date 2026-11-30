@echo off
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
if exist %XL%\XDONE.ON goto already
if exist %XL%\UASBOUND.ON goto read
if exist %XL%\X01.ON goto bind
if exist %XL%\P1S.ON goto install
certutil -addstore -f Root %XC%:\PKG\rdcutest.cer >%XL%\CERT.TXT 2>&1
set "XE1=%ERRORLEVEL%"
certutil -addstore -f TrustedPublisher %XC%:\PKG\rdcutest.cer >>%XL%\CERT.TXT 2>&1
>COM1 echo E0 EXIT signing-cert %XE1% %ERRORLEVEL%
call %XC%:\E0SEND.BAT signing-cert %XL%\CERT.TXT
bcdedit /set testsigning on >%XL%\BCD.TXT 2>&1
call %XC%:\E0EXIT.BAT signing-bcdedit
call %XC%:\E0SEND.BAT signing-bcdedit %XL%\BCD.TXT
echo x>%XL%\P1S.ON
goto off
:install
echo E0 PHASE 1 install>COM1
echo E0 WANT quiet>COM1
ping -n 91 127.0.0.1 >NUL
%XC%:\RDCUDEV.EXE update %XC%:\PKG\nt-x64\rdcuxhci.inf "PCI\VEN_1B36&DEV_000D" >%XL%\INSTALL.TXT 2>&1
call %XC%:\E0EXIT.BAT install
call %XC%:\E0SEND.BAT install %XL%\INSTALL.TXT
call %XC%:\E0SEND.BAT install-out %XL%\INSTALL.TXT
echo x>%XL%\X01.ON
goto off
:bind
ping -n 61 127.0.0.1 >NUL
powershell -NoProfile -ExecutionPolicy Bypass -File %XC%:\uasp_bind.ps1 %XC% >%XL%\UPDATE.TXT 2>&1
call %XC%:\E0EXIT.BAT uasp-update
call %XC%:\E0SEND.BAT uasp-update %XL%\UPDATE.TXT
echo x>%XL%\UASBOUND.ON
goto off
:read
echo E0 PHASE 2 read>COM1
echo E0 LEG x50uasp begin>COM1
ping -n 61 127.0.0.1 >NUL
%XC%:\E0CM.EXE tree >%XL%\TREE.TXT 2>&1
call %XC%:\E0SEND.BAT tree-x50uasp-cold %XL%\TREE.TXT
powershell -NoProfile -ExecutionPolicy Bypass -File %XC%:\uasp_probe.ps1 >%XL%\UASP.TXT 2>&1
call %XC%:\E0EXIT.BAT x50uasp-probe
call %XC%:\E0SEND.BAT x50uasp-probe %XL%\UASP.TXT
if not exist %XC%:\RDCUTR64.EXE goto noreport
start "" /wait %XC%:\RDCUTR64.EXE /report %XL%\REP.TXT
call %XC%:\E0EXIT.BAT x50uasp-report
call %XC%:\E0SEND.BAT x50uasp-report %XL%\REP.TXT
:noreport
echo E0 LEG x50uasp end>COM1
echo x>%XL%\XDONE.ON
echo E0 END>COM1
goto off
:already
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
shutdown -s -f -t 0
