# 0261 - Why a controller did not start: the start-failure record, and the log after a failed start

**State.** Proposed. Roadmap task 12.11. Changes `rdcuxhci.sys`, `rdcuehci.sys` and the USB Tree. Prompted by a field report of an Intel H310 xHCI controller on XP x64 that Device Manager showed at Code 10 with "None allocated" in its Resources tab: the user had no way to see why the start failed, since the Tree read the driver's log only through a running controller's device.

## 1. What changes

1. **A start-failure record.** When a controller's start fails, the driver writes `RdcUsbStartFailure`, a `REG_BINARY` of 96 bytes, in the controller's driver key: which step failed, the start's `NTSTATUS`, the step's own codes, the register window and the interrupt the start was given, the driver's version, the failed starts in a row, and the step's short name as text. A start that succeeds, or that leaves a controller alone because its type is disabled by `RdcUsbDisableControllers`, writes an existing failure record again marked cleared. The layout is `src/include/rdcu_sfr.h` (section 2).
2. **Controllers that are not started are listed.** The USB Tree lists every controller of `rdcuxhci` or `rdcuehci` that is not started, as `<name>  (rdcuxhci)  not started (Code 10)` with the problem code Device Manager shows, with its "Driver log" item. That item and the controller's details show the start-failure record, read from the driver key, which needs no driver to answer (section 4).
3. **The log after a failed start, on 98 SE and ME.** Where the system keeps the driver's device after a failed start (section 3), both drivers make the door's names as a successful start makes them, and the Tree reads the log through the door as before. `rdcuxhci.sys` then answers only the log request and the driver key's name until a start that succeeds.

What stays: a successful start is unchanged but for one registry read (and, once after a failure, one write); no setting is added or changed; the record is never read by a driver to decide how a start proceeds; nothing of the log, the query or the snapshot changes.

## 2. The record

Every field is a little-endian 32-bit word at a fixed offset, read as bytes:

| Offset | Field |
|---|---|
| 0 | magic `RSFR` (0x52465352) |
| 4 | version, 1 |
| 8 | the record's length, 96 |
| 12 | driver: 1 `rdcuxhci`, 2 `rdcuehci` |
| 16 | driver version, a byte a field from the most significant |
| 20 | step (below) |
| 24 | the start's `NTSTATUS` |
| 28, 32 | the step's codes (below) |
| 36, 40, 44 | the register window: address low and high, length. The address is raw except for EHCI's translated window refusal on VMM (record 0052, section 5.3). |
| 48, 52 | the interrupt: raw level or line (for a message-signalled grant, the messages granted), translated vector; the grant as the raw descriptor gave it, whatever delivery the start then chose |
| 56 | flags: window given, interrupt given, message-signalled, window is I/O ports, written by a test build |
| 60 | failed starts in a row of this device object, from 1 |
| 64 | the step's short name, 32 bytes of ASCII, NUL-padded |

