# The WDM shim below on Windows NT 3.1 to 4.0, its first slice: the reference reading on Windows 98 SE and the shim's readings on NT 4.0, 3.51, 3.5 and 3.1

Code removed: the shim this record is about, `src/ntwdm` (`rdcuwdm.sys`), is no longer in the tree. Roadmap question 492 kept it as history until a later decision; that decision is the maintainers': it goes, rdc-winwdm's WDMHOST now hosting this project's drivers on NT 3.1 to 4.0 (roadmap task 25.9). The test driver `rdcuwtst.sys` and its program `rdcuwctl.exe` (`tests/ntwdm`) stay. The record stays as history; the code is in this repository's history.

What was read of task 15.3's first slice (design record 0013, its questions 132 to 140 answered): first the test driver `rdcuwtst.sys` on Windows 98 SE, whose log of every request it receives is the reference order of start, removal and power; then the same binary hosted by `rdcuwdm.sys` on NT 4.0 SP1 (on one processor and on two), NT 3.51, NT 3.5 and NT 3.1. Every reading here is an emulator reading, in QEMU 11.1.0; each is a single reading unless it says otherwise; nothing was read on a real machine.

## Answer

- **The reference (Windows 98 SE, single):** installed from its INF with the Add New Hardware wizard for a root-enumerated device, the test driver gets, in this order: `DriverEntry`, `AddDevice`, `IRP_MN_FILTER_RESOURCE_REQUIREMENTS` (no list), `IRP_MN_START_DEVICE` (raw and translated resource lists, each with one full descriptor), then `IRP_MN_QUERY_CAPABILITIES`, `IRP_MN_QUERY_PNP_DEVICE_STATE` and `IRP_MN_QUERY_DEVICE_RELATIONS` for its bus relations; each request arrives with `STATUS_NOT_SUPPORTED` in it, at PASSIVE_LEVEL. The same order at the next start with the system. An orderly removal is `IRP_MN_QUERY_REMOVE_DEVICE` then `IRP_MN_REMOVE_DEVICE`, then the driver's unload; a refused query is followed by `IRP_MN_CANCEL_REMOVE_DEVICE`; a removal with no query is `IRP_MN_REMOVE_DEVICE` alone; no surprise-remove request in any of them. At shutdown with the device present: one `IRP_MN_SET_POWER` for S5 with the action `PowerActionShutdownOff` (6), no `IRP_MN_QUERY_POWER`, and the device D3 request the driver asks for; at a restart the same with `PowerActionShutdownReset` (5).
- **The shim sends that order** on NT 4.0, 3.51, 3.5 and 3.1, and NT 4.0 on two processors: the test driver's log of start, orderly removal, refused removal, removal without warning and shutdown is the reference's request for request, with the differences listed below, none of them in the order or the kinds of requests.
- **Loading:** the shim loads at system start with nothing to host and stays loaded; at the first test device it reads the test driver's file, places it in non-paged pool, relocates it, fills its 49 imports from its table of 51 supplied calls and runs its `DriverEntry`, `AddDevice` and start; after the device's last removal it calls the driver's unload and frees the image. 100 plug and unplug cycles per system, the removals alternating orderly and without warning, every one succeeded, and the shim's own pool came back to the same count after them (12,272 bytes in 3 blocks with one device and its driver present, before and after).
- **The 28 calls** of the first set were each reached by the test driver on every NT system and answered as on Windows 98 SE: the spin lock calls at the IRQL they give; `InterlockedIncrement`, `InterlockedDecrement` and `InterlockedExchange` returning 6, 5 and 5 from 5, on `ExInterlockedAddUlong` and `ExInterlockedExchangeUlong` (question 140, (a), confirmed on NT 3.1); `KeTickCount` advancing across a 100 ms timer; `IoIsWdmVersionAvailable` TRUE for 1.0 and FALSE for 1.10 and 2.0; a structured exception raised by `ExRaiseStatus` and caught through `_except_handler3` on all four NT systems.
- **A copy of the test driver made wrong on purpose** (two import names changed by one letter) was refused on every NT system, both names logged, and the system went on; the device stayed with no driver.
- **Windows 98 SE itself** stopped with a fatal exception in NTKERN when the test driver raised a structured exception with `ExRaiseStatus` inside a `__try` (single reading); the test driver raises one only when the test program asks, on NT.
- **Not read in this slice:** Windows 98 first edition and Windows 2000 (the record's other references); Windows 98's refusals of malformed copies; contention on two processors and two devices at once (reading 5's second half, reading 7's); a device deleted with a handle open (reading 9); the 100 cycles on Windows 98.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/shim`: `src/ntwdm`, `tests/ntwdm` and `tests/guests/ntwdm` as committed with this record |
| The shim read | `RDCUWDM.SYS`, the test build (`out/ntwdm/x86/qemu`), 43,460 bytes, SHA-256 `7556779922af14a0a0a259bb5ba827899cd7482e841d76658ea240956521848c`, built by `scripts/build-ntwdm.ps1` (MSVC 6.0, NT 4.0 DDK), no compiler warning but C4276 on `KeGetCurrentIrql`'s declaration in the kit; 56 imports, within `scripts/imports/rdcuwdm.sys-x86.allow`, each exported by NT 3.1, 3.5, 3.51 and 4.0 SP1 (`tests/guests/nt/checkexports.py`). The release build of the same source, not read in a guest: 43,460 bytes, the same 56 imports |
| The test driver | `RDCUWTST.SYS`, 11,818 bytes, SHA-256 `488eef86a9a83590353a02adc3ae4c01b2652992b2688896c70eae3e7039c11a`, the same file on Windows 98 SE and on every NT system; built by `scripts/build-ntwdm.ps1` with the Windows 2000 DDK's w2k x86 free environment and MSVC 6.0; 49 imports, within `scripts/imports/rdcuwtst.sys-x86.allow`, each a name Windows 98 first edition gives WDM drivers (`docs/gap-analysis/wdm98se.csv`) and each a row of `src/ntwdm/calls.tsv` |
| `rdcuwtst.inf` | as tracked, `DriverVer` stamped; the copy read SHA-256 `1a271c66f043314694c589dc27f3531852b5c32aeba51664adbb894d9f178367` |
| Test program | `RDCUWCTL.EXE`, 5,120 bytes: on Windows 98 SE SHA-256 `4dad3856d7b14937d369dbbba4f1385ff67884db8a845869eaed438ac14dfad7`; on NT `abca13f79472856e0e1cdc0f1ceceddc5f394e4d4fb3b5bc135d435741067181`, the same source with `ilog` added; 13 imports of `kernel32.dll` and `advapi32.dll`, each exported by the four NT systems. `ntsvc.exe` (`tests/guests/nt/firstimage`), 5,632 bytes, SHA-256 `e73fdc23a0f5d8406259b63927759d3349c0f80c70643f3fdd665ca9ec84ae82` |
| Emulator | QEMU 11.1.0 |
| Guests | Windows 98 SE: xHCI98's installed image `win98-clean.qcow2` (SHA-256 `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee`), read through a fresh qcow2 overlay. NT 3.1, 3.5, 3.51 and 4.0 SP1: the installed disks of the earlier records, each through a fresh overlay; NT 4.0 on two processors: an overlay of the multiprocessor overlay `lifecycle.py mpkernel` prepared for `docs/testing/rdcu-nt-lifecycle.md`. No installed disk or image was written; every overlay was deleted after |

## How it was read

**Windows 98 SE** (`tests/guests/ntwdm/wdm98.py reading`): the machine of `tests/guests/rdcu-9x` (`-machine pc`, Pentium III, 256 MB), with no USB controller and QEMU's `isa-debugcon` at port 0xE9, to which the test driver writes every line of its log; the medium (`D:`) a folder through QEMU's `vvfat`. Boot 1: the test program copied; the test driver installed with the Add New Hardware wizard (Next; Next; "No, the device isn't in the list"; "No, I want to select the hardware from a list"; Other devices; Have Disk, `D:\`; the one model; Next; Finish), which loads and starts it at once; the configuration manager's devnodes dumped (`WTDIAG.BAT`), the device's instance `ROOT\RDCUTEST\0000`; then with `rdcuwctl.exe`: the log; an orderly removal (`CM_Query_Remove_SubTree` and `CM_Remove_SubTree` of `cfgmgr32.dll`, the calls of Device Manager's removal without its deleting the device's entries); the root enumerated again (`CM_Reenumerate_DevNode`), which finds and starts the device again; the next query-remove refused by the test driver; a removal with no query; the root enumerated again; the log; a shutdown (`SHExitWindowsEx` 1). Boot 2: the device started with the system; the log; a shutdown. Boot 3: the log; a restart (`SHExitWindowsEx` 2). The registry entries a `.reg` file wrote were not used: on Windows 98 SE, `regedit /s` wrote the device's `Class` and description under `Enum\Root` but not its `HardwareID` and `Driver` values, and no driver loaded (two readings); the wizard was used instead.

**NT** (`tests/guests/ntwdm/wdmnt.py read`): the machine of `tests/guests/nt` (`ntvm.py`: `-machine pc`, 64 MB, the system's processor; NT 3.51 with `-icount` and its waits three times as long; NT 3.5 with its CD on the NCR 53C810), with no USB controller and `isa-debugcon` at 0xE9, to which the shim (its `RdcUsbDebugPort` 0xE9) and the test driver both write. The floppy holds the shim, the test driver, the wrong copy `rdcuwbad.sys`, `rdcuwctl.exe`, `ntsvc.exe` and `wn.cmd`. Boot 1: `wn inst` (the files copied; the service `rdcuwdm` created with `ntsvc` and made system start; `RdcUsbDebugPort`; the test driver's installation, the values of `tests/ntwdm/rdcuwtst.reg`, and the wrong copy's, written with `rdcuwctl regsz` and `regdw`); a restart. Boot 2: `wn chk 1` (the service's state, the shim's counts and log); `wn plug 1` (a test device `ROOT\RDCUWTST`; the test driver's log through its own name and through its device interface); `wn steps` (an orderly removal refused by the test driver, one accepted, a device plugged again and removed without warning, a device plugged again, the self-tests with a structured exception); `wn bad` (a device `ROOT\RDCUWBAD`); `wn cyc 100`; `wn chk 2`; a shutdown with the device present. Boot 3: `wn chk 3`; a shutdown.

## Readings

### The reference: Windows 98 SE (single)

The test driver's log, debug console, boot 1 (the self-tests' lines left out):

```
WT 1 DriverEntry path System\CurrentControlSet\Services\Class\RdcuTest\0000
WT 2 wdm 1.0 1 1.10 0 2.0 0
WT 3 driver-object size 168 ext C14D6280 name \Driver\rdcuwtst.sys
WT 4 driver-extension service System\CurrentControlSet\Services\Class\RdcuTest\0000
WT 6 callback create st C0000034
WT 7 AddDevice pdo C14D3158
WT 10 attach lower C14D3158 stacksize 2
WT 12 prop desc st 00000000 len 62 RDC WDM shim test device (RDC)
WT 13 prop hwid st 00000000 len 30 ROOT\RDCUWTST
WT 14 prop compat st C0000225 len 0 -
WT 15 prop driverkey st 00000000 len 28 RdcuTest\0000
WT 16 prop pdoname st 00000000 len 24 \Device\U_8
WT 17 prop class st 00000000 len 18 RdcuTest
WT 18 devkey device st 00000000
WT 20 devkey driver st 00000000
WT 21 iface st 00000000 name \DosDevices\0000000000000003#{5c1d7a2e-3b9f-4e61-9a0d-52f4c3b8e901}
WT 22 PNP FILTER_RESOURCE_REQUIREMENTS minor 0000000D st C00000BB irql 0 list 00000000 info 00000000
WT 23 PNP START_DEVICE minor 00000000 st C00000BB irql 0 res ... tr ... res-count 1 tr-count 1
WT 24 PNP-done START_DEVICE st 00000000
WT 37 PNP QUERY_CAPABILITIES minor 00000009 st C00000BB irql 0
WT 39 caps size 64 ver 1 removable 1 surpriseok 0 uniqueid 1 address 00000000 ui 00000000 dstate 1 1 1 1 1 1 4 syswake 0 devwake 0
WT 40 PNP QUERY_PNP_DEVICE_STATE minor 00000014 st C00000BB irql 0
WT 41 PNP QUERY_DEVICE_RELATIONS minor 00000007 st C00000BB irql 0 type 0
   (orderly removal)
WT 45 PNP QUERY_REMOVE_DEVICE minor 00000001 st C00000BB irql 0
WT 46 PNP REMOVE_DEVICE minor 00000002 st C00000BB irql 0
WT 50 Unload devices 00000000
   (the root enumerated again: DriverEntry to QUERY_DEVICE_RELATIONS as above)
   (query-remove refused, then removal with no query)
WT 45 PNP QUERY_REMOVE_DEVICE minor 00000001 st C00000BB irql 0
WT 46 query-remove refused 00000001
WT 47 PNP CANCEL_REMOVE_DEVICE minor 00000003 st C00000BB irql 0
WT 49 PNP REMOVE_DEVICE minor 00000002 st C00000BB irql 0
WT 53 Unload devices 00000000
   (shutdown)
WT 45 POWER minor 00000002 system S5 action 6 ctx 4D505950 st C00000BB irql 0
WT 46 POWER minor 00000002 device D3 action 0 ctx 4D505950 st C00000BB irql 0
WT 47 posetstate prev 00000004
WT 48 poreq-done minor 00000002 D3 st 00000000 irql 0
```

The refused query answered `CR_REMOVE_VETOED` (0x17) to the test program. Boot 2 gave the same start order at the system's start and the same shutdown; boot 3's restart gave `system S5 action 5`, the rest as at shutdown. On every start the spin lock was held at IRQL 2, the interlocked calls returned 6, 5, 5 and left 9, and the 100 ms timer's deferred call ran at IRQL 2 with the tick count advanced by 7.

### The shim: NT 4.0 SP1, NT 3.51, NT 3.5, NT 3.1, and NT 4.0 on two processors (single each)

| | NT 4.0 | NT 4.0, 2 processors | NT 3.51 | NT 3.5 | NT 3.1 |
|---|---|---|---|---|---|
| Shim loaded at system start, nothing to host, counts all 0 | yes | yes | yes | yes | yes |
| Test device: driver loaded, added, started in the reference's order | yes | yes | yes | yes | yes |
| Log read through the device interface | yes | yes | yes | yes | yes |
| Orderly removal refused: QUERY_REMOVE, CANCEL_REMOVE, device stays | yes | yes | yes | yes | yes |
| Orderly removal: QUERY_REMOVE, REMOVE, unload, image freed | yes | yes | yes | yes | yes |
| Removal without warning: REMOVE alone, unload | yes | yes | yes | yes | yes |
| Structured exception caught (`seh caught E0570001`) | yes | yes | yes | yes | yes |
| Wrong copy refused, both names logged, device stays | yes | yes | yes | yes | yes |
| 100 cycles, failures | 0 | 0 | 0 | 0 | 0 |
| Shim's pool before and after the cycles (one device and driver present) | 12,272 / 12,272 | 12,272 / 12,272 | 12,272 / 12,272 | 12,272 / 12,272 | 12,272 / 12,272 |
| Shutdown: S5 with action 6, then the driver's D3 request | yes | yes | yes | yes | yes |
| Next boot: shim loaded, counts all 0 | yes | yes | yes | yes | yes |

The shim's own lines, NT 4.0, the first device (debug console):

```
WDM device plugged ROOT\RDCUWTST 00000000
WDM matched ROOT\RDCUWTST
WDM   to service rdcuwtst
WDM loading \SystemRoot\System32\drivers\rdcuwtst.sys
WDM image placed, base rdcuwtst 80534000
WDM image placed, size rdcuwtst 00002B40
WDM DriverEntry returned rdcuwtst 00000000
WDM AddDevice returned 00000000
WDM FILTER_RESOURCE_REQUIREMENTS 00000000
WDM START_DEVICE 00000000
WDM QUERY_CAPABILITIES 00000000
WDM QUERY_PNP_DEVICE_STATE 00000000
WDM QUERY_DEVICE_RELATIONS 00000000
```

and the wrong copy:

```
WDM import not supplied: ntoskrnl.exe!PoSetPowerStatx rdcuwbad
WDM import not supplied: ntoskrnl.exe!IoIsWdmVersionAvailablx rdcuwbad
WDM refused rdcuwbad 0000000D
WDM imports not supplied, count 00000002
```

### The differences from the reference

What the test driver logged on NT, line for line against Windows 98 SE; none is in the order or the kinds of requests:

1. **Its registry path and names:** `\Registry\Machine\System\CurrentControlSet\Services\rdcuwtst`, driver name `\Driver\rdcuwtst`, service key name `rdcuwtst`, where Windows 98 SE gave the class key `System\CurrentControlSet\Services\Class\RdcuTest\0000` for both and `\Driver\rdcuwtst.sys`. The record's section 4 gives the service key, as NT and Windows 2000 give it; roadmap question 186 is which key a hosted driver's parameters are read from.
2. **The device object's name:** `\Device\RdcUsbWdm0` and on, where Windows 98 SE named `\Device\U_8`.
3. **The interface's number:** the shim numbers interfaces from 1 per device; Windows 98 SE gave 3. The form is the same.
4. **The system context word** of the power requests: 0, where Windows 98 SE gave `4D505950`, a value of its own.
5. **The description, class and driver key** on NT come from the hosted driver's service key (`DisplayName`, `Class`) that the installation writes, and the driver key is `RdcuTest\0000`, `0000` the device's number; Windows 98 SE gave the same strings from its own records.

### Changes to the design the reference made

Each entered in design record 0013, section 17: the start order (the record's first image would have sent `IRP_MN_START_DEVICE` alone); no `\Callback\PowerState` made in advance, since Windows 98 SE has none a driver can open without creating it; `PoSetPowerState` returning the state given, which Windows 98 SE did, not the previous one; the shutdown action (roadmap question 185).

## After the fixes

Design record 0013, section 17, "Fixed after reading the code", lists the lifetime and safety defects fixed after the readings above, and question 250 (the shim offers no unload). Read again, single each: NT 4.0 SP1 on two processors (a fresh overlay of the multiprocessor overlay as above) and NT 3.1, with `wdmnt.py read --cycles 100 --stress 50`: after the 100 cycles, 50 more in which the test driver asks for eight device power requests (`IOCTL_RDCUWT_POREQ`) and one wait or wake request (`IOCTL_RDCUWT_WAKE`) with `PoRequestPowerIrp`, and holds each, pending, for 300 ms before it passes it down, so that the removal that follows at once finds all nine in flight, the wait or wake request accepted by the shim but not yet at the device; the removals alternate orderly and without warning. Shim `RDCUWDM.SYS`, the test build, 45,616 bytes, SHA-256 `172c3c58386bc8ddd99fe1fb44e9c2a16d25d06bdfc681ae4e8c30a4c3252fc7`, 52 imports within its list; the test driver, 12,730 bytes, SHA-256 `ad402c1bd1a372c83da27de979171bbcb6f7412424af0e537fcf745012e153e5`, rebuilt with those requests and otherwise the source read on Windows 98 SE; `rdcuwctl.exe`, 5,632 bytes, SHA-256 `58bb91084913e2b0bb23e067a230a8919bfd1223e64ca9660ce78c04eb43e8e6`.

| | NT 4.0, 2 processors | NT 3.1 |
|---|---|---|
| Start, refused and accepted orderly removal, removal without warning, structured exception, wrong copy refused | as before | as before |
| 100 cycles, failures | 0 | 0 |
| 50 cycles with nine power requests held at each removal, failures | 0 | 0 |
| Removals that found requests in flight (the shim's "removal waits for power requests in flight, count 9") | 50 of 50 | 50 of 50 |
| Of the nine, completed before the shim sent `IRP_MN_REMOVE_DEVICE` | 9, in each of the 50 | 9, in each of the 50 |
| The wait or wake request, reaching the device after the removal began | refused, `STATUS_DELETE_PENDING`, 50 of 50 | refused, `STATUS_DELETE_PENDING`, 50 of 50 |
| Power requests sent in the 50 cycles (the shim's count) | 450 | 450 |
| Shim's pool with no device of the test driver's / with one and its driver present, before and after the cycles | 0 / 13,144 | 0 / 13,144 |
| Shutdown: S5 with action 6, the driver's D3 request; next boot's counts | as before, 0 | as before, 0 |

Not read: an image kept for its power requests and unloaded at the last one's completion (in these readings each removal waited for its requests, which gave the pins back before the unload, so no image was kept); the shim's absent unload (`net stop rdcuwdm` was not tried).

Before these readings, the two-processor reading stopped three times in its first or second boot with STOP 0x0000000A in `ntoskrnl.exe` at the same address, 80116EBE, while the command prompt opened and read the floppy (the modules on its screen: the kernel, the HAL, `Fastfat.sys`), twice before the shim was installed and once with it loaded; each time a fresh overlay then ran through. The address and the stack are the system's own with the floppy file system; none of this project's code was on the screen. Not read further.

## After the test driver's hold was made race-free

The test driver's hold of a power request was changed after the readings above (a flag for the first hold's arming, and a counted timer set only under the device's lock; a request held while the timer is set is passed down when the first hold's 300 ms runs out). Read again, single each, with the same command (`wdmnt.py read --cycles 100 --stress 50`), on fresh qcow2 overlays: NT 4.0 SP1 on two processors (an overlay of the prepared multiprocessor overlay, as above) and NT 3.1, the two read side by side. Shim `RDCUWDM.SYS`, the test build, 45,616 bytes, SHA-256 `bf94fb1d7dd76636d7846665fbf2adf74aed6fd1e019bb73aa92349244c17127`, built from the same shim source as the readings before (the file differs only in what the build stamps); the test driver, 12,762 bytes, SHA-256 `cdf0d5499ff3572294ada12dbb39ee70dc033bbe5c3e9049e640a80f9580e0ae`, built by `scripts/build-ntwdm.ps1`; `rdcuwctl.exe`, 5,632 bytes, SHA-256 `d8a7483c6a39a21f9b2e609191c7dcb22514f89dec2987c7f0c2dbb4de4a88f2`.

| | NT 4.0, 2 processors | NT 3.1 |
|---|---|---|
| Start, refused and accepted orderly removal, removal without warning, structured exception, wrong copy refused (both names logged) | as before | as before |
| 100 cycles, failures | 0 | 0 |
| 50 cycles with nine power requests held at each removal, failures | 0 | 0 |
| Removals that found requests in flight (the shim's "removal waits for power requests in flight, count 9") | 50 of 50 | 50 of 50 |
| Of the nine, completed before the shim sent `IRP_MN_REMOVE_DEVICE` | 9, in each of the 50 | 9, in each of the 50 |
| The test driver's "held power requests passed down 9" before each `REMOVE_DEVICE` | 50 of 50 | 50 of 50 |
| The wait or wake request, reaching the device after the removal began | refused, `STATUS_DELETE_PENDING`, 50 of 50 | refused, `STATUS_DELETE_PENDING`, 50 of 50 |
| Power requests sent in the 50 cycles (the shim's count) | 450 | 450 |
| Shim's pool with no device of the test driver's / with one and its driver present, before and after the cycles | 0 / 13,176 | 0 / 13,176 |
| Shutdown: S5 with action 6, the driver's D3 request; next boot's counts | as before, 0 | as before, 0 |
| Stop screen | none | none |

The pool with a device and its driver present is 32 bytes more than in the readings before, the test driver being 32 bytes larger. Neither system stopped, and the two-processor reading, which stopped three times in an earlier series, ran through on its first overlay. Not read: as in the section above, an image kept for its power requests and the shim's absent unload.

## The test driver kept loaded on more than one processor

The test driver's counts do not prove a deferred call of its own has returned, and on more than one processor nothing in WDM 1.0 does (design record 0013, section 17, "Not covered by these", and its question 13, roadmap question 303). The test driver now takes the processor count from the test program (`IOCTL_RDCUWT_RESIDENT`, `rdcuwctl resident`, which `wn plug` sends with `wdmnt.py`'s `--smp` count) and, above 1, clears its unload routine; on one processor it keeps it. Read again, single, on NT 4.0 SP1 on two processors (a fresh qcow2 overlay of the prepared multiprocessor overlay, as above) with `wdmnt.py read --smp 2 --shell explorer --cycles 100 --stress 50`. Shim `RDCUWDM.SYS`, the test build, 45,616 bytes, SHA-256 `6f2e9265297efeef48a94e0ad721bc788e5fd1f019509b417f06377d88839c6b`, the shim source as before; the test driver, 12,954 bytes, SHA-256 `ff59f4b98eb432960cae685bac13f9793d42322eb6b6786f3d1f4ff6b0eeddb4`, built by `scripts/build-ntwdm.ps1`; `rdcuwctl.exe`, 5,632 bytes, SHA-256 `ec1d48bb248ea1f9df69827ff55a8da4210c9e2bf6ca42ea56db188a743dab48`. Two earlier attempts on fresh overlays ran without `--shell explorer`, so the harness never opened a command prompt on NT 4.0's desktop and no step ran; they read nothing and are not counted.

| | NT 4.0, 2 processors |
|---|---|
| The test driver told 2 processors (`resident processors 2`, `resident unload kept 0`) | yes, after the first plug |
| Start, refused and accepted orderly removal, removal without warning, structured exception (`E0570001` caught), wrong copy refused (both names logged) | as before |
| The shim at the test driver's last device gone, in the steps | "driver kept: no DriverUnload rdcuwtst", twice; its image not freed (the one image freed is the refused copy's) |
| 100 cycles, failures | 0 |
| 50 cycles with nine power requests held at each removal, failures | 0 |
| Removals that found requests in flight (the shim's "removal waits for power requests in flight, count 9") | 50 of 50 |
| The test driver's "held power requests passed down 9" | 50 of 50 |
| The wait or wake request, reaching the device after the removal began | refused, `STATUS_DELETE_PENDING`, 50 of 50 |
| Power requests sent in the 50 cycles (the shim's count) | 450 |
| Shim's pool with no device of the test driver's / with one and its driver present, before and after the cycles | 0 / 13,368 |
| Shutdown: S5 with action 6, the driver's D3 request; next boot's counts | as before, 0 |
| Stop screen | none |

The pool with a device and its driver present is 192 bytes more than in the section above, the test driver being 192 bytes larger. The test driver had a device from the end of the steps to shutdown, as in the readings before, so the 150 cycles never brought its devices to none and no unload was due in them; the kept image shows in the steps. Not read: NT 3.1 and the other one-processor systems with this test driver, where it keeps its unload as before; an image kept for its power requests and the shim's absent unload, as above.
