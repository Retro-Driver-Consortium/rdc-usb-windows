# rdcuxhci.sys's step W6 for rdcu_hcd_inj.c, rdcu_hcd_quirk.c and rdcu_hcd_log.c (design record 0060)

Step W6 of design record 0060 for three of its files: each feature's file reaching the core by the xHCI part alone (rdc-usb-core's `src/include/rdcuxhc.h`, with its lists (b) and (c), `scripts/rules/xhci-part-entries.txt` and `xhci-part-state.txt`, and the core's own headers of `src/xhci` that the part names), its names and fields unchanged (questions 1403 and 1404), held by step W1's surface and state checks. And one change of behaviour in the qemu flavour's trace (question 1605). The other files of step W6 are their own steps.

The xHCI part read: rdc-usb-core at `693e4f347d1db446a9875eec782d8fce12b30286`, the commit `src/wdm/core.commit` pins.

## What the three files reach

**The state** (list (c); question 1403). First, `python -I scripts/check-state.py --accesses` as step W1 made it, its accesses of the three files of the kinds `core`, `device`, `pipe` and `transfer` (the core's records; `controller` is this driver's own structure and not the part's) each held to a row of list (c), the list's record names read as the check's kinds (`XHCI_CORE` as `core`, `HCD_USB_DEVICE` as `device`, `HCD_PIPE` as `pipe`, `HCD_XFER` as `transfer`):

| File | Accesses of the core's records | Not on list (c) |
|---|---|---|
| `rdcu_hcd_inj.c` | 327 | 0 |
| `rdcu_hcd_log.c` | 178 | 0 |
| `rdcu_hcd_quirk.c` | 10 | 0 |

That was the inventory of step W1, which did not follow a pointer to a part of the core's state (the three files reach much of it through `PXHCI_EXTENSION ext`, `&hc->Core->Hc` and the like). With the core's parts read as roots (`check-state.py` from `wt/w6b` at `f95ca783`, merged here) and the files held to list (c) by the check itself, `python -I scripts/check-state.py --part-list <list (c)> --file <file>`:

| File | Accesses | Distinct fields | Outside the part |
|---|---|---|---|
| `rdcu_hcd_inj.c` | 1233 | 204 | 6: `Hc.CommandControl`, `Hc.CommandRing`, `Hc.CommandRing.Trbs`, `Hc.CommandTrbPA`, `Hc.CommandType`, `Hc.Quirk.Mode` |
| `rdcu_hcd_quirk.c` | 110 | 37 | 14: `Hc.Quirk.Identity`, `.Matched`, `.Mode`, `.MsiRefused`, `.Norm`, `.On`, `.Outcome`, `.Overridden`, `.PciRevision`, `.Raw`, `.ShutFlushSinkOff`, `.ShutFlushUnacked`, `.ShutFlushes`, `.Why` |
| `rdcu_hcd_log.c` | 306 | 259 | 76: the tolerance's statistics and locations (`Hc.Tol.Stats.*`, `Hc.Tol.RootLoc.*`, `Hc.Tol.HubLoc.*`, `Hc.Tol.Window.Count`), the log ring's words (`Hc.Log` and seven of its fields; `Hc.Log.DebugViewBytes` written where the list says `r`), and 22 other words of the extension it reads for its notes and the counter block (`Hc.CommandsIssued`, `Hc.Signature` among them) |
| The three | 1649 | 489 | 95 (`Hc.Quirk.Mode` in two files) |

Every one of the 95 is a field the check finds only because it now follows the core's parts. As question 1602 decided for such fields, the code and the names are unchanged and they are asked of rdc-usb-core as rows of list (c) (the one written, a `w` added to its row) at the list's next making; the files hold list (c) once that list has them.

**The functions** (list (b) and `rdcuhost.h`; question 1404). `check-surface.py` reads the build's objects, and a lane builds no image, so its count is the batch build's. In its place, a search of the source made as rdc-usb-core's design record 0065 made list (b) for the amd64 objects (its section 3): every name that one of the three files names, directly or through a macro of a header of `src/wdm` or of the core, that a `.c` file of the pinned core's `src/xhci` or `src/common` defines and that no `.c` file of `src/wdm` defines, held to the names of `rdcuhost.h`, `rdcucore.h`, `rdcutypes.h`, `rdcuxhc.h` and list (b):

| File | The core's functions named | Not on the part's lists |
|---|---|---|
| `rdcu_hcd_inj.c` | 104 | 2: `HcdTolNow`, `HcdDrainPending` |
| `rdcu_hcd_quirk.c` | 16 | 1: `HcdSvcConfigSpace` |
| `rdcu_hcd_log.c` | 12 | 0 |

The three were this driver's own definitions when list (b) was made (rdc-usb-windows `4091cf34`, before the cutover) and are the adapter's since step W3 (`src/xhci/xhci_adapt.c`: the tolerance clock's word, the drain asked under the adapter's admission, and the configuration space over `RdcuSvcPciRead` and `RdcuSvcPciWrite`). As question 1601 decided for the names the cutover took to the adapter (seven in the whole image by `check-surface.py` on the batch's objects, these three among them), they keep their names and the files keep calling them: they are asked of rdc-usb-core as rows of list (b) at its next remake of the lists, and the files are not rewritten for them. Step W6 changes no call of the three files.

**The headers.** Each file includes `rdcu_hcd.h`, which includes the part after the core's `xhci_core.h`, and the core's headers of `src/xhci` that declare what it calls (`hcd_svc.h`, `xhci_hw.h`, `xhci_xfer.h`, `xhci_dbg.h`, `xhci_cntrace.h`), as `rdcuxhc.h` says a host of the part does; no include changes.

## The qemu flavour's trace on port 0xE9 (question 1605)

Found under rdc-winwdm on Windows 3.1: the qemu flavour writes each live trace line to port 0xE9 itself (`xhciDbgPortLine`) and then calls `DbgPrint`, which `WINWDM.386` also writes to port 0xE9 (rdc-winwdm's `src/kernel/vxd_plat.c`, `WkPlatDebug`), so every line was there twice. `HcdDbgEmit` now asks `RdcuWsvcDbgSinks` (`rdcu_wsvc_pure.c`) where a line goes: on VMM (`RdcuPlatIsVmm`: 98 SE, ME, and Windows 95 and 3.x under `WINWDM.386`) with the port built, the port line alone; on NT, and while the kernel is not sure (before `RdcuPlatInit`, or with facts that disagree), the port line and then `DbgPrint`, as before; without the port (no build of `src/wdm/sources` has the trace without it: the qemu flavour defines `XHCI_DBG_LIVE` and `XHCI_DBG_E9` together), `DbgPrint` alone. On 98 SE and ME `DbgPrint` goes to NTKERN's debugger output, which the guests' rigs do not read: they read port 0xE9 (`tests/guests/rig98`, `tests/guests/rdcu-9x`). What is given up: a 9x kernel debugger or DebugView on 98 SE or ME no longer shows the qemu flavour's live trace. The log ring's own copy to DebugView (`hcdLogEmit`, `RdcUsbLogDebugView`) is another path and is unchanged. The release flavour builds none of this.

Left as it is, and recorded (question 1605): on NT 3.1 to 4.0 rdc-winwdm's `WDMHOST.SYS` takes the image's `DbgPrint` for its own and writes it to port 0xE9 too (its `src/host/hexport.c`, `WhKernelOverride`; `src/host/hlog.c`, `WhLogV`), so there each line is still on the port twice: the image does not tell NT below 5 from 2000 and later at the trace, and the kernel's debugger keeps its copy on 2000 and later.

## What was run

- `tests/host/test_wsvc.c`, `test_dbg_sinks`: the four cases of the two facts and the sinks' bits. Built with gcc (32 and 64 bits, `-std=c89 -pedantic -Werror`): 471 checks, 0 failures; with MSVC 6.0 (`/W3 /WX /Za`, as `tests/run-host-tests.ps1` builds it): 471 checks, 0 failures. The runner's whole run is the batch's.
- Altered copies of `RdcuWsvcDbgSinks`, each built with gcc with `test_wsvc.c` and each failing it while the unaltered file passes (6 of 6): VMM answered as NT (both sinks, the doubling back), VMM answered with the debugger alone, no sink without the port, NT answered with the port alone, VMM read before the port (the port written in a build without it), and the port's test inverted.
- `rdcu_hcd_log.c`, `rdcu_wsvc_pure.c`, `rdcu_hcd_inj.c` and `rdcu_hcd_quirk.c` compiled alone in the x86 qemu flavour (MSVC 6.0, the Windows 2000 DDK), and the first two in the x86 release and the amd64 qemu and release flavours (the Windows Driver Kit 7.1), with rdc-usb-core at the pinned commit: no error and no diagnostic of the source; the Windows Driver Kit 7.1's compiler gave its command-line warning D9035 (`/Ze` deprecated), of the flags the compile was given, for each amd64 file. No image was linked: that is the batch's.
- `scripts/arrival-wdm/arrival.py check`: 160 files, 0 differences, the trace's region of `rdcu_hcd_log.c` (an insertion of xHCI98's `xhci_dbg.c`'s emission, `permitted-differences.json`) carrying the new `HcdDbgEmit` and its reason; `scripts/refresh-arrival-sha.ps1`: the row of `rdcu_hcd_log.c`, in this lane's fragment.
- `python -I scripts/check-state.py --part-list FILE --file rdcu_hcd_inj.c --file rdcu_hcd_quirk.c --file rdcu_hcd_log.c`, FILE `git -C <rdc-usb-core> show 693e4f347d1db446a9875eec782d8fce12b30286:scripts/rules/xhci-part-state.txt`: self-test ok (139 access cases, 20 list cases, 6 part list cases, 1 header case), then exit 1 with the 95 fields above, each file alone giving its row; this step's change touches no field.
- `python -I scripts/check-irql.py`: the three files' gaps unchanged by this step (`rdcu_hcd_inj.c` 2, `rdcu_hcd_log.c` 8, `rdcu_hcd_quirk.c` 0), which step W9 tags.

Not run: a guest. The change of question 1605 is the qemu flavour's alone and a guest can show it (a line once on port 0xE9 under rdc-winwdm, and on 98 SE as before); it is not read here, and is left to the release round.
