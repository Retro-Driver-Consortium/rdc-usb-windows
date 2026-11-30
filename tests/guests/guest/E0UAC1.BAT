@echo off
rem E0UAC1.BAT stage|check - Windows 98 SE only, called by E0LEG.BAT and
rem MLEG.BAT (%XC% the medium's drive letter) when the host put the test
rem set's uac1 on the medium (UAC1\): QEMU's usb-audio is then plugged and
rem bound to it, not to Windows' own usbaudio.sys, which stops Windows at
rem the device's first sound (docs/issues/0019, 0032).
rem   stage  rdcuuac1.inf and rdcuuac1.sys to C:\RDCUUAC1 (where a copy
rem          prompt is offered them) and the INF to C:\WINDOWS\INF, where
rem          Windows searches for a driver of a device it finds: its
rem          USB\Class_01&SubClass_01&Prot_00 line ranks above WDMA_USB.INF's
rem          USB\CLASS_01, so Add New Hardware takes this one.
rem   check  says on COM1 whether the image reached SYSTEM32\DRIVERS.
if "%XC%"=="" goto end
if not exist %XC%:\UAC1\RDCUUAC1.INF goto end
if "%1"=="check" goto check
if not exist C:\RDCUUAC1\NUL md C:\RDCUUAC1
copy %XC%:\UAC1\RDCUUAC1.INF C:\RDCUUAC1\RDCUUAC1.INF >NUL
copy %XC%:\UAC1\RDCUUAC1.SYS C:\RDCUUAC1\RDCUUAC1.SYS >NUL
copy %XC%:\UAC1\RDCUUAC1.INF C:\WINDOWS\INF\RDCUUAC1.INF >NUL
if not exist C:\WINDOWS\INF\RDCUUAC1.INF goto stagebad
if not exist C:\RDCUUAC1\RDCUUAC1.INF goto stagebad
if not exist C:\RDCUUAC1\RDCUUAC1.SYS goto stagebad
goto stageok
:stagebad
echo E0 CHECK audio-uac1-stage FAIL RDCUUAC1.INF or .SYS not copied>COM1
goto end
:stageok
echo E0 CHECK audio-uac1-stage PASS>COM1
goto end
:check
if exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUUAC1.SYS echo E0 CHECK audio-uac1-file PASS>COM1
if not exist C:\WINDOWS\SYSTEM32\DRIVERS\RDCUUAC1.SYS echo E0 CHECK audio-uac1-file FAIL no RDCUUAC1.SYS in SYSTEM32\DRIVERS>COM1
:end
