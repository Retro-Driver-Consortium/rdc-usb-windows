# 0252 - USB Tree reads four-byte binary settings

**State.** Agreed (maintainers: "Tree reads 4-byte binary").

Use the driver rule in design record 0053, section 12 for numeric
settings: a REG_DWORD or REG_BINARY of exactly four bytes is the number,
lowest byte first. Tree applies it by an allow list, not a blanket: a
row is promoted only when every consumer of it reads binary so, and every
other row takes a REG_DWORD only. A text row is never promoted. Where the
rule applies it covers log levels, the Settings window, the /set /show
listing and setter read-back, including machine-wide values. Settings
rows remained xHCI-only here; design record 0255 adds `rdcuehci.sys`'s
rows, below. Registry writes and text settings keep their
existing formats (a changed number is always written as a REG_DWORD).

**Allowed rows (100, and 5 from design record 0255), each with its consumers**, all read in this
repository's sources and the pinned function-driver source:

- The xHCI rows (`RdcUsbIntel*` except the Ready row, `RdcUsbInterruptMode`,
  `RdcUsbSilentInstall`, `RdcUsbSelectiveSuspend` and the other
  `RdcUsb...` rows of the USB tab, the `RdcUsbXhci...` rows, the Msi,
  Poll, Usb2Flap, FirstEnum, DmaStaging, StagePool, Tolerance,
  DeviceIsolation, CancelStatus, UnplugComplete, FailedRetrySec,
  AcpiTables, IntervalCap, MaxTransfer, WideMap, LinkKeep, ResumeKeep,
  FastPollFsLs and LogDebugView rows): `rdcuxhci.sys`'s `hcdTakeDword`
  (`rdcu_hcd_ctl.c`), which `HcdReadValueDword` (the mode cache and the
  quirks, `rdcu_hcd_msi86.c`, `rdcu_hcd_quirk.c`) and the core's reads
  through the host all use; it takes `REG_DWORD` and `REG_BINARY`.
- `RdcUsbForceBulkOnly` and `RdcUsbBulkOnlyOwnId`, also read by
  `rdcuehci.sys`'s `EhciTakeDword` (`rdcu_ehci_os.c`): both types.
- `RdcUsbLogVerbosity`: the drivers' readers above and the properties
  page's reader (`rdcupg.c`): both types. `RdcUsbCmLogVerbosity`: the
  connection manager's `cmTakeDword` alone.
- The connection manager's numeric `RdcUsbCm...` rows, read through
  `rdcucm.sys`'s `cmTakeDword` (`rdcu_cm_reg.c`): both types. Not
  `RdcUsbCmBridgeReq` and not `RdcUsbCmTunnelBridge`, below.
- The UAS rows `RdcUsbUasNoAtaPassThrough` and `RdcUsbUasFastReset`:
  the host's configuration read above, and in the function drivers'
  source `FdReadOne` (`rdcuasfd.c`), which reads them from the device
  key and takes `REG_DWORD` and `REG_BINARY`. `RdcUsbUasMaxRequestKB`:
  `UasReadFieldSetting` (`rdcuasbw.c`), both types.
- Design record 0255: `rdcuehci.sys`'s own rows on the Settings
  window's "USB 2.0 and 1.1" tab, `RdcUsbVendorConfig`,
  `RdcUsbUsb3Hubs`, `RdcUsbHubMultiTt`, `RdcUsbDisableControllers` and
  `RdcUsbOhciOutPackets`: `EhciTakeDword` (`rdcu_ehci_os.c`), both
  types. That tab's `RdcUsbForceBulkOnly`, `RdcUsbBulkOnlyOwnId` and
  `RdcUsbLogVerbosity` are the names above.

One row keeps its staging rule: an explicit On of `RdcUsbSilentInstall`
stays staged even where the switch reads 1 (`trs_stage_same`), because
Apply also merges the `SilentClasses` list then, as before a stored
binary 1 read as 1; the switch's own write is still skipped when it holds
the number.

**Rows not promoted (6: five numeric DWORD-only rows and one text row)**,
each from its consumer's own code; a four-byte
REG_BINARY is another type there, so the Now column does not show it as
the number, Apply does not skip the write because of it, and a read-back
verifies only a DWORD (the text row: its text):

- `RdcUsbIntelPortSwitchReady`: the core's port-switch guard arms only on
  an exact four-byte REG_DWORD of 1 (rdc-usb-core `xhci_psw.c`, step 1).
- `RdcUsbPfwNhiLine`: the VxD's reader refuses any type but a REG_DWORD
  of four bytes (`PfwSwitchSetting` in `src/vxd/pfw/rdcu_pfw_line.c`).
- `RdcUsbMarkRestart` and `RdcUsbMarkLogBytes`: the mark service takes
  the default for any type but REG_DWORD (`mk_reg_dword` in
  `src/wdm/mark/rdcumark.c`).
- `RdcUsbCmBridgeReq`: the connection manager takes binary, but the mark
  service also reads it and takes a REG_DWORD only (`rdcumark.c`), so the
  two disagree and the row is DWORD-only in Tree.
- `RdcUsbCmTunnelBridge`: a text row, `REG_SZ` only in `cmTakeText`; its
  value stays text and Apply writes text.

**Known issues that predate this record, not changed here (for the next
release):**

- The Now column of `RdcUsbPfwNhiLine` shows the VxD's enabled default for
  a stored value of the wrong type or size, where the VxD leaves the
  IRQ lines alone (`PfwSwitchSetting`: only a missing value is the
  default).
- The mark service reads the machine-wide value of `RdcUsbCmBridgeReq`
  under `Services\USB`, where Tree and the connection manager use
  `Services\RdcUsb`.
- After an Off then On of `RdcUsbSilentInstall` whose list is already
  complete, Settings keeps the On staged: closing without Apply asks
  to discard it, and an Apply that also changes another row marks Silent
  Install as waiting for a restart although nothing was written for it.
  Both are prompts only; a per-row changed flag fixes them.

**Tests.** The test_tr and test_trset host suites check that binary
01 00 00 00 reads as 1 and that three-byte binary, five-byte binary and
REG_SZ remain other types; that on every row of the table
`trs_row_binary_ok` is true except the six, that the six read a binary as
another type and force a write (`trs_raw_holds`), and that an equal
binary on an allowed row skips it. Tree's own registry query, Apply and
read-back (`set_raw`, `set_write_dword`, `rdcutree.c`) are Win32 code in
the program's one source file and are not host-built; no registry shim
exists, so those paths reach the host suites only through the pure
functions they call. The guest readings of the Tree on Windows 95, 98 SE
and XP cover the real paths.

This widens item 5 of design record 0249, which read a four-byte binary
only for the rows kept in the machine-wide key: `trs_raw_from_query_row`
decides by the row.
