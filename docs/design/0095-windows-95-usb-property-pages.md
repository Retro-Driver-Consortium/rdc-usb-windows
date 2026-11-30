# 0095 - Device Manager USB pages on Windows 95

**Status: Agreed under the maintainers' decision in roadmap question 2029 for the Windows 95 USB property pages.** Roadmap question 1959 records the Win16 provider choice and the merged decision at `62a7cb30` records both pages.

**Roadmap.** Tasks 19.1 and 19.7, rows 9 and 12 of record 0077. Questions
1959 to 1964 record the choices under the maintainers' standing instruction.

**What it was written from.**

- rdc-winwdm at commit `3ad1451`, as cited in record 0065:
  `docs/using/vmm-gateway.md` and `src/include/wk_gate.h`.
- Windows 95 OSR2 `MODEMUI.DLL`, SHA-256
  `e35c3738bd0182336733f42bd567c9d44a451c5e1175bab19d355d95845f0b1c`.
- Windows 95 DDK `INC16/SETUPX.H` (device information and registry
  access) and `INC16/PRSHT.H` (property sheet declarations).
- Records 0014 (bandwidth), 0020 (hub power) and 0065 (older-system
  gateway and driver keys). This repository's `src/wdm/rdcu_hcd_door.c`
  at `d911f7d3` gives the Win9x connection speed encoding.

## 1. The provider and its device

Windows 95 OSR2's `SYSDM.CPL`, `SETUPX.DLL` and `MODEMUI.DLL` are Win16
images. The system's modem class uses `EnumPropPages`. The modem provider
takes a far device-info pointer, a far page-adding callback and a 32-bit
cookie, in that order, and returns a Win16 BOOL. Its call to COMMCTRL
ordinal 160 takes a 38-byte property-page record. The callback takes the
four-byte page handle and the cookie. On refusal it calls ordinal 161 to
destroy the page. These facts are from the OSR2 `MODEMUI.DLL` export
`EnumPropPages` (SHA-256
`e35c3738bd0182336733f42bd567c9d44a451c5e1175bab19d355d95845f0b1c`)
and its page-creation call at segment 2, offset 0x0c86. The Windows 95
DDK's `INC16/SETUPX.H`, `DEVICE_INFO`, `DiOpenDevRegKey`, `DIREG_DRV`
and `DIREG_DEV`, describes the two keys of this device. The later
providers named in records 0014 and 0020 cannot supply these pages on 95.

Use a Win16 `rdcupg.dll` in the system directory, registered under
`EnumPropPages` by the undecorated controller, root hub and external
hub install sections of both older-systems host INFs. The hub sections
share the provider already copied by the controller. The Windows 95
installer requires the DLL beside the controller INFs, checking its
presence and recording its hash before installation changes the system.
Composite nodes have no page. The two entry points open the supplied
devnode's key and keep their own state for the life of the page. The
Windows 98 SE and later INFs keep their system providers. The NT sections
carry no pages.

## 2. Advanced and Power

Advanced opens the controller's SymbolicName and retrieves the root
hub name, following connected hub names through the gateway. Show each
device with open periodic pipes, identified by hub port path and USB IDs.
Use the open pipe descriptors and the estimates of record 0014, section
2.5. Label the numbers as estimates because the host does not return
the scheduler's reservations or SuperSpeed companion data in these
replies. For each low- or full-speed device, report a share of the
full-speed budget of 384,000 bits (12,000 per frame over 32 ms). This
is the full-speed basis used for isochronous devices on the Windows 2000 page (record
0014, section 2.1). For high-speed and faster devices, report a share
of the 12,800,000-bit controller reference budget over the same time.
Use SuperSpeed arithmetic for SuperSpeedPlus.
Show separately when the walk is incomplete.

Advanced also exposes the controller's existing logging level (0, 1 or 2).
Use the same software key the driver opens: on Windows 95 the hosted PDO
is a native devnode and the hardware key's `Driver` value identifies
its software key under `Services\Class` (record 0065, section 4). Read
the four-byte binary form used by the two INFs and accept an existing
DWORD. Apply writes the INF's binary form for this controller only and
only on a change. Installation owns the default. The driver reads it
when started and its existing machine-wide override still takes precedence.
A failed write keeps the page open. Cancel before Apply writes nothing.

Power shows the power source, port count, and each port's connection and
requested current where available. Use the hardware key's `SymbolicName`
and the hub requests of record 0020, including the active configuration's
`bMaxPower`. Read through the versioned rdc-winwdm gateway described in
record 0065, section 3. Win16 calls the required KERNEL32 entry points
through the Windows 95 generic thunk (Microsoft KB 104009). Resolve
GetVDMPointer32W and translate protected-mode pointers to fixed stack
buffers explicitly. CallProcEx32W then takes numeric arguments and a
zero conversion mask. A missing gateway, stopped hub or unavailable
descriptor is shown as unavailable.
The Power page writes nothing. No driver request or default changes.

NT 3.1 to 4.0 have no Device Manager to host either tab. The USB Tree
offers the inspection and settings paths described in record 0065,
with the NT limits in sections 4 and 6. The machine-wide values are
available through the older installer and registry (record 0057,
section 14).

## 3. Checks

Build the DLL and hold its imports to the Windows 95 exports. Check
both INFs, including the provider names, child roles and absence of
Windows 95 page registrations in the NT sections. Run the host suites,
including the connection-speed mapping for bandwidth and the Windows 95
installer's provider ownership checks.
On Windows 95 OSR2, open Advanced on a controller and Power on a hub
in Device Manager, capture the tabs, and read back the controller's
software key before and after Apply. Record the installed devnodes and
the gateway readings, including the bandwidth list and whether an
external USB 2.0 hub was read.
