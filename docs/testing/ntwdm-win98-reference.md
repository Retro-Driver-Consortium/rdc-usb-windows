# The WDM shim's test driver on Windows 98 first edition: the reference readings and the copies made wrong on purpose

What was read of design record 0013's reference readings on Windows 98 first edition (its section 13; roadmap task 15.3): the shim's test driver `rdcuwtst.sys` installed with the Add New Hardware wizard and taken through start, orderly removal, refused removal, removal with no query, shutdown, start with the system and restart; then device power requests asked by the test driver, 50 removals with eight requests asked at each and 100 removals with none; then six copies of the test driver made wrong on purpose (`tests/guests/ntwdm/wtbad.py`), each put in place of the test driver's file and the device found again, so that what Windows 98's own loader does with each stands beside what the shim's loader does with it (record 0013, section 4: no check stricter than Windows 98's). Every reading here is an emulator reading, in QEMU 11.1.0, single unless it says otherwise; nothing was read on a real machine. The Windows 98 SE reference and the shim's NT readings are in the shim's own test record, `rdcu-ntwdm-shim.md`, which comes with the shim's code.

## Results

- **The order of requests is Windows 98 SE's.** At the install and at each start with the system: `DriverEntry`, `AddDevice`, `IRP_MN_FILTER_RESOURCE_REQUIREMENTS` (no list), `IRP_MN_START_DEVICE` (raw and translated lists, one full descriptor each), `IRP_MN_QUERY_CAPABILITIES`, `IRP_MN_QUERY_PNP_DEVICE_STATE`, `IRP_MN_QUERY_DEVICE_RELATIONS` (bus relations); each arriving with `STATUS_NOT_SUPPORTED` in it, at PASSIVE_LEVEL. An orderly removal is `IRP_MN_QUERY_REMOVE_DEVICE` then `IRP_MN_REMOVE_DEVICE` then the unload; a refused query is followed by `IRP_MN_CANCEL_REMOVE_DEVICE`; a removal with no query is `IRP_MN_REMOVE_DEVICE` alone; no surprise-remove request. The device's capabilities as on SE.
- **Shutdown and restart differ from SE in one field.** Both give one `IRP_MN_SET_POWER` for S5 with the action `PowerActionShutdownReset` (5), no `IRP_MN_QUERY_POWER`, then the device D3 request the driver asks for; `PoSetPowerState` returns the state given (4). Windows 98 SE gave action 6 (`PowerActionShutdownOff`) at a shutdown and 5 at a restart. Read at three shutdowns (`SHExitWindowsEx` 1) and one restart (`SHExitWindowsEx` 2), all giving 5.
- **Three answers differ from SE's** (the same test driver's lines): the driver object's extension carries an empty `ServiceKeyName` (SE gave the class key `System\CurrentControlSet\Services\Class\RdcuTest\0000`); the hardware identifier property is 28 bytes, `ROOT\RDCUWTST` with one terminating null (SE gave 30, a multi-string's two); the interface name's number is 1 (SE gave 3; the form is the same).
- **A device power request for D0, asked by the driver of a device in D0, never reaches the device.** `PoRequestPowerIrp` called its completion function at once, inside the call, with success at PASSIVE_LEVEL, and returned `STATUS_PENDING`; no `IRP_MN_SET_POWER` reached the test driver's dispatch. 408 such requests, every one completed so. So the 50 removals "with eight requests in flight" had none in flight on Windows 98 first edition; the shim on NT sends each such request down the stack (its test record). Open question below.
- **50 removals with eight power requests asked at each, and 100 with none**, alternating orderly and without warning, the root enumerated again after each: no failure in 150; each removal followed by the unload and each enumeration by a new `DriverEntry` and start in the order above.
- **The six copies made wrong on purpose:** two refused quietly with the system going on, one refused quietly at the device's enumeration, and three took Windows 98 down. Each, beside the shim's loader:

