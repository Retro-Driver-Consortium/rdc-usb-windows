# 0001 - xHCI98's bus driver arrives in src/wdm

**Status: Agreed** (maintainers: "Agree, start the arrival"). The arrival starts, by the order of work of section 11. Agreeing the record leaves open the points still open in it, each listed as open in section 13: the placement as the core is adapted (Q3), the quirk names in rdc-usb-core (Q6, in part), the values no INF writes (Q7, in part), the silent install's files (Q12), the INF lines not carried and the helper's lines (Q13), the private request codes (Q16), and of the questions raised since, where the one surviving routine of `hcd_msgnt.c` goes (Q17, in part). A name, placement or choice below that names one of those questions stays a proposal until it is answered.

**Roadmap tasks:** 2.2 and 2.7 to 2.9, and 2.3 as far as an arrival can go (section 3). Task 2.1, the design of the bus driver's request interface, is not here: it waits for task 14.2 (`roadmap.md`, "How the order is reached"). This record only says that xHCI98's request handling arrives as it stands.

**Source read:** xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5` (`044021d01` below), the measure of parity (`roadmap.md`, "The goal"). Read there: the 143 files at the top level of its `src/`, its `docs/contributing/source-files.md` and `architecture.md`, `src/sources` and `src/makefile`, `scripts/build-driver.cmd`, `scripts/build-steps.ps1`, `scripts/import-gate/`, `scripts/inf-gate/`, `test/run-host-tests.cmd` and `scripts/vm-matrix/`. Also read: rdc-usb-core's `AGENTS.md`, `README.md`, `src/include/README.md` and `docs/roadmap.md`. rdc-usb-core is layout only, and its contract with the host side is not settled (its `src/include/README.md`, "Who the contract is for"). Its design records 0002 (the xHCI core: which code it starts from) and 0006 (the host contract, first form) are being revised and are cited here by number, not quoted.

**Since this record was written,** the maintainers decided what it asked in part (`roadmap.md`): the bases of the cores (xHCI98's core for xHCI; WINUSB 1.4's transfer and execution model as the shared foundation, with xHCI98's code behind adapters), how rdc-usb-core is embedded, the licences, the prefix `rdcu`, the shape of the streams interface, the parts that serve only Stor98, and a setting for the xHCI command timeout. Since then they have also decided the names of section 6 as proposed (maintainers: "Accept as proposed"), the names Device Manager shows (6.3), the copyright-holder line (Q10), the build meanwhile (maintainers: "Core files arrive in rdc-usb-core first"; 5.2) and the treatment of values a driver writes itself and reads back (maintainers: "Exemption list, each justified"; 6.2). The record's status stayed Proposed until the maintainers agreed it as a whole. The sections below are brought in line; section 13 marks each question answered or points to the roadmap's open question that carries it.

**Since then** the maintainers agreed the record (maintainers: "Agree, start the arrival") and answered four more of its questions: the version (maintainers: "0.1.0.0, rising to 1.0.0.0 at parity"; Q9), `msi4nt.h` and the message-signalled interrupt of 2000 and XP (maintainers: "No MSI4nt. But OS level MSI from Vista onwards is same policy as xhci98"; Q11, section 7.1), the comments that cite xHCI98's own work (maintainers: "Rewrite on arrival"; Q14, section 7), and inline assembly (maintainers: "Allowed as it stands"; Q15, in part). The interim's renames in rdc-usb-core's copy are no longer a question (5.2). Upstream tags are not cited (`AGENTS.md`, "Maintainers decide"): xHCI98 is named by its repository, its version 3.6.0.0 and its commit.

**Later** the maintainers dropped side by side with xHCI98 (maintainers: "Don't worry about this, users will uninstall their existing xhci98 if they have one."; "Yes, side by side is dropped"): this project is installed on a machine without xHCI98, and running both at once is not supported and not read. The names of section 6 stay as decided; section 6.4 no longer claims that the two run together, reading E6 is removed (10.3), and the date in `DriverVer` gets no special handling (Q18). They also answered the rest of Q15 (maintainers: "Added after arrival, file by file"; section 8, F1) and two parts of Q17: a value `4` of the event-delivery setting is treated as automatic (maintainers: "Treated as automatic"; section 7, change 9), and mode 4's fields stay as reserved (maintainers: "Kept as reserved"; 7.1). Where the one surviving routine of `hcd_msgnt.c` goes stays open, with a proposal (Q17).

This is a design only. No code is written and no file is moved by the record itself; the arrival it describes starts by its section 11.

## 1. What this record settles, and what it leaves open

It proposes:

- where each file at the top level of xHCI98's `src/` goes (section 4);
- how `src/wdm` builds and runs while rdc-usb-core has no code (section 5);
- the names the arriving code takes, distinct from xHCI98's as decided (section 6);
- how "no behaviour beyond xHCI98's" is held (section 7);
- where the arriving code meets the rules of `AGENTS.md` as it stands, and where it does not (section 8);
- what the provenance record gets (section 9), how the arrival is tested (section 10), and the order of work (section 11).

It leaves to the maintainers every question in section 13. It leaves to other records: the request interface (task 2.1), and rdc-usb-core's contract and the form of its xHCI core (rdc-usb-core's records 0002 and 0006; its xHCI core starts from xHCI98's, decided after the comparison: `roadmap.md`, "Decided for every RDC repository"), and the other xHCI98 drivers (`src/cm`, `src/hlpr`, `src/net`, `src/pfw`, `src/uas`, `src/vsd`), which `README.md` places and later records bring.

"As it stands" means here: the files arrive with the content they have at `044021d01`, changed only by the permitted arrival changes listed in section 7: the renames of section 6, the paths the new layout needs, the line endings, comment text, the stated removals (among them interrupt mode 4, section 7.1), and the few others named there. A file whose content straddles the seam is moved whole to one side now and split later, under a follow-up named in section 12.

## 2. The seam, measured

`README.md` plans "`src/hcd_*` ... to `src/wdm`" and rdc-usb-core's `README.md` plans "`src/xhci_*` ... to `src/xhci`" and "to `src/common`". That split is only as clean as the seam between the two groups of files. It was measured, not assumed.

### 2.1 Method

Over each `src/hcd_*.c` and `src/xhci_*.c` at `044021d01`, with comments, string literals and preprocessor lines removed: a function definition is a top-level identifier followed by a parameter list and a body; a call is an identifier followed by `(` inside a body; a kernel function is a name beginning `Ke`, `Io`, `Ex`, `Mm`, `Rtl`, `Zw`, `Ob`, `Ps`, `Hal`, `Po`, `Dbg`, `Interlocked`, `READ_` or `WRITE_` that no file of `src/` defines. Calls a macro hides are not seen. The figures are call sites in the text, not calls at run time.

**How each figure is read again.** The call-graph figures of 2.2 (the 1,365 functions defined in the core and the 1,056 of them declared in a header; the 842 called from the operating-system side, the 837 of those declared in a header, and the 45 core files they lie in; the 3,325 call sites; the 44 functions the core calls back) and the per-file counts of 2.4 were measured by a script that applies the method above. That script is not yet tracked: step 1 of section 11 tracks it in `scripts/`, and these figures are to be reproduced with it then and corrected where it reads otherwise. Until then they stand as measured, not as checkable from a fresh clone. The figures below can be checked by hand now, from a clone of xHCI98:

```
git grep -nE '\b(Ke[A-Z][A-Za-z]*|READ_REGISTER_[A-Z]+|WRITE_REGISTER_[A-Z]+|WRITE_PORT_[A-Z]+|DbgPrint|Interlocked[A-Za-z]+)\s*\(' 044021d01 -- 'src/xhci_*.c'
git grep -nE '#include\s*<(ntddk|wdm)\.h>' 044021d01 -- 'src/xhci*' 'src/hcd*'
git grep -ohE '(\bext->|\bHc\.)[A-Za-z_][A-Za-z0-9_]*' 044021d01 -- 'src/hcd_*.c' | sed -E 's/^(ext->|Hc\.)//' | sort -u | wc -l
git grep -cE '(\bext->|\bHc\.)[A-Za-z_]' 044021d01 -- 'src/hcd_*.c'
```

The first lists the kernel calls of the core files: `xhci_cmd.c`, `xhci_init.c`, `xhci_pci.c` and `xhci_dbg.c`, and also one line of `xhci_log.c` that is a comment naming `KeGetCurrentIrql()` and two lines of `xhci_dbg.c` that are macro definitions, which `git grep` does not tell from calls. The second gives no line. The third gives the 125 distinct fields; the fourth lists the 25 files that reach them, with 847 matches in all (comments included).

### 2.2 Headline figures

| Measure | Figure |
|---|---|
| Files | 32 `hcd_*.c` (66,455 lines), 46 `xhci_*.c` (43,139 lines), 2 `hcd*.h` (4,653), 51 `xhci*.h` (31,350), `msi4nt.h` (7,647) |
| `xhci_*.c` that include `<ntddk.h>` or `<wdm.h>` directly | 0 |
| `xhci_*.c` that include `<ntddk.h>` indirectly | All 46, in the driver build: `xhci_compat.h` line 115 includes it unless `XHCI_HOST_TEST` is defined, and every core file reaches `xhci_compat.h` |
| `xhci_*.c` that call a kernel function directly | 4: `xhci_cmd.c` (4 call sites: `KeAcquireSpinLock`, `KeReleaseSpinLock`, `InterlockedIncrement` twice), `xhci_init.c` (2: `KeStallExecutionProcessor`), `xhci_pci.c` (4: `READ_REGISTER_ULONG`, `WRITE_REGISTER_ULONG`, `KeStallExecutionProcessor` twice), `xhci_dbg.c` (5, and two macros on amd64: `KeRaiseIrql`, `KeLowerIrql`, `KeGetCurrentIrql`, `DbgPrint`, `WRITE_PORT_UCHAR`). `xhci_evt.c`, which xHCI98 lists on its DDK side with these four (2.4), calls no kernel function directly; it calls into `hcd_*.c`, the next row |
| `xhci_*.c` that call into `hcd_*.c` | 4 (`xhci_cmd.c`, `xhci_evt.c`, `xhci_init.c`, `xhci_pci.c`), reaching 44 functions: 9 in `hcd_svc.c`, 20 in `hcd_dev.c` (the `XhciSlot*` and `XhciRootHub*` call-outs `xhci_hw.h` declares), 1 in `hcd_poll.c` (`HcdSvcDoorbell`), 1 in `hcd_ctl.c` (`HcdSvcQemuPsiE460`) and 13 in `hcd_inj.c` (test build only) |
| The services `hcd_svc.h` declares | 28 (13 in every build, 15 in the test build only); `hcd_svc.h` itself includes `xhci.h` |
| Functions defined in `xhci_*.c` | 1,365, of which 1,056 are declared in a header |
| Of those, called from `hcd_*.c` | 842 (837 of them declared in a header), in 45 of the 46 core files: all but `xhci_dbg.c`, which is reached through its macros |
| Call sites from `hcd_*.c` into the core | 3,325 |
| `hcd_*.c` that call no core function | 2: `hcd_entry.c`, `hcd_pool.c` |
| Core headers `hcd.h` includes | 26 `xhci_*.h`, and it embeds the core's `XHCI_EXTENSION` by value (`hcd.h`, `HCD_CONTROLLER.Hc`) |
| Fields of `XHCI_EXTENSION` read or written directly by `hcd_*.c` | 125 distinct fields, in 25 of the 32 files (847 matches of `ext->` and `Hc.`, comments included; the commands of 2.1) |

**What this says.** The core is DDK-free in xHCI98's sense: 42 of the 46 files call no kernel function directly, and every one compiles under `XHCI_HOST_TEST` with no DDK. It is not behind a narrow contract. The operating-system side calls 842 of its functions and reaches into 125 fields of its state; the core calls back 44 functions of the operating-system side, 20 of them outside `hcd_svc.h`. rdc-usb-core's rule, "Nothing under `src/` includes an operating system's header or calls an operating system directly", is met as it stands by 42 files for direct calls, and by none for includes, because of `xhci_compat.h`.

So task 2.3, "the operating-system side reaches the controller only through the contract of rdc-usb-core", cannot be met by an arrival as it stands. The arrival keeps xHCI98's seam (`hcd_svc.h`, `xhci_hw.h`, `xhci.h` and the per-file headers); meeting task 2.3 is follow-up F3 (section 12), after rdc-usb-core's contract exists.

### 2.3 Operating-system concepts inside the DDK-free core

Free of the DDK is not free of Windows. These core files compile without a DDK but decide things that only Windows has:

| File | What of Windows it carries |
|---|---|
| `xhci_usbport.h` | The `usbport.sys` miniport ABI, kept because the transfer engine's input structures and the embedded extension use its types (`source-files.md`, "Headers"); included by `xhci_ctx.c`, `xhci_desc.c`, `xhci_topo.c`, `xhci_cmd.c`, `xhci_evt.c`, `xhci_init.c`, `xhci_pci.c` and `xhci_hw.h` |
| `xhci_pipe.c`, `xhci_pipe.h` | The pure half of URB dispatch, with the USBD status values re-declared as `XHCI_PIPE_USBD_*` (for example `0xC0000004`) |
| `xhci_usbdx.c` | Windows 8's client contract (`GUID_USBD_INTERFACE_V1`, the 0x602 contract) |
| `xhci_silent.c` | The Windows 98 SE and ME silent install |
| `xhci_dname.c` | The `\DosDevices` names (`HCD<n>`, `XHCI98HC<k>`) |
| `xhci_regsrc.c` | Which registry key a value is taken from; `xhci_psw.h` includes `xhci_regsrc.h` |
| `xhci_msg4.c` | The walk of a `CM_RESOURCE_LIST`, for interrupt mode 4 on Windows 2000 to XP x64 |
| `xhci_msi.c`, `xhci_hlpr.c` | MSI on Vista and 7: the requirements list, and the channel to the helper driver |
| `xhci_qry.c`, `xhci_acpi.c` | The answers of the driver's private requests to XHCITR |
| `xhci_func.c`, `xhci_hub.c`, `xhci_xport.c` | Composite splitting, the hub class and the transport choice, with the Windows hardware and instance id strings that follow from them |
| `xhci_inj.c` | The test build's fault injection, pure half |
| `xhci_stream.c` | Includes `xhci98_streams.h`, the bus driver's private request interface to its UAS driver |

### 2.4 Controller logic inside the operating-system side

The other direction. Calls from each `hcd_*.c` to the core's register accessors (`XhciRead*`, `XhciWrite*`, doorbells), its command TRB builders (`XhciTrb*`) and its context builders, with its kernel calls beside them:

| File | Register | TRB builders | Contexts | Core calls | Kernel calls |
|---|---|---|---|---|---|
| `hcd_enum.c` | 44 | 18 | 10 | 579 | 64 |
| `hcd_ctl.c` | 19 | 0 | 0 | 386 | 132 |
| `hcd_inj.c` | 15 | 4 | 2 | 296 | 238 |
| `hcd_susp.c` | 14 | 1 | 2 | 173 | 189 |
| `hcd_poll.c` | 10 | 0 | 0 | 61 | 37 |
| `hcd_cfg.c` | 8 | 8 | 11 | 420 | 26 |
| `hcd_hub.c` | 5 | 1 | 2 | 93 | 13 |
| `hcd_io.c` | 5 | 0 | 0 | 168 | 126 |
| `hcd_msg4.c`, `hcd_retry.c`, `hcd_door.c`, `hcd_power.c`, `hcd_quirk.c`, `hcd_bot.c`, `hcd_dev.c`, `hcd_msgnt.c` | 1 to 4 each | 0 | 0 to 3 | 35 to 105 | 1 to 70 |
| `hcd_strict.c` | 0 | 0 | 3 | 21 | 0 |
| `hcd_sshub.c` | 0 | 0 | 1 | 35 | 1 |

`hcd_strict.c` calls no kernel function at all, and `hcd_sshub.c` and `hcd_retry.c` one each: by content they are core files under an `hcd_` name. `hcd_enum.c`, `hcd_cfg.c` and `hcd_susp.c` issue xHCI commands and write `PORTSC` themselves. xHCI98's own map says the same of the five kept miniport files the other way round: `xhci_pci.c`, `xhci_init.c`, `xhci_evt.c`, `xhci_cmd.c` and `xhci_dbg.c` are listed under "the DDK side" (`source-files.md`).

## 3. Task 2.3 at arrival

The arrival meets this much of task 2.3: every file that handles an IRP is in `src/wdm`, and of the files it places in rdc-usb-core only `xhci_cmd.c` and `xhci_init.c` call a kernel function (6 call sites, section 4.2). It does not meet the rest: the operating-system side still calls the core's functions and fields directly. Task 2.3 stays unticked until F3.

## 4. Placement, file by file

### 4.1 The rule used

A file of `src/xhci_*.c` goes to rdc-usb-core when it calls no kernel function and its decisions are about a controller or USB, not about a Windows interface. A file whose decisions are about a Windows interface (Windows 8's client contract, Windows Setup, PnP resource lists, MSI on Vista, device names, the private requests of Windows tools) comes to `src/wdm`, even though it is DDK-free. `README.md`'s table for `src/hcd_*` is followed as it is. rdc-usb-core's `README.md` places `src/xhci_*` there without naming files; this record proposes that 12 of them come here instead, which changes that table and is for the maintainers (question Q3).

Where a file's dependencies would make the split circular, it stays with what calls it: `xhci_pipe.c` is called by the host suites of `xhci_hub.c`, `xhci_tol.c` and the transfer engine and `xhci_sshub.c` includes `xhci_pipe.h`, so it goes with the core although it carries USBD statuses; `xhci_psw.h` includes `xhci_regsrc.h`, so `xhci_regsrc.c` goes with the core.

### 4.2 `xhci_*.c`

| File | To | Why, and what straddles |
|---|---|---|
| `xhci_mem.c`, `xhci_ring.c`, `xhci_caps.c`, `xhci_port.c`, `xhci_ctx.c`, `xhci_xfer.c`, `xhci_stream.c`, `xhci_link.c`, `xhci_quirk.c`, `xhci_strict.c`, `xhci_stage.c`, `xhci_xpipe.c`, `xhci_xstat.c`, `xhci_own.c`, `xhci_susp.c`, `xhci_poll.c`, `xhci_psw.c`, `xhci_pirq.c` | rdc-usb-core `src/xhci` | Rings, contexts, ports, transfers, streams, capabilities and controller quirks (rdc-usb-core `README.md`). No kernel call. `xhci_stream.c` includes `xhci98_streams.h` (section 2.3); `xhci_psw.c` and `xhci_pirq.c` program chipset devices through accessors the caller supplies |
| `xhci_cmd.c`, `xhci_init.c`, `xhci_evt.c` | rdc-usb-core `src/xhci`, **straddling** | Controller sequence, command engine and event drain. Kernel calls: 4 in `xhci_cmd.c` (its controller lock wrapper and a start epoch), 2 in `xhci_init.c`, none in `xhci_evt.c`; together they call 20 device-layer functions of `hcd_dev.c` and the services. xHCI98 lists them on its DDK side. Where they go first is question Q3; F4 puts their 6 kernel call sites behind services |
| `xhci_enum.c`, `xhci_hub.c`, `xhci_sshub.c`, `xhci_topo.c`, `xhci_desc.c`, `xhci_log.c`, `xhci_snap.c` | rdc-usb-core `src/common` | Enumeration, hub, descriptors, topology, log and snapshot, as rdc-usb-core's `README.md` names them. `xhci_hub.c` also composes the hub PDO's Windows ids and node information answers: straddling, F4 |
| `xhci_tol.c`, `xhci_retry.c` | rdc-usb-core `src/common` | "Tolerance and recovery" (rdc-usb-core `README.md`). Their content is about xHCI: `xhci_tol.c` names xHCI TRB, completion-code and port-register constants 46 times. Whether they belong in `src/xhci` is for rdc-usb-core's comparison |
| `xhci_func.c`, `xhci_bot.c`, `xhci_pipe.c`, `xhci_regsrc.c` | rdc-usb-core `src/common`, **straddling** | USB-level logic with Windows forms inside: composite splitting with Windows id strings; the Bulk-Only machine of the resume keep (a device kind inside the bus); URB dispatch's pure half with USBD statuses; a registry precedence. F4 |
| `xhci_usbdx.c`, `xhci_silent.c`, `xhci_dname.c`, `xhci_msg4.c`, `xhci_msi.c`, `xhci_hlpr.c`, `xhci_qry.c`, `xhci_acpi.c`, `xhci_xport.c`, `xhci_inj.c` | `src/wdm` | DDK-free pure halves of Windows behaviour (section 2.3). `xhci_msg4.c` is not carried (maintainers: "No MSI4nt"; section 7.1). `xhci_hlpr.c` is also compiled into xHCI98's helper and connection manager, which `README.md` also places in `src/wdm`. Decided for `xhci_msi.c` and `xhci_hlpr.c` with their headers (maintainers: "rdc-usb-windows, src/wdm"): they live here, in `src/wdm`, long term; for now they sit in rdc-usb-core's unadapted candidate folder with the other `xhci_*` files, so that the driver builds (5.2), and move to `src/wdm` when the core is adapted (rdc-usb-core's Phase 4). `xhci_inj.c` calls `xhci_caps.c` in the core, which the embedding allows |
| `xhci_pci.c` | `src/wdm` | The only file that touches BAR0 and PCI configuration space: the register accessors and bounded waits the core asks for. These are services in rdc-usb-core's sense; their declarations stay in `xhci_hw.h` |
| `xhci_dbg.c` | `src/wdm` | The test build's trace channel: DbgPrint, the port 0xE9 mirror, x86 inline assembly. Its macros, `xhci_dbg.h`, are used by `xhci_cmd.c`, `xhci_evt.c` and `xhci_init.c` and stay with them |

Count: 21 to rdc-usb-core `src/xhci`, 13 to `src/common`, 12 to `src/wdm`.

### 4.3 `hcd_*.c`

All 32 to `src/wdm`, as `README.md` says. Straddling, by section 2.4: `hcd_enum.c`, `hcd_cfg.c` and `hcd_susp.c` (xHCI commands and port writes), `hcd_strict.c` (no kernel call), `hcd_sshub.c` and `hcd_retry.c` (one kernel call each). They move whole now; F4 moves their controller logic to rdc-usb-core when the contract allows. Not carried (maintainers: "No MSI4nt"; section 7.1): `hcd_msg4.c`, and `hcd_msgnt.c` but for the one routine whose fate is Q17.

### 4.4 Headers

| Header | To | Note |
|---|---|---|
| `hcd.h` | `src/wdm` | The WDM objects; embeds `XHCI_EXTENSION` |
| `hcd_svc.h` | rdc-usb-core `src/include` | As rdc-usb-core's `README.md` says. It declares 28 services but is not the whole of what the core asks: the 20 device-layer call-outs and the register accessors are in `xhci_hw.h` |
| `xhci.h` | rdc-usb-core, whole | rdc-usb-core's `README.md` puts "the public part of `src/xhci.h`" in `src/include`. As it stands it is one file of 9,912 lines and moves whole to `src/xhci`; the split into a public part is F3's |
| `xhci_hw.h` | rdc-usb-core `src/include` | The seam itself: register accessors (implemented in `xhci_pci.c`, here), the core's lifecycle (implemented in the core), the device layer's call-outs (implemented in `hcd_dev.c`, here) |
| `xhci_compat.h` | rdc-usb-core `src/include`, **straddling** | Includes `<ntddk.h>` in the driver build. F6: the core takes its types from this header in every build, as under `XHCI_HOST_TEST`, and the host side includes the DDK |
| `xhci_usbport.h` | rdc-usb-core `src/xhci`, **straddling** | The usbport ABI the core's structures still use. F7 carves it out (xHCI98's own note in `src/sources` says the carve "waits for 26-A.5") |
| `xhci_dbg.h` | rdc-usb-core `src/include` | Macro declarations; empty outside the test build; implemented by `xhci_dbg.c` here |
| `xhci_counters.h`, `xhci_probe.h`, `xhci_vhub.h` | rdc-usb-core, with `xhci.h` | Layouts `XHCI_EXTENSION` embeds. XHCITR's `tr_hcctr.h` follows `xhci_counters.h` name by name. `xhci_vhub.h` is not carried: the virtual hub is not offered, and every `Vhub*` field leaves `XHCI_EXTENSION` with it (`VhubConfig` and `Vhub[]` among them), as the snapshot header's twelve fields of the hub leave the header, which is schema 6 (maintainers: "Remove them"; `roadmap.md`, question 13; rdc-usb-core `candidate/xhci98/README.md`) |
| The headers of the core files of 4.2 (`xhci_xfer.h`, `xhci_desc.h`, `xhci_topo.h`, `xhci_enum.h`, `xhci_link.h`, `xhci_pipe.h`, `xhci_func.h`, `xhci_hub.h`, `xhci_sshub.h`, `xhci_stream.h`, `xhci_bot.h`, `xhci_psw.h`, `xhci_pirq.h`, `xhci_tol.h`, `xhci_retry.h`, `xhci_xstat.h`, `xhci_xpipe.h`, `xhci_stage.h`, `xhci_poll.h`, `xhci_quirk.h`, `xhci_own.h`, `xhci_susp.h`, `xhci_regsrc.h`, `xhci_strict.h`, `xhci_log.h`) | rdc-usb-core, beside their files | |
| The headers of the `src/wdm` files of 4.2 (`xhci_usbdx.h`, `xhci_silent.h`, `xhci_dname.h`, `xhci_msg4.h`, `xhci_msi.h`, `xhci_hlpr.h`, `xhci_qryb.h`, `xhci_acpib.h`, `xhci_xport.h`, `xhci_inj.h`) | `src/wdm` | `xhci_hlpr.h` includes `<ntddk.h>`. `xhci_msg4.h` is not carried (section 7.1) |
| `xhci_cmiso.h` | `src/wdm` | The isolation statement of xHCI98's connection manager, which the bus driver takes at start; shared with the connection manager when it arrives |
| `xhci_version.h`, `xhci_verpk.h`, `xhci_qry.h`, `xhci_acpi.h` | `src/include` | Shared by the driver and the user-mode programs (the Tree reads the query and firmware-table answers and the packed version) |
| `xhci98_xfer.h` | `src/include`, renamed (section 6) | The private transfer-size interface the UAS driver includes; the UAS driver is rdc-usb-class-drivers' |
| `xhci98_streams.h` | rdc-usb-core `src/include` as it stands, **straddling**, renamed | The private streams interface. `architecture.md` says the streams interface is "specified here, used there"; as it stands the core's `xhci_stream.c` includes it. Where it lives is task 2.1's |
| `xhci_cmnet.h` | Not in this record | Not used by the bus driver; arrives with USB4 networking (Phase 10) |
| `msi4nt.h` | Not carried (maintainers: "No MSI4nt"; Q11, answered) | In xHCI98 a vendored single-header library under MIT, compiled into `hcd_msgnt.c` (and into the connection manager's `cm/cm_rirqnt.c`). Here it is neither vendored nor fetched into `external/` (section 7.1) |

### 4.5 Build, install and packaging inputs

| File | To | Note |
|---|---|---|
| `sources`, `makefile` | `src/wdm` | `makefile` unchanged. `sources` keeps its flavours, defines and linker flags; its target name and source paths change (sections 5 and 6) |
| `xhci98.rc` | `src/wdm`, renamed | Version resource (section 6) |
| `xhci98.inf`, `xhci98-amd64.inf` | `src/wdm`, renamed | Section 6; one section is not carried (6.6) |
| `txtsetup.oem`, `txtsetup-amd64.oem` | `src/wdm` | The F6 floppy descriptions; the name `txtsetup.oem` is Windows Setup's and is kept in the package |
| `silent-on.bat`, `silent-off.bat`, `silent.reg`, `silent.vbs` | `src/wdm`, renamed | The 98 SE and ME silent install's user files. Whether they belong to `src/installer` instead, now that setting a value belongs to the script installer (task 11.14), is question Q12 |
| `buildchk*.log`, `buildfre.log`, `obj*` | Not coming | Build output, not tracked by xHCI98 either |
| `cm`, `hlpr`, `net`, `pfw`, `uas`, `vsd`, `stor98` | Not in this record | Placed by `README.md`; `stor98` is not coming, and neither are `vsd` (`S98VSD.VXD`), `cm/stor98cm.h` and the link-state channel, which serve only Stor98 (maintainers: "Not carried") |

## 5. Building meanwhile

### 5.1 The difficulty

rdc-usb-core has no code and its contract is unsettled. Its xHCI core was chosen "core by core, comparison recorded first" (`roadmap.md`, "Decided for every RDC repository"): it starts from xHCI98's core, on WINUSB 1.4's transfer and execution model as the shared foundation, with xHCI98's code behind adapters (rdc-usb-core's records 0002 and 0006). Section 2 shows that the operating-system side builds only against xHCI98's core as it is: 26 of its headers, 842 of its functions, 125 of its fields. Nothing else can stand in for it. So until rdc-usb-core holds that core, `src/wdm` has nothing to build against.

### 5.2 The options

| Option | What it is | Costs |
|---|---|---|
| (a) A mirror | `src/wdm` builds the 34 core files from a git-ignored mirror of xHCI98 at `044021d01` in `external/`, fetched by a script and checked by commit; the build copies them to its output tree and applies the renames of section 6 there | Nothing duplicated in the tree. A fresh clone needs the fetch. The renames inside the core files (the 4 enumerator ids in `xhci_hub.h`, the 15 setting names in `xhci_quirk.h`, the include of `xhci98_streams.h` in `xhci_stream.c`: section 6) must be applied by a tracked script, since the mirror may not change. The source of a binary built so is not in any RDC repository, so no release is cut from it. The switch to rdc-usb-core later changes every include path once |
| (b) A candidate core in rdc-usb-core | The 34 files arrive in rdc-usb-core as it stands, renamed, as xHCI98's candidate for the comparison, in a place that says it is not yet chosen (for example a folder outside its `src/`, so its rule for `src/` holds while two of them still call the kernel and all reach `<ntddk.h>` through `xhci_compat.h`). This repository embeds rdc-usb-core and builds against the candidate | One tracked copy, its renames and provenance recorded once, in the repository the code belongs to; the comparison reads it in place; the embedding (task 0.6) is exercised from the first build. It asks rdc-usb-core's maintainers to take code before the comparison, which their decision may not allow, and a record in rdc-usb-core. If the comparison chooses another core, the operating-system side is ported to it, which is so under every option |
| (c) Wait | Phase 2 starts when rdc-usb-core has chosen its xHCI core and written its contract | Nothing to undo; nothing builds, though code may arrive in any order (maintainers: "Any order, core by core") |
| (d) A vendored copy here | The 34 files in `src/wdm` for the interim | Puts controller logic in this repository against `AGENTS.md` ("Controller logic does not belong here"); listed for completeness, not proposed |

**Decided** (maintainers: "Core files arrive in rdc-usb-core first"; `roadmap.md`, question 11). xHCI98's `xhci_*` files land in rdc-usb-core as they stand, in a folder there marked as the unadapted candidate; its name is rdc-usb-core's to choose, and a proposal for it is recorded there. `src/wdm` builds against them through the sibling checkout (5.3), its build recording the commit of rdc-usb-core it expects (task 0.6). There is one copy, adapted in place later behind the contract: xHCI98's core behind adapters onto WINUSB 1.4's transfer and execution model, by the decision on the cores' bases and rdc-usb-core's records 0002 and 0006. No mirror is used: (a) is not taken. (b) stands, its candidate now the unadapted copy that is later adapted in place rather than a core awaiting a comparison, which is done. (c) no longer applies, and (d) stays excluded. Still open: where the 12 files of 4.2 proposed for `src/wdm`, and the three straddling ones, go as the core is adapted (Q3). Whether the unadapted copy carries the renames of section 6 that lie in core files (the 4 enumerator ids in `xhci_hub.h`, the 15 setting names in `xhci_quirk.h`, the include of `xhci98_streams.h` in `xhci_stream.c`) was open here; it is not a question any more (maintainers): the unadapted candidate copy in rdc-usb-core carries the decided renames and the same comment rewriting as the files here (section 7), so the image carries none of xHCI98's ids and setting names, which B2 (10.1) and task 11.16 refuse; the removals of section 7.1 that lie in core files are made there too, by rdc-usb-core's record of the candidate. Under the adapters the operating-system side may meet a different seam from section 2's; F3 follows whatever rdc-usb-core's record 0006 settles.

**The record's proposal, as first written: (b), with (a) as the fallback.** (b) keeps controller logic in rdc-usb-core as `AGENTS.md` asks, keeps one copy and one provenance row per file, and lets the comparison read xHCI98's core where it will live. If rdc-usb-core's maintainers do not take a candidate before the comparison, (a) lets steps 1 to 6 of section 11 proceed regardless, with no release cut until the core is in rdc-usb-core. Both need question Q1 answered; (b) also needs a record in rdc-usb-core.

**Licence, stated, not concluded.** rdc-usb-core's `LICENSE` is the text of the Mozilla Public License 2.0, and rdc-usb-core keeps it (maintainers: "Keep MPL 2.0"). This repository's code is under the GNU General Public License version 2 or any later version (maintainers: "GPL-2.0-or-later"; `README.md`, "Licence"). xHCI98's code is under the GPL, version 2 or later (section 9). The decision "The author's permission, recorded" covers WINUSB and WINUSB 1.4, not xHCI98. These are facts; no conclusion is drawn from them here. What remains open is recorded in rdc-usb-core: whether the author's permission for WINUSB and WINUSB 1.4 names the MPL 2.0.

### 5.3 How "embedded" works (task 0.6)

How this repository embeds rdc-usb-core is decided, as recorded below the table. When this record was first written neither repository's documents said it, and the record set out these choices:

| Mechanism | For | Against |
|---|---|---|
| A git submodule, at a path to be agreed (proposed `src/core`) | The commit of rdc-usb-core is pinned in this tree, per commit; a fresh clone takes it with `git clone --recursive` | Submodule handling for contributors; a hosting service's source archive omits it, so a release's source package must be made by a script that includes it |
| A sibling checkout (`..\rdc-usb-core`), its commit pinned in a tracked file the build checks | Simple for work across both repositories at once | Not embedded in the tree: two clones to keep in step; the pin is a convention the build enforces, not git |
| A vendored copy (a subtree or a copied folder) | One clone builds | rdc-usb-core's code duplicated here; changes have to flow back by hand; close to option (d) |

**Decided** (maintainers: "Long term as git submodule, but for now [we] have sibling checkout until it's pushed to the remote."; task 0.6): for now a sibling checkout by relative path (`../rdc-usb-core`), with the build recording the commit of rdc-usb-core it expects and checking it; a git submodule once rdc-usb-core is pushed. The submodule's path, and the change it makes to the layout tables of `AGENTS.md` and `README.md`, are `roadmap.md`, question 24. The record's proposal as first written was a submodule at once, with a switch for a sibling worktree.

## 6. Names on arrival

The rules: the provider is `Retro Driver Consortium`; every driver carries ` (RDC)` in the name Device Manager shows; output files carry the prefix `rdcu`, within 8.3, kept after the collision check (maintainers: "Keep rdcu"; `docs/names-to-avoid.md`, task 0.9); registry settings are `RdcUsb` plus xHCI98's wording, area parts kept, a controller type named only where a setting is specific to one; no setting name is shared with xHCI98 (`AGENTS.md`). Task 11.16 adds: the service, file, INF and hardware-id names, the device objects and the key for every controller at once differ from xHCI98's, as decided. Running both drivers at once is not supported (maintainers: "Yes, side by side is dropped"): the names are distinct by decision, not so that the two run together, and they also keep what an uninstalled xHCI98 leaves behind from clashing with this project's (task 11.18).

C identifiers (`Xhci*`, `Hcd*`, `XHCI_*`, `HCD_*`) are not outputs and are not renamed: renaming them would hide the arrival's diff. Comments that cite xHCI98's own tasks, design records and question labels are rewritten or removed as the files arrive, keeping the technical reason each comment gives (maintainers: "Rewrite on arrival"; Q14, answered); this replaces the record's proposal that comments naming `xhci98.sys` keep their wording as history. The identifiers that name xHCI98 are the exception (maintainers: "Only the ones naming xHCI98"): each C identifier that holds `XHCI98` takes `RDCU` in its place (`XHCI98_FAIL_*`, `XHCI98_TELEMETRY`, `XHCI98_STREAMS_*`, `IOCTL_XHCI98_*` to `IOCTL_RDCU_*`, `PXHCI98_*` to `PRDCU_*`, `_XHCI98_*` to `_RDCU_*`, include guards among them), by four prefix rows of rdc-usb-core's map, in code and in the comments that name them; what each stands for is unchanged, so a request code keeps its number and a signature that spells `'X98'` keeps it. Every name below was proposed by this record; names are the maintainers'. The names of 6.1 and 6.2 are decided (maintainers: "Accept as proposed"), except the rows that name a question of section 13, which stay open.

### 6.1 Files, services, ids and objects

| What | xHCI98 3.6.0.0 | Decided (maintainers: "Accept as proposed") | Where it is in xHCI98 |
|---|---|---|---|
| Driver image | `xhci98.sys` | `rdcuxhci.sys` | `sources` `TARGETNAME`; INFs; `txtsetup*.oem`; `xhci98.rc` |
| 32-bit INF | `xhci98.inf` | `rdcuxhci.inf` | |
| 64-bit INF | `xhci98-amd64.inf`, packaged as `xhci98.inf` | `rdcuxhci-amd64.inf` in the tree, packaged as `rdcuxhci.inf` in the 64-bit folder (task 8.1) | |
| Catalog | `xhci98.cat` | `rdcuxhci.cat` | 64-bit INF `CatalogFile` |
| Version resource | `xhci98.rc` | `rdcuxhci.rc` | |
| Copy names in the INF | `xhci98.tmp`, `xhcihlpr.tmp` | `rdcuxhci.tmp`, `rdcuhlpr.tmp` | `[Xhci.CopyFiles]`, `[XhciHlpr.CopyFiles]` |
| Service | `xhci98` | `rdcuxhci` | `AddService`; `txtsetup.oem` |
| Helper image and service | `xhcihlpr.sys`, `xhcihlpr` | `rdcuhlpr.sys`, `rdcuhlpr` | Named by the 32-bit INF's NT sections; the helper arrives later (F5) |
| Text-mode Setup keys | `XHCI98`, `XHCI98W2K` | `RDCUXHCI`, `RDCUXW2K` | `txtsetup.oem` |
| Enumerator ids | `USB\XHCI98_ROOT_HUB`, `USB\XHCI98_HUB`, `USB\XHCI98_HUB30`, `USB\XHCI98_COMPOSITE` | `USB\RDCUXHCI_ROOT_HUB`, `USB\RDCUXHCI_HUB`, `USB\RDCUXHCI_HUB30`, `USB\RDCUXHCI_COMPOSITE` | `xhci_hub.h` (`XHCI_ID_*`, core); INFs; `txtsetup*.oem` |
| Refused-transport id prefix | `USB\XHCI98_NOXPORT&` | `USB\RDCUXHCI_NOXPORT&` | `xhci_xport.h` |
| Device objects | `\Device\XHCI98HC<n>`, `\Device\XHCI98RH<n>`, `\Device\XHCI98DEV<n>` | `\Device\RDCUXHC<n>`, `\Device\RDCURH<n>`, `\Device\RDCUDEV<n>` | `hcd_entry.c`, `hcd_rh.c`, `hcd_pdo.c` |
| Helper device | `\Device\Xhci98Helper` | `\Device\RdcuHelper` | |
| Symbolic links | `XHCI98HC<k>` (NT), `XHCI98RH<serial>`, `XHCI98HUB<serial>` | `RDCUXHC<k>`, `RDCURH<serial>`, `RDCUHUB<serial>` | `hcd_door.c` |
| Windows' controller names | `HCD<n>` on 98 SE and ME, the alias `HCD<m>` on 2000 to XP x64 | Unchanged | Windows' convention; `xhci_dname.c` takes a free number by probing |
| Device interfaces | `GUID_DEVINTERFACE_USB_HOST_CONTROLLER`, `_HUB`, `_DEVICE` | Unchanged | Windows' own |
| Private interface GUID | `GUID_XHCI_CM_ISOLATION` (`xhci_cmiso.h`) | A new GUID, generated when the file arrives | Shared with the connection manager; distinct from xHCI98's, as every other name of this table |
| Private request codes | `IOCTL_XHCI98_*`, `XHQ_IOCTL`, `XHA_IOCTL`, the helper's and the streams' device types | Codes unchanged at arrival, proposed, open (Q16); the macro names that name xHCI98 renamed (maintainers: "Only the ones naming xHCI98"): `IOCTL_XHCI98_*` are `IOCTL_RDCU_*`, the device types `RDCU_STREAMS_DEVICE_TYPE` and `RDCU_XFER_DEVICE_TYPE`; `XHQ_IOCTL` and `XHA_IOCTL` unchanged | They reach only this driver's own device objects; their names and shape are task 2.1's (question Q16) |
| Pool tags | `'X98H'`, `'X98U'` | `'RdcH'`, `'RdcC'` | `hcd_pool.c` |
| Flavour marker | `XHCI98_FLAVOUR_RELEASE`, `XHCI98_FLAVOUR_QEMU` | `RDCUXHCI_FLAVOUR_RELEASE`, `RDCUXHCI_FLAVOUR_QEMU` | `hcd_entry.c`; read by the flavour check |
| Version string in the image | `"xhci98 "` and the version | `"rdcuxhci "` and the version | `hcd_entry.c` |
| Trace prefix, test build | `"xhci98: "` | `"rdcuxhci: "` | `xhci_dbg.c` |
| Key for every controller at once | `HKLM\System\CurrentControlSet\Services\USB` (`HCD_MACHINE_KEY`) | `HKLM\System\CurrentControlSet\Services\RdcUsb` | `hcd_ctl.c`; Q8, answered |
| Volatile session key | `XhciIntelPortSwitchSession` | `RdcUsbIntelPortSwitchSession` | `hcd_ctl.c` |
| Private headers | `xhci98_streams.h`, `xhci98_xfer.h` | `rdcu_streams.h`, `rdcu_xfer.h` | |
| Silent install files | `silent-on.bat`, `silent-off.bat`, `silent.reg`, `silent.vbs` | Proposed, open (Q12): `rdcuson.bat`, `rdcusoff.bat`, `rdcusil.reg`, `rdcusil.vbs` | Within 8.3; question Q12 |

Kept as they are, because they are Windows' or another project's: `Class=USB` and its class GUID, `DevLoader *NTKERN`, `PCI\CC_0C0330` and the controllers' `PCI\VEN_&DEV_` ids, the device PDOs' `USB\VID_&PID_` and class ids, and the silent install's list `Services\USB\SilentClasses` with its value names, which NUSB reads too (task 11.18).

### 6.2 Registry settings

xHCI98's bus driver names 99 values. 62 are written by its INFs and documented in its `docs/using/tuning.md`, every one of them; 4 more are documented but not written by an INF; 33 are the test build's. Mapped by the rule of `AGENTS.md`. A setting is taken as specific to xHCI where it names an xHCI register, ring, TRB, command or version, or is one of the controller quirks xHCI98 takes from Linux's xHCI driver (its `xhci_quirk.h`, `XHCI_QK_VALUE_NAMES`); those get `RdcUsbXhci`. That reading of the rule was the record's, and the classification of each row the maintainers'; both are decided (maintainers: "Accept as proposed") as the tables below have them (Q6).

Written by xHCI98's INFs (the 64-bit INF writes all but the four `XhciMsiPools`, `XhciMsiInputFirst`, `XhciMsiInputLast`, `XhciMsiInputBudget`; the 98 SE and ME section all but `XhciIntelPortSwitchReady`):

| xHCI98 | Decided | xHCI98 | Decided |
|---|---|---|---|
| `XhciLogVerbosity` | `RdcUsbLogVerbosity` | `XhciLogDebugView` | `RdcUsbLogDebugView` |
| `XhciForceBulkOnly` | `RdcUsbForceBulkOnly` | `XhciFastPollFsLs` | `RdcUsbFastPollFsLs` |
| `XhciFirstEnumWaitMs` | `RdcUsbFirstEnumWaitMs` | `XhciFirstEnumPortMs` | `RdcUsbFirstEnumPortMs` |
| `XhciIntelPortSwitchSetup` | `RdcUsbIntelPortSwitchSetup` | `XhciIntelPortSwitchReady` | `RdcUsbIntelPortSwitchReady` |
| `XhciIntelPortSwitch` | `RdcUsbIntelPortSwitch` | `XhciIntelIrqRoute` | `RdcUsbIntelIrqRoute` |
| `XhciIntelNoRouteIrq` | `RdcUsbIntelNoRouteIrq` | `XhciTolerance` | `RdcUsbTolerance` |
| `XhciIntervalCap` | `RdcUsbIntervalCap` | `XhciAvgTrbEsit` | `RdcUsbXhciAvgTrbEsit` |
| `XhciMaxTransferKB` | `RdcUsbMaxTransferKB` | `XhciInterruptMode` | `RdcUsbInterruptMode` |
| `XhciMsiStrategy` | `RdcUsbMsiStrategy` | `XhciMsiIsaIrq` | `RdcUsbMsiIsaIrq` |
| `XhciMsiShare` | `RdcUsbMsiShare` | `XhciMsiPools` | `RdcUsbMsiPools` |
| `XhciMsiInputFirst` | `RdcUsbMsiInputFirst` | `XhciMsiInputLast` | `RdcUsbMsiInputLast` |
| `XhciMsiInputBudget` | `RdcUsbMsiInputBudget` | `XhciPollIdleMs` | `RdcUsbPollIdleMs` |
| `XhciPollActiveMs` | `RdcUsbPollActiveMs` | `XhciPollFineTimer` | `RdcUsbPollFineTimer` |
| `XhciWideMap` | `RdcUsbWideMap` | `XhciSelectiveSuspend` | `RdcUsbSelectiveSuspend` |
| `XhciSilentInstall` | `RdcUsbSilentInstall` | `XhciUsb2HubSpeedFallback` | `RdcUsbUsb2HubSpeedFallback` |
| `XhciAccept096` | `RdcUsbXhciAccept096` | `XhciCommandCheck` | `RdcUsbXhciCommandCheck` |
| `XhciCancelStatus` | `RdcUsbCancelStatus` | `XhciDeviceIsolation` | `RdcUsbDeviceIsolation` (the decided example) |
| `XhciUnplugComplete` | `RdcUsbUnplugComplete` | `XhciFailedRetrySec` | `RdcUsbFailedRetrySec` |
| `XhciStreamDequeueRepair` | `RdcUsbXhciStreamDequeueRepair` | `XhciAcpiTables` | `RdcUsbAcpiTables` |
| `XhciUsb2Bos` | `RdcUsbUsb2Bos` | `XhciResumeKeep` | `RdcUsbResumeKeep` |
| `XhciLinkKeep` | `RdcUsbLinkKeep` | `XhciSsFlapFallback` | `RdcUsbSsFlapFallback` |
| `XhciEventRingTrbs` | `RdcUsbXhciEventRingTrbs` | `XhciBulkOnlyOwnId` | `RdcUsbBulkOnlyOwnId` |
| `XhciStagePoolKiB` | `RdcUsbStagePoolKiB` | `XhciDmaStaging` | `RdcUsbDmaStaging` |
| `XhciMsiAvoid` | `RdcUsbXhciMsiAvoid` | `XhciStreamsOff` | `RdcUsbXhciStreamsOff` |
| `XhciResumeReinit` | `RdcUsbXhciResumeReinit` | `XhciIntelShutdownToEhci` | `RdcUsbXhciIntelShutdownToEhci` |
| `XhciShutdownReset` | `RdcUsbXhciShutdownReset` | `XhciSuspendHaltDelay` | `RdcUsbXhciSuspendHaltDelay` |
| `XhciSuspendHaltTimeout` | `RdcUsbXhciSuspendHaltTimeout` | `XhciAsmediaFlowControl` | `RdcUsbXhciAsmediaFlowControl` |
| `XhciTiIntervalCap` | `RdcUsbXhciTiIntervalCap` | `XhciStuckLinkReset` | `RdcUsbXhciStuckLinkReset` |
| `XhciStreamRingPad` | `RdcUsbXhciStreamRingPad` | `XhciControlLinkNoOp` | `RdcUsbXhciControlLinkNoOp` |
| `XhciIsochSpuriousSuccess` | `RdcUsbXhciIsochSpuriousSuccess` | `XhciAmdSuspendBitClear` | `RdcUsbXhciAmdSuspendBitClear` |
| `XhciStreamDequeueAvoid` | `RdcUsbXhciStreamDequeueAvoid` | `XhciImodInterval250ns` | `RdcUsbXhciImodInterval250ns` |

Not written by an INF, documented in xHCI98's `tuning.md`:

| xHCI98 | Decided | What it is |
|---|---|---|
| `XhciResumeKeepBot` | `RdcUsbResumeKeepBot` | Read at every start; written by xHCI98's Setup, not its INF (question Q7) |
| `XhciIntelPortSwitchResult` | `RdcUsbIntelPortSwitchResult` | Written by the driver at each Intel start as a record, never read |
| `XhciMode4Refusal` | `RdcUsbMode4Refusal` | Written by the driver: a refused start's record (`hcd_msg4.c`) |
| `XhciIntelPortSwitchSession` | `RdcUsbIntelPortSwitchSession` | A volatile key the driver creates (6.1) |

One value is not in the count of 99 and not in `tuning.md`'s tables: `ReadyAtStart`, the one `REG_DWORD` of that volatile key (`hcd_ctl.c` line 77, `HCD_PSW_SESSION_VALUE`). The driver writes it itself and reads it back: when its start creates the key it writes `ReadyAtStart` (`hcd_ctl.c` about line 1493) and reads it back, and a later start in the same session that finds the key reads it (about line 1385), as xHCI98's design record for the switchover describes (below). Under the same key the guard also tries to create a subkey `V` as a probe (`HCD_PSW_SESSION_PROBE`, line 78); that is a key, not a value. No INF can write `ReadyAtStart`, since the key exists only from the driver's first start to the restart. xHCI98's own design record for the switchover (its `docs/contributing/design/16-intel-port-switchover.md`, decision 36) records an exception of its owner, in xHCI98, for this one driver-created volatile value; that exception is xHCI98's and is not a decision here.

| xHCI98 | Decided | What it is |
|---|---|---|
| `ReadyAtStart`, in `XhciIntelPortSwitchSession` | `RdcUsbReadyAtStart`, in `RdcUsbIntelPortSwitchSession` | Written by the driver and read back, in a volatile key; never written by an INF or the user. The name is `RdcUsb` plus xHCI98's wording, by the rule of `AGENTS.md`, so that the settings check (task 0.5), which takes every literal beginning `RdcUsb` as a value read, sees it. Decided (maintainers: "Exemption list, each justified"; `roadmap.md`, question 9): it is named in a tracked exemption list with its reason and where it is documented, and the check passes the listed values and nothing else. The list (`scripts/settings/exemptions.allow`) and the check's support for it exist; this row is added to it at the arrival (task 0.5; step 6 of section 11) |

The test build's values, written by no INF and in no user document: each `XhciQemu<x>` becomes `RdcUsbQemu<x>`, for the 31 values `BigRefuse`, `BotDelayMs`, `DeadLine`, `EventRing`, `HciVersion`, `Inject`, `IsoRing`, `LineConnectFail`, `MapGrant`, `Msg4Fail`, `MsgConnectFail`, `NoInterrupt`, `NoRouteGsi`, `NoRouteListed`, `PinUnreadable`, `PsiE460`, `PswModel`, `RetryScale`, `StageFault`, `StageMapProbe`, `StagePool`, `StartFailLate`, `StartHold`, `StripFail`, `SuspHoldDx`, `ThreadExitOld`, `ThreadExitSleep`, `ThreadRefCb`, `ThreadRefCtl`, `ThreadRefReader` and `TmrDelayMs`; and the two test-build values without `Qemu` in their name, `XhciMsi86NoStrip` and `XhciMsi86InjNoLine`, become `RdcUsbQemuMsi86NoStrip` and `RdcUsbQemuMsi86InjNoLine`.

Added by the maintainers' decision ("A setting, default 5,000 ms"), not one of xHCI98's values:

| xHCI98 | Decided | What it is |
|---|---|---|
| None: the constant `XHCI_COMMAND_TIMEOUT_MS`, 5,000 ms (rdc-usb-core's record 0002) | `RdcUsbXhciCommandTimeoutMs` (decided (maintainers: "Accept as proposed")) | The xHCI command timeout, in milliseconds, default 5,000. Written by the INF at its default and documented in `docs/using/`, as every setting (`AGENTS.md`). How the core is given the value is rdc-usb-core's (its record 0006). It is change 6 of section 7's permitted arrival changes, by that decision; at its default the behaviour is xHCI98's |

**Not carried** (maintainers: "No MSI4nt"; section 7.1). Of the names above, these belong to interrupt mode 4 alone and are not carried: the seven INF-written `XhciMsiStrategy`, `XhciMsiIsaIrq`, `XhciMsiShare`, `XhciMsiPools`, `XhciMsiInputFirst`, `XhciMsiInputLast` and `XhciMsiInputBudget` (`RdcUsbMsiStrategy` to `RdcUsbMsiInputBudget`), read only by `hcd_ctl.c`'s `hcdMsg4Decide` and by `hcd_msi86.c`'s mode cache (`XhciMsiStrategy`); the driver-written record `XhciMode4Refusal` (`RdcUsbMode4Refusal`, `hcd_msg4.c`); and the test build's `XhciQemuMsg4Fail` (`RdcUsbQemuMsg4Fail`, `hcd_msg4.c`). They are not written by the INF, not read and not documented in `docs/using/`. So of the 62 INF-written values 55 are carried, of the 4 documented but not INF-written 3, and of the 33 test-build values 32. `XhciInterruptMode` (`RdcUsbInterruptMode`) is carried; a value `4` found in it is treated as automatic, as `0`, with a line in the log saying so (maintainers: "Treated as automatic"; Q17 (i); section 7, change 9), and the settings page documents `0` to `3`. The decided names of the rows not carried stay as recorded and are not used.

Where the names live: 84 in the `hcd_*.c` files and `hcd.h`; the 15 quirk names in `xhci_quirk.h` (core). So the 15 quirk names are renamed in rdc-usb-core's copy, which makes Windows registry names part of the core as they were in xHCI98 (question Q6).

### 6.3 User-visible strings

Every string Windows or the user sees. The names Device Manager shows for the controllers and hubs are approved (maintainers), in the form "USB 3 Controller (...) (RDC)": xHCI98's text without its own prefix, with the suffix. The maintainers later approved the wording inventoried at the revision named in roadmap question 30.

| Where | xHCI98 | Wording |
|---|---|---|
| INF `Provider` | xHCI98's author's name | `Retro Driver Consortium` (decided) |
| INF `Mfg` | `xHCI98 Project` | `Retro Driver Consortium` (maintainers: "Mfg 'Retro Driver Consortium'; disk 'RDC USB Driver Disk'") |
| INF `DiskName` | `xhci98 xHCI Host Controller Disk` | `RDC USB Driver Disk` (maintainers: "Mfg 'Retro Driver Consortium'; disk 'RDC USB Driver Disk'") |
| INF `XhciDesc` | `xHCI98 USB 3 Controller` | `USB 3 Controller (RDC)` (approved) |
| INF, the 107 controller names (`X<Vendor><Product>Desc`) | `xHCI98 USB 3 Controller (AMD Navi 10)` and so on | `USB 3 Controller (AMD Navi 10) (RDC)` and so on: xHCI98's text without its prefix, with the suffix (approved; task 11.5) |
| INF `RootHubDesc`, `hcd_rh.c` | `xHCI98 USB 3 Root Hub` | `USB 3 Root Hub (RDC)` (approved) |
| INF `HubDesc`, `hcd_pdo.c` | `xHCI98 USB Hub` | `USB Hub (RDC)` (approved) |
| INF `Hub30Desc`, `hcd_pdo.c` | `xHCI98 USB 3 Hub` | `USB 3 Hub (RDC)` (approved) |
| INF `CompositeDesc` | `xHCI98 USB Composite Device` | `USB Composite Device (RDC)` |
| INF `XhciSvcDesc` | `xHCI98 USB 3 Controller Driver` | `USB 3 Controller Driver (RDC)` |
| INF `XhciHlprSvcDesc` | `xHCI98 helper for 32-bit Windows 2000 to 10 (xhcihlpr)` | `USB 3 helper for 32-bit Windows 2000 to 10 (RDC)` |
| `txtsetup.oem` disk and choice names | `xHCI98 USB 3 Driver Disk (32-bit)`, `xHCI98 USB 3 Controller (32-bit Windows 2000/XP)`, `xHCI98 USB 3 Controller (2000/XP, USB keyboard/mouse, files from CD)` | the same with `xHCI98` replaced by `RDC` |
| Version resource `CompanyName` | xHCI98's author's name | `Retro Driver Consortium`, following the decided provider name (Q10, answered) |
| Version resource `FileDescription`, `ProductName` | `xHCI98 USB 3 Controller Driver`; `xhci98 - USB host controller driver for xHCI` | `USB 3 Controller Driver (RDC)`; `RDC USB host controller driver for xHCI` |
| Version resource `LegalCopyright` | xHCI98's copyright line and "GNU GPL v2 or later" | Follows the copyright-holder line, `Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.` (maintainers: "Retro Driver Consortium"; Q10, answered). It is a licence statement, which must stay true; the wording that names the licence beside the line, as xHCI98's "GNU GPL v2 or later" does, is not drafted yet |
| `silent-on.bat`, `silent-off.bat`, `silent.vbs` | Their messages name `xhci98` and `XhciSilentInstall` | the same messages with the new names |

**The version** (maintainers: "0.1.0.0, rising to 1.0.0.0 at parity"; Q9, answered). `rdcuxhci.sys`, its version resource and the version in its INFs' `DriverVer` start at 0.1.0.0; the parity release (Phase 13) carries 1.0.0.0. The reason first given with the decision, that where both drivers match a controller Windows not prefer this one by its version, no longer applies: side by side with xHCI98 is dropped (maintainers: "Yes, side by side is dropped"), and the numbers stand. The `DriverVer` line also carries a date, because the INF file format requires one; the build stamps it, and it is not a document's date (`AGENTS.md`, "Maintainers decide"). How that date ranks against xHCI98's INFs gets no special handling (Q18, answered).

### 6.4 Distinct from xHCI98 3.6.0.0

What differs from xHCI98, by the names decided (task 11.16), and what this record found that touches what xHCI98 installs. Running both at once is not supported (maintainers: "Yes, side by side is dropped"): this project is installed on a machine without xHCI98, and its installer asks for xHCI98's uninstall and stops where xHCI98 is installed (task 11.17). The names are distinct as decided; nothing here claims that both run together. They also keep what an uninstalled xHCI98 leaves behind from clashing with this project's (task 11.18). Since (maintainers: "Also the installer for rdc windows needs to be able to upgrade from xhci98"), the installer upgrades an installed xHCI98 in place instead of stopping, and still never leaves both running (design record 0002, section 6; tasks 11.31 to 11.34); what follows here is unchanged by it, and Q18's answer stands (`roadmap.md`, question 32).

| Concern | At arrival |
|---|---|
| Files, service, INF, catalog | All renamed (6.1); no file of this project is named as a file of xHCI98 |
| Settings | No name shared (6.2); the key for every controller at once renamed (6.1) |
| Enumerator ids | Renamed, so neither INF matches the other's hubs and composite parents |
| Device objects, links, pool tags, private GUID | Renamed or new (6.1) |
| `[XhciMsi.DelFiles]` and `DelService=xhcimsi` in the 32-bit INF | They delete `xhcimsi.sys` and its service, a file of an earlier xHCI98. Not carried: they would touch xHCI98's files, not this project's (question Q13) |
| `PCI\CC_0C0330` and the controllers' ids | Both INFs match every xHCI controller. This project is installed only where xHCI98 is not (task 11.17); an xHCI98 INF left staged after its uninstall is task 11.18's |
| `usbd.sys` and `usbui.dll` copied from the system's own source (`[Xhci.CopyOS]`, `[Xhci.CopyUI]`, flag 16) | Windows' own files, which xHCI98's INF copies the same way; task 11.18 |
| `Services\USB\SilentClasses` | The silent install's list, which NUSB reads too and xHCI98 writes; task 11.18 |
| `HCD<n>` and `HCD<m>` names | Windows' namespace, numbers taken by probe |

### 6.5 Changed after arrival: the left command's settlement

xHCI98's design record 17 (`docs/contributing/design/17-controller-tolerance.md` in its repository), section 4.15.3, describes the settlement of a left command's debt that `src/wdm/rdcu_hcd_enum.c` carries. That record is xHCI98's and is not in this repository, so what changed here is recorded here.

- **The settlement hands back a record whose own left Disable Slot was confirmed.** When the left command was the owed record's own Disable Slot and its completion, matched by TRB and generation, came back Success, `hcdLeftSettleRecord` gives the record back as a confirmed Disable Slot gives it back (`hcdLeftOwnDisableDone`), with no Stop Endpoint and no second Disable Slot; the strict map is told of the disable through `HcdStrictAfter`. As arrived, the settlement issued that Disable Slot again, a controller refused it with Slot Not Enabled, and the failed settlement requested a controller reset: the root hub's removal raises `HCD_LEAVE_DETACH` before the detach submits its first Disable Slot (`docs/testing/rdcuxhci-left-disable-slot.md`; Windows XP Setup's F6 readings). Every other left command settles as before. Two regions of `scripts/arrival-wdm/permitted-differences.json` carry it.
- **A Disable Slot the controller does not confirm still requests the reset.** `hcdDisableSlotId` and the settlement request a controller reset on any completion but Success, Slot Not Enabled included. Kept: (A) keep the reset, the answer to a disagreement whose cause is not known, such as an HCRST this driver never saw, which may have taken every slot. Taken under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), with [an independent review] agreeing; not the maintainers' own pick. The other options: (B) take Slot Not Enabled on a Disable Slot as the slot already disabled and give the record back with no reset, since the controller then holds nothing of that slot (xHCI 1.2 section 4.6.4); (C) as (B), with a counter and a log note, and the reset only when the disagreement comes again. (B) and (C) are a rule of how a controller behaves and would belong in rdc-usb-core. The words in brackets stand in for a name in the instruction as given.

### 6.6 Changed after arrival: the DMA ledger's cap counted for the boot across driver images

xHCI98's design record 13, section 11.11.6 (its task 48.33, the owner's answer (a) to its question Q-STG.3), caps the DMA memory the bus driver's controllers can name at 64 MiB for the boot (`XHCI_STAGE_LEDGER_CAP`, rdc-usb-core's `candidate/xhci98/xhci_stage.h`): each allocation is charged to a ledger before it is made and refused past the cap, and a charge whose block an unproven stop keeps (the controller not proven to have stopped mastering) stays kept until Windows restarts. That record is xHCI98's and is not in this repository, so what changed here is recorded here (issue 0017; roadmap question 310).

**What was wrong.** The ledger was the static data of the driver image (`src/wdm/rdcu_hcd_dma.c`), and the image was kept loaded at the first kept charge (its `DriverUnload` cleared) so that the ledger would last the boot. On Windows 98 SE the start after such a stop ran in a new image whose ledger began at zero (`docs/testing/executor-move-dma-retention.md`, wt/dmakeep's reading), so each unproven stop could keep up to the cap again and repeated ones could exhaust memory.

**What changes.**

- **One ledger for the boot.** The ledger is `RDCU_LEDGER_BOOT` (`src/wdm/rdcu_ledger.h`): its size, the boot's kept bytes, the live bytes of every image joined to it, the images joined, and a mark that it is being deleted. It is the extension of a named device object, `\Device\RdcuXhciLedger` (name listed in question 310 and approved in question 30), of kind `HCD_KIND_LEDGER`, with the extension's size and a spin lock of its own. Every image takes that lock, after its own ledger lock and never the other way, for every charge, return and keep, and admission reads the boot's live and kept bytes under it, so images that follow one another and images that serve controllers at the same time are held to one cap and never write over each other's charges.
- **Joining and leaving.** An image joins the ledger at the start of its first controller (`HcdDmaOpen`): it opens the name with `IoGetDeviceObjectPointer`, already on the x86 import list with a Windows 98 SE precedent (`1394bus.sys`), holding the open's reference until it has joined, or makes the device when the name is not there; what it already holds is carried in. It leaves when it holds nothing (`HcdDmaClose`), and the last image to leave deletes the device when nothing is kept, so an image that kept nothing still unloads after its proven stops. An image that kept memory holds it and never leaves; it is kept loaded with it, as before. Joining and leaving are serialised within the image by a synchronisation event.
- **No admission until joined.** An image that has not joined the ledger admits no allocation at all, so nothing is ever charged where another image cannot count it; the first such refusal is noted in the log ring (`dma.ledger.refuse`). It has not joined when a ledger exists that it cannot read (another kind, a smaller layout, or an open that fails other than by the name not being there), when its make fails (noted, `dma.ledger.record`), or when the ledger it found is being deleted. A make that meets the name taken (`STATUS_OBJECT_NAME_COLLISION`: another image made the ledger between this image's look and its make) looks again, once, and joins what it finds. An image not joined tries again at its next start, at each charge (`hcdLedgerCharge` joins first, at PASSIVE_LEVEL, its one caller's level) and at each keep; joining carries in whatever the image holds. Its private ledger, of the same layout, only holds what an image not joined could still hold. The layout only grows (the fields before it never change, size and kept stay its first two ULONGs), so an image of another build joins what it can rely on or admits nothing.
- **The ledger's device** takes only an open from kernel mode, its close and cleanup (`HcdDmaLedgerDispatch`, reached from the dispatch for other requests by its kind); an open from user mode is refused and every other request is not supported. It is no PnP device and gets no PnP or power request.
- **The ledger's arithmetic** is pure and in `rdcu_ledger.h`, so the host suite `tests/host/test_ledger.c` reads it.

**What stays.** The cap, its value and where it is checked; what is charged, kept and returned; the image kept at the first kept charge (`HcdDmaKeepImage` and the keep's clearing of `DriverUnload`); the trace lines' form (the two words of "dma.ledger" are the boot ledger's live and kept bytes, or the private ledger's while none is joined). The device exists only while an image holds DMA memory, so a driver that kept nothing unloads as before.

**The first form, revised.** As first written on this branch, the record held the kept bytes alone, was made at the first keep, and was read once by a later image's `DriverEntry`, each image admitting under its own lock; a failure to read or make it fell back to the image's own ledger. An independent review found that images serving controllers at once could each admit up to the cap and write over each other's total, and that the fallback counted nothing kept elsewhere; the shared ledger and the conservative fallback above answer both. The review then found that fallback still admitted an image that had not joined against its private cap (two images both finding no ledger, the second's make colliding; or memory kept while every make failed, which a later image's new ledger could not count); admission now waits for the join, and a collision looks again.

**Limits.**

- Joining a ledger an earlier image left, images overlapping, the collision and a failed make are read by the host suite's model alone: on Windows 98 SE the kept image serves the later starts, and on NT one image serves the boot, so no guest reading reaches them.
- Anything else holding the name `\Device\RdcuXhciLedger`, or a ledger of a smaller layout an earlier build left, keeps every image from joining: the controller's start then fails for want of DMA memory (Code 10) until Windows restarts. That is the conservative side; no image of this project makes such a ledger.
- A ledger being deleted by its last image while another looks for it is not joined; that image refuses until its next start or charge, when the name is gone or made again.
- The gate serialises joining and leaving within one image only; across images the gone mark, the open's held reference and the name's collision order them.
- Memory a caller frees after its controller's DMA has closed is counted kept, as before this change (`hcdDmaFree` with no adapter), and keeps its image joined and loaded.
- Read on no NT guest and on no real machine; the form that waits for the join was not read on a guest.

**Seen on Windows 98 SE** (`docs/testing/dma-ledger-across-images.md`, emulator, single readings of both forms): with the ledger's device left in the kept image, Windows served the next starts from that same image, its `DriverEntry` not run again, so the image was still joined and its kept bytes counted at the next start; wt/dmakeep's reading, where a new image loaded, had no device object left in the kept image. With the revised form a proven stop deleted the device and the image unloaded as before. A later image joining a ledger an earlier one left, and images overlapping, are read by the host suite alone.

**How it is tested.** `tests/host/test_ledger.c`, on a model of the images as `rdcu_hcd_dma.c` keeps them: a start and a proven stop (the ledger made and deleted); two image lifetimes with an unproven stop between (the 98 SE reading's figures); two images overlapping, neither admitted past the cap beside the other and both keeps counted, and a third image after them; 64 images each keeping a start's blocks after an unproven stop (the boot's kept bytes never past the cap, a start refused once it is reached, and the same run on private ledgers alone passing the cap); a ledger that cannot be read (nothing admitted, then joined at a charge once it can be); two images whose makes race, the second colliding, looking again and joining the same ledger under one cap, and two collisions refused then joined at a later charge; a make that fails, nothing admitted or held meanwhile, then made and joined at a later charge; the ledger's own rules. Twelve mutants of the header each caught. The guest readings above, with the test build's `RdcUsbQemuStageFault` bit 0 reporting each stop's halt as not proven.

## 7. What is carried unchanged

Behaviour. `roadmap.md`: "No behaviour beyond xHCI98's"; a change of behaviour is an improvement, and improvements are Phase 22. The rule has two stated exceptions, which the maintainers chose ahead of the parity release. The streams interface ("Windows 8 shape + extension") is task 2.1's record; this arrival does not make it, and xHCI98's request handling arrives as it stands. The command timeout setting of 6.2 (maintainers: "A setting, default 5,000 ms") is made at arrival. Beside them, the removal of interrupt mode 4 brings one small difference, change 9 below, covered by that deliberate narrowing (7.1). It is held so:

- **The arrival's diff is the permitted changes and nothing else.** A file arrives changed only by these, each of which the arrival check below accounts for:
  1. The names of section 6: the file, service, id, object and private-header names of 6.1 (the new GUID of `GUID_XHCI_CM_ISOLATION` included), the setting names of 6.2, and the user-visible strings of 6.3.
  2. The paths of section 4: where each file goes, and the `#include` lines and `sources` entries that follow from it.
  3. The line endings, as section 8 says.
  4. The INF lines of 6.4 that are not carried: `[XhciMsi.DelFiles]` and `DelService=xhcimsi` (Q13).
  5. The head comment section 9 asks of a file changed on arrival, naming its source file and commit.
  6. The command timeout setting, by the maintainers' decision: the INF's `AddReg` line that writes `RdcUsbXhciCommandTimeoutMs` at its default of 5,000, its entry in the settings page of `docs/using/`, and the lines that read it and give it to the core, in the form rdc-usb-core's record 0006 settles. At its default the behaviour is xHCI98's.
  7. Comment text (maintainers: "Rewrite on arrival"; Q14): a comment that cites xHCI98's own tasks, design records or question labels is rewritten or removed as its file arrives, keeping the technical reason the comment gives.
  8. The stated removals: what rests on msi4nt, interrupt mode 4, by the table of section 7.1 (maintainers: "No MSI4nt"), with its INF lines and settings (6.2). Mode 4's fields, counters and reason codes are not removed: they stay in place as reserved, unused and zero (maintainers: "Kept as reserved"; Q17 (iii)).
  9. A value `4` of `RdcUsbInterruptMode` treated as automatic (maintainers: "Treated as automatic"; Q17 (i)): where the driver reads `4`, on any system, it falls back to its automatic choice, as `0`, and writes a line to its log saying so. xHCI98 runs `4` as `0` on 98 SE and ME with no log line (`hcd_ctl.c` at `044021d01`, where it reads the value) and runs mode 4 itself on 2000 to XP x64; this is a small difference of behaviour from xHCI98, covered by the deliberate narrowing of section 7.1, not an improvement of Phase 22. The log line's code is named when the change is written, beside xHCI98's codes.

  Nothing else changes at arrival: code tokens outside comments are unchanged apart from the renames of 1, the paths of 2, the lines of 4 and 6, the removals of 8 and the change of 9. The streams interface ("Windows 8 shape + extension") is not among these: it is task 2.1's record, after the arrival.
- **The arrival check.** A tracked script, written as part of the arrival (step 4 of section 11), compares each arriving file with its source at `044021d01` as `git show` gives it, both with their comments stripped, the source with the renames of section 6 and the path map of section 4 applied: the two must be equal token for token, apart from the lines and regions the script lists explicitly per file for changes 4, 6, 8 and 9. The comments themselves are not compared, so changes 5 and 7 need no list; line endings are the text check's (task 0.4). This replaces the check first proposed here, by which the arriving files were to equal the renamed sources byte for byte. The check runs in the build until the arrival is agreed complete. Each file's provenance row names which of the permitted changes it carries.
- **The flavours stay.** Release (`fre`, `XHCI_FLAVOUR_RELEASE`, frame pointers kept on x86) and the test build (`chk_qemu`, `XHCI_DBG_LIVE`, `XHCI_DBG_E9`, `XHCI_FLAVOUR_QEMU`), and the refusal of `XHCI_EXTRA_DEFINES`, as `src/sources` has them; x86 merges `.rdata` into `.text`, amd64 does not.
- **xHCI98's host tests come along where they apply** (10.2), with the same results.
- **The import gate's lists come along** as this repository's allow-lists for `rdcuxhci.sys` (task 0.3): `xhci98-imports.allow`, 75 pairs on x86 (67 of `ntoskrnl.exe`, 8 of `HAL.dll`; 74 in every flavour and `HAL.dll!WRITE_PORT_UCHAR` in the test build only) and a deny list of 31 names; `xhci98-imports-amd64.allow`, 66 pairs and 7 denied. Their evidence columns cite xHCI98's evidence lists (`win98-evidence.list` and the `*-baselines.expected` files, export names read from Windows binaries). Whether those lists come too, as facts, is for task 0.3.
- **The INF gate's expected footprint comes along** (`scripts/inf-gate/expected-footprint.txt`, 421 lines, and its amd64 twin): every file, registry value and section each setup engine is to install, renamed by the table. It is also the check of 6.4.
- **The log is unchanged** (task 2.7): the ring and its producers in `xhci_log.c` (rdc-usb-core `src/common`), the one sink in `hcd_log.c` (here), the levels of `RdcUsbLogVerbosity`, the DebugView copy when `RdcUsbLogDebugView` is set, and every log code (`pnp.hc`, `tol.mode` and the rest) as they stand.

### 7.1 Not carried: interrupt mode 4, on msi4nt

**Later:** since roadmap question 78 (which stands in place of question 18's first part for now), interrupt mode 4 returns as xHCI98 3.6.0.0 has it, with `msi4nt.h` a tracked copy (question 79): design record 0009 says what returns and what stays out. What follows records the narrowing as it was decided and drawn.

Decided (maintainers: "No MSI4nt. But OS level MSI from Vista onwards is same policy as xhci98"). What rests on the separate msi4nt project is not carried: xHCI98's `XhciInterruptMode` `4`, a message-signalled interrupt on Windows 2000, XP, Server 2003 and XP x64, which xHCI98's `tuning.md` calls "an unsupported test feature" and which automatic delivery never chooses; and `msi4nt.h` itself, neither vendored nor fetched. The operating system's own message-signalled interrupts on Vista and later are carried and handled as xHCI98 handles them, the x86 helper driver's part included (tasks 6.1 and 6.2). This is a deliberate narrowing of parity (`roadmap.md`, "The goal").

Read at `044021d01` (the files' head comments and a `git grep` of the names each defines, over `src/`, `test/`, `xhcitr/` and `xhciinst/`; `docs/using/tuning.md`, "Polling and message-signalled interrupts", the settings table and "A value the driver writes"):

| File or code region | What it does | On which systems | Here |
|---|---|---|---|
| `msi4nt.h` (7,647 lines; MIT, its own copyright line) | The msi4nt library: a message-signalled interrupt for NT drivers before Vista, by an ISA IRQ claimed or the controller's line borrowed | 2000 to XP x64 (`MSI4NT_ISA_LINE`: "for the WDM builds (2000 and later)") | Not carried |
| `hcd_msgnt.c` (864 lines) | The seam to msi4nt: the one file compiling its implementation, with the pool, configuration access and name lookup it is given | 2000 to XP x64; "never initialised on 98 SE or ME" | Not carried, except `HcdMsgNtFindRoutine` and its lock, which the Intel port switchover calls for `ZwCreateKey` on x86 (`hcd_ctl.c`, `XHCI_PSW_OP_ROUTINE`; task 6.3, carried): where that routine goes is Q17 (ii), still open; proposed, `hcd_msi86.c` |
| `hcd_msg4.c` (991 lines) | Mode 4's lifetime: the refusal table, the connection, the start's No Op by interrupt, release, D3 and D0, the lost connection's watchdog, and the record `XhciMode4Refusal` | 2000 to XP x64; "on 98 SE and ME mode 4 runs as 0" | Not carried |
| `xhci_msg4.c`, `xhci_msg4.h` (495 and 324 lines) | Mode 4's pure half: the decision from the `XhciMsi*` values, the ISA IRQ choice, the walk of a `CM_RESOURCE_LIST` | As `hcd_msg4.c` | Not carried; with them the host suite `test_msg4` |
| Mode 4's regions in other files: `hcd_ctl.c` (`hcdMsg4Read`, `hcdMsg4Decide`, `HcdCtlMsg4Isr`, `HcdCtlMsg4Location`, and the calls into `hcd_msg4.c` at start, interrupt, drain, watchdog, stop and release), `hcd_entry.c` (`HcdMsg4Init`, `HcdMsgNtInit`, `HcdMsgNtEnd`), `hcd_pnp.c`, `hcd_power.c`, `hcd_retry.c`, `hcd_inj.c` (the query-stop injection), `hcd_svc.c` (`HcdSvcConfigBytes`, the configuration access msi4nt is given, called only by `hcd_msgnt.c`; declared in `hcd_svc.h`), `hcd.h` (the `Msg4*` fields and declarations, `HCD_MSI_ROUTINES_MSI4NT`); `hcd_msi86.c` (`HcdMsiFindRoutineLook` and `HcdMsiResolve` as msi4nt's resolver, the `XhciMsiStrategy` mode cache, the mode-4 branch of the 2000 and XP filter) | Mode 4's calls, fields and settings in the bus driver | 2000 to XP x64 | Not carried, region by region, as the removal list of step 4 (section 11) names them; `HcdMsiFindRoutineLook` and `HcdMsiResolve` stay, since `HcdMsgNtFindRoutine` does (Q17). The `Msg4*` fields of `hcd.h` stay in place as reserved, unused and zero (maintainers: "Kept as reserved"; Q17 (iii)); the code that reads and writes them is what is removed |
| Mode 4's regions in core files: `xhci_poll.c` and `xhci_poll.h` (`XHCI_POLL_MODE_MSG4` and the reasons 21 to 27 and 30 to 34), `xhci_init.c` (`XhciQuietController`, the quiet step, called only by `hcd_msg4.c`, and `Msg4NoLine`), `xhci_evt.c` (the removal bar `IntrBarred`), `xhci_tol.c` and `xhci_tol.h` (`XHCI_TOL_TERMINAL_MSG4`), `xhci_retry.c` and `xhci_retry.h` (`Msg4Barred`), `xhci_counters.h` (the 38 `Msg4*` counters), `xhci.h` (`Msg4NoLine`, `IntrBarred`), `xhci_inj.c` and `xhci_inj.h` (the query-stop reason) | The same, in the core | 2000 to XP x64 | The code regions not carried; removed in rdc-usb-core's candidate copy by its record (5.2). The fields, counters and reason codes stay in place as reserved, unused and zero (maintainers: "Kept as reserved"; Q17 (iii)), so that the structure layouts, the snapshot and counters' layout the Tree reads (`xhcitr/tr_hcctr.h`) and the offsets the device matrix reads (10.3) stay as xHCI98's; removing them later needs a design record |
| `hcd_msi86.c` (1,198 lines), but for the regions above | Message-signalled interrupts on Vista and later: where `IoConnectInterruptEx` comes from (amd64 `MmGetSystemRoutineAddress`, x86 the helper), the helper's binding and its timer service, `IRP_MN_FILTER_RESOURCE_REQUIREMENTS` on Vista and later; and on 2000, XP and XP x64 the filter that adds line-less copies so a controller no line can be given starts polled | Vista and later; the line-less filter 2000 to XP x64; 98 SE and ME pass the IRP down untouched | Carried, as xHCI98 handles them |
| `xhci_msi.c`, `xhci_msi.h` (902 and 310 lines) | Their pure half: the MSI and MSI-X capability walk, the requirements list's walk and rewrite | As `hcd_msi86.c` | Carried; the host suite `test_msi` with them |
| `xhci_hlpr.c`, `xhci_hlpr.h`; `src/hlpr` (`hlpr_entry.c`, `sources`, `makefile`, `xhcihlpr.rc`) | The x86 helper `xhcihlpr.sys` and both ends of its channel: `IoConnectInterruptEx` and `IoDisconnectInterruptEx` on Vista and 7, `ExSetTimerResolution` for the finer timer, and minor 1's routine service (`MmGetSystemRoutineAddress`), used by msi4nt's resolver, by the port switchover's `ZwCreateKey` and by the connection manager (`cm/cm_oscnt.c`) | 32-bit 2000 to 7; the message part on Vista and 7 | Carried (task 6.2; F5) |
| The other users of `msi4nt.h`, outside this record: the connection manager's `cm/cm_rirqnt.c` and the regions of `cm_rirq*.c`, `cm_thr.c` and `cm_vals.h` behind `XhciCmRingInterrupt` `2` (a message-signalled interrupt for the Thunderbolt or USB4 controller on 2000, XP and XP x64, "an unsupported test feature"); the Tree's (`xhcitr/`) and Setup's (`xhciinst/inst_core.c`) handling of mode 4 and `XhciMode4Refusal` | The same feature in the connection manager, and its display and setting | 2000 to XP x64 | Not carried, by the same decision, when those parts arrive (Phases 9, 11 and 12) |

The settings that go with the part not carried are listed in 6.2 ("Not carried"): `RdcUsbMsiStrategy`, `RdcUsbMsiIsaIrq`, `RdcUsbMsiShare`, `RdcUsbMsiPools`, `RdcUsbMsiInputFirst`, `RdcUsbMsiInputLast`, `RdcUsbMsiInputBudget`, the driver-written `RdcUsbMode4Refusal` and the test build's `RdcUsbQemuMsg4Fail`. They are not written by the INF and not documented; for the connection manager, `XhciCmRingInterrupt`'s value `2` likewise.

**Windows 98 SE and ME.** No message-signalled interrupt path of xHCI98's runs there, so none is affected: mode 4 "on 98 SE and ME runs as 0" (`tuning.md`; `hcd_ctl.c` maps it before the decision), `XhciCmRingInterrupt` `2` "is not available" there, and `hcd_msi86.c` passes the filter IRP down untouched. msi4vxd, a sibling library for VxDs, is named only in comments of `msi4nt.h` (status 11, the event kinds 64 to 127, a time unit); no file of xHCI98 at `044021d01` includes or calls it.

## 8. The rules of AGENTS.md, as the code stands

| Rule | As it stands at `044021d01` | At arrival |
|---|---|---|
| ASCII, CRLF | All 143 files at `src/`'s top level are ASCII with no control byte but TAB, CR and LF. They are stored with LF in git and checked out with CRLF (`core.autocrlf`, and `eol=crlf` for some types in xHCI98's `.gitattributes`). This repository's files are stored the same way, with no `.gitattributes` | Met. The text check (task 0.4) reads the working tree; a `.gitattributes` that fixes CRLF for every text type is for task 0.4 |
| C only, no C runtime | C89 throughout; no C runtime call in the driver files, and none among the allowed imports. x86 inline assembly (`__asm`) in `hcd_ctl.c` (5 blocks), `hcd_io.c` (2), `hcd_stage.c` (1), `xhci_dbg.c` (4) and `msi4nt.h` (9) | Arrives as it stands: assembly already in arriving code is allowed, new assembly needs a design record (maintainers: "Allowed as it stands"; Q15; `AGENTS.md`, "Coding style"). `msi4nt.h`'s blocks do not arrive (7.1) |
| IRQL and lock readable at each function | Measured over all 32 `hcd_*.c`: of 1,613 function definitions, 811 state an IRQL in the comment directly above or at their declaration in a header; 496 mention a lock there. 23 of the 32 files state an IRQL for all or most of their functions in the comment at the file's head. No SAL annotation, `PAGED_CODE` or `alloc_text` is used. A sample: `hcd_svc.c` 29 of 31 at the function; `hcd_dma.c` 24 of 32; `hcd_io.c` 41 of 97; `hcd_rh.c` 4 of 24, the rest by the file's head comment; `hcd_pnp.c` 0 of 5 and `hcd_entry.c` 0 of 9, all by the head comment ("every function here runs at PASSIVE_LEVEL except ..."). Lock requirements are written in prose ("controller lock held", 67 times; "lock held", 156) where written | Not met at the function at arrival: the arrival only rewrites the comments that cite xHCI98's own work (7, change 7). Decided (maintainers: "Added after arrival, file by file"; Q15): F1 adds each function's IRQL and lock requirement after the arrival, file by file, as commits of their own, comments only, each checked against the code, before Phase 2 is ticked (`roadmap.md`, task 2.10). The head comments' blankets of the 23 files do not discharge the rule (maintainers: "Every function, no blanket"): each function is tagged, the blanket kept as a summary |
| Settings written by the INF and documented | 62 of the values read are written by the INFs and documented in xHCI98's `tuning.md`. `XhciResumeKeepBot` is written by xHCI98's Setup, not its INF. The 33 test-build values are written by no INF and documented nowhere | Task 2.9: the INF writes the 62 under their new names, less the seven of interrupt mode 4 (55; 6.2, "Not carried"), and `docs/using/` gets the settings page, from xHCI98's `tuning.md`, renamed (a document row in section 9). The settings check (task 0.5) needs an answer for the Setup-written value and the test build's values (question Q7), and its exemption list for the driver-written `RdcUsbReadyAtStart` (maintainers: "Exemption list, each justified"; the list exists, its row for this value added at the arrival) |
| Do not refuse what a client sends unless the system's own stack does | xHCI98 refuses URBs and requests in many places: `hcd_urb.c` returns an invalid-parameter, not-supported or invalid-request status at 67 sites, and nine named checks in `xhci_pipe.c` and `xhci_usbdx.c` (`XhciPipeUrbHeaderCheck`, `XhciPipeCheckRawSetup`, `XhciPipeIsoCheck`, `XhciPipeRecordCheck`, `XhciUsbdxV1Check`, `XhciUsbdxOpenCheck`, `XhciUsbdxCloseCheck`, `XhciUsbdxCapBlockCheck`, `XhciUsbdxGrantCheck`). Whether each matches what Windows' own stack refuses is not recorded beside each site | Arrives as it stands: changing a refusal is a change of behaviour. F2 lists every refusal site with its evidence or its lack, and feeds task 2.1's record |
| Error paths release what they acquired; no physical address above 4 GB assumed | xHCI98's design records hold it to both (`xhci_hw.h`: "There is no 64-bit DMA here") | Not read file by file here; F2's reading of the request path notes what it meets |

## 9. Provenance

`docs/legal-provenance.md`, "Code that has arrived", gets one row per file here, in the commit that brings it, by its rules: the file here; `xhci98`, its path at `044021d01` (`git show 044021d01:src/<file>` gives the text that arrived); the commit in full; the licence and notices as the file states them; the notices kept; what changed on arrival, in a sentence (which of the permitted changes of section 7 the file carries: for most, the names of section 6 and the include paths; for the INF also the lines not carried and the command timeout setting); the task. A file changed on arrival says so in its head comment, naming the source file and commit. The files that go to rdc-usb-core are recorded there.

Also recorded:

- **`msi4nt.h`**: nothing, since it is not carried (maintainers: "No MSI4nt"; 7.1). The record first proposed a row under "Exceptions", from these facts: it carries `SPDX-License-Identifier: MIT` and its own copyright line; xHCI98's record (`docs/contributing/legal-provenance.md`, "Third-party headers incorporated unchanged") lists it as its owner's work, vendored, never edited, at version 1 before its publication, with the SHA-256 of its copy.
- **xHCI98's own rows** for the arriving files are cited in each row: its record has rows for `hcd_quirk.c`, `xhci_quirk.c` and `xhci_quirk.h` (the ASM1042A wait, "rewritten from" the specification and its design record), and its section on the Linux xHCI quirk exception records that nothing was copied under it into `xhci_quirk.c` or `hcd_quirk.c`.
- **Documents**: the settings page made from xHCI98's `tuning.md`, and anything else taken from its documentation, get a row with the licence xHCI98 states for its documentation.

The licence statements, quoted, with no conclusion drawn:

- **xHCI98**, `LICENSE` at `044021d01`: "This program is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation; either version 2 of the License, or (at your option) any later version." and "SPDX-License-Identifier: GPL-2.0-or-later". Its `LICENSE-docs.md`: "This project's own documentation is licensed under the Creative Commons Attribution 4.0 International License (CC BY 4.0)", "SPDX-License-Identifier: CC-BY-4.0".
- **This repository**, `LICENSE`: the text of the GNU General Public License, version 2, with no notice of this project's own above or below it; `README.md`, "Licence": GPL-2.0-or-later; `LICENSE-docs.md`: CC BY 4.0 for the documentation (`legal-provenance.md`, "The licence statements, as they stand").
- **rdc-usb-core**, `LICENSE`: the text headed "Mozilla Public License Version 2.0", kept (maintainers: "Keep MPL 2.0").
- **`msi4nt.h`**: "SPDX-License-Identifier: MIT". Not carried (7.1).

## 10. How it will be tested

### 10.1 The build

With xHCI98's toolchain (`build-and-test.md`): for x86, MSVC 6.0 (`cl` 12.00.8804) with the Windows 2000 DDK (5.00.2195), its free environment for the release flavour and its checked environment with `BUILD_ALT_DIR=chk_qemu` for the test build; for amd64, WDK 7.1 (7600.16385), `fre x64 WNET`. Each build runs the checks of Phase 0: the text check (0.4), the import check against the carried lists (0.3), the settings check (0.5) against the INF and `docs/using/`, the arrival check of section 7, the flavour check (the marker and the version string in the image), and, once the INF gate is carried, the INF footprint. A check is shown to stop the build by planting what it refuses, as Phase 0's exit asks.

**B1.** The release and test builds for x86, and the release build for amd64, link with every check passing. **B2.** No string `xhci98`, `XHCI98` or `Xhci` followed by a capital letter is left in either image or in an INF, outside the C identifiers the images do not carry and the list of 6.1's kept names. The 64-bit build is built and checked here; it is read on a system in Phase 8.

### 10.2 Host tests

xHCI98's host suites, built and run as `test/run-host-tests.cmd` builds them (MSVC 6.0 with `XHCI_HOST_TEST`, and WDK 7.1's amd64 compiler for the amd64 layouts), in the repository each file goes to. No suite exercises an `hcd_*.c` file: the operating-system side has no host test in xHCI98, and gets none at arrival.

