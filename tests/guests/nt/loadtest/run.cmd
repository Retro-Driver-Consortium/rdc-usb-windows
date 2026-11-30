@echo off
rem The load test, run in the guest from the floppy: run SYS EXE
rem SYS: the driver's base name on the floppy (LDTEST or LDTEST31).
rem EXE: the console program's base name (LDTESTU or LDTESTU4).
rem Results go to A:\RESULT.TXT, the output of net to A:\NET.TXT.
set LDTEST_LOG=A:\RESULT.TXT
echo RUN %1 %2 >> A:\RESULT.TXT
ver >> A:\RESULT.TXT
copy A:\%1.SYS %SystemRoot%\SYSTEM32\DRIVERS\%1.SYS
if errorlevel 1 echo COPY failed >> A:\RESULT.TXT
A:\%2 install %1 \SystemRoot\System32\drivers\%1.SYS
echo NET START %1 >> A:\NET.TXT
net start %1 >> A:\NET.TXT 2>&1
if errorlevel 1 echo NET START failed >> A:\RESULT.TXT
if not errorlevel 1 echo NET START ok >> A:\RESULT.TXT
A:\%2 query %1
A:\%2 ioctl
echo NET STOP %1 >> A:\NET.TXT
net stop %1 >> A:\NET.TXT 2>&1
if errorlevel 1 echo NET STOP failed >> A:\RESULT.TXT
if not errorlevel 1 echo NET STOP ok >> A:\RESULT.TXT
A:\%2 query %1
A:\%2 ioctl
A:\%2 remove %1
echo END %1 %2 >> A:\RESULT.TXT