| Copy | What is wrong | Windows 98 first edition (the root enumerated again) | The shim's loader (`rdcuw_pe.c`, run by `wtpechk`) |
|---|---|---|---|
| `WTBIMP.SYS` | two import names unknown (`PoSetPowerStatx`, `IoIsWdmVersionAvailablx`) | not loaded (no `DriverEntry`, the interface absent); the system goes on; at the next start the device has no driver and Windows starts | checks and relocations pass; refused at the imports, both names logged |
| `WTBMOD.SYS` | an imported module unknown (`HAL.dll` named `HAX.dll`) | not loaded; the system goes on | refused at the imports, all six of the module's names logged |
| `WTBRAW.SYS` | `.data`'s raw data said to run 64 KB past the end of the file | not loaded; the system goes on | refused by the checks: a section outside the file or the image |
| `WTBVIR.SYS` | `.data`'s virtual size 64 KB, past `SizeOfImage` | fatal exception 0E at `0028:C02BEA74` in `VXDLDR(04)+0000143C`, no `DriverEntry`; after a key, Windows went on with its screen not redrawn. At the next start (single, without `-icount`) Windows started and the copy was not loaded | refused by the checks: a section outside the file or the image |
| `WTBNRL.SYS` | no base relocations, `IMAGE_FILE_RELOCS_STRIPPED` set | fatal exception 0E at `0028:F8E38053`, no line from the copy's `DriverEntry`; after a key, Windows went on with its screen not redrawn. At the next three starts: "While initializing device CONFIGMG: Windows protection error", Windows not started | refused at the relocations: no base relocations |
| `WTBNRD.SYS` | no base relocations, the flag clear | fatal exception 0E at `0028:F8E38053`, as `WTBNRL.SYS` | refused at the relocations: no base relocations |

