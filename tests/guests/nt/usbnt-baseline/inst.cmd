@echo off
rem Run in the guest from the install floppy: copies the WINUSB 1.4 (its NT line, as it stood at 1.3) release
rem files from A: to C:\USBNT and installs them with the release's own
rem usbinst as its README gives it (usbinst /install); writes A:\INST.TXT.
md C:\USBNT
copy A:\*.* C:\USBNT > NUL
C:\USBNT\usbinst /install > A:\INST.TXT
C:\USBNT\usbinst /status >> A:\INST.TXT
echo INSTDONE >> A:\INST.TXT
