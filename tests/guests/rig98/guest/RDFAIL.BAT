@echo off
rem RDFAIL.BAT on, off, bme, tree, collect or nofile; drive; name - the
rem failed-start reading (run_rig98.py --fail-start). "on" sets the test
rem build's late start fault to 1, copies the Tree to C:\RDC\RDCUTR32.EXE,
rem and writes its Run value as Setup writes it (RDFRUN.REG). "off" sets
rem the fault to 0. Both send the key back and delete any C:\RDCUDIAG.TXT
rem before the next login. "tree" and "collect" send the two /report
rem files. "nofile" checks for an absent login file. "bme" arms the
rem clear-BME reading. The third argument "core" selects the core fault.
if not exist C:\RDC\NUL md C:\RDC
if "%1"=="on" goto on
if "%1"=="off" goto off
if "%1"=="bme" goto bme
if "%1"=="tree" goto tree
if "%1"=="collect" goto collect
if "%1"=="nofile" goto nofile
echo RD FAIL usage>COM1
goto end
:on
if "%3"=="core" goto coreon
start /w regedit /s %2:\RDFON.REG
goto onrest
:coreon
start /w regedit /s %2:\RDCON.REG
:onrest
copy %2:\RTREE.EXE C:\RDC\RDCUTR32.EXE >NUL
start /w regedit /s %2:\RDFRUN.REG
if exist C:\RDCUDIAG.TXT del C:\RDCUDIAG.TXT
if exist C:\RDC\FAULT.REG del C:\RDC\FAULT.REG
start /w regedit /e C:\RDC\FAULT.REG HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\RdcUsb
call %2:\RDSEND.BAT fault-on C:\RDC\FAULT.REG
echo RD FAIL on>COM1
goto end
:off
if "%3"=="core" goto coreoff
start /w regedit /s %2:\RDFOFF.REG
goto offrest
:coreoff
start /w regedit /s %2:\RDCOFF.REG
:offrest
if exist C:\RDCUDIAG.TXT del C:\RDCUDIAG.TXT
if exist C:\RDC\FAULT.REG del C:\RDC\FAULT.REG
start /w regedit /e C:\RDC\FAULT.REG HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\RdcUsb
call %2:\RDSEND.BAT fault-off C:\RDC\FAULT.REG
echo RD FAIL off>COM1
goto end
:bme
start /w regedit /s %2:\RDBON.REG
echo RD FAIL bme>COM1
goto end
:tree
if exist C:\RDC\REP.TXT del C:\RDC\REP.TXT
start /w %2:\RTREE.EXE /report C:\RDC\REP.TXT
call %2:\RDSEND.BAT %3 C:\RDC\REP.TXT
echo RD FAIL tree %3 end>COM1
goto end
:collect
if exist C:\RDC\DIAG.TXT del C:\RDC\DIAG.TXT
start /w %2:\RTREE.EXE /report C:\RDC\DIAG.TXT
call %2:\RDSEND.BAT %3 C:\RDC\DIAG.TXT
echo RD FAIL collect %3 end>COM1
goto end
:nofile
if exist C:\RDCUDIAG.TXT goto found
echo RD CHECK failstart-login-nofile PASS>COM1
goto end
:found
echo RD CHECK failstart-login-nofile FAIL>COM1
:end
cls