| Suites | What they cover | Run in |
|---|---|---|
| `test_membuf`, `test_membuf_amd64`, `test_ring`, `test_caps`, `test_port`, `test_ctx`, `test_xfer`, `test_iso`, `test_td`, `test_link`, `test_stream`, `test_quirk`, `test_strict`, `test_stage`, `test_xpipe`, `test_own`, `test_susp`, `test_poll`, `test_psw`, `test_pirq` | The core files of `src/xhci` | rdc-usb-core |
| `test_cmd` | `xhci_cmd.c` and `xhci_init.c`, included into the test file, over a modelled controller, with stand-ins for `hcd_svc.h`'s services | rdc-usb-core, with the two files |
| `test_packet`, `test_packet_amd64` | The usbport ABI declarations in `xhci_usbport.h`, both architectures | rdc-usb-core |
| `test_enum`, `test_hub`, `test_sshub`, `test_topo`, `test_desc`, `test_log`, `test_snap`, `test_tol`, `test_retry`, `test_func`, `test_bot`, `test_pipe`, `test_regsrc` | The files of `src/common` | rdc-usb-core |
| `test_sdeq` | Stream recovery; links `src/uas/uas_iu.c`, which is rdc-usb-class-drivers' | rdc-usb-core, once the dependency is settled (F4) |
| `test_usbdx`, `test_silent`, `test_dname`, `test_xport`, `test_msg4`, `test_msi`, `test_inj`, `test_dbg` | The `src/wdm` files of 4.2 (`test_msg4` also links the core's `xhci_poll.c`, `test_inj` its `xhci_caps.c`) | Here, `tests/`, by the build; `test_msg4` not carried, with `xhci_msg4.c` (7.1). The suites that also check mode 4's cases (among them `test_poll`, `test_retry`, `test_tol` and `test_snap`) lose those checks with the removal, so H1's counts for them are read against the removal list |
| `test_xhq`, `test_tracpi` | The query and firmware-table answers, linked with XHCITR's and the connection manager's files | Here, with the Tree (Phase 12); `test_tracpi` came to `tests/host` (`docs/testing/tree-answer-suites.md`) |

**H1.** Each suite passes, with the same count of checks as at `044021d01`, read from xHCI98's runner on the same toolchain first (step 2 of section 11).

### 10.3 Emulator readings

In QEMU guests, set up as xHCI98's `scripts/setup-qemu.ps1` and its per-system scripts do (`setup-qemu-win2k.ps1`, `-winxp`, `-vista`, `-win7` and the rest), with QEMU's `qemu-xhci` and `nec-usb-xhci` controllers, toward Phase 2's exit, on its systems: 98 SE with NUSB and without it, ME, 2000 SP4, XP SP3, and 32-bit Vista SP2 and 7 SP1 (`testing/test-plan.md`). xHCI98's guest images are its own, local and untracked; the guests here are built from the maintainers' media as the test plan says. xHCI98's scripts name the install media by their former file names; the media here are named as `docs/references/README.md` lists them, identified by SHA-256, and xHCI98's scripts are not changed for this. Every reading below is an emulator reading and is recorded as one, naming QEMU's version and the controller model.

| Reading | What is read |
|---|---|
| E0 | xHCI98 3.6.0.0's own release on each guest, the device rows of E2: the reference for E5 |
| E1 | The install from the INF: the controller and root hub with their approved names and `Retro Driver Consortium` as provider; the service `rdcuxhci` running; the registry and the driver folder listed before and after, showing under the controller's driver key exactly E1's expected set (below the table) and nothing named for xHCI98 |
| E2 | The device rows xHCI98's `scripts/vm-matrix/matrix-hcd.psd1` holds for Phase 2's devices: `usb-kbd`, `usb-mouse`, `usb-tablet` (HID), `usb-storage` and `usb-bot` (Bulk-Only; on 98 SE on NUSB's storage where present), `usb-audio` (composite audio), each on a root port at its expected speed, under Windows' own class drivers |
| E3 | Device Manager's disable, enable, remove and rescan on the controller and on each device of E2, the devices working after each (Phase 2's exit) |
| E4 | The log: with `RdcUsbLogDebugView` set to 1, DebugView shows the log's lines; with the test build, the port 0xE9 trace with the prefix `rdcuxhci: ` |
| E5 | The comparison: E2's rows read with this driver and with xHCI98 3.6.0.0 on the same guest image and devices give the same outcome for each row, the names aside. The two are read one after the other, never installed together: xHCI98 is uninstalled, or a fresh copy of the guest image is used, before this driver is installed |

The side-by-side reading first listed here as E6 is removed: side by side with xHCI98 is dropped (maintainers: "Yes, side by side is dropped"). E0 and E5 stay: parity is still measured against xHCI98 3.6.0.0.


**E1's expected set.** What the INF writes, by the section that installs on each system, the same for the release and the test build, which install from the same INF (the test build's `RdcUsbQemu...` values are written by no INF; they are set by hand only for the readings that need them, and E1 sets none):

