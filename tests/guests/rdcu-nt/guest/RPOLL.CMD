@echo off
rem RPOLL.CMD - the poller, started at every logon by RRUN.VBS: says BOOT
rem on COM1 and runs RLEG.CMD from the first drive whose root holds it.
rem Adapted from tests/guests/guest/E0POLL.CMD.
setlocal
mode COM1: BAUD=115200 PARITY=N DATA=8 STOP=1 >NUL 2>&1
echo R BOOT>COM1
rem Vista and later: no display, disk, sleep or hibernate timeout, so that
rem a prompt waiting for the host's answer is never hidden by a display
rem Windows switched off. powercfg /change takes these names on Vista, 7,
rem 8 and 10; a name a machine has no use for (the dc ones on a desktop)
rem fails and is passed over. The lock screen's display timeout, which
rem Windows 10 keeps apart, is set to 0 as well (its failure on Vista to 8
rem is no matter). 2000 and XP take another powercfg and are left alone.
if not exist %SystemRoot%\system32\reg.exe goto powerdone
ver | find " 5." >NUL
if not errorlevel 1 goto powerdone
set "XP=0"
for %%s in (monitor-timeout-ac monitor-timeout-dc standby-timeout-ac standby-timeout-dc hibernate-timeout-ac hibernate-timeout-dc disk-timeout-ac disk-timeout-dc) do powercfg /change %%s 0 >NUL 2>&1 || set "XP=1"
powercfg /setacvalueindex SCHEME_CURRENT SUB_VIDEO VIDEOCONLOCK 0 >NUL 2>&1
powercfg /setdcvalueindex SCHEME_CURRENT SUB_VIDEO VIDEOCONLOCK 0 >NUL 2>&1
powercfg /setactive SCHEME_CURRENT >NUL 2>&1
>COM1 echo R NOTE power timeouts set to 0 (a change failed: %XP%)
:powerdone
:look
set "XC="
for %%d in (D E F G H I J K L M) do if exist %%d:\RLEG.CMD set "XC=%%d"
if not "%XC%"=="" goto run
ping -n 4 127.0.0.1 >NUL 2>&1
goto look
:run
call %XC%:\RLEG.CMD %XC%
