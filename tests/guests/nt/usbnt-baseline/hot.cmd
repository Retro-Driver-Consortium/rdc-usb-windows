@echo off
rem Run in the guest from the check floppy: hot N writes A:\HN.TXT, the
rem drive letters D: to M: and the drive that holds HOT.TXT, the stick
rem plugged in while the guest runs, with HOT.TXT typed out.
set R=A:\H%1.TXT
echo HOT %1 > %R%
set H=
for %%d in (D E F G H I J K L M) do if exist %%d:\HOT.TXT set H=%%d:
for %%d in (D E F G H I J K L M) do if exist %%d:\NUL echo LETTER %%d >> %R%
echo HOTSTICK %H% >> %R%
if "%H%"=="" goto end
type %H%\HOT.TXT >> %R%
:end
echo HOTDONE >> %R%