The steps: 0 cleared (the last start succeeded or the EHCI driver left a disabled controller type alone); 1 the bus driver below refused the start; 2 the driver refused it before using the controller (WINUSB's NT driver loaded on NT 3.1 to 4.0, design record 0061, the code its verdict; or an xHCI start when the controller was already started or its map pump was quarantined); 3 no resources; 4 no usable register window (`rdcuehci`: the code is its window check, `RdcuEhciPickWindow`, and the window recorded is the one it refused, if any); 5 no usable interrupt; 6 the interrupt delivery the settings ask for refused; 7 the registers not mapped; 8 no DMA adapter or memory; 9 the interrupt not connected; 10 the BIOS hand-off; 11 the controller's halt or reset; 12 capabilities or version refused; 13 another step of the controller's initialisation; 14 other (the code says where: the controller's thread, interrupt mode 4's first interrupt, the test build's `RdcUsbQemuStartFailLate`, more controllers than `rdcuehci` serves, its lock, its PCI function, its state's memory).

| xHCI step | Detail | Evidence |
|---|---|---|
| 7 (map) | 8 (`RDCU_SFR_AT_BAR_HIGH`) | Windows cannot map the register window: any address above 4 GB under VMM, one its page tables do not hold on NT (design record 0271, section 3.1; there `rdcuehci` records it too). The BAR fields hold the address refused: on NT the translated one, also where the window starts below 4 GB and ends above it; under VMM the translated one if it is above 4 GB, otherwise the raw one. |
| 14 (other) | 9 (`RDCU_SFR_AT_BRIDGE`) | An upstream bridge has Memory Space Enable clear, or Bus Master Enable clear and the driver could not set it and prove it set (design record 0271, section 4.1). Detail2 holds the PCI bus:device:function in its upper word (8:5:3 bits) and the Command register as last read in its lower word. On NT where the bridge cannot be written (more than one processor, or no proof of processor 0 alone), a failed core start that only lost DMA explains is recorded this way too, in place of the core's step (record 0271, section 4.1, "Where the bridge cannot be written"). |

Both details use the version 2 layout. The Tree renders them from the
common prefix, including when reading version 1. Host cases cover an
unconnectable line in modes 0 through 2 on each Windows family, raw
and translated high BARs on VMM, the legacy host's BME grant and its
exclusion for message delivery, bridge refusals and the resume check.
The host never sets Bus Master Enable itself; on a granting host the core
sets it after HCRST (section 8 and record 0271).
The [host test record](../testing/xhci-start-refusals.md) gives the results.

For a refusal in the controller's initialisation, `rdcuxhci` takes the step from rdc-usb-core's own word of where the initialisation stopped, `XHCI_EXTENSION.InitStep` with `InitStatus` (rdc-usb-core's `xhci.h`): step 7 is the hand-off, 8 and 9 the halt and reset, 4 and 5 the capability checks (HCIVERSION among them), any other is "controller initialisation"; the two codes are those words. `rdcu_hcd_ctl.c` holds the record's copies of those numbers to the core's at compile time. `rdcuehci`'s controller start can fail inside a start Plug and Play saw succeed (its devnode runs with no root hub); that failure is recorded the same way, with the code the driver's own start answer.

For EHCI, the interrupt grant is saved from the start IRP before the coexistence check and before forwarding the start to the lower stack. The first raw interrupt supplies its level or message count and the first translated interrupt supplies its vector. A field whose descriptor is absent is zero. The grant belongs to that start and stays with the FDO, so it is available for early refusals and for deferred takeover. Interrupt capture is independent of picking the register window. The controller still polls.

**When it is written.** The record is written before the start IRP completes, in the PnP start's thread, so no removal can delete the device under it; the one exception is `rdcuehci`'s controller start deferred on 98 SE and ME until Windows' own start has finished (design record 0081), which records its outcome in the driver's worker under the driver's core gate, as that start already reads the settings there, the FDO kept by the gate as for the rest of that start. The failed starts in a row are counted before any registry call, so a failure whose record could not be written still counts. It is overwritten at every failed start. A successful start reads the value and writes the cleared record only over a failure record or a value it does not recognise, so an absent value stays absent. The EHCI driver uses the same clear path when it leaves a controller alone because its type is disabled by `RdcUsbDisableControllers`. No value is ever deleted, because Windows 98's NTKERN exports no `ZwDeleteValueKey`. A key that does not open or a write that fails changes nothing of the start; `rdcuxhci` notes the outcome in its log (`start.sfr`).

**Settings rule.** The value is the driver's own, never a setting: no installation file writes it, and it is listed as self-written in `scripts/settings/exemptions.allow`, with `RdcUsbMode4Refusal`, which `rdcuxhci.sys` also reads back to decide whether to write a cleared record.

## 3. Whether the driver's device stays after a failed start

- **Windows 2000 and later.** When a driver fails `IRP_MN_START_DEVICE`, the PnP manager sends `IRP_MN_REMOVE_DEVICE` to the stack (WDK documentation, `IRP_MN_START_DEVICE` and `IRP_MN_REMOVE_DEVICE`), and the driver deletes its device there; `rdcuxhci.sys`'s own start already says so (`rdcu_hcd_pnp.c`, `hcdStart`). Keeping the device would mean answering the start with success and a failed state, which Device Manager then shows as another problem and which leaves a stack Windows believes started; this record does not do that. The log cannot be read after a failed PnP start there, and the record (section 2) is the route. If rdcuehci's CoreAdd fails, the driver writes the record, opens its door and completes the PnP start with success. The devnode stays started and its door can serve the shared driver log.
- **NT 3.1 to 4.0 under rdc-winwdm.** rdc-winwdm's host follows a failed start with `IRP_MN_REMOVE_DEVICE` (rdc-winwdm's design record 0003, section 3); the record is the route. Whether the Tree finds the driver key there is read from rdc-winwdm's own list of devices; this record does not change that reading.
- **Windows 98 SE and ME.** NTKERN keeps the device object after a failed start and later stops or removes it as CONFIGMG asks; a Windows 98 disable is a stop with no remove, which is why both drivers already keep the door's names from a start to the remove. After a failed start, both drivers now make the names (`HcdDoorControllerFailed`; `rdcuehci`'s `FdoStartFailed`, which opens its door as a stop leaves it), and the Tree opens the door as for any controller, finds the devnode at Code 10, and lists the controller as not started with its log. `rdcuxhci.sys` answers only `IOCTL_RDCU_LOGX` and the driver key's name while the last start failed; every other request returns `STATUS_DEVICE_NOT_READY`, since it would read state no start made. The mark is set after a failed start and cleared only by a start that succeeds, so it stays through a retry. A request admitted in full before a first failed start (a handle kept from an earlier running lifetime) can still meet the failed controller, as it could before this change after a stop; the door's handlers already serve a stopped controller. `rdcuehci.sys`'s door already serves a stopped controller, whose state is the same. This is the repository's own reading of the 98 path: what NTKERN sends after a failed start, and whether the door then opens, were confirmed on 98 SE by the guest reading of section 6 (the door opened and the log read through it after the failed start); 98 ME is not read, and the user documents say the log is shown "where Windows keeps the driver on the controller".
- **Windows 95 under rdc-winwdm.** The same code runs as on 98 SE and ME; whether rdc-winwdm's host removes the device after a failed start is not read here, and a removal deletes the names as usual.

