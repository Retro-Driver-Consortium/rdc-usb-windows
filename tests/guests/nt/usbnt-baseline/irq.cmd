@echo off
rem Run in the guest from the check floppy: runs the release's usbinst
rem again from C:\USBNT, where inst.cmd put the release, with /irq
rem (UseInterrupts = 1, as its README gives it); writes A:\IRQ.TXT. The
rem driver reads the value at the next start.
C:\USBNT\usbinst /install /irq > A:\IRQ.TXT
usbinst /status >> A:\IRQ.TXT
echo IRQDONE >> A:\IRQ.TXT
