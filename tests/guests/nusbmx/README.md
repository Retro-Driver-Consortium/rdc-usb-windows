# NUSB storage matrix on Windows 98 SE

Draft rig instructions for task 11.27 and design record 0002, sections 7.4
to 7.7. Each guest run is an emulator reading. The host self-tests use
made-up evidence. The completed guest runs are in
[the test record](../../../docs/testing/nusb-matrix-98se.md).

`run_nusbmx.py` subclasses `matrix/run_matrix.py`'s 9x reading. Its overlay,
set-up start, poller, dialog watcher, QMP device requests, COM1 blocks and
result.json are reused. With the 98 SE CD attached, the leg gives
`E:\WIN98` to the Insert Disk file-location dialog. The base has one
partition at `C:`, so the package disk takes `D:` and the CD takes `E:`.
The set-up start installs the poller and finishes the controller's hardware
wizard. The first subsequent start prepares the selected state. Preparation is followed
by a cold start before classification. Each leg needs its own work folder.

`nusbmx_eval.py` reads the installer's own storage row and `nusb:` lines,
REGEDIT4 exports with rig98's readers, and the inherited E0 checks.
Timestamp prefixes are removed from installer log lines before matching. Missing
blocks or failed reads cannot pass. Exit 0 means every required check passed;
2 means failed or not read; 1 means END was not reached. The inherited record
has `nusbmx_checks`, `nusbmx_verdict`, `nusbmx_leg`,
`nusbmx_case_evidence` and the release 2 exclusion. The ordinary legs and
nusb-after also record `nusbmx_order`. Raw evidence remains
under logs and serial files. A partial reading retains its record and
exits nonzero. Exit 4 means a focused leg lacks a prerequisite or is outside release 1.

## Inputs and commands

Supply host paths as arguments. The Windows folder and scratch folder are
explicit guest DOS paths, without spaces. The base is read only, under a
new qcow2 overlay. `--base` means a clean image for s-clean, s-usb20u and
nusb-after. It means an English NUSB 3.3 image for the other ordinary legs.
The focused cases give their bases below. The base must not be the
matrix's 98se-sl image, which already has another USB stack. Supply the
whole installer package, including rdcumsc and rdcumsio, made as described
in `../installer/README.md`. Pass E0CM.EXE as `--e0cm`. For safe-eject,
composite-storage and uas-fallback, rebuild it from this tree with
`../build-e0cm.cmd`.

Common invocation (replace every placeholder):

```
python tests/guests/nusbmx/run_nusbmx.py --leg LEG --base IMAGE --package PACKAGE --e0cm EXE --work WORK --port PORT --cdrom CD --windows GUEST_WINDOWS --scratch GUEST_SCRATCH
```

The output is WORK/98se. Use a distinct WORK for each invocation. The inherited
poller uses its existing C:\E0 folder. The new helpers take their paths as
arguments. Leave enough space for the overlay and stick. The stick is a new
FAT image with TESTDATA.BIN and a stable serial, E0STICK0001. Replugging that
same image and serial exercises a known disk.

| LEG | Starting base and preparation | Initial expected result |
|---|---|---|
| s-clean | A 98 SE image that never had NUSB; no preparation change | Cleanly absent; rdcumsc staged, disk on rdcumsc/rdcumsio |
| s-nusb33 | English NUSB 3.3 base; no preparation change | Supported and coherent; NUSB kept, front end not staged |
| s-nusb36 | NUSB 3.3 base; add `--nusb-uninstall COMMAND --nusb36 PACKAGE_FILE`; own uninstall, cold start, setup, cold start | Supported and coherent 3.6; NUSB kept |
| s-left | NUSB 3.3 base; add `--nusb-uninstall COMMAND`; own uninstall, cold start | NUSB_LEFT; offered unticked; NUSB storage kept |
| p-file | NUSB 3.3 base; delete SYSTEM32\DRIVERS\USBSTOR.SYS and its loose source in OPTIONS\CABS | Unknown or inconsistent; untouched |
| p-inf | NUSB 3.3 base; delete INF\USBNTMAP.INF | Unknown or inconsistent; lone-INF warning; install and update may exit 4 |
| p-rename | NUSB 3.3 base; copy INF\USBSTOR.INF beside it as OEMNUSB.INF | Supported and coherent: identical copies are allowed |
| c-mix | NUSB 3.3 base; replace USBSTOR.SYS with deliberately foreign text bytes | Unknown or inconsistent; untouched |
| c-filter | NUSB 3.3 base; add `--filter-key ENUM_INSTANCE`; install the controller, plug the stick and plant USBNTMAP.SYS,USBCCGP.SYS upper filters on its live Enum instance | Unknown or inconsistent: USBCCGP.SYS is missing on 3.3 |
| s-usb20u | Clean base; REGEDIT creates the USB20U uninstall key alone | Cleanly absent; the key is only a clue; front end staged |

