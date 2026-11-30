# Windows USB host readings after the core split

Each verdict row is a single emulator reading. The release-round logs
that print the build, the staging manifests cited below and the xHCI98
issue package manifests identify rdc-usb-windows
`e9b0ad520ba8095ea02e5dbe81867367a6e58d47` and its rdc-usb-core pin
`d8c327fc8ff03b784dd09b33924b0e78a22187e4`.
Package and emulator selection is recorded below. Job IDs identify the
corresponding queue logs.

## Release 1 reading tasks

Package paths below are relative to the release staging root. The
streams client, send-back, timeout, 0.96 and timed recovery logs
give x86 `rdcuxhci.sys` SHA-256
`35409299d15272c55a954ba77499d8dc46a4a0399cc1444aa93a58069f56663e`.
The two Renesas logs and the 95 OSR2 and 98 SE S5 launch logs give
`2970ca8323d8c33d2ae5bb9b39df7c0f9b3c79500862adcb159dd7989fd5ccaa`.
The NT 4.0 topology log gives
`c05f0e937aca90159faaf11197c711a1f7051453e17890e3f51845428ae2f01a`
for its refreshed hosted image. The 5.8 logs select `legs/uasbig/native-hcd`
and `legs/uasbig/pkg`. The staging manifest `legs/uasbig/winpkg/POST-SPLIT.txt`
records the Windows and core commits above and the x86 `rdcuxhci.sys`
SHA-256 `35409299d15272c55a954ba77499d8dc46a4a0399cc1444aa93a58069f56663e`,
which matches the binary in `native-hcd`.

The two EHCI repeats select `legs/fdrigs/hostpkg-ehci`. Its `SHA256SUMS.txt`
records `rdcuehci.sys` SHA-256
`784057dd15f783ed6f7a7d40777ca282344e692d4859ca3d60bdcbad6a81e3b6`.
`legs/fdrigs/winpkg/POST-SPLIT.txt` identifies the refreshed build's
Windows and core commits above.

| Legs | Windows driver package | QEMU runtime |
|---|---|---|
| `rel1w-5.1-xp-xhci-ps2` | `legs/uasx/pkg`, x86 qemu test driver | `rdc-models2`, i386 |
| `rel1w-5.4-*-xhci-{paired,unpaired,hub}-ps2` (passing rows below) | `legs/rigsAfix/winpkg`, x86 qemu | `rel1w` send-back model |
| `rel1w-5.4-*-xhci-timeout` (four rows below) | `legs/rigsAfix2/winpkg`, x86 qemu | `rel1w-timeout` runtime with USB 2.0 arrival suppressed |
| `rel1w-5.5-{2000,xp}-xhci-recover-ps2` | `legs/rigsAfix2/winpkg` and `legs/rigsAfix2/uas-pkg`, x86 qemu | `rel1w` timed downstream link-drop model, x86_64 |
| `rel1w-5.8-xp-xhci-{256,1024}-ps2` | `legs/uasbig/native-hcd` and `legs/uasbig/pkg`, with the corresponding controller INF | Default QEMU, i386 |
| `rel1w-18.4-nt40-xhci-ps3` | `legs/fdrigs/hostpkg-xhci`, refreshed rdc-winwdm package | `rdc-models2`, i386 |
| `rel1w-18.4-{nt40,95osr2}-ehci-nt40r` | `legs/fdrigs/hostpkg-ehci`, refreshed rdc-winwdm package | `rdc-models2`, i386 |
| `rel1w-18.6-xp-xhci-096` | `legs/rigsAfix/winpkg`, x86 qemu | `rdc-models2`, x86_64 |
| `rel1w-18.6-xp-xhci-renesas-{control,norom}` | `legs/rigsBfix/nt-package`, x86 qemu ring fixture | `rel1w` model with Renesas identity and firmware controls |

