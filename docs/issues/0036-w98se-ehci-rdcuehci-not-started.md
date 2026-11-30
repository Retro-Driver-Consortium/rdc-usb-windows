# 0036 - Windows 98 SE: rdcuehci.sys not started on EHCI

**State:** open; emulator; cause not established. Two real-device readings reported `rdcuehci` not started. A separate storage reading reported no drive; it did not establish the EHCI driver's start state.

## Seen

Three readings of the final round, Windows 98 SE in QEMU (TCG), the EHCI controller (`usb-ehci`):

- A Logitech Brio 100 camera and a capture-only USB audio device, each a real device passed through to the emulated machine by QEMU's `usb-host`: each leg staged `rdcuehci.sys` and `rdcuehci.inf` into the guest, then read "G FIND name=rdcuehci started=0" after 123 seconds (the camera) and 121 seconds (the audio). The camera's `rdcuvdu.sys` never started (started=0 after 420 seconds, no camera nodes, no kernel streaming), and the audio's `rdcuaud.sys` never started (wave in and out 0).
- A storage reading on the class-drivers leg: a stick on the EHCI controller got no drive letter in either plug ("no drive with TESTDATA.BIN").

The two real-device readings ran on the 98 SE base that carries NUSB; the storage reading ran on the base without NUSB, on a release image whose class core writes no port-0xE9 lines, so its "no drive" could not be read as this driver's and was left to the class lane.

## Diagnosis

The batch's base-image inspection recorded NUSB 3.3e, including `USB2.INF`, `USBEHCI.SYS` and `USBPORT.SYS`. The saved Brio wizard screenshots show Windows selecting the recommended Intel EHCI driver from `USB2.INF`. These rigs staged `rdcuehci.sys` directly and used Windows' hardware wizard; they do not demonstrate the RDC installer's exclusion rule. The final EHCI binding remains unconfirmed by the saved results.

Windows ME, which has no NUSB, read the same EHCI driver started in the final round (its stick reading passed except for the write issue recorded on its own line), and the 98 SE and ME readings differ.

Question 1831 proposes extending the same branch to Windows 98 first edition (its recommended option (a); proposed, not yet made). The 98 SE branch is the recorded rule as it stands.

## Not known

- Whether NUSB's USB 2.0 part was bound to the EHCI controller: neither the saved results nor the guest logs establish it.
- A 98 SE reading on a base without NUSB, where the rule offers `rdcuehci.sys`, that would show it starts there: not made in these readings (the storage leg on the base without NUSB read the storage class's drive, not `rdcuehci`'s start).