## 4. The USB Tree

- The controller scan, after the doors, adds each devnode whose service is `rdcuxhci` or `rdcuehci`, on PCI, not started, with a driver key, that no door matched; and it marks a controller whose door opened but whose devnode is not started (Code 10 after a failed start, Code 22 disabled) as not started, and reads no ports of it. Such a controller is kept out of every reading of a running controller (its holds, recovery status, queries, the red icon, the restart), which skip it as another driver's. A status that could not be read is taken as running, including when deciding whether to report a door that could not be opened.
- Its tree item reads `<name>  (rdcuxhci)  not started (Code <n>)`, with no root hub, and one child, "Driver log (rdcuxhci)" or "(rdcuehci)". Selecting that item, Save Report and `/report` show `<driver> has not started this controller.`, the record's lines, then `This record may be from an earlier start.` if a record was read (set 0262), and then the log where the door serves it. For a disabled controller (Code 22), the item says it is disabled and reports when its log is unavailable. Any stored record is described as potentially from an earlier start. For other problem codes, if there is no door, the NT paragraph says the log cannot be read while the controller is not started. On Windows 9x it says no door was found for this controller (an older driver, or it did not make its names).
- The Tree reads the start-failure value only for nodes whose service is `rdcuxhci` or `rdcuehci`. A running controller's details also show a failure record that is still there (`rdcuehci`'s controller start that failed inside a started devnode).
- The Tree reads registry values up to 1024 bytes so it can pass longer records to the parser with their full length. The pure half is `tr_sfr_parse`, `tr_sfr_text` and `tr_sfr_step_words` in `src/tree/rdcu_tr_lgx.c`. The maintainers approved the texts (sets 0261 and 0262 of `scripts/arrival-installer/drafts.json`).

