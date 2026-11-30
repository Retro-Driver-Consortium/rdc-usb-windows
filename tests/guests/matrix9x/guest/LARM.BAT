@echo off
rem LARM.BAT - arms the next leg (tests/guests/matrix9x/README.md). The
rem first leg of the medium's E0DATA\L01.BAT to L12.BAT not yet marked done
rem (C:\E0\LDnn.ON) is armed: every value any leg sets is deleted, that
rem leg's values (E0DATA\L-<name>.REG) are set, C:\E0\LAnn.ON marks it armed
rem and the line "E0 LEG <name> armed" goes to COM1. XLN is left empty when
rem no leg is left (the values are deleted all the same). COMMAND.COM has
rem no way to read a file line by line, so the host makes one small batch
rem file a leg (it sets XLN, XLK and XLA) in place of MLEG.CMD's LEGS.TXT.
set XLN=
set XLI=
for %%n in (01 02 03 04 05 06 07 08 09 10 11 12) do call %XC%:\LFIND1.BAT %%n
if "%XLI%"=="" goto none
call %XC%:\E0DATA\L%XLI%.BAT
if exist %XC%:\E0DATA\LRESET.REG regedit /s %XC%:\E0DATA\LRESET.REG
if exist %XC%:\E0DATA\L-%XLN%.REG regedit /s %XC%:\E0DATA\L-%XLN%.REG
echo x>C:\E0\LA%XLI%.ON
echo E0 LEG %XLN% armed>COM1
goto end
:none
if exist %XC%:\E0DATA\LRESET.REG regedit /s %XC%:\E0DATA\LRESET.REG
:end
