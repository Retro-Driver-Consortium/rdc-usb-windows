# 0025 - Windows ME: a fatal exception 0E at the shut down after a standby that ME refused

**State:** open; emulator; seen also with no driver of this project's loaded, so not caused by `rdcuehci.sys` running; what its installation or the INF's binding of the controller adds is not read (no run with the controller unbound). Recorded because it stops ME's shut down in every reading of `rdcuehci.sys`'s standby path on this guest.

## Seen

Windows ME (xHCI98's `vm/t37me/winme-stock-base.qcow2`, a qcow2 overlay, the base only read), QEMU 11.1.2 (the build of `docs/testing/control-transfer-lengths.md`), `-machine pc -cpu pentium3 -m 256`, the ICH9 set (`ich9-usb-ehci1` and three UHCI companions), S3 and S4 offered (`PIIX4_PM.disable_s3=0`, `disable_s4=0`). Standby asked for with `rundll32.exe powrprof.dll,SetSuspendState 0,1,0`; ME answered "Your computer cannot hibernate or standby at this time because it may be configuring a device", as in `docs/testing/rdcuehci-suspend-resume.md`. The box closed, then `rundll32.exe shell32.dll,SHExitWindowsEx 1` (shut down): "An error has occurred. ... File Name: VMM(01) + 00013DF9 Error: 0E : 0028 : C0014DF9", and QEMU did not end.

| Run | `rdcuehci.sys` | Standby | Shut down |
|---|---|---|---|
| The first start with the driver | New image (rdc-usb-core `46435a5`) | refused; the driver suspended and resumed its controller | the fault |
| `n1` | New image | the same | the fault |
| `o1` | Old image (rdc-usb-core `86e0fd7`) | the same | the fault |
| `x1` | Not loaded | refused | the fault |
| `o2` | Old image | not asked | ended QEMU |
| `n2` | New image | not asked | ended QEMU |

How each run's driver was established (the file copied or renamed, a shut down that ended QEMU, a cold start, and the driver's log present or empty) is in `docs/testing/rdcuehci-pin-46435a5.md`, "How each run's driver was established". Single readings, four of the fault.

## Not known

Whether it is ME's own, the emulated machine's, or of this base; whether it happens with no USB 2.0 controller in the machine, with the driver unbound from the controller by its INF (only its file was renamed), or on a machine. Nothing was read inside the guest at the fault.