## 5. What is not done here

Design record 0262 covers collecting each controller's Device Manager status, resources, record, log and `RDCUINST.LOG` into the Tree's one report (Save Report). The automatic run was removed before release (design record 0262, section 8). The collection includes the shared rdcuehci log under the first controller entry that supplies and writes its body without a cut, including a cut reported for the whole export or for either kind of section rendered as log lines (text or xHCI notes). The writer is identified by its controller index. A reference can omit the name when the writer has no device node. A controller with a failed start can supply that body where its door serves the log. The record does not keep a history: the last failed start's alone.

## 6. Tests

- Host: `test_trlgx`'s `test_sfr_layout`, `test_sfr_steps`, `test_sfr_refusals` and `test_sfr_clear`: records built by the drivers' own builder (`RdcuSfrBuild`, compiled into the test with `RDCU_SFR_BUILDER`) read back field by field, the layout's offsets, every step's words and name, the core's initialisation steps told as steps, a window above 4 GB, a port window, a message interrupt, a test build, a first failure and two in a row, a refusal before the resources, a later driver's step and version, a short value, another magic, version 0, a length below 96, a text with no NUL and a byte not printable, and the builder's rule for writing the cleared record.
- Driver paths on the host: `test_tr` compiles the xHCI controller door's failed-start check and early completion. `test_trlgx` compiles EHCI's start up to the slot join, `CoreAdd`, the failed-start door open and the registry record writer with synthetic kernel, PCI and core calls. It checks the interrupt grant on coexistence refusal and lower start failure, the other early start failures, all `CoreAdd` failure records, line and message grants, incomplete lists, and the disabled-type clear. The host does not run the later start and deferred worker, the IOCTL handlers after the xHCI check, or Windows Plug and Play, actual resource lists, registry access, door opens and log reads. Those need the driver on Windows.
- Tree self-test: render an EHCI grant from a failure record and recognise the cleared state.
- Builds: `rdcuxhci.sys` (x86 and amd64, release and test) and `rdcuehci.sys`, with their import lists unchanged; the USB Tree (32 and 64 bits).
- Test switch in `rdcuehci.sys` (task 12.11-E): its qemu flavour reads `RdcUsbQemuStartFailLate` from the machine-wide key and, for any value but 0, fails the start after the register window is picked and before `CoreEnter` (step 14, detail 3), so it unwinds as the busy refusal does. The release flavour has no such read. Guest (emulator): `tests/guests/ehci/run_ehci.py one --fail-start --tree` on XP and `tests/guests/rig98/run_rig98.py one --controller ich9 --flavour qemu --fail-start --tree` on 98 SE, read through `/report` (`testing/tree-diagnostics-readings.md`).
- Guest (emulator, task 12.11-R): the test build of `rdcuxhci.sys` with `RdcUsbQemuStartFailLate` 1 (`tests/guests/rdcu-nt/guest/RFAIL.REG`; on 2000 and later the rig's `run_rdcu.py --fail-start`, which checks each point below in the guest; on 98 SE `tests/guests/rig98/run_rig98.py --fail-start`; both read the record whole on the host, `tests/guests/rigcore/sfr.py`) on XP and on 98 SE: the controller at Code 10, `RdcUsbStartFailure` in its driver key with step 14 and code 3, the Tree's report listing the controller as not started with the record's lines; on 98 SE the log under its "Driver log" item as well; and after `RdcUsbQemuStartFailLate` is removed and the controller started again, the record cleared (step 0) and the controller listed as running.

## 7. Amendment: version 2 and xHCI initialization evidence

The No Op step reserves word 1. The core leaves its validity bit clear
and Tree skips the word. The host wire fixture also checks version 3
with the version 2 layout.

Version 2 keeps all offsets in the 96-byte version 1 prefix. The earlier
172-byte version 2 layout never shipped. The layout below is version 2.
The 0.1.8.0 Tree accepts the nonzero version and length from 96 through
the available bytes and shows the prefix. The new Tree also reads
version 1 and reads the version 2 blocks from version 2 and later
records when their flags and length permit. Both writers use the same
builder. A cleared version 1 or 2 record can stay in the key.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 96 | Version 1 prefix, section 2 |
| 96 | 32 | Identity DWORDs in order: CAPLENGTH/HCIVERSION, HCSPARAMS1/2/3, HCCPARAMS1/2, DBOFF, RTSOFF |
| 128 | 16 | Four step words |
| 144 | 4 | WaitedUs |
| 148 | 4 | Valid |
| 152 | 4 | Core initialization step |
| 156 | 4 | USB-named Supported Protocol capability count |
| 160 | 4 | Entries stored |
| 164 | 4 | Skipped protocol group count |
| 168 | 4 | Trimmed protocol group count |
| 172 | 128 | Sixteen entries, eight bytes each: raw revision/range word then detail word |

The total is 300 bytes, within the 512-byte budget and Tree's 1024-byte
registry read limit. Flag 0x20 marks the core snapshot at any xHCI
initialization failure. A start refused before the core's initialization
begins carries the flag with step 0 and no valid word. A start the host
ends outside `RdcuCtlStart` carries no flag, also where mode 4's quiet
step had already run the core's first reads. Core record 0112 defines
the validity bits, step words and accounted waits. Tree uses the bit for
each observation and leaves unread values out. In particular HCSPARAMS3
is unread. The report and controller details share the decoded text.

Flag 0x10 marks the port block. The writer takes the preflight evidence
until the post-reset re-parse and its evidence thereafter, including a
partial parse on refusal. Failures before either parse leave this flag
clear. Core record 0111 defines the two words in each entry, including
the advertised PSIC, slot type (zero where unread) and parser outcome.
Only the first sixteen entries are stored. The skipped count also
covers groups past the protocol table limit, which lie after that
prefix. The snapshot's .DEV has its own device report.

On Windows 98 SE and ME the x86 rdcuxhci.sys writes the same value from
HcdCtlSfrRecord. The x86 RDCUTR reads it from the controller's driver key
through the same registry read and parser. The DOS host has no matching
persistent start-failure record. Its next core re-pin owes the pool model
update in core record 0111. A DOS record, if wanted, belongs to that host.

Host checks cover the encoded words and text for the steps in core
record 0112, the five-capability AMD layout, the full size, omitted
observations, a version 1 value and the 0.1.8.0 read rules. The Tree
self-test renders both blocks. Driver start decisions and registry
access follow the paths in sections 2 through 4.

## 8. xHCI Command evidence and guest fault readings

Line delivery clears PCI Interrupt Disable at the existing post-HCRST
step. Ordinary starts preserve BME in host Command writes. The core
alone can set BME on a start granted that operation.

The host reads and records the original Command on VMM and NT 4-class
hosts before the contract starts. The QEMU flavour can clear just BME
before the contract when the start grants BME restoration. It reports
the read-back and makes the core's actual start notes visible on port
E9h for the 98 SE and ME reading. A clear bit stops mastering (PCI Local
Bus 3.0, section 6.2.2). The test switch defaults to off.

The host test models PCI Command and the before-reset and before-enable
steps. It checks the ordinary write's timing and mask, the QEMU write
and read-back, and the unarmed and release paths. The 98 SE and ME rig
arms the switch after checking installation and requires the hook, the
core's clear-BME grant note and a successful start with ports. Its ICH9
core-fault variant uses the existing failed-start report sequence and
checks Code 10 and the controller-initialisation failure record. Host
fixtures alter the log and records to check refusals.