COMMAND is the full command from NUSB 3.3's own uninstall entry, passed as
one quoted host argument. It must run synchronously; do not substitute a
hand deletion of its files. The c-filter Enum instance must match this
stick's serial. The rig installs the xHCI controller with `/nostorage`,
then plugs the stick on the next boot and waits for its first binding
before importing the upper filters.
It repeats the import for the boot and update reads. Before the controller
is installed, the stick cannot enumerate. When it first enumerates, PnP
setup writes the INF's original filter value into the instance key.
The c-filter leg first enumerates the stick during preparation. Its `new`
I/O step reads that established instance.
The classification must show the intended outcome; a base with extra INF
copies preventing p-inf from becoming partial will fail the leg.

The package arguments are checked on the host before any overlay or guest
is started. Only these file names and SHA-256 values identify the packages:

| File | SHA-256 (record 0002 section 7.5) |
|---|---|
| nusb33e.exe | f1f30a800cf6013eb6f18db775d88e777ddc3924622e6560edd2dcd7b53698d3 |
| nusb36e.exe | 42b13ce440cc6528600a7b085226050d855c50199ecde6cbd6f31cbf83a69621 |

No package, extracted file or third-party listing is tracked. A supplied
package is copied only to the run's medium. `--nusb33 PACKAGE_FILE` is
required with `--order after`; when supplied elsewhere its hash is checked
too. The already installed 3.3 base does not need its setup package.

The watcher answers the NUSB licence page with Alt+Y during setup. The
3.6 leg waits for its setup process and then shuts down for a cold start. If
the watcher cannot finish setup, the leg is incomplete, never a pass. For
s-nusb36 use `--base-nusb36 PREPARED_IMAGE` instead: this must have been made
by 3.3's own uninstall, a restart, nusb36e.exe, and a restart. In that mode
`--base` remains a required argument but the prepared image is used as the
overlay's base; neither setup nor uninstall is rerun. Keep the preparation's
evidence beside the reading. This fallback makes no claim that unattended
setup is impossible.

For the older classification-only sequence, run s-clean with the common arguments plus
`--order after --nusb33 PACKAGE_FILE`. It installs this project, restarts,
starts nusb33e.exe without `start /w` and lets setup restart Windows. The
phase marker advances to `/list` on the next start. The initial clean
classification and installation, the later classification and the hash of
NUSB's USBSTOR.SYS after the restart are required. The later
classification is recorded as observed; no specific drift policy or
migration is asserted. This order stops there and does not run the ordinary
update/uninstall sequence.

## Focused legs

These legs use the same overlay, install and serial capture. Their checks
cover the named case on one base.

| Leg | Base and prerequisites | Required evidence |
|---|---|---|
| nusb-after | Clean 98 SE. Supply `--nusb33 PACKAGE_FILE` or `--nusb36 PACKAGE_FILE` (the 3.6 setup from a clean base is unread). | Clean classification and RDC storage staged. The same stick reads and writes on RDC before NUSB setup and reads and writes after the restart. `/list` reads the chosen profile's complete storage and USB 2.0 files and the USBSTOR.SYS hash. It reports coherent NUSB when NUSB owns both devnodes or the inconsistent state with an unrecorded RDC binding when RDC still owns both. The row and read-only log are checked, along with both host readbacks. |
| composite-storage | Clean 98 SE, the 98 SE installation CD, rebuilt E0CM.EXE and the `usb-storage-kbd` model with the `display` property. | One serialled configuration with Bulk-Only storage and a boot keyboard. Require RDC storage binding, guest I/O, host readback and a key received by Windows and seen on that device's HID endpoint. |
| uas-fallback | NUSB 3.3 with no UAS driver installed, the dual-protocol StoreJet model build and a plain release package with USB Tree. | USB Tree reports forced Bulk-Only for the StoreJet on SuperSpeed port 3. The capture shows Bulk-Only I/O at alternate 0. NUSB serves the disk and remains coherent. |
| safe-eject | NUSB 3.3, rebuilt E0CM.EXE and a package with `tools\rdcutree\RDCUTR32.EXE`. | Windows stops the USB stick through USB Tree's `/eject` and reports that it can be unplugged. The volume and active binding are gone before QMP detaches the still-connected model. Replugging must rebind it to NUSB, with guest compares and host readback of both writes. |