| Leg | Guest | Controller | Verdict | Evidence |
|---|---|---|---|---|
| `rel1w-5.1-xp-xhci-ps2` (5.1-R, 5.6-R) | Windows XP SP3 | `qemu-xhci`, SuperSpeed UAS, ordinary and fault 33 | PASS | QUERY, DECLARE, open, READ, close and reopen passed. The refused select kept the declaration (ack mask 7) and the served select dropped it (mask 0). The two phases reported 35 and 36 passing steps, zero failures. In each trace a transfer was active on stream 16, Stop Endpoint stopped endpoint 7 and a Stopped Transfer Event retired the request. The control sent one Set TR Dequeue Pointer for stream 16. With fault 33 there were zero from cancel through recovery, zero endpoint doorbells or transfer starts before the client's reset, and streams 1 to 16 started again after reset. |
| `rel1w-5.4-2000-xhci-paired-ps2` | Windows 2000 SP4 | `qemu-xhci`, paired root ports | PASS | The UAS-only drive moved from 5000 to 480 Mb/s, started on `rdcuas` with problem 0, and passed `uas-write`, `uas-read` and the host readback. The trace counted 836 transfers with zero stream transfers. |
| `rel1w-5.4-2000-xhci-unpaired-ps2` | Windows 2000 SP4 | `qemu-xhci`, unpaired SuperSpeed root port | PASS | Port 3 showed 5000 Mb/s. The trace confirmed refusal on the unpaired route. The sole `RDCUXHCI_NOXPORT` devnode had problem 28 and no service. |
| `rel1w-5.4-2000-xhci-hub-ps2` | Windows 2000 SP4 | `qemu-xhci`, SuperSpeed hub | PASS | The UAS-only child on port 4.1 showed 5000 Mb/s. The trace confirmed the hub route and refusal. The sole `RDCUXHCI_NOXPORT` devnode had problem 28 and no service. |
| `rel1w-5.4-xp-xhci-paired-ps2` | Windows XP SP3 | `qemu-xhci`, paired root ports | PASS | The UAS-only drive moved to 480 Mb/s and started on `rdcuas` with problem 0. Guest write/read and host readback passed. The trace counted 798 transfers and zero stream transfers. |
| `rel1w-5.4-xp-xhci-unpaired-ps2` | Windows XP SP3 | `qemu-xhci`, unpaired SuperSpeed root port | PASS | The device linked at 5000 Mb/s on port 3. The trace confirmed the refusal route. The sole `RDCUXHCI_NOXPORT` devnode had problem 28 and no service. |
| `rel1w-5.4-xp-xhci-hub-ps2` | Windows XP SP3 | `qemu-xhci`, SuperSpeed hub | PASS | The device linked at 5000 Mb/s on port 4.1. The trace confirmed the refusal route. The sole `RDCUXHCI_NOXPORT` devnode had problem 1 and no service. |
| `rel1w-5.4-vista-xhci-unpaired-ps2` | Windows Vista SP2 x86 | `qemu-xhci`, unpaired SuperSpeed root port | PASS | The device linked at 5000 Mb/s on port 3. The trace confirmed the refusal route. The sole `RDCUXHCI_NOXPORT` devnode had problem 1 and no service. |
| `rel1w-5.4-vista-xhci-hub-ps2` | Windows Vista SP2 x86 | `qemu-xhci`, SuperSpeed hub | PASS | The device linked at 5000 Mb/s on port 4.1. The trace confirmed the refusal route. The sole `RDCUXHCI_NOXPORT` devnode had problem 1 and no service. |
| `rel1w-5.4-7-xhci-unpaired-ps2` | Windows 7 SP1 x86 | `qemu-xhci`, unpaired SuperSpeed root port | PASS | The device linked at 5000 Mb/s on port 3. The trace confirmed the refusal route. The sole `RDCUXHCI_NOXPORT` devnode had problem 28 and no service. |
| `rel1w-5.4-7-xhci-hub-ps2` | Windows 7 SP1 x86 | `qemu-xhci`, SuperSpeed hub | PASS | The device linked at 5000 Mb/s on port 4.1. The trace confirmed the refusal route. The sole `RDCUXHCI_NOXPORT` devnode had problem 28 and no service. |
| `rel1w-5.4-2000-xhci-timeout` | Windows 2000 SP4 | `qemu-xhci`, suppressed USB 2.0 arrival | PASS | The timeout trace showed release and RxDetect re-arm. The drive reappeared on port 3 at 5000 Mb/s as a single `RDCUXHCI_NOXPORT` devnode with problem 28 and no service. |
| `rel1w-5.4-xp-xhci-timeout` | Windows XP SP3 | `qemu-xhci`, suppressed USB 2.0 arrival | PASS | Timeout, release and RxDetect re-arm. The drive reappeared on port 3 at 5000 Mb/s as a single `RDCUXHCI_NOXPORT` devnode with problem 28 and no service. |
| `rel1w-5.4-vista-xhci-timeout` | Windows Vista SP2 x86 | `qemu-xhci`, suppressed USB 2.0 arrival | PASS | Timeout, release and RxDetect re-arm. The drive reappeared on port 3 at 5000 Mb/s as a single `RDCUXHCI_NOXPORT` devnode with problem 1 and no service. |
| `rel1w-5.4-7-xhci-timeout` | Windows 7 SP1 x86 | `qemu-xhci`, suppressed USB 2.0 arrival | PASS | Timeout, release and RxDetect re-arm. The drive reappeared on port 3 at 5000 Mb/s as a single `RDCUXHCI_NOXPORT` devnode with problem 28 and no service. |
| `rel1w-5.5-2000-xhci-recover-ps2` | Windows 2000 SP4 | `qemu-xhci`, UAS drive behind a SuperSpeed hub | PASS | The 2 s downstream drop held a pending read. The drive kept its letter, volume and devnode. I/O on the same open handle and host readback passed. The trace recorded deferred traffic and no warm reset. |
| `rel1w-5.5-xp-xhci-recover-ps2` | Windows XP SP3 | `qemu-xhci`, UAS drive behind a SuperSpeed hub | PASS | The 2 s drop on downstream port 4.1 held a pending read. The drive kept its letter, volume and devnode. The same open handle passed I/O and host readback. The trace recorded deferred traffic and no warm reset. |
| `rel1w-5.8-xp-xhci-256-ps2` | Windows XP SP3 | `qemu-xhci`, streamed UAS | PASS | The 256 KiB override gave 262144 command bytes in the registry and the same maximum block command in the SCSI trace. All 4194304 bytes compared correctly. |
| `rel1w-5.8-xp-xhci-1024-ps2` | Windows XP SP3 | `qemu-xhci`, streamed UAS | PASS | The 1024 KiB setting gave 1048576 command bytes in the registry and the same maximum block command in the SCSI trace. All 4194304 bytes compared correctly. |
| `rel1w-18.4-nt40-xhci-ps3` | Windows NT 4.0 under rdc-winwdm | `qemu-xhci`, High-Speed and SuperSpeed hubs and root-attached SuperSpeed stick | PASS | The controller, both hubs and all three sticks enumerated. The sticks ran at 480 Mb/s on port 1.1 and 5000 Mb/s on ports 2.1 and 3. Guest I/O and host readback passed for each stick. |
| `rel1w-18.4-nt40-ehci-nt40r` | Windows NT 4.0 under rdc-winwdm | ICH9 EHCI, USB 2.0 hub and stick | PASS | `rdcuehci` started with its own root hub. `USB\RDCUEHCI_HUB` on port 1 and its child `RDCHUBHS0001` on port 1.1 ran at 480 Mb/s. Guest write/read comparison and host readback of `RAND1.BIN` passed. |
| `rel1w-18.4-95osr2-ehci-nt40r` | Windows 95 OSR2 under rdc-winwdm | ICH9 EHCI, USB 2.0 hub and stick | PASS | `rdcuehci` mapped with no missing imports. The guest read started nodes and parentage for the controller and hubs. The external hub and child `RDCHUBHS0001` ran at 480 Mb/s on ports 1 and 1.1. Guest write/read comparison and host readback of `RAND1.BIN` passed. Per-node driver identity was unread. |
| `rel1w-18.6-xp-xhci-096` | Windows XP SP3 | `qemu-xhci`, xHCI 0.96 and 1.0 capability versions | PASS | The controller started and `td-io` passed with a 480 Mb/s stick on both boots. Each trace checked 576 TRBs, with 224 distinguishing witnesses and zero mismatches. On the first witness (12288-byte transfer, 4096-byte TRB, 8192 bytes after it) TD Size was 12 on 0.96 and 16 on 1.0. |
| `rel1w-18.6-xp-xhci-renesas-control` | Windows XP SP3 | Renesas `1912:0014` xHCI model, firmware ready | PASS | `DN_STARTED=True`, problem 0, root hub started. Both boot logs had zero `start.renesas.nofirmware` entries. |
| `rel1w-18.6-xp-xhci-renesas-norom` | Windows XP SP3 | Renesas `1912:0014` xHCI model, no firmware ROM | PASS | `DN_STARTED=False`, Code 10, no started root hub. Each boot logged `start.renesas.nofirmware` with `00141912`. |

