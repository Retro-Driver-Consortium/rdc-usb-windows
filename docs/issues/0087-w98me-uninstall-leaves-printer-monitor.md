# 0087 - Windows 98 and Me uninstall can leave the RDC printer monitor registered

**State.** Fixed in 0.1.5.0 (design record [0250](../design/0250-uninstall-removes-printer-monitor.md); readings in [prnmon-uninstall-readings.md](../testing/prnmon-uninstall-readings.md)). Known issue of 0.1.4.0.

## What was seen

Source inspection for 0.1.4.0 found that uninstall leaves the RDC print
monitor registered on Windows 98 first edition and SE if it was installed.
It leaves the key
`HKLM\System\CurrentControlSet\Control\Print\Monitors\USB Printer Port (RDC)`
and its `Driver` and `RdcUsbPrinterResetOnCancel` values, along with
`rdcuprmn.dll` in the Windows SYSTEM folder. On Me, the same cleanup gap
applies to a pre-existing RDC monitor. Windows 95 Setup removes the
registration and DLL when it verifies ownership.

## Cause

On Windows 98 first edition and SE, `rdcuprn.inf` registers the RDC monitor
and copies its DLL to SYSTEM. Setup reads that registration when refreshing
the installed DLL. On Me, `rdcuprnm.inf` binds Windows' own `usbprint.sys`.
The Windows 98 and Me uninstall lacks a cleanup step for the RDC monitor.

## Workaround

After uninstall, finish any print jobs on the RDC monitor's ports and
reassign or remove any printer still using those ports. Proceed only if
you can verify that the key above and the DLL in the Windows SYSTEM folder
belong to the RDC installation, the key's `Driver` value is `rdcuprmn.dll`,
and the key has no subkeys. If any check fails, leave both items in place.

Export the key as a backup, then delete that key in Registry Editor.
Restart Windows. If the key is still absent after the restart, delete
`rdcuprmn.dll` from the Windows SYSTEM folder.

## For the next release

Design record [0250](../design/0250-uninstall-removes-printer-monitor.md)
answers the points below; its guest readings are owed.

A first correction was tried in 0.1.4.0 and not shipped. Review of it left
these design points open:

- Ownership evidence. The Have Disk journal proves which bytes Setup staged,
  not who put the resident DLL in place or registered the monitor. Setup needs
  evidence recorded at install or refresh, tied to the resident DLL and the
  registration. If staging plus an exact byte match is meant to qualify on its
  own, that policy has to be written down. A fallback that reads package bytes
  relative to the working directory is not acceptable, and a staged copy with
  no source media, and identical bytes installed independently, both need
  cases.
- Unreadable evidence. An unreadable `Driver` value or DLL must stop the
  uninstall before the package journals go and keep the evidence for a retry;
  only a verified foreign value or hash is left alone. A missing DLL removes
  the key only with independent proof that the registration is ours.
- Foreign subkeys. Windows 98's `RegDeleteKeyA` can delete descendants, so the
  key is checked for subkeys first and kept, with the DLL and record, if any
  are there.
- The spooler. Deleting the registration does not show that a running spooler
  has unloaded the monitor. The route is either a spooler removal path that
  Windows 98 and Me support, or a restart-based one that keeps the DLL and
  receipt until after the restart. The Windows 95 path deletes the key the
  same way and has the same question. A Windows 98 and Me guest reading with
  the monitor loaded is needed.
- Tests should drive the real preview and uninstall paths, with the staged DLL
  under the installed folder and no package root, and a retry that has only the
  retained placement hash.