So no check of the shim's loader refuses a copy that Windows 98 first edition runs: the three it refuses at its checks or relocations and Windows 98 does not refuse outright are the three that stop Windows 98 with a fatal exception. The shim refusing them is not stricter than the system in what a driver can rely on (`AGENTS.md`, the rule on refusals; record 0013, section 4).

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | the scripts as committed with this record (`tests/guests/ntwdm/wdm98fe.py`, `win98fe.py`, `wtbad.py`, `wt98ctl.c`, `guest/WFBAD.BAT`, `guest/WFSTEP.BAT`, `wtpechk.c` and `build-wtpechk.cmd`); `tests/guests/ntwdm/wdm98.py` and `tests/guests/rdcu-9x/vm9x.py`, which `wdm98fe.py` imports, as they are in the repository (the readings ran them from the shim's code at `7d2fd77`, byte for byte the same files) |
| The test driver | `RDCUWTST.SYS`, 12,356 bytes, SHA-256 `d94e3a7a42edac4727c56475857310997994e091007dcb9148e81e6b507de66d`, built by `scripts/build-ntwdm.ps1` from the shim's code at `cc7ec50` (the test driver read on Windows 98 SE, with eight power requests held on request; before `368392d`'s race-free hold); `rdcuwtst.inf` SHA-256 `ebe17e626a8b0bfe9eafa67ad6f8be9857a2eaa6b8e3064ef71cd9d88e92c18a`; `RDCUWCTL.EXE` SHA-256 `ca6df75a31877e5b8363e1ad79ef57b6292a60bb6c4c258d4cf41ef587dec57e` |
| The copies | made by `wtbad.py` from that test driver (`python wtbad.py RDCUWTST.SYS OUTDIR`; made again from the same file, the same bytes), 12,356 bytes each, SHA-256: `WTBIMP.SYS` `1339789aa0380c264c5d3d831c660c3b449713987198b37cd05b989f3fa29926`, `WTBMOD.SYS` `400748b06a351c514c71e738adf774da793be1da36df96850aa0b92cd2454f05`, `WTBNRL.SYS` `044db6c53938afcaa8565f4f70738c8d35612cd5265697937e8edbd09008776a`, `WTBNRD.SYS` `23c0754b145dcefba132ad83f05123df475e1a82885ddf32c4333b052226b4cc`, `WTBRAW.SYS` `3923f61ba1e890f2479926ee228c779db3d0991251d15afb79392f206d4f1b12`, `WTBVIR.SYS` `2b7dca1a80191a38648bea03c15d632eeaa2d4fc9cf9e6d3a874303fb5a2e6f8` |
| Stress program | `WT98CTL.EXE` (`build-wt98ctl.cmd`, MSVC 6.0), SHA-256 `22f7271e036bc89ee9da4fe2f6674c771f2aa4f037061ef6bf9dfc6a7632ed72` |
| The shim's loader | `src/ntwdm/rdcuw_pe.c` (the same at `cc7ec50` and in the repository), its check, relocation and import passes run on the host on the test driver and each copy by `tests/guests/ntwdm/wtpechk.c`, which resolves imports against the rows of `src/ntwdm/calls.tsv` as the shim's `RwResolve` does; the test driver passes all three (commands below) |
| Emulator | QEMU 11.1.0, `-icount shift=1` (without it, the image's NDIS stopped Windows with a protection error at one of two starts) |
| Guest | Windows 98 first edition, installed headless by `win98fe.py` from the retail CD's `WIN98` folder: raw disk image SHA-256 `be5c9402386bc7826b1cb6d59ad2a8cf348498f987f5fa0a9c753bb91fc8d490`, read through one fresh qcow2 overlay for all the readings, deleted after |

## How it was read

The machine of `tests/guests/rdcu-9x` (`-machine pc`, Pentium III, 256 MB) with no USB controller and QEMU's `isa-debugcon` at 0xE9, to which the test driver writes every line of its log; the medium (`D:`) a folder through QEMU's `vvfat`; `-icount shift=1`; 300 s given to each start.

**`wdm98fe.py reading`**, wdm98.py's reading with the first edition's waits. Boot b1: the test driver installed with the Add New Hardware wizard by wdm98.py's keys, which fit the first edition: Next; Next; "No, the device isn't in the list"; "No, I want to select the hardware from a list"; Other devices; Have Disk, `D:\`; the one model; Next; Finish. The one difference: Install From Disk opened 30 to 90 s after Have Disk, where wdm98.py waits 5 s, so wdm98fe.py waits 180 s. Then the configuration manager's devnodes (instance `ROOT\RDCUTEST\0000`); the log; an orderly removal; the root enumerated again; a query-remove refused by the test driver; a removal with no query; the root enumerated again; the log; a shutdown. Boot b2: the device started with the system; the log. Boot b3: the log. The shutdown of b2 and the restart of b3 were not asked (below); boot b6 asked the restart again.

**`wdm98fe.py more`.** Boot b4: the log; `wt98ctl poreq 8` (eight device power requests for D0, each to be held 300 ms); the log; `wt98ctl stress 50 ROOT\RDCUTEST\0000 8` (50 cycles: eight requests asked, the device removed at once, orderly and without warning alternately, the root enumerated again, the device waited for); `wt98ctl stress 100 ROOT\RDCUTEST\0000 0`. Boots b5, b7 and b8 (`--first 5`, `--tag5`, `--bad`): for each copy, `WFBAD.BAT`: the device removed with no query, the copy put in place of `SYSTEM32\DRIVERS\RDCUWTST.SYS`, the root enumerated again, the test driver's log asked; b5 read `WTBIMP.SYS`, `WTBMOD.SYS` and `WTBNRL.SYS`, b7 `WTBVIR.SYS`, b8 `WTBRAW.SYS` and `WTBNRD.SYS`. After each fatal exception the guest was stopped, booted from the startup menu to "Command prompt only" without `-icount` and the good file copied back (`copy /y`, compared with `fc /b`) before the next boot. Boot b6: the log; a restart.

**The shim's column**, from a clone, with MSVC 6.0 and Python 3, in `tests\guests\ntwdm`, after `scripts/build-ntwdm.ps1` has built the test driver; `RDCU_MSVC6` names the MSVC 6.0 folder, as for `scripts/build-ntwdm.ps1`:

```
set DRV=..\..\..\out\ntwdm\x86\tests\rdcuwtst.sys
python wtbad.py %DRV% OUT
build-wtpechk.cmd %RDCU_MSVC6% OUT
OUT\wtpechk.exe ..\..\..\src\ntwdm\calls.tsv %DRV% OUT\WTBIMP.SYS OUT\WTBMOD.SYS OUT\WTBRAW.SYS OUT\WTBVIR.SYS OUT\WTBNRL.SYS OUT\WTBNRD.SYS
```

`DRV` is the test driver as `scripts/build-ntwdm.ps1` builds it; the output below names it `RDCUWTST.SYS`, as the file was named when read. Built at `cc7ec50` it is the file read here, and the copies are those whose hashes are above; built from later source the bytes differ and each copy carries the same fault. The run printed:

```
calls: 51 rows
RDCUWTST.SYS: check 0 ok; relocate 0 ok; imports 0 ok, not supplied 0; loaded
WTBIMP.SYS:   check 0 ok; relocate 0 ok;
              import not supplied: ntoskrnl.exe!PoSetPowerStatx
              import not supplied: ntoskrnl.exe!IoIsWdmVersionAvailablx
              imports 13 imports not supplied, not supplied 2; refused
WTBMOD.SYS:   check 0 ok; relocate 0 ok;
              import not supplied: HAX.dll!KfLowerIrql, !KeGetCurrentIrql,
              !WRITE_PORT_UCHAR, !KfAcquireSpinLock, !KfReleaseSpinLock, !KfRaiseIrql
              imports 13 imports not supplied, not supplied 6; refused
WTBRAW.SYS:   check 8 a section outside the file or the image; refused
WTBVIR.SYS:   check 8 a section outside the file or the image; refused
WTBNRL.SYS:   check 0 ok; relocate 9 no base relocations; refused
WTBNRD.SYS:   check 0 ok; relocate 9 no base relocations; refused
```

(one line per pass in the program's own output, joined here).

**What did not work as written, and was changed.** Each recorded in `wdm98fe.py`:

1. The first edition's Welcome window opens at every start behind the desktop and takes the focus from the Run box from time to time, so that a typed command lost its first words or went to the Welcome window (whose Register Now opened the registration wizard): b2's shutdown and b3's restart were never asked, and two attempts at boot b4 stopped at their first step. The Welcome window was turned off by hand before b4 (brought in front, "Show this screen each time Windows 98 starts" cleared, closed), and `reading` now does the same at its first start.
2. The Run box under `-icount` took keys typed in its first 6 s as nothing and ran its last command again (a first attempt of b1); `wdm98fe.py` gives it 15 s, types a key each 0.5 s and waits 8 s before Enter.
3. `CHOICE /T` did not time out in the first edition's MS-DOS box (a first attempt of b5); `WFBAD.BAT` waits with a `START /W` of `regedit` instead.
4. 8 s after a stress step ended its box was still busy and not closed, so the next commands' keys went to it in part: b4's last log and its shutdown were not taken. The wait is 30 s now.

## Readings

### The reference order (boots b1 to b3 and b6)

The test driver's log, boot b1 (the self-tests' lines left out; device object addresses as logged):

```
WT 1 DriverEntry path System\CurrentControlSet\Services\Class\RdcuTest\0000
WT 2 wdm 1.0 1 1.10 0 2.0 0
WT 3 driver-object size 168 ext C14C1CA0 name \Driver\rdcuwtst.sys
WT 4 driver-extension service -
WT 6 callback create st C0000034
WT 7 AddDevice pdo C14D9CE8
WT 10 attach lower C14D9CE8 stacksize 2
WT 12 prop desc st 00000000 len 62 RDC WDM shim test device (RDC)
WT 13 prop hwid st 00000000 len 28 ROOT\RDCUWTST
WT 14 prop compat st C0000225 len 0 -
WT 15 prop driverkey st 00000000 len 28 RdcuTest\0000
WT 16 prop pdoname st 00000000 len 24 \Device\U_3
WT 17 prop class st 00000000 len 18 RdcuTest
WT 21 iface st 00000000 name \DosDevices\0000000000000001#{5c1d7a2e-3b9f-4e61-9a0d-52f4c3b8e901}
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
   (the root enumerated again; then the shutdown)
WT 45 POWER minor 00000002 system S5 action 5 ctx 4D505950 st C00000BB irql 0
WT 46 POWER minor 00000002 device D3 action 0 ctx 4D505950 st C00000BB irql 0
WT 47 posetstate prev 00000004
WT 48 poreq-done minor 00000002 D3 st 00000000 irql 0
WT 49 poreq st 00000103
```

Boots b2, b3, b4 and b6 start the device with the system in the same order, `DriverEntry` to `IRP_MN_QUERY_DEVICE_RELATIONS`. Boot b6's restart gave the same five power lines as b1's shutdown, action 5. The two shutdowns asked by hand (`SHExitWindowsEx` 1), after b4's second attempt and in the start before b6, gave them too.

### Power requests and removals (boot b4)

```
WCTL poreq ok 00000008
WCTL stress-cycles ok 00000032
WCTL stress-poreq-asked ok 00000190
WCTL stress-failed ok 00000000
WCTL stress-cycles ok 00000064
WCTL stress-poreq-asked ok 00000000
WCTL stress-failed ok 00000000
```

The test driver's log of `poreq 8` (each completion logged before the request's count, which is logged after the eighth `PoRequestPowerIrp` returned):