For uas-fallback, "bridge" means the RDC xHCI bus's transport choice
between UAS and Bulk-Only, as exercised in design record 0002, section 7.4,
and described in roadmap task 5.3. Use an installer built with
`INST_CARRIES_UAS=0` in this tree and build into an empty destination with
`make_pkg.py --inst-dir INSTALLER --flavour release`. The packager reads
that declaration to select the UAS files.
Preflight keeps the entire UAS set (`rdcuas.sys`, `rdcuas.inf`,
`rdcuasio.pdr` and `rdcuasio.inf`) out of `98-me` so the leg
exercises only the Bulk-Only path. This leg uses the dedicated build
with the flag cleared. Ordinary task 11.30 packages carry the pair.
The leg imports `RdcUsbForceBulkOnly=1` into the overlay's machine-wide
key after installation and before hotplug. The setting is needed because
the bus chooses the transport before class-driver binding, independently
of whether the UAS driver is installed. The controller uses
`p2=4,p3=4` as in the UASP rig. QMP identifies the model and reports
5000 Mb/s on connector 3. Its capture must show Bulk-Only alternate 0
and UAS alternate 1 on the same interface. The host checks that it was
configured at alternate 0 without a successful switch to another
alternate and saw successful Bulk-Only READ(10) and WRITE(10).
After guest I/O, `RDCUTR32 /report` sends the release driver's transport
decision on COM1 in the `transport` log block. The evaluator joins USB
Tree's detail lines prefixed with `| ` within each device block to read
the wrapped Transport field. The port 3 entry with the fixture's serial
must say that Bulk-Only was chosen because
`RdcUsbForceBulkOnly` is set. The started StoreJet BOT instance must
parent the USBSTOR port-driver node and that node must parent the started
disk. The guest file compare and host readback must match and
the subsequent `/list` must exit 0 and classify NUSB as coherent.
Task 11.26-R owns the reading of UAS I/O and the UAS IOS path.

Composite-storage needs the build with `usb-storage-kbd` from the
combined fixture in [design record 0098](../../../docs/design/0098-composite-storage-fixture.md).
The build entry point is
[tests/qemu/README.md](../../qemu/README.md). The fixture connects
at port 3 on the USB 2.0 profile
and presents storage on interface 0 and the keyboard on interface 1.
On the clean base, the RDC bus driver supplies and binds its own
composite parent through `USB\RDCUXHCI_COMPOSITE` in
`src/wdm/rdcuxhci.inf`. The fixture keyboard is bound to the VGA console,
so the unbound setup keys go to PS/2. The watcher identifies the HID opening
page and follows the search choice and search options pages before changing
the HID search options. If the page still calls for the same key after
two fresh matching looks, the watcher retries that key once. The storage
wizard uses the ordinary page-by-page Enter handling. The CD's source folder is available to the copy prompts. Once storage readiness
and guest I/O are complete, E0CM opens the input box and reports when its
edit field has focus. The runner sends the test key to the bound USB
keyboard and submits the box with PS/2 Enter. The guest input check and
the key's interrupt report on endpoint `0x83` must both pass.

Both capture legs allow up to ten minutes for first-install PnP and the
test volume. E0CM waits for the setup dialogs to close, follows the live
Configuration Manager links from the fixture's USB instance through the
started port-driver and disk nodes, and reads their Enum driver links and
class keys. Composite-storage also requires the started composite parent
and HID interface. Two consecutive matching walks with the same readable
`TESTDATA.BIN` volume produce one `live-composite` or `live-fallback`
block before the copy. The copy uses that drive letter. A timeout records
the pending requirement and leaves binding evidence incomplete. A complete
linked snapshot with different driver files fails the binding check.

For either capture leg, deploy `tests/guests/w2k-stick/run_stick.py` with
the rig and keep the model build's runtime DLLs and `qemu-img.exe` with
QEMU. Pass its executable as `--qemu` or use `NUSBMX_UAS_QEMU` or
`NUSBMX_COMPOSITE_QEMU`, respectively. Pass `--qemu-bios` if firmware
is outside the `pc-bios` directory beside the executable. Exit 4 is
returned before an overlay is made if the model executable or its runtime
files are missing, the model lacks a required property, or the decoder lacks
the packet-reading interface the leg uses.

