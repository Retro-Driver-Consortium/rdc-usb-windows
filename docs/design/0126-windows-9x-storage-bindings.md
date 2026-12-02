# 0126. Windows 98 SE and ME storage bindings and install reporting

Status: Proposed.

The 0.1.1.0 field log shows an xhciuas binding in an earlier run
(lines 48 and 63), the misleading UAS plan (2353), the queued image
(2481-2482), and successful UAS and IOS file placement (3533-3535).
The drive was absent in the 0.1.1.0 run. Its binding after the run and
the cause of the missing letter remain unknown.

1. Base the 98 SE and ME UAS plan on live UAS-compatible USB devnodes.
   Report file placement in the result only after the files are placed.
   At the binding pass log candidate IDs, compatible IDs and drivers,
   including Bulk-Only candidates and an explicit empty reading.
2. Inspect registry-only USB instances separately from the live device
   tree. Report xhciuas, missing NTMPDriver images, and mass-storage
   bindings other than rdcuas, USBSTOR or rdcumsc. Offer repair by
   default. Preserve working third-party bindings and all Enum keys.
   Only clear a verified stale Driver value after saving and flushing
   its original value, confirming the instance is still absent, and
   proving the Windows drive is protected. Let Windows select the driver
   when the device returns. Leave ambiguous instances for manual action
   using issue 0064. Report the limit of the repair list and skip IDs too
   long to use. Uninstall prunes undo values for vanished Enum keys or
   keys with a Driver value again. Treat either missing-key error from
   opening the Enum path as a vanished key. Keep the remaining undo
   values for manual restoration and remove the empty journal and
   install key.
3. Identify the RDC controller INF by its content before the xHCI98
   classifier interprets its shared identifiers. Compare its version
   with the package. Keep the previous copy in the staged-file journal
   until the install succeeds. Recover the prior copy after rollback or
   interruption before commit. Recover the journal on the next driver
   install or uninstall, before the uninstall sweeps the staged INFs.
4. During an install, preserve recorded controller names if the
   controller is absent and still belongs to the package. Uninstall
   retains its name cleanup.
5. Keep ASM1142 for PCI 1B21:1242. The PCI ID Repository maps the ID to
   ASM1142, the PCI-SIG listing identifies the ASM1142 USB host, and
   the CalDigit TS3 Plus emulator reading records the same mapping
   (docs/testing/usb4emu-readings.md). The other ASMedia host rows were
   checked against the available ID and product listings and kept.
   See https://pci-ids.ucw.cz/read/PC/1b21 and https://pcisig.com/asm1142-0.
6. Report the transport from USB compatible IDs. DEFERRED: the logon
   disk check of present rdcuas parents, their rdcuasio disk children and
   live drive letters wedges Windows 98 SE at first logon in the stock
   IFSMGR.VXD DOS device lookup loop. In the s1fix 98-s1 candidate
   emulator readings, first logon wedged three times in three starts with
   the Run value present. The leg booted and reported FIXED with the Run
   value removed. The hardened sweep is parked on `wt/s1fixfin` at
   `dc5170525` pending investigation of the DOS device chain root cause.
   The maintainers directed Setup to stop scheduling the check for now.
   Keep the finisher and guard scheduling with a default-off build
   constant. Setup and uninstall withdraw the old Run value and release
   its nonce's atom when present, preserving shared helper state. Use
   issue 0064's manual recovery steps for a missing drive letter.
7. Keep the issue and package documentation in agreement. Preserve
   the shared DevicePath folder and its install-root fallback.

Host fixtures cover no-device and transport reporting, stale binding
classification and protection, INF ownership and freshness, absent
names and ASMedia names, and per-child drive-letter results. Exercise
engine revalidation, journal ordering and scoped pruning, the per-DCB
IOS disk layout and disk status, and one-file journal recovery and
rollback. Record what the host fixtures exercised and which Windows
readings remain.

The staged-INF ownership and rollback rule in item 3 also applies to
the 9x UAS parent. See [record 0146](0146-xhci98-uas-upgrade.md) for the
xHCI98 comparison, the
separate IOS child INF, and the order before stale binding repair.

The deferral's installer host fixtures check that successful UAS placement
creates no Run value, a prior candidate's trigger and nonce are withdrawn,
and a clean install remains clean. Withdrawal reads the full string when
the old value exceeds the usual command buffer and accepts a nonce with or
without a space after the switch. It deletes the value even when it cannot
read a nonce. Uninstall withdraws the trigger after confirmation. Deferral
also drops the scheduling-failure step. Keep the drive-letter engine
fixtures.