```
WT 46 IOCTL 0022240C
WT 47 poreq-done minor 00000002 D0 st 00000000 irql 0
   (seven more the same)
WT 55 poreq asked 00000008
```

Over the boot: 151 `DriverEntry` and start, 150 `IRP_MN_REMOVE_DEVICE` and unloads, 75 `IRP_MN_QUERY_REMOVE_DEVICE`, 408 completions of D0 requests all with success at PASSIVE_LEVEL, no `IRP_MN_SET_POWER` received and no held request passed down.

### The copies (boots b5, b7 and b8)

For each copy the test program's lines were `cm-remove ok`, `cm-reenumerate ok`, then `log err 00000002` (no device interface: the copy did not start) for the three refused quietly, and nothing more for the three that took Windows down, the fatal exception's screen in front. The debug console showed no line of the copy's `DriverEntry` in any of the six. The configuration manager's devnodes after each enumeration, asked through `regedit /e`, were not obtained (the file was not written in the MS-DOS box), so the devnode's problem code for the quietly refused copies is not read.

## Not read

- Windows 2000, record 0013's third reference.
- A power request held at a removal on Windows 98 first edition: none reached the device (above). Windows 98 SE was not asked for power requests.
- The devnode's problem code after each refused copy; Device Manager's view of it.
- A second reading of any step; every step here is single.

## Questions this reading leaves

1. **Shutdown action.** Windows 98 first edition gives `PowerActionShutdownReset` (5) at a shutdown, SE gives `PowerActionShutdownOff` (6). The shim sends SE's (roadmap question 185). Taken under the standing instruction, the recommended option: keep SE's values, the shim's reference being SE, and record the first edition's here; for the maintainers to confirm.
2. **A device power request for the state the device is in.** The first edition completes it at once without sending it down the stack; the shim sends it down (its test record). Taken under the standing instruction, the recommended option: record the difference and leave the shim as it is until Windows 98 SE is read for the same request, since SE is the shim's reference; a design record change follows that reading if SE does the same.
3. **The empty `ServiceKeyName` and the hardware identifier's single null.** The shim gives the service key name and a multi-string, as NT does. Taken under the standing instruction, the recommended option: no change (a driver written for Windows 98 SE and 2000 sees what it sees there); recorded here.
