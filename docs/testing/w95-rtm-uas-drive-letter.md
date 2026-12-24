# Windows 95 first release: the drive letters with a UAS drive connected

Emulator readings on the first release of Windows 95 under rdc-winwdm, with the 0.2.1.0 download's files installed
by its Setup, `rdcuxhci.sys` on an emulated xHCI controller and an emulated StoreJet UAS device. The drive was
left out of the start that installs the root hub and connected before the next start's power-on. A disc with the
label `RDCCD` was in the CD drive. The guest was asked for the volume label of D: to G: once its New Hardware
Found boxes had been answered.

| Start | D: | E: | F:, G: |
|---|---|---|---|
| Root hub installed, no drive | `RDCCD`, the CD | no label | no label |
| Next start, drive connected | `QEMU VVFAT`, the drive's volume | `RDCCD`, the CD | no label |

The drive takes D: and the CD drive moves to E:. A single reading. It asks each volume for its label; no file is
written to the drive or read back from it.

An earlier run with an empty CD drive stopped at "Not ready reading drive E", read on the guest's screen, in the start
with the drive connected,
after a start without it that had passed the same point. By this reading the likely drive is the empty CD drive; that
run did not itself show which drive held E:.

## Not read

- A file written to the drive and read back on the first release.
- A drive connected while Windows runs: [issue 0090](../issues/0090-w95-xhci-drive-attached-after-firmware.md).
- Two further runs with the drive connected before the start did not reach a drive letter and ran to their time limit:
  in one the last line was the question for D:'s label, with a New Hardware Found box open behind the window; in the
  other the wait before the letters never ended, and the page that asks for the disk was not seen after the drive's
  box was answered. The cause of neither is established.