Safe-eject passes the fixture's serial to E0CM. E0CM finds the unique USB
device instance with that serial, skipping composite interface instances,
and passes its full instance ID directly to the
Tree with a file handle for its output. The guest sends the Tree's exit
code and output on COM1. The run keeps the confirmation screenshot,
the stopped binding snapshot and the before/after QMP detach observations.

The capture and native eject paths still need their Windows 98 SE readings.
The capture readings must confirm wizard completion, INF selection for the
composite storage function, the live readiness gate, and I/O on the
selected volume. The composite reading also owes the guest key receipt.
The 3.6 setup route previously read starts with 3.3's own uninstall.
The nusb-after leg reads the classifier and live storage owner after
the second install. The drift record and the migration offer are release 2.

## Ordinary leg sequence

1. Prepare the state on the overlay and restart. Read `/list`, including
   the storage row and classifier inputs/outcome, then run `/yes`.
2. Restart; read `/list`; plug the new stick, write and compare byte for
   byte, export Enum, class keys and dynamic status, and list INF\OTHER and
   SYSTEM\IOSUBSYS. Unplug and replug the same stick, compare again.
3. Start the large copy in another window; require its running marker at
   the QMP unplug when storage serves the disk. Cold start, plug usb-hub
   and the same stick behind it; compare again. This is the reconnect after
   the interrupted transfer, across a restart as the existing 9x matrix
   does to avoid repeated disk-error dialogs.
4. Restart, plug the stick at the root and compare; run the same install
   again as the update, then `/list` and another state snapshot. The outcome
   must equal the original outcome and the storage binding must equal the
   restart binding. This is not a remembered-mode test.
5. Run `/uninstall /yes`, restart, plug the stick and read `/list` and the
   state again. Removing the xHCI controller driver leaves no live stick
   binding. For c-filter, the absent device drops out of the final
   classification and the NUSB files read coherent. Compare every initially
   hashed NUSB file with the final hashes, including effective INF copies.
   For 3.3,
   Windows' own USB 1.1 files are excluded; on clean bases there is no NUSB
   byte-preservation claim. Files outside the classifier's table are not
   hashed by this rig. Host readback of RAND1/2/3 checks the new, known and
   hub writes against the source SHA-256.

For partial and conflicting states the binding is read as NUSB, RDC or none;
I/O is required where a started storage binding serves the disk. A missing
binding read fails; it is not treated as no driver. Negative states are not
repaired by the rig. USB20U alone follows section 7.5 rule 1, identical
renamed INFs rule 2, partial/foreign bytes rule 3, and the missing-filter
case sections 7.5 rule 3 and 7.6. The LEFT case follows question 68.

## Section 7.4 case table

### Release 1 gates (task 11.27)

This table lists the release 1 cases of section 7.4.
The ordinary storage-use rows apply where a driver serves the disk.
Passing emulator readings are recorded in the
[Windows 98 SE test record](../../../docs/testing/nusb-matrix-98se.md).