The paired 5.4 case was attempted on Vista SP2 x86 and 7 SP1 x86.
The drive reached 480 Mb/s on both, but `rdcuas` did not start and
I/O did not pass. Both paired cases remain open under 5.4-R.

The two 5.5 readings cover interrupted I/O and in-place recovery. The
reset case and the other systems remain owed.

The 5.8 readings cover the command limit and data comparison. The
transfer-policy IOCTL and each stream's open-time `MaximumTransferSize`
remain owed under 5.8-R.

The Windows 95 OSR2 xHCI attempt (`rel1w-18.4-95osr2-xhci-nt40r`)
failed the High-Speed hub node, storage child, I/O and UAS checks.
The Windows 95 OSR2 xHCI topology and the SuperSpeed UAS readings on
both systems remain owed under 18.4-R.

## xHCI98 issue cases and controller coexistence

The launch logs select these restaged packages. Their `POST-SPLIT.txt`
manifests give the Windows and core commits above.

| Legs | Package selected in the launch log | SHA-256 of `POST-SPLIT.txt` |
|---|---|---|
| `x98i-x98reg-xp-r2-ps2` | `x98issues/pkg/qemu` | `9d9d8e971ea83b8a5e9e3a5539e2af4fc39a7e10b82f4da3247e7cba60fd6dd5` |
| `x98i-2000-mixed-r2`, `x98i-7-xhci-r2-ps2`, `x98i-98se-x11psi-r2-ps3`, `x98i-xp-x11psi-r2`, `x98i-xp-x12pirq-r2`, `x98i-xp-x12pirqoff-r2`, `x98i-xp-x13vl805-r2` | `x98issues/pkg/release` | `d2998f271b568fe8c775c5c6ecd881a55a38ab388fc927f55188d6cad13594b5` |

