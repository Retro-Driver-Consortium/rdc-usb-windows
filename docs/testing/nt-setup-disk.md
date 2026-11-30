# The NT driver disk and boot piece, host-tested

Design record 0068, sections 3, 6, 7 and 9; roadmap task 19.5; questions 1689 to 1698 and 1761. Host-only: nothing here was read in a guest. This follows [the pure part's first record](ntboot-pure-part.md); its earlier counts and limits stand for that reading.

## What was built and checked

- `rdcuboot.sys` built with MSVC 6.0 and the NT 4.0 DDK, 0 warnings, 1,193,828 bytes. Its inputs were a release-flavour package built elsewhere from this repository's dev. It carries `rdcuxhci.sys`, `rdcuehci.sys`, `rdcuhdu.sys`, `hidclass.sys` and the key list; no storage image was carried in this reading.
- The key list generator, `src/ntboot/rdcukeys.c` with the installer's INF reader `src/installer/rdcu_inst_nt.c`, run on that package's `rdcuxhcw.inf`, `rdcuehcw.inf` and `rdcuhdu.inf`: 313,681 bytes, 11,016 lines, 498 key lines. It mirrors `write_driver` and `write_id` of `rdcu_inst_ntw.c`; this is not a reading of registry writes by the kernel half.
- `check-imports` passed: each import in its list. The list `scripts/imports/rdcuboot.sys-x86.allow` now has 32 rows; `scripts/check-ntboot.py` holds every row to the kernel columns for NT 3.1, 3.5, 3.51 and 4.0 SP1 in `docs/gap-analysis/usbnt-exports.csv`.
- `scripts/check-ntboot.py` passed with the built piece's resources compared byte for byte with that package's files and the key list, its imports checked, and `txtsetup.oem`, `rdcuboot.reg` and the disk checked. Its self-test caught all 11 altered copies.
- `test_ntboot`: 76 checks, 0 failures. The pure part's earlier cases are joined by binary lines and byte conversion, the key-writing decision (late, boot, unknown start; Drivers key absent, present or not known; pending mark), and the candidate host's whole x86 native PE32 image and file bounds.
- `test_ntkeys`: 25 checks, 0 failures, for the generator, using fixtures for the installer's INF reader, the selected ids, values, key-only and deletion entries and the generated output. These fixtures do not establish every value of the package's INFs against a live installer.
- `test_ntinst` gained 13 checks in `test_boot`: the installed boot piece's path and refusal cases, and which recorded entries the uninstall keeps. They test the pure helpers, not a live install or uninstall.
- `RDCUINST.EXE` built with MSVC 6.0 with the NT route changes. On a system with `Services\rdcuboot`, the code replaces the installed piece with the package's without recording that replacement, clears `RdcUsbBootKeysPending` after writing its keys, keeps the hosted drivers' keys on uninstall, and does not write either service's `Start`. This is a code reading, not a system reading.
- `tests/run-host-tests.ps1` in full, with `test_ntkeys` among its suites: 105 suite runs passed (the x86 legs with MSVC 6.0, the amd64 legs with WDK 7.1), 167,519 checks, 0 failures; `tests/test-gather-fragments.py` 28 tests OK, its new case a note to a task that has a reading task.
- `check-settings` passed (215 settings); `check-text` and `check-arrival-sha` passed.

## The disk

`scripts/make-nt-setup-disk.ps1` made a folder from the package above and a `WDMHOST.SYS` built from rdc-winwdm on its branch with the provider, 184,320 bytes. The folder held four files, 1,378,682 bytes: `txtsetup.oem`, `rdcuboot.tag`, `rdcuboot.sys` and `WDMHOST.SYS`. With `-Image`, the 1.44 MB image was written with 78,336 bytes free. A host without the provider name was refused; `-Out` equal to `-Package` was refused.

This is a host reading of the folder and image, not a reading of Setup loading either. Question 1761 removes the requirement that the media fit a floppy; this particular set fits. `[Config.wdmhost]` carries only `BootQuietMs` and `BootWaitMs`; the piece carries the key list. The full list as `[Config]` lines is about 10,500 lines and 1.04 MB. Whether NT 3.1 to 4.0's Setup accepts a section that size is not read; the two DDK samples named in record 0068, section 3.2 state no limit.

## Altered copies

Thirteen copies of `rdcubtp.c` and `rdcukeys.c`, each with one change, built and run against `test_ntboot` and `test_ntkeys`. The unaltered pair passed, 76 and 25 checks respectively. All thirteen altered copies were caught:

| Copy | Change | Result |
|---|---|---|
| 1 | the pending mark ignored at a boot start | 1 failure in `test_ntboot` |
| 2 | an unknown start writes the list | 1 failure in `test_ntboot` |
| 3 | the subsystem not checked | 1 failure in `test_ntboot` |
| 4 | a section's end not checked | 1 failure in `test_ntboot` |
| 5 | the machine not checked | 1 failure in `test_ntboot` |
| 6 | an odd count of binary digits taken | 1 failure in `test_ntboot` |
| 7 | binary bytes reversed | 1 failure in each suite |
| 8 | Function left out | 2 failures in `test_ntkeys` |
| 9 | a deletion written as a value | 4 failures in `test_ntkeys` |
| 10 | an id the boxes leave out listed | 1 failure in `test_ntkeys` |
| 11 | binary bytes written reversed | 2 failures in `test_ntkeys` |
| 12 | a key named twice in a row | 1 failure in `test_ntkeys` |
| 13 | a name with a blank taken | 1 failure in `test_ntkeys` |

## Provider resource lifetime on installed NT 4.0

The single installed NT 4.0 Workstation emulator leg
`final.wininst.wrk2-demand-nt40` used an IDE system disk, ICH9 EHCI,
a USB stick and both services configured at Start=3. The EHCI provider
had SHA-256
`81492c8392468a10d07d00a21ebb4038fd67941cb17fcd4a9076a8864ae29a3e`.
The guest reached the desktop and shut down without Stop 0x50.
The WDMHOST log shows it mapped RDCUEHCI.SYS, RDCUHDU.SYS, HIDCLASS.SYS
and RDCUMSC.SYS from the provider, confirming that the linked .rsrc
remained readable. The desktop demand command found the provider
already started. The rig found no drive letter and could not run its
file checks. The disk class rescan and drive-letter gap is covered by
the storage WDM front end's design record 0029, section 11.3. The
comparison with the stop and the saved evidence are in [issue 0053](../issues/0053-nt40-demand-provider-resource-discard.md).

## What the host checks did not cover

These host checks did not exercise the kernel paths: the provider device and image answers, start-kind lookup, registry writes and their failures, pending mark and retry after an interrupted write, `ConnectMultiplePorts`, either order with the host, its request or checked-path load, the thread and bounded wait, keyboard connection lending and retries, and the log (`DbgPrint` and the service key's `Log`, `REG_SZ`). The pure decisions and built resources do not establish those paths.

The host checks could not establish NT Setup's behaviour with this disk: whether it copies the second driver line, makes and keeps the host boot start, the path it writes, the host loaded by the piece, the devices available after the wait, the keyboard answering Setup, the disk offered as a target, or the installed system's first start.

Later emulator readings and the remaining task 19.5-R work are recorded
in [design record 0068, section 7](../design/0068-nt-text-setup-under-winwdm.md#7-how-it-is-tested).
The prepared disk's BIOS partition layout and MBR code were retained
in the [NT 4.0 Setup readings](nt-bootroute.md#text-mode-setup-onto-a-usb-disk).