- **98 SE and ME** (the INF's 98 SE and ME section): the 55 carried INF-written values of 6.2 under their new names, less `RdcUsbIntelPortSwitchReady`, and `RdcUsbXhciCommandTimeoutMs`: 55 values.
- **2000 SP4, XP SP3, 32-bit Vista SP2 and 7 SP1** (the 32-bit INF's NT sections): the 55 and `RdcUsbXhciCommandTimeoutMs`: 56 values.
- **64-bit systems** (the 64-bit INF, read with the amd64 build in Phase 8, not among Phase 2's systems): the 55, since the four values xHCI98's 64-bit INF does not write are among the seven not carried, and `RdcUsbXhciCommandTimeoutMs`: 56 values.
- **Not expected after an INF install on these guests**: `RdcUsbResumeKeepBot` (written by an installer, not the INF, until Q7 is answered); `RdcUsbIntelPortSwitchResult`, `RdcUsbIntelPortSwitchSession` and its `RdcUsbReadyAtStart` (written by the driver on an Intel controller only, and QEMU's `qemu-xhci` and `nec-usb-xhci` are not Intel's); every `RdcUsbQemu...` value; and never the values of interrupt mode 4, not carried (7.1): the seven `RdcUsbMsi...` values of 6.2's "Not carried" and `RdcUsbMode4Refusal`. Any value outside the expected set is a finding.

These counts replace the first ones (62, 63 and 59), which included the seven values of interrupt mode 4.

The counts are to be read again against the INF when it arrives (step 6) and corrected here if the INF says otherwise.

The device matrix reads its counters at the extension's offsets (`offsets-hcd.txt`) and its expectations name xHCI98's binary and settings. Where its scripts go, and how they are renamed, is for the record that places xHCI98's build and check scripts (`README.md`, "Still to be placed"). Until then E2 and E5 are read by hand or by xHCI98's harness pointed at the renamed driver, and the record says which.

Readings on real machines (one per system on a parity candidate, by the test plan) follow the emulator readings; they are not part of this record's steps.

## 11. Order of work

Each step ends in something checkable. "Q" refers to section 13.

| Step | Work | Checkable end | Depends on |
|---|---|---|---|
| 1 | The measuring script of section 2 tracked in `scripts/`, run over a clone of xHCI98 at `044021d01`, which is read only: no build here uses it, since no mirror stands in for the core (5.2) | `git rev-parse HEAD` in that clone gives the commit; the script reproduces section 2's figures | Task 0.1 (toolchains) |
| 2 | xHCI98's own host suites and build run in that clone with this repository's toolchain, unchanged, as the reference | H1's reference counts, and xHCI98's two x86 flavours and amd64 linked, recorded in `docs/testing/` | Step 1; task 0.1 |
| 3 | E0: xHCI98 3.6.0.0's release read in the Phase 2 guests | A test record per guest | Task 0.8 (test plan, guests, media) |
| 4 | The arrival check of section 7 written as a tracked script in `scripts/`: the rename table and path map, a comment stripper, and the explicit per-file list of the lines and regions of changes 4, 6, 8 and 9, the removal list of section 7.1 among them, read from xHCI98's files at `044021d01` as `git show` gives them | Run on a trial arrival made from xHCI98's files by the table and the lists, it passes; a token changed outside a comment, the table and the lists, planted in that trial, stops it (the trial's diff listed in the record of the step) | The names of section 6 (decided, Q5 and Q6); the one open part of Q6, the quirk names; for the removal list, Q17 (ii) |
| 5 | xHCI98's `xhci_*` files arrive in rdc-usb-core as they stand, in the folder it marks as the unadapted candidate (Q1, answered; 5.2), with their provenance recorded there; the sibling checkout set up, and the commit of rdc-usb-core the build expects recorded | rdc-usb-core's host suites of 10.2 pass there on the unadapted files; this repository's build finds the candidate in the sibling checkout at the commit it records, and stops at any other | rdc-usb-core's record of the candidate folder; task 0.6. Not Q3, which is about where files go as the core is adapted |
| 6 | The `src/wdm` files of section 4 arrive, with their provenance rows; `sources` points at the core; the import lists carried. With them, in the same change, what the settings check needs of the source that reads each value: the two INFs, renamed, with their `AddReg` sections (the command timeout setting included) and the wording of 6.3, and the settings page of `docs/using/` | B1 for x86 release and test builds, the settings check among the checks; a planted import stops the build | Step 5; the names of section 6 (decided, Q5, Q6 and Q8); Q7 for `RdcUsbResumeKeepBot` and the test build's values, and the exemption list of task 0.5 for `RdcUsbReadyAtStart` (decided, maintainers: "Exemption list, each justified"; the list and the check's support for it exist, and the row for this value is added in this step): without them the values no INF writes fail the settings check, so the step does not end; Q13; tasks 0.2, 0.3, 0.4, 0.5, 0.7 |
| 7 | `tests/` builds and runs the suites of `src/wdm` | H1 for those suites | Step 6 |
| 8 | The version resource, `txtsetup*.oem` and the silent install files arrive renamed, with the wording of 6.3; the INF footprint carried | B2; the footprint check passes; the settings check still passes | Step 6; Q9, Q10 and Q18 (answered), Q12 |
| 9 | E1 to E4, on 98 SE first, then the other Phase 2 systems | Test records | Step 8 |
| 10 | E5 | Test records | Step 9; step 3 |
| 11 | The amd64 release build | B1 for amd64 | Step 6 |

**Why the INF and the settings page arrive in step 6** (the record's proposal). The settings check runs before compilation and reads the value names in the source; if the source that reads a value arrived before the INF line that writes it and the page that documents it, the check would fail at step 6 and step 6 could not end with every check passing. So they arrive in the same change as that source. The alternative, a separately checked stage in which the settings check is held back until step 8, is not proposed: it would let the build pass with the rule of `AGENTS.md` unchecked.

Tasks 2.2, 2.7, 2.8 and 2.9 can be ticked when steps 6 to 10 are recorded and F1 is done, since the IRQL rule binds the code here; task 2.3 waits for F3.

## 12. Follow-ups named here

| Name | What | When |
|---|---|---|
| F1 | IRQL and lock requirement stated at every function of `src/wdm`, comments only, a commit per file, each checked against the code (`roadmap.md`, task 2.10). Every function gets its own tag (maintainers: "Every function, no blanket"): a file-header blanket stays as a summary but does not discharge the rule; the gap, the functions without a tag of their own (section 8 measured 811 of 1,613 with an IRQL at the function), is counted first and recorded | After the arrival, file by file, before Phase 2 is ticked (maintainers: "Added after arrival, file by file"; Q15, answered) |
| F2 | Every refusal of a client's request listed with its evidence that Windows' own stack refuses the same, or its lack | With task 2.1's record, after task 14.2 |
| F3 | The operating-system side reaches the core only through rdc-usb-core's contract: `hcd_svc.h`, `xhci_hw.h` and the public part of `xhci.h` replaced by it; the 125 fields and 842 functions reached directly brought behind it | After rdc-usb-core's contract and its choice of xHCI core; a record in each repository; task 2.3 |
| F4 | The straddling files split: the controller logic of `hcd_enum.c`, `hcd_cfg.c`, `hcd_susp.c`, `hcd_strict.c`, `hcd_sshub.c` and `hcd_retry.c` to rdc-usb-core; the 6 kernel call sites of `xhci_cmd.c` and `xhci_init.c` behind services; the Windows forms out of `xhci_hub.c`, `xhci_func.c`, `xhci_pipe.c`, `xhci_bot.c` and `xhci_regsrc.c`; `test_sdeq`'s link to the UAS driver | With F3 |
| F5 | The helper `rdcuhlpr.sys` arrives (`src/hlpr`), which the 32-bit INF names. **Arrived**, in `src/wdm/hlpr`, where `README.md` places xHCI98's `src/hlpr` (with the driver it serves): its four files by `scripts/arrival-wdm` (0 differences beyond the listed ones: the names of section 6, the version resource's strings, a new class GUID for its device, proposed, and the include and source paths), its comments rewritten; nothing of it rests on msi4nt, so nothing is cut (7.1). Built by `scripts/build-wdm.ps1` for x86 alone, release and qemu, with WDK 7.1's `WXP` environment as xHCI98 builds it, held to that toolchain by `scripts/check-helper-build.ps1`, its imports to `scripts/imports/rdcuhlpr.sys-x86.allow` (xHCI98's list); the x86 package folder holds it beside the INF. `src/wdm/hlpr/README.md` says what it is and why. Read on the 32-bit guests in QEMU: `testing/rdcuxhci-helper-and-32bit-nt.md`. The folder, the class GUID and the test value's name `RdcUsbQemuHlprInject` are decided (maintainers: "Accept all three"; `roadmap.md`, question 42): the helper's path here is `src/wdm/hlpr`, not the `src/hlpr` named at the head of this row, which is xHCI98's; the inventoried version resource strings are approved (roadmap question 30) | Before MSI is read on 32-bit Vista and 7 (Phase 6); the INF's helper lines arrived with the INF in step 6 (Q13) |
| F6 | `xhci_compat.h` no longer includes `<ntddk.h>`: the core takes its own types in every build | With F3 |
| F7 | `xhci_usbport.h` carved out of the core | With F3 |

## 13. Questions for the maintainers

Each lists the possible answers, and the record's proposal where it makes one. A question the maintainers have answered is marked so, with the decision; each open one names the question of `roadmap.md`, "Open questions", that carries it.

1. **Q1. The interim** (5.2): (a) a mirror; (b) a candidate core in rdc-usb-core; (c) wait; (d) a vendored copy here. Proposed: (b), with (a) as the fallback. **Answered** (maintainers: "Core files arrive in rdc-usb-core first"; `roadmap.md`, question 11): xHCI98's `xhci_*` files land in rdc-usb-core as they stand, in a folder there marked as the unadapted candidate, and `src/wdm` builds against them through the sibling checkout; one copy, adapted in place later behind the contract; no mirror is used (5.2).
2. **Q2. The licence under which xHCI98's code arrives** in rdc-usb-core (whose `LICENSE` is the MPL 2.0 text) and in this repository, recorded before any of it arrives, as was done for WINUSB and WINUSB 1.4. **Answered as far as this repository goes:** this repository is GPL-2.0-or-later (maintainers: "GPL-2.0-or-later") and rdc-usb-core keeps the MPL 2.0 ("Keep MPL 2.0"), stated as facts (5.2). What remains open is recorded in rdc-usb-core.
3. **Q3. The placement change** (4.1; open, `roadmap.md` question 12): the 12 `xhci_*.c` files of 4.2 and their headers come to `src/wdm` instead of rdc-usb-core, and rdc-usb-core's `README.md` table changes with it; and where `xhci_cmd.c`, `xhci_init.c` and `xhci_evt.c` go first: (a) rdc-usb-core, straddling, as proposed; (b) `src/wdm` until F4. Since Q1's answer every `xhci_*` file lands first in rdc-usb-core's unadapted candidate; this question is now where these files go as the core is adapted in place. **Answered in part** (maintainers: "rdc-usb-windows, src/wdm"): `xhci_msi.c`, `xhci_msi.h`, `xhci_hlpr.c` and `xhci_hlpr.h` live in `src/wdm` long term; they sit in rdc-usb-core's candidate folder for now so that the driver builds, and move to `src/wdm` when the core is adapted (rdc-usb-core's Phase 4) (4.2). The other files of 4.2 proposed for `src/wdm`, and the three straddling ones, stay open.
4. **Q4. How rdc-usb-core is embedded** (5.3): (a) a submodule, proposed, at `src/core` or another path; (b) a sibling checkout with a pinned commit; (c) a vendored copy. A new folder changes the layout tables. **Answered:** (b) for now, (a) once rdc-usb-core is pushed (5.3); the submodule's path is `roadmap.md` question 24.
5. **Q5. The names of 6.1**, every one, and the user-visible wording of 6.3 (`roadmap.md` question 13; the prefix `rdcu` itself is kept, maintainers: "Keep rdcu"). **Answered:** the names of 6.1 as proposed (maintainers: "Accept as proposed"), except the private request codes, left to Q16, and the silent install's files, left to Q12. The names Device Manager shows, in 6.3, are approved (maintainers); the other strings inventoried for 6.3 are also approved (`roadmap.md`, question 30).

    The maintainers later approved the inventoried wording in question 30.
6. **Q6. The settings of 6.2**: the reading of "specific to one controller type" used for `RdcUsbXhci...`, and each row's name; and whether the 15 quirk names stay in rdc-usb-core's `xhci_quirk.h` as they stand in xHCI98 (`roadmap.md` question 14). **Answered in part:** the reading and each row's name as 6.2 has them, with the command timeout setting's name `RdcUsbXhciCommandTimeoutMs` (maintainers: "Accept as proposed"). Still open: whether the 15 quirk names stay in rdc-usb-core's `xhci_quirk.h`.
7. **Q7. Values the INF does not write**: (a) the INF writes `RdcUsbResumeKeepBot`, which xHCI98's Setup writes; (b) the installer writes it and the settings rule names the installer. And the test build's 33 values: (a) the rule exempts the test build, the values listed in `docs/testing/`; (b) a test-build INF section writes them (open, `roadmap.md` question 15). And values the driver writes itself and reads back: one has now appeared, `RdcUsbReadyAtStart` in the volatile key `RdcUsbIntelPortSwitchSession` (6.2); how the settings check treats it was `roadmap.md` question 9 (maintainers: "Decide when one appears"). **Answered for that value** (maintainers: "Exemption list, each justified"): a tracked list names each such value with its reason and where it is documented, and the settings check passes those and nothing else; the list (`scripts/settings/exemptions.allow`) and the check's support for it exist, and the row for this value is added at the arrival (task 0.5). `RdcUsbResumeKeepBot` and the test build's values stay open.
8. **Q8. The key for every controller at once**: `Services\RdcUsb`, proposed, or another name (`roadmap.md` question 16). **Answered:** `Services\RdcUsb` (maintainers: "Accept as proposed").
9. **Q9. The version** `rdcuxhci.sys` and its INF carry, and their `DriverVer`, which also decide how Windows ranks the two INFs for one controller (task 11.17; `roadmap.md` question 17). **Answered** (maintainers: "0.1.0.0, rising to 1.0.0.0 at parity"): the version starts at 0.1.0.0; 1.0.0.0 at the parity release. The reason first given with it, that where both drivers match a controller Windows not prefer this one, no longer applies: side by side with xHCI98 is dropped (maintainers: "Yes, side by side is dropped"); the numbers stand. The date of `DriverVer` is the build's stamp, required by the INF file format (6.3), with no special handling (Q18, answered).
10. **Q10. The version resource's `LegalCopyright` and `CompanyName`**, which must keep the licence statements true (`roadmap.md` question 10, with the copyright-holder line). **Answered:** `LegalCopyright` follows the line `Copyright (c) 2026 Retro Driver Consortium` (maintainers: "Retro Driver Consortium"); `CompanyName` is `Retro Driver Consortium`, following the decided provider name (6.3). The wording that names the licence beside the line is not drafted yet.
11. **Q11. `msi4nt.h`**: (a) vendored unchanged in `src/wdm`, recorded under "Exceptions", proposed; (b) fetched from its own repository into `external/` once it is published (`roadmap.md` question 18). **Answered** (maintainers: "No MSI4nt. But OS level MSI from Vista onwards is same policy as xhci98"): neither; `msi4nt.h` is not vendored and not fetched, and interrupt mode 4, which rests on it, is not carried; the operating system's own message-signalled interrupts on Vista and later are carried as xHCI98 handles them, the x86 helper's part included (7.1).
12. **Q12. The silent install's files**: `src/wdm`, proposed, or `src/installer`; and their names (open, `roadmap.md` question 19).
13. **Q13. The INF lines not carried**: `[XhciMsi.DelFiles]` and `DelService=xhcimsi`, proposed dropped; and whether the helper's lines arrive with the INF in step 6, pointing at a file not yet built, or with F5 (open, `roadmap.md` question 20).
14. **Q14. Comments that name xHCI98's files**: kept as they stand, proposed, or rewritten (`roadmap.md` question 21). **Answered** (maintainers: "Rewrite on arrival"): comments that cite xHCI98's own tasks, design records and question labels are rewritten or removed as the files arrive, keeping the technical reason each comment gives. With it the permitted changes gain comment text and the arrival check compares the files with comments stripped (section 7); the check script is step 4's work.
15. **Q15. Two rules as the code stands**: whether x86 inline assembly is allowed under "C only"; and whether F1's IRQL and lock comments may be added in the arrival itself, or only after it, as proposed (`roadmap.md` question 22, with the NASM stubs from WINusb beside it). **Answered** (maintainers: "Allowed as it stands"): the inline assembly already in xHCI98's files arrives as it stands; "C only" rules out C++; assembly already in arriving code is allowed and new assembly needs a design record (`AGENTS.md`, "Coding style"). And when the IRQL and lock statements are added (maintainers: "Added after arrival, file by file"), (b): the arrival only rewrites the comments that cite xHCI98's own work (change 7); each function's IRQL and lock requirement is added afterwards by F1, file by file, as commits of their own, each checked against the code (section 8; `roadmap.md`, task 2.10, and question 22).
16. **Q16. The private request codes and their macro names**: kept at arrival, proposed, with their shape left to task 2.1 (open, `roadmap.md` question 23). **Answered in part:** the macro names that name xHCI98 are renamed, `XHCI98` to `RDCU` (maintainers: "Only the ones naming xHCI98"; section 6); the codes, their shape and the names that do not name xHCI98 stay open. The streams shape is decided ("Windows 8 shape + extension"); the extension's codes and names are task 2.1's.
17. **Q17. What is left of interrupt mode 4, and how its removal is drawn** (7.1; `roadmap.md` question 31). Raised by reading the code the decision removes. **Answered in part.** (i) What `RdcUsbInterruptMode` `4` does once mode 4 is gone: (a) it runs as `0`, as xHCI98 runs it on 98 SE and ME and as it runs a reserved value; (b) it is refused as an invalid value, so the default stands. Either way the settings page documents `0` to `3`. **Answered** (maintainers: "Treated as automatic"): a value `4` found in the setting makes the driver fall back to its automatic choice and say so in its log (section 7, change 9). (iii) The fields, counters and reason codes of mode 4 in `hcd.h`, `xhci.h` and `xhci_counters.h`: (a) removed, the Tree's counter layout and the device matrix's offsets following; (b) kept as reserved, unused, so that layouts and numbers stay xHCI98's. **Answered** (maintainers: "Kept as reserved"), (b): they stay in place, unused and zero, in the driver's structures and in the snapshot the USB Tree reads, so that the structure layouts and the snapshot's format stay as xHCI98's; removing them later needs a design record (7, change 8; 7.1). Still open, (ii): `HcdMsgNtFindRoutine` in `hcd_msgnt.c`, with `HcdMsiFindRoutineLook` and `HcdMsiResolve` in `hcd_msi86.c`, serves the Intel port switchover on x86 (its `ZwCreateKey`, task 6.3) as well as msi4nt: (a) `hcd_msgnt.c` arrives reduced to that routine and its lock; (b) the routine moves to `hcd_msi86.c` beside the look, a move the arrival check lists. **Proposed: (b).** Read at `044021d01` (`git grep` of `HcdMsgNtFindRoutine`, `HcdMsgNtLock`, `HcdMsiFindRoutineLook` and `HcdMsiResolve` over `src/` and `test/`): with mode 4 removed, the routine's one remaining caller is the `XHCI_PSW_OP_ROUTINE` case of `hcdPswGuardOp` in `hcd_ctl.c` (about line 1453), x86 only, the guard the core's `xhci_psw.c` calls (`test_psw` stands in for it in the host suite); amd64 takes `ZwCreateKey` directly. The routine calls only `HcdMsiFindRoutineLook` and `HcdMsiResolve`, both in `hcd_msi86.c` and carried. Its lock `HcdMsgNtLock`, an event, is set up by `HcdMsgNtInit` from `DriverEntry` (`hcd_entry.c` line 108); the rest of `HcdMsgNtInit` (the copy of the registry path) and `HcdMsgNtEnd` serve msi4nt alone. So under (b) the routine and its lock move to `hcd_msi86.c`, the lock's setup with them as a reduced initialiser called from `DriverEntry` where `HcdMsgNtInit` was, and `hcd_msgnt.c` does not arrive at all, leaving no file named for msi4nt's seam; the move and the reduced initialiser are listed by the arrival check under change 8. Under (a) a file of 864 lines arrives as one routine, its lock and that initialiser.
18. **Q18. The date in `DriverVer` beside the version** (6.3; `roadmap.md` question 32). Windows ranks two drivers that match a device equally by the date in `DriverVer` before their version, as Microsoft's documentation of driver ranking describes it for Windows Vista and later (to be read and cited for 98 SE, ME, 2000 and XP when task 11.17 is worked); a build's stamp later than the date in xHCI98 3.6.0.0's INFs would then rank this driver first despite 0.1.0.0. (a) The rule "A controller keeps its current driver" is held by the installer alone (task 11.17), whatever the ranking; (b) the build stamps a date no later than xHCI98's; (c) another way the maintainers name. **Answered:** no special handling (maintainers: "Don't worry about this, users will uninstall their existing xhci98 if they have one."; "Yes, side by side is dropped"). With side by side dropped, this project is never installed where xHCI98 is (task 11.17), so how the two INFs rank for one controller does not arise; the build stamps the date the INF file format requires. `notes-driver-ranking.md` is kept as a record of facts.