The x98reg queue note retains the stale `caf04fac pkg-cm-qemu` label.
Its launch log (line 4) selects the restaged qemu package above. The
two saved results below also carry the release manifest hash in their
media inventories. The mixed, Windows 7 and x98reg legs used the
default QEMU runtime from their launch logs. The 98 SE PSI leg and
the four XP model legs used `rdc-models2`.

| Leg | Guest | Controller | Verdict | Evidence |
|---|---|---|---|---|
| `x98i-2000-mixed-r2` | Windows 2000 SP4 | `qemu-xhci`, ICH9 EHCI and three UHCI companions, PCI OHCI | PASS | `x20hcd`: the USB Tree opened each controller before and after the EHCI disable, restart and re-enable sequence. The four transition steps returned 0. |
| `x98i-x98reg-xp-r2-ps2` | Windows XP SP3 | `qemu-xhci`, test build | PASS | The result lines are `PASS x11e460`, `PASS x12busy`, `PASS x12dead`, `PASS x31ring` and `PASS x30aud`. The storage cases passed guest I/O and host readback. The ring case also passed the large transfer. The audio case had a captured tone and `URBs refused - malformed=00000000`. |
| `x98i-xp-x11psi-r2` | Windows XP SP3 | `qemu-xhci`, USB 3 PSI with speed ID 4 omitted | PASS | `x11psi`: Slot Context speed ID 4 on root port 1, the stick linked at 5000 Mb/s, and `x11psi-plugged-write` and `x11psi-plugged-read` passed. |
| `x98i-xp-x12pirq-r2` | Windows XP SP3 | Intel `8086:9CB1` xHCI model, ICH9 LPC with D20IR | PASS | `x12pirq`: the model recorded a D20IR write with routing enabled. Storage write/read and USB mouse movement passed. |
| `x98i-xp-x12pirqoff-r2` | Windows XP SP3 | Intel `8086:9CB1` xHCI model, ICH9 LPC with D20IR, routing disabled | PASS (saved run rejudged) | Original queue verdict NOT READ. The corrected matcher folds line wraps in the polling report. Zero D20IR writes at both trace boundaries. The report showed INTx, INTA mapped to PIRQA at `0x3210` and Windows IRQ 20 via PIRQE. The runtime delivery changed to `POLLING` with the reason "automatic: the line interrupt went dead; moved to polling at run time", wrapped across two lines in the report. Storage write/read and USB mouse movement passed. |
| `x98i-xp-x13vl805-r2` | Windows XP SP3 | VIA VL805 `1106:3483` xHCI model, High-Speed-only USB 2.0 PSI | PASS (saved run rejudged) | Original queue verdict NOT READ. The corrected matcher recognizes the RDC hub name. One High-Speed single-TT hub with a working Full-Speed keyboard and Low-Speed mouse beneath it. The controller trace showed child Slot Context speed IDs 1 and 2. The saved device tree showed the started RDC hub and both HID children, and the keyboard token and mouse movement passed. |
| `x98i-7-xhci-r2-ps2` | Windows 7 SP1 x86 | `qemu-xhci`, release build | PASS | `x05idle` passed storage write/read after the idle period. `x07ena` passed keyboard and storage checks before and after a live controller disable and re-enable. Both transitions and both playback commands returned 0. |
| `x98i-98se-x11psi-r2-ps3` | Windows 98 SE | `qemu-xhci`, USB 3 PSI with speed ID 4 omitted | PASS | `x11psi` passed the guest write/read and the rig's SuperSpeed link and Slot Context speed ID 4 checks. The separate `x03comp` composite case remains unread. |