| Case | Disposition |
|---|---|
| English 3.3 already installed | leg s-nusb33 |
| English 3.6 already installed, reached from 3.3 | leg s-nusb36 |
| Second language of 3.3 | not read: no package held |
| Second language of 3.6 | not read: no package held |
| Clean absence | leg s-clean |
| Own uninstall leftovers, fourth outcome | leg s-left |
| One storage file missing | leg p-file |
| One storage INF missing | leg p-inf |
| Renamed identical INF copy | leg p-rename |
| Two profiles mixed | not read: no differing 3.6 file supplied; their storage SYS files are identical |
| File with another hash | leg c-mix |
| Filter naming a missing file | leg c-filter |
| USB20U key alone | leg s-usb20u |
| NUSB before this project, 3.3 | leg s-nusb33 |
| NUSB before this project, 3.6 | leg s-nusb36 |
| Install on every release 1 branch | leg s-clean, s-nusb33, s-nusb36, s-left, p-file, p-inf, p-rename, c-mix, c-filter, s-usb20u |
| Update, same outcome and binding | leg s-clean, s-nusb33, s-nusb36, s-left, p-file, p-inf, p-rename, c-mix, c-filter, s-usb20u |
| Uninstall, NUSB hashes kept | leg s-clean, s-nusb33, s-nusb36, s-left, p-file, p-inf, p-rename, c-mix, c-filter, s-usb20u |
| New disk on each branch | leg s-clean, s-nusb33, s-nusb36, s-left, p-file, p-inf, p-rename, c-mix, c-filter, s-usb20u |
| Known disk on each branch | leg s-clean, s-nusb33, s-nusb36, s-left, p-file, p-inf, p-rename, c-mix, c-filter, s-usb20u |
| Behind usb-hub on each branch | leg s-clean, s-nusb33, s-nusb36, s-left, p-file, p-inf, p-rename, c-mix, c-filter, s-usb20u |
| Composite storage | Passed once on a clean base with `usb-storage-kbd` (`composite-storage-r9`). |
| Composite storage on each branch | Clean base read. Other serving branches remain unread. |
| Bulk-Only on each branch | leg s-clean, s-nusb33, s-nusb36, s-left, p-file, p-inf, p-rename, c-mix, c-filter, s-usb20u |
| UAS falling back to Bulk-Only | Passed once on English NUSB 3.3 with the StoreJet model (`uas-fallback-r8`). |
| UAS falling back to Bulk-Only on each branch | English NUSB 3.3 base read. Other serving branches remain unread. |
| Unplug during transfer, reconnect | leg s-clean, s-nusb33, s-nusb36, s-left, p-file, p-inf, p-rename, c-mix, c-filter, s-usb20u |
| Eject | Passed once on English NUSB 3.3 (`safe-eject-r6`). |
| Eject on each branch | English NUSB 3.3 base read. Other serving branches remain unread. |
| Restart on each branch | leg s-clean, s-nusb33, s-nusb36, s-left, p-file, p-inf, p-rename, c-mix, c-filter, s-usb20u |

### Release 2 migration and rollback (tasks 11.23 to 11.25, 11.24-R and 11.25-R)

The reverse-order leg can read installation order today. The migration,
mode retention, drift policy and rollback require the release 2 transaction.

| Case | Disposition |
|---|---|
| NUSB after this project, English 3.3 or 3.6 | English 3.3 passed once on a clean base (`nusb-after-r6`). English 3.6 remains unread. |
| Reverse order for the second language | not read: no package held |
| Drift and migration offer after either profile | release 2, not read |
| Update with mode remembered | release 2, not read |
| Rollback of a failed migration | task 11.25-R; the runner returns 4 until the release 2 migration transaction is available |
| Migration to this project, then rerun | release 2, not read |
| Reverse migration to NUSB, then rerun | release 2, not read |
| Storage use after migration or reverse migration | release 2, not read |

Device capability check, without booting a guest:

```
qemu-system-i386 -device usb-storage,help
qemu-system-i386 -device usb-uas,help
qemu-system-x86_64 -device usb-uas-storejet,help
qemu-system-x86_64 -device usb-storage-kbd,help
```

usb-storage accepts a block drive and removable/serial properties;
Stock usb-uas offers UAS alone. The StoreJet model comes from a separate
QEMU build and must expose `drive`, `pcap`, `serial` and `attached`.
The composite model must expose `drive`, `pcap`, `serial`, `removable`
and `display` and put both functions at the same USB address.

## Host self-tests

```
python tests/guests/nusbmx/test_nusbmx_eval.py
python -m unittest discover -s tests/guests/installer -p test_ehcibox_eval.py
python -m py_compile tests/guests/nusbmx/run_nusbmx.py tests/guests/nusbmx/nusbmx_eval.py tests/guests/nusbmx/test_nusbmx_eval.py
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check-text.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check-lists.ps1
```

The samples use E0 EXIT, READY, CHECK and LOG-BEGIN/LOG-END's real names,
REGEDIT4 exports and live snapshots, with contrary outcomes, choices,
hashes, status codes and parent links.
On a Windows host with the UCRT64 compiler on PATH, run the guest gate
against scripted Configuration Manager, registry, and volume responses.
Use a fresh scratch folder and run from the repository root.

```powershell
$work = 'X:/scratch/nusbmx-host'
New-Item -ItemType Directory -Force $work
gcc -std=c89 -Wall -Wextra -Wno-cast-function-type -o "$work/test-e0cm-ready.exe" tests/guests/nusbmx/test_e0cm_ready.c -ladvapi32 -luser32
& "$work/test-e0cm-ready.exe" "$work/NXVOL.BAT"
```

This runs the E0CM command with the readiness arguments for both cases
and checks argument count, instance links, driver class data, volume
counts, and stable and changing reads.
The Python test also checks the generated timeout and E0STICK batch
branches. The Windows 98 SE reading of the live APIs and COMMAND.COM is
owed.
