@echo off
rem SBLEG.CMD - the guest side of the Secure Boot refusal reading
rem (tests/guests/secboot/README.md). Put on the medium as E0LEG.CMD and
rem run by tests/guests/guest/E0POLL.CMD at every logon, %1 the medium's
rem drive letter. One phase per start, chosen by the marker files in
rem C:\E0; each phase ends by switching the machine off.
rem
rem   phase 1  on the machine the base was installed on (BIOS): the system
rem            disk converted from MBR to GPT (mbr2gpt, which starts the
rem            system's own check first), and Windows Boot Manager copied
rem            to the removable-media path of the system partition, which
rem            is where firmware with no boot entry looks
rem   phase 2  the same disk on firmware with Secure Boot on: whether it
rem            started by UEFI, whether Windows reads Secure Boot as on,
rem            and the installer's run with the USB drivers, whose answer
rem            and what it changed are read
setlocal EnableExtensions
set "XC=%~1"
set "XL=C:\E0"
if exist %XL%\P3.ON goto again
if exist %XL%\P2.ON goto ph2

echo x>%XL%\P2.ON
>COM1 echo E0 PHASE 1 convert
ver >%XL%\VER.TXT
call :send ver %XL%\VER.TXT
mbr2gpt /validate /allowFullOS >%XL%\V.TXT 2>&1
>COM1 echo E0 EXIT mbr2gpt-validate %ERRORLEVEL%
call :send mbr2gpt-validate %XL%\V.TXT
mbr2gpt /convert /allowFullOS >%XL%\C.TXT 2>&1
>COM1 echo E0 EXIT mbr2gpt-convert %ERRORLEVEL%
call :send mbr2gpt-convert %XL%\C.TXT
rem mountvol /S mounts the system partition only on a system started by
rem UEFI (the second smoke: exit 1 here, on the BIOS start). Then the
rem partition of the EFI system partition's GPT type on disk 0 is given
rem the letter S by diskpart, and the letter is taken away again after.
set "XD="
mountvol S: /S >%XL%\M.TXT 2>&1
>COM1 echo E0 EXIT mountvol %ERRORLEVEL%
if exist S:\EFI goto haveesp
powershell -NoProfile -Command "(Get-Partition -DiskNumber 0 | Where-Object GptType -eq '{c12a7328-f81f-11d2-ba4b-00a0c93ec93b}').PartitionNumber" >%XL%\ESPN.TXT 2>&1
>COM1 echo E0 EXIT esp-number %ERRORLEVEL%
call :send esp-number %XL%\ESPN.TXT
set "XP="
set /p XP=<%XL%\ESPN.TXT
echo %XP%| findstr /r /x "[0-9][0-9]*" >NUL
if errorlevel 1 goto noespn
>%XL%\DPA.TXT echo select disk 0
>>%XL%\DPA.TXT echo select partition %XP%
>>%XL%\DPA.TXT echo assign letter=S
diskpart /s %XL%\DPA.TXT >%XL%\DPAO.TXT 2>&1
>COM1 echo E0 EXIT diskpart-assign %ERRORLEVEL%
call :send diskpart-assign %XL%\DPAO.TXT
set "XD=1"
:haveesp
if not exist S:\EFI\Microsoft\Boot\bootmgfw.efi goto noesp
if not exist S:\EFI\BOOT mkdir S:\EFI\BOOT
copy /y S:\EFI\Microsoft\Boot\bootmgfw.efi S:\EFI\BOOT\BOOTX64.EFI >%XL%\ESP.TXT 2>&1
if exist S:\EFI\BOOT\BOOTX64.EFI (>COM1 echo E0 CHECK esp-fallback PASS) else (>COM1 echo E0 CHECK esp-fallback FAIL BOOTX64.EFI not written)
dir /s /b S:\EFI >%XL%\ESPDIR.TXT 2>&1
call :send esp-files %XL%\ESPDIR.TXT
goto unmount
:noespn
>COM1 echo E0 CHECK esp-fallback FAIL no EFI system partition number read on disk 0
goto off
:noesp
>COM1 echo E0 CHECK esp-fallback FAIL no bootmgfw.efi on the system partition
:unmount
if not defined XD goto unmvol
>%XL%\DPR.TXT echo select disk 0
>>%XL%\DPR.TXT echo select partition %XP%
>>%XL%\DPR.TXT echo remove letter=S
diskpart /s %XL%\DPR.TXT >%XL%\DPRO.TXT 2>&1
>COM1 echo E0 EXIT diskpart-remove %ERRORLEVEL%
goto off
:unmvol
mountvol S: /D
goto off

:ph2
echo x>%XL%\P3.ON
>COM1 echo E0 PHASE 2 uefi
bcdedit /enum {current} >%XL%\BCD.TXT 2>&1
call :send bcd %XL%\BCD.TXT
find /i "winload.efi" %XL%\BCD.TXT >NUL
if errorlevel 1 (>COM1 echo E0 CHECK uefi-boot FAIL no winload.efi in the boot entry) else (>COM1 echo E0 CHECK uefi-boot PASS)
reg query "HKLM\SYSTEM\CurrentControlSet\Control\SecureBoot\State" /v UEFISecureBootEnabled >%XL%\SB.TXT 2>&1
call :send secureboot-state %XL%\SB.TXT
find "0x1" %XL%\SB.TXT >NUL
if errorlevel 1 (>COM1 echo E0 CHECK secureboot-on FAIL UEFISecureBootEnabled is not 1) else (>COM1 echo E0 CHECK secureboot-on PASS)
rem The installer of the system's own architecture: the 32-bit
rem RDCUINST.EXE refuses on 64-bit Windows before any other check, with
rem exit 1 (src/installer/rdcu_inst_eng.c, the WOW64 refusal).
set "XI=RDCUINST.EXE"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XI=RDCUIN64.EXE"
if defined PROCESSOR_ARCHITEW6432 set "XI=RDCUIN64.EXE"
>COM1 echo E0 NOTE installer %XI%
pnputil /enum-drivers >%XL%\DRV1.TXT 2>&1
%XC%:\PKG\tools\rdcuinst\%XI% /list /nopause /log %XL%\LIST1.LOG >%XL%\LIST1.TXT 2>&1
>COM1 echo E0 EXIT list-before %ERRORLEVEL%
call :send list-before %XL%\LIST1.TXT
>COM1 echo E0 RUN install
%XC%:\PKG\tools\rdcuinst\%XI% /yes /nopause /notray /log %XL%\INSTALL.LOG >%XL%\INSTALL.TXT 2>&1
>COM1 echo E0 EXIT install %ERRORLEVEL%
call :send install-out %XL%\INSTALL.TXT
call :send install %XL%\INSTALL.LOG
find "32-bit program cannot" %XL%\INSTALL.TXT >NUL
if errorlevel 1 (>COM1 echo E0 CHECK not-wow64 PASS) else (>COM1 echo E0 CHECK not-wow64 FAIL the 32-bit installer refused under WOW64)
find "Secure Boot is on" %XL%\INSTALL.TXT >NUL
if errorlevel 1 (>COM1 echo E0 CHECK refusal-text FAIL the run did not say Secure Boot is on) else (>COM1 echo E0 CHECK refusal-text PASS)
find "Nothing was changed" %XL%\INSTALL.TXT >NUL
if errorlevel 1 (>COM1 echo E0 CHECK refusal-nothing FAIL the run did not say nothing was changed) else (>COM1 echo E0 CHECK refusal-nothing PASS)
pnputil /enum-drivers >%XL%\DRV2.TXT 2>&1
fc /b %XL%\DRV1.TXT %XL%\DRV2.TXT >%XL%\FCD.TXT 2>&1
find "no differences" %XL%\FCD.TXT >NUL
if errorlevel 1 (>COM1 echo E0 CHECK no-driver-added FAIL the driver store listing changed) else (>COM1 echo E0 CHECK no-driver-added PASS)
if exist %SystemRoot%\System32\drivers\rdcuxhci.sys (>COM1 echo E0 CHECK no-driver-file FAIL rdcuxhci.sys is on the disk) else (>COM1 echo E0 CHECK no-driver-file PASS)
%XC%:\PKG\tools\rdcuinst\%XI% /list /nopause /log %XL%\LIST2.LOG >%XL%\LIST2.TXT 2>&1
call :send list-after %XL%\LIST2.TXT
>COM1 echo E0 END
goto off

:again
>COM1 echo E0 END already
:off
>COM1 echo E0 POWEROFF
if exist %SystemRoot%\system32\shutdown.exe (
    shutdown -s -f -t 0
) else (
    cscript //nologo C:\E0\E0OFF.VBS
)
goto :eof

:send
if not exist "%~2" (
    echo E0 LOG-MISSING %1 %2>COM1
    goto :eof
)
echo E0 LOG-BEGIN %1>COM1
type "%~2">COM1
echo.>COM1
echo E0 LOG-END %1>COM1
goto :eof
