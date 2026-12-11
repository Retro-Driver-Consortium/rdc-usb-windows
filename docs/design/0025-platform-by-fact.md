# 0025 - The platform asked by fact, not by the WDM version

**Status: Agreed under the maintainers' decision in roadmap question 2029 for the platform-by-fact rule.** Task 2.12 records the maintainers' direction and roadmap questions 740 to 745 record agreement on its implementation. The later stages have their own question status below. The helper, its host test and the build's check are built. Stage 1, `rdcuxhci.sys`'s ten uses, is converted and read (`docs/testing/platform-stage1.md`); stage 5, `rdcucm.sys`, is converted and built, not read yet in a guest (section 9.1, `docs/testing/platform-stage5.md`); stage 4, `rdcuehci.sys`, and the uses of `rdcu_hcd_ctl.c` in stages 2 and 3 are converted and their host suites run, not built yet by a whole build and not read yet in a guest (section 9.3, `docs/testing/platform-stage4.md`); the rest of stages 2 and 3, `rdcuxhci.sys`'s other files, is converted, its host suite run and its objects compiled, not linked yet and not read yet in a guest (section 9.4, `docs/testing/platform-stage23.md`). Six questions, roadmap 740 to 745, each decided under the maintainers' standing instruction by its recommended option; not by the maintainers' own choice; an independent review agreeing. Three more, 1264 to 1266, of stage 5, decided the same way (section 11); an independent review agreeing. Three more, 1304 to 1306, of section 9.2, decided the same way (section 11); an independent review agreeing. Four more, 1334 to 1337, of section 9.3, decided the same way (section 11); an independent review to agree. Two more, 1707 and 1708, of section 9.4, decided the same way (section 11); an independent review to agree.

**Roadmap:** task 2.12. Its twin is rdc-usb-class-drivers record 0021, with the same rule and the same helper; rdc-winwdm's record 0006, section 7.3, asks for it.

## 1. What was asked

(maintainers: "Can we fix the arrived drivers to not tell 9x and NT apart by the 1.10 vs 1.0 method?") And, on what Windows 95 reports: (maintainers: "I think Windows 95 should still report WDM 1.0 because there are other drivers that we do not control. For our own class drivers, we can control those.")

So Windows 95 goes on reporting WDM 1.0 under rdc-winwdm, and this is not about a 1.10 there. It is that a driver of this project must not take the number for a kernel:

- `IoIsWdmVersionAvailable(1, 0x10)` is TRUE on NT 3.1 to 4.0 under `WDMHOST.SYS`, which are not Windows 2000 (rdc-winwdm record 0003, section 3.7; its target is 1.20, at which they would be taken for XP);
- the answer can be lowered, for one driver or on a whole host, by the troubleshooting override rdc-winwdm's record 0006 proposes: on NT this project's drivers told 1.0 end their threads the Windows 98 way and read firmware the system owns (its section 4.1);
- a host has services above the level it reports, so the number does not say what is there either way.

The work is therefore not urgent as a whole: it is staged (section 9), by which uses are wrong on a winwdm host that the image can load on.

**The rule.** One rule for both repositories (rdc-usb-class-drivers record 0021 and rdc-usb-windows record 0025), applied to each use in this order:

1. **The fact itself, where there is one.** Is a service there: look it up, or make the call and read its answer. Does the stack below or above do something: ask it (an interface queried, a property asked, a driver object's name read). Is a resource of a kind: look at the resource. The WDM version is none of these.
2. **The platform, where the use is about the kernel as a whole** (a wait on a thread object, the Plug and Play manager's order, the class stack above, a VxD): `RdcuPlatIsVmm` or `RdcuPlatIsNt` (section 3).
3. **Which Windows, only where the kernel is NT already and no fact of 1 is there** (section 5).
4. **The WDM version decides nothing by itself.** It may stand as the second half of a test whose first half is 2 (section 5), and it may be logged.

## 2. What is not touched

Behaviour on 98 first edition to 11, in every stage: the platform answer equals the (1, 0x10) test on each of those systems that was read (section 3). Windows' names, settings, INFs and packages.

## 3. The helper

`rdcuplat.h` and `rdcuplat.c`, the same bytes in both repositories (SHA-256 with CRLF endings in section 8), one object in each image. `DriverEntry` calls `RdcuPlatInit` first, with the registry path it was given; the answer is kept and every later question reads it, at any IRQL. (`IoIsWdmVersionAvailable` is for PASSIVE_LEVEL; two drivers keep copies of its answer for that alone.)

| Fact | VMM | NT |
|---|---|---|
| The registry path given to `DriverEntry` | does not begin with `\REGISTRY\` | begins with it, in any case |
| The code selector (x86) | not 0x0008 | 0x0008 |

Both facts must say the same. It is the platform check of rdc-usb-class-drivers record 0013, question 180, read there on 98 first edition, 98 SE and ME (`System\CurrentControlSet\Services\Class\...`, selector 0x0028) and on 2000 and XP (`\REGISTRY\MACHINE\...`, 0x0008), emulator readings (rdc-usb-class-drivers `docs/testing/serial-vcomm-probe.md`). Nothing else is needed of a system: no import, no call, no memory read but the string `DriverEntry` was given.

- **No path, or the facts disagree: neither question is TRUE.** So each use says, by which of the two it asks, what it does when unsure; a path that only one kernel survives is taken only when that kernel is sure (question 741).
- **x64.** An image of 64 bits runs under NT alone; VMM never loads one. The answer is NT at compile time and the selector is not read: the 64-bit kernel's is 0x0010, and the x86 rule would call it VMM's. So the code selector idea does not carry to x64, and needs no carrying.
- **Under rdc-winwdm on Windows 95** (`WINWDM.386`): the path is in NTKERN's form (its record 0004, sections 3.8 and 3.15, R1; `rdcuxhci.sys` was given `System\CurrentControlSet\Services\Class\USB\0000`, its `docs/testing/evidence/vmm-stage-2-osr2-xhci-interrupt-claimed.txt`), and an image of its runs under VMM's flat selector (R1). The path read; the selector in an image there not read.
- **Under rdc-winwdm on NT 3.1 to 4.0** (`WDMHOST.SYS`): the host makes the path from the one NT gave it, with `\Drivers\<name>` behind it (its `src/host/hmain.c`), so it begins with `\REGISTRY\` in whatever case NT used; the image runs in NT's kernel under its selector. From its source; the two facts not read in a guest there.
- **Vista to 11, x86 and x64:** x86 not read; the selector is the kernel's since NT 3.1 and the path the I/O manager's. x64 needs neither.
- **A loader that gives no path, or another form,** makes the answer unsure and leaves the driver on what it does then; it never makes VMM out of NT or the reverse by one fact.
- **Assembly.** `mov s, cs` is one instruction of new assembly, which `AGENTS.md` asks a record for: no intrinsic of MSVC 6.0 reads the selector. It executes in every mode with no fault and no side effect.

Where it is: `src/wdm/rdcuplat.h` and `rdcuplat.c` (question 745). SHA-256, with CRLF endings: `rdcuplat.h` `78686e76ea99644dcfe0d7abb585ae738d79046c7d93446591668911b954abb7`, `rdcuplat.c` `89a974e0a5001c7ec3fe02e4d406fb95969cefcfac7ab31d9e11fd365f327e36`.

## 4. Every use

Read at `af914fa`: 87 uses of `IoIsWdmVersionAvailable` in 35 files under `src/wdm`, two of them in `msi4nt.h`, carried verbatim; 68 of (1, 0x10), 14 of (6, 0), 4 of (1, 0x20), 1 of (1, 0x30). 52 in `rdcuxhci.sys`'s own files, 29 in `rdcucm.sys`'s, 2 in `rdcuehci.sys`'s, 2 in `rdcuhlpr.sys`'s. rdc-winwdm's record 0006, section 7.2, counted 87 at an earlier commit. By kind, as the table sorts them: 51 (a), 11 (b), 16 in pairs that ask (a) and (b) together, 7 (c), where a fact can stand in the platform's place, and 2 verbatim. The check's list sorts by file and argument and so more coarsely (63 platform, 18 which, 4 service, 2 verbatim).

(a) a platform fact; (b) which Windows; (c) whether a service or a behaviour is there. "95" is Windows 95 under `WINWDM.386`, which answers 1.0; "NT 3.1 to 4.0" is under `WDMHOST.SYS`, which answers 1.10. `rdcucm.sys` was run on neither, `rdcuehci.sys` on neither; "right" there and in the table is by reading the source unless a record is named. "Lowered" is the override.

| Use | Asks for | Kind | What is asked | On 95 today | On NT 3.1 to 4.0 today | Becomes |
|---|---|---|---|---|---|---|
| `rdcu_hcd_acpi.c` 236 | (1, 0x10) | c | an ACPI system owns the firmware tables | right | wrong: no system there has ACPI, and the tables are left unread | the fact: no ACPI system; until one is found that 2000 and later and NT 4.0 both answer, not VMM (unsure: left to the system) |
| `rdcu_hcd_ctl.c` 789 | (1, 0x10) | a | the cancelled status of the class drivers above | right | ours above, 2000's taken | `RdcuPlatIsNt` |
| `rdcu_hcd_ctl.c` 801 | (1, 0x10) | a | the unplug policy the class drivers above need | right | as 789 | `RdcuPlatIsNt` |
| `rdcu_hcd_ctl.c` 825, 826 | (1, 0x10) and (1, 0x20) | a, b | 2000, whose `usbstor` loses the BOT tag over a resume | right | wrong: taken for 2000, whose `usbstor` is not there; a default of one setting | `RdcuPlatIsNt` and which Windows (section 5) |
| `rdcu_hcd_ctl.c` 972 | (1, 0x10) | a | 98 SE's install prompts for a new device (the silent install) | not read | right | `RdcuPlatIsVmm` |
| `rdcu_hcd_ctl.c` 1703, 1704 | (1, 0x10) and (6, 0) | a, b | 9x, 2000 to XP, or Vista and later, for the port switchover | right | taken for 2000 to XP; its effect not read | platform, then (6, 0) |
| `rdcu_hcd_ctl.c` 2218 | (1, 0x10) | a | an interrupt below 16 is the 8259's | right | a 8259 HAL there too, left unsteered: safe | `RdcuPlatIsVmm` |
| `rdcu_hcd_ctl.c` 2416 (two), 2538 (two) | (1, 0x10) and (6, 0) | a, b | 2000 to XP, where Windows offers a chipset-routed line the firmware's tables lack | right | wrong: taken for 2000 to XP; what the host's resources do with it not read | platform, then (6, 0), then not a hosted NT (section 5) |
| `rdcu_hcd_ctl.c` 2518, 2519 | (1, 0x10) and (1, 0x20) | a, b | 2000, whose arbiter keeps a listed line | right | wrong: taken for 2000 | as 825 |
| `rdcu_hcd_ctl.c` 3341 | (1, 0x10) | a | an interrupt line held at the start is looked for, on 98 and ME | right | right | `RdcuPlatIsVmm` |
| `rdcu_hcd_ctl.c` 3498 | (1, 0x10) | c | `DevicePropertyAddress` is answered | right | right: the host answers it | the property asked, its failure the way to the other one; what 98 does with an unknown property to be read first, until then `RdcuPlatIsNt` |
| `rdcu_hcd_ctl.c` 3579, 3580 | (1, 0x10) and (6, 0) | a, b | 2000 to XP, where a line that cannot be connected is polled | right | taken for 2000 to XP, and it is what is wanted: the poll | the fact: the connect failed; on VMM as now |
| `rdcu_hcd_ctl.c` 3975 | (1, 0x10) | c | the connection manager's filter below answers its interface | right | right | the interface asked wherever a filter can be below; until 98's answer to the query is read, `RdcuPlatIsNt` |
| `rdcu_hcd_ctl.c` 4407 | (1, 0x10) | a | a thread ends by the calls chained on its stack | right | right; lowered to 1.0, the end of 98 SE on NT | `RdcuPlatIsVmm` |
| `rdcu_hcd_ctl.c` 4531 | (1, 0x10) | a | a thread object may be waited for | right | right; lowered, a weaker join | `RdcuPlatIsNt` |
| `rdcu_hcd_dma.c` 1363 | (1, 0x10) | a | NT's adapter, whose grant is judged next | right | right: the grant judges | `RdcuPlatIsNt` |
| `rdcu_hcd_door.c` 467 | (1, 0x10) | a | the door is named `HCD<n>`, which the 9x tools open | right | right | `RdcuPlatIsVmm` |
| `rdcu_hcd_door.c` 471 | (6, 0) | b | 2000 to XP get the alias `HCD<m>` for `usbui.dll` | none | an alias no program there needs: harmless | stays, (6, 0) |
| `rdcu_hcd_door.c` 472 | (6, 0) | b | Vista's WMI | none | none | stays, (6, 0) |
| `rdcu_hcd_door.c` 3749 | (1, 0x10) | a | the form of one answer, as 98 and ME give it | right | right | `RdcuPlatIsVmm` |
| `rdcu_hcd_hubfdo.c` 484 | (1, 0x10) | a | what power the parent asks for after a system power request | right | right | `RdcuPlatIsNt` |
| `rdcu_hcd_inj.c` 2891, 2920, 3331 | (1, 0x10) | a | the test build's machine key is read at this point | right | right | `RdcuPlatIsNt` |
| `rdcu_hcd_inj.c` 3274, 3383 | (1, 0x10) | a | as 4407 and 4531, the test build's reader | right | right; lowered as there | `RdcuPlatIsVmm`, `RdcuPlatIsNt` |
| `rdcu_hcd_io.c` 2415 | (1, 0x10) | a | the isochronous release the 9x class drivers need | right | right | `RdcuPlatIsVmm` |
| `rdcu_hcd_msg4.c` 53, 56 | (1, 0x10) and (6, 0) | a, b | the system class of interrupt mode 4 | right | taken for 2000 to XP; mode 4 not read there | platform, then (6, 0): done, `RdcuPlatIsNt` then (6, 0), with the kernel's version asked before msi4nt's hosted build is started (design record 0009, section 13) |
| `rdcu_hcd_msi86.c` 108 | (6, 0) | b | Vista and later, whose MSI is the system's | none | none | stays, (6, 0); the pair itself is the helper's answer already |
| `rdcu_hcd_msi86.c` 114 | (1, 0x10) | a | the NT 5 filter, the helper | right | taken for 2000; the helper is not there and its absence is handled | `RdcuPlatIsNt` |
| `rdcu_hcd_pdo.c` 1968 | (1, 0x10) | a | a device's text is kept in an ANSI devnode | right | right | `RdcuPlatIsVmm` |
| `rdcu_hcd_pdo.c` 2244, 2415, 3303 | (1, 0x10) | a | the 9x Plug and Play manager's order: the carry, the late delete, the ghost start | NTKERN's order assumed of WINWDM's; not read | right | `RdcuPlatIsVmm` |
| `rdcu_hcd_pdo.c` 3750 | (1, 0x20) | b | XP and later, where a function answers its bus information | no answer | no answer, as 2000 | as 825; no client there asks (amended in section 9.5) |
| `rdcu_hcd_pool.c` 48 | (1, 0x10) | b | NT 6.2 and later, by the shared page | right, the page not read | the page read: `rdcuxhci.sys` started on all four (rdc-winwdm `docs/testing/wdmhost-bus-drivers.md`), what the field holds on NT 3.x not read | (6, 0) before the page |
| `rdcu_hcd_stage.c` 537 | (1, 0x10) | a | staging's NT rules | right | right | `RdcuPlatIsNt` |
| `rdcu_hcd_susp.c` 619, 702, 4073, 4230 | (1, 0x10) | a | as 4407 and 4531, the suspend workers | right | right; lowered as there | `RdcuPlatIsVmm`, `RdcuPlatIsNt` |
| `rdcu_hcd_tmr.c` 365 | (1, 0x10) | c | `ExSetTimerResolution` is there | right | the look fails and says so | the routine looked for, behind `RdcuPlatIsNt` |
| `rdcu_hcd_tmr.c` 380 | (6, 0) | b | Vista and later: the helper is asked at the start | none | none | stays, (6, 0) |
| `rdcu_hcd_urb.c` 2101 | (6, 0) | b | the USBDI version to report | 0x500 | 0x500 | stays, (6, 0) (amended in section 9.5) |
| `ehci/rdcu_ehci_pnp.c` 1915 | (1, 0x10) | a | as `rdcu_hcd_ctl.c` 789 | right | ours above, 2000's taken | `RdcuPlatIsNt` |
| `ehci/usbdi.c` 2460 | (1, 0x10) | a | as `rdcu_hcd_pdo.c` 3303 | as there | right | `RdcuPlatIsNt` |
| `hlpr/rdcu_hlpr_entry.c` 254 | (1, 0x10) | a | the NT kernel, or the load is refused | not loaded | not loaded | `RdcuPlatIsNt` |
| `hlpr/rdcu_hlpr_entry.c` 268 | (6, 0) | c | `IoConnectInterruptEx` and its pair are there | not loaded | not loaded | the pair looked for, with no version before it |
| `msi4nt.h` 5784, 5787 | (1, 0x10) and (6, 0) | verbatim | msi4nt's own | right | taken for 2000 to XP | msi4nt's: a system class its host can give it |
| `cm/rdcu_cm_callwk.c` 188 | (1, 0x10) | a | CONFIGMG is the way to the bridges | not run | not run | `RdcuPlatIsNt` |
| `cm/rdcu_cm_dsdos.c` 104 | (6, 0) | c | the routine of the device property is there | none | none | stays: the routine's look can fail for want of memory, which the version cannot (the source says so) |
| `cm/rdcu_cm_ejectos.c` 1214, 1239 | (1, 0x10) | a | the bridges are reached through the bridge filter | not run | not run | `RdcuPlatIsNt` |
| `cm/rdcu_cm_entry.c` 314, 509, 525 | (1, 0x10) | a | the host interface role alone, the resident object, no unload | not run | not run; lowered, 98 SE's package on NT | `RdcuPlatIsVmm`, `RdcuPlatIsVmm`, `RdcuPlatIsNt` |
| `cm/rdcu_cm_entry.c` 539 | (1, 0x10) | b | NT's gates, one of them by the shared page | not run | wrong by its reading: the page on NT 3.x | `RdcuPlatIsNt`; the page only after (6, 0) or where the platform is 2000 and later (section 5) |
| `cm/rdcu_cm_net.c` 2134 | (1, 0x10) | a | no IRP follows a REMOVE | not run | not run | `RdcuPlatIsNt` |
| `cm/rdcu_cm_nhi.c` 873, 910 | (1, 0x10) | a | the loss is reconciled by the bridge filter | not run | not run | `RdcuPlatIsNt` |
| `cm/rdcu_cm_oscnt.c` 308 | (1, 0x10) | c | the kernel can be asked for a routine | not run | not run | the helper's lookup found or not, behind `RdcuPlatIsNt` |
| `cm/rdcu_cm_oscnt.c` 430 | (1, 0x10) | a | NT's _OSC | not run | not run | `RdcuPlatIsNt` |
| `cm/rdcu_cm_oscnt.c` 2222 | (1, 0x20) | b | 2000, where `RtlGetVersion` is not there | not run | wrong by its reading: NT 3.1 to 4.0 go on as 2000 does, on boards none of them has | as 825 |
| `cm/rdcu_cm_oscnt.c` 2418 | (1, 0x30) | b | Server 2003 and later | none | none | stays: no host answers above 1.20 |
| `cm/rdcu_cm_oscos.c` 112, 1300 | (1, 0x10) | a | the _OSC of 98 SE and ME | not run | not run | `RdcuPlatIsNt`, `RdcuPlatIsVmm` |
| `cm/rdcu_cm_pool.c` 60 | (1, 0x10) | b | as `rdcu_hcd_pool.c` 48 | not run | as there | (6, 0) before the page |
| `cm/rdcu_cm_power.c` 791 | (1, 0x10) | a | NT's power path | not run | not run | `RdcuPlatIsNt` |
| `cm/rdcu_cm_qryos.c` 149 | (1, 0x10) | a | the query's answers, kept for a raised IRQL | not run | not run | `RdcuPlatIsNt`, its own copy gone |
| `cm/rdcu_cm_reenum.c` 4815 | (1, 0x10) | a | the route: the filter, or CONFIGMG | not run | not run | `RdcuPlatIsNt` |
| `cm/rdcu_cm_reg.c` 374 | (1, 0x10) | a | the read path's setting is NT's | not run | not run | `RdcuPlatIsNt` |
| `cm/rdcu_cm_rirqos.c` 589, 591 | (1, 0x10) and (6, 0) | a, b | which library serves the ring interrupt | not run | taken for 2000 to XP; not run | platform, then (6, 0) |
| `cm/rdcu_cm_statos.c` 92 | (1, 0x10) | a | the kernel for the status report | not run | not run | `RdcuPlatIsNt` |
| `cm/rdcu_cm_thr.c` 841, 857, 872 | (1, 0x10) | a | 98 SE's registry gate | not run | not run | `RdcuPlatIsVmm` turned about |
| `cm/rdcu_cm_thr.c` 1218 | (1, 0x10) | a | a thread object may be waited for | not run | not run | `RdcuPlatIsNt` |

**Wrong today, on a host the image loads on** (`rdcuxhci.sys` on NT 3.1 to 4.0): `rdcu_hcd_ctl.c` 825 and 826, 2416, 2518 and 2519, 2538; `rdcu_hcd_acpi.c` 236; `rdcu_hcd_pool.c` 48, whose page is read there with a field that may not exist. By reading, each takes NT 3.1 to 4.0 for 2000; none was seen to fail in rdc-winwdm's readings. **On Windows 95:** none by reading; the four uses that assume NTKERN's Plug and Play order or its prompts (`rdcu_hcd_pdo.c` 2244, 2415 and 3303; `rdcu_hcd_ctl.c` 972) are not read there.

**A third answer.** `RdcuPlatIsVmm` does not tell Windows 98's NTKERN from `WINWDM.386`. No use of the table was found that needs it: each that asks for VMM asks for something of VMM, CONFIGMG or the 9x class drivers, or uses documented calls alone (`HcdThreadEnd9x` chains `KeSetEvent` and `PsTerminateSystemThread`, taken from the import table). The four above are to be read on Windows 95 before one is added.

## 5. Which Windows

- **Vista and later, (6, 0):** stays. On VMM and on the hosts it is FALSE (no host reports above its target, 1.20; the override only lowers), on real Windows it is right.
- **The kernel's shared page** (`SharedUserData`, `NtMajorVersion`): read only once (6, 0) is TRUE, or where the kernel is NT and known to be 5.0 or later. On VMM there is no such page and a read faults. On NT 3.x whether the field is there is not read (rdc-winwdm roadmap question 20); `MmIsAddressValid`, which would guard it, is not exported by 98 (`gap-analysis/wdm9x.csv` has no row of it).
- **2000 told from XP, (1, 0x20), and from NT 3.1 to 4.0:** there is no call for it an image that loads on 98 can import: `PsGetVersion` and `RtlGetVersion` are not there, nor is `MmGetSystemRoutineAddress`, by which they would be looked for (`gap-analysis/calls.csv`). So: the platform, then not (1, 0x20), then the page's major version 5, once the page is read on NT 3.1, 3.5, 3.51 and 4.0 and found there with a version below 5 or zero. Until then the platform takes (1, 0x10)'s place and the rest stands (question 742).
- A registry value (`CurrentVersion`) is not there when a boot driver starts, and answers 6.3 on 10.
- **Amendment: WDM 6.0 answered by a host** (issue [0088](../issues/0088-w95-wdm600-shared-page-fault.md)). The first item's premise no longer holds: rdc-winwdm's 6.00 option (`[WINWDM] WdmApproximate=2` on Windows 95; `WdmApproximate` 2 for `WKW120` on 98 and ME; its NT 3.1 to 4.0 host likewise) answers (6, 0) TRUE to every driver it serves, so "(6, 0) is TRUE" stopped meaning "an NT kernel with the page". `rdcuxhci.sys` then read `SharedUserData->NtMajorVersion` (0xFFDF026C) at `DriverEntry` on Windows 95 and bug-checked 0x1E. So the page is now read through one rule, `RdcuCoexPageVersion` (`src/wdm/rdcu_coex.c`): on the NT kernel by fact (`RdcuPlatIsNt`) and not on NT 3.1 to 4.0, never by the level. NT 3.1 to 4.0 is told by `CurrentVersion` (`RdcuCoexOldNt`, the rule of `CmHpOldNt`) or, since a boot start under rdc-winwdm's host cannot read `CurrentVersion` yet, by the registry path that host gives the driver it hosts, its own registry path with `\Drivers\<service>` after it (rdc-winwdm's `hostDriver`), so `\Registry\Machine\System\<set>\Services\<host>\Drivers\<service>` whole, `<set>` `CurrentControlSet` or `ControlSet` and three digits, `<host>` and `<service>` one component each, any case, an odd byte length refused, where the system's own loader gives `...\Services\<service>` (`RdcuCoexHostedPath`); the two facts together are `RdcuCoexLegacyNt`. `rdcuxhci.sys` tells NT 3.1 to 4.0 once, in `HcdPoolInit` at `DriverEntry`, whatever level is answered, and keeps it (`HcdPoolLegacyNt`); it reads the page once, there, and the qemu flavour's `plat.page` note takes that reading; `rdcucm.sys` reads it through `CmPageVersion` alone (`rdcu_cm_reg.c`), after `CmReadOldNt` and `CmHostedNt` are written. Where (6, 0) chose a facility only NT 6 has, the platform and the NT 3.1 to 4.0 fact come first too (`RdcuCoexNt6`: the NT kernel, (6, 0), not NT 3.1 to 4.0): the message-signalled interrupt paths and the resource filter (`hcdMsiNt6`), the mode-4 class (`HcdMsg4SystemClass`, which stays NT 5 there, as without the option) and the WMI block for usbui.dll (`hcdWmiOn`). The host's `IoConnectInterruptEx` connects a line alone: a message request succeeds only through its fallback routine, on the line (rdc-winwdm, `src/host/hwdm600.c`, `ioConnectInterruptEx`), and NT 3.1 to 4.0 have no usbui.dll to read the block. On 2000 and later the platform is NT and `CurrentVersion` is 5 or more or not yet there, so every read and choice is as before. The tick count and interrupt time are not page reads on x86 (`KeTickCount` is a data import, `KeQueryInterruptTime` a function import, both in the import lists); on amd64 the kit reads them from the page, and amd64 is NT alone.

## 6. The version answer as a diagnostic

Kept where a driver already writes what it read of its system into its log, beside the platform facts (`RdcuPlatFacts`, one word), so that a report shows which host answered and whether an override was on. Not added to a driver that asks it for nothing else: the import goes with the last use (question 744). `rdcuxhci.sys` keeps (6, 0), so its log gains, with its stage, one note of the facts and one of the levels answered.

## 7. What is built now

`src/wdm/rdcuplat.h` and `rdcuplat.c`, which no image builds yet but `tests/host/test_plat.c`, run by `tests/run-host-tests.ps1` on x86 and amd64; the check of section 8; its list. The twenty-five altered copies of `rdcuplat.c` are run in rdc-usb-class-drivers (`scripts/test-plat.ps1`), on the same bytes.

## 8. The check

`scripts/check-platform.ps1`, a step of `scripts/build.ps1` before any toolchain: every mention of `IoIsWdmVersionAvailable` in the C sources and headers under `src` is a row of `scripts/platform/wdm-version.allow`, by file, arguments and count. A new use fails, a listed use that is gone fails until its row goes too, and so do its address taken, a macro made of it, a string that holds it (a lookup) and another spelling of its arguments. Its own cases run first at every invocation; `tests/test-checks.ps1` plants the faults.

## 9. The stages

Each stage is one commit: the image's uses, its rows out of the list, its entry's `RdcuPlatInit`, its import list. Each is checked by its objects before and after (only the files named differ, and in them only the sites), by the arrival check with its regions, and by the guest readings named, one image at a time.

| Order | Image | Why here | Size | Readings before it is merged |
|---|---|---|---|---|
| 1 | `rdcuxhci.sys`: the uses wrong on NT 3.1 to 4.0 | loads there (rdc-winwdm's readings) and 825, 2416, 2518, 2538, 236 and 48 are wrong there by reading | 10 uses; `rdcu_hcd_pool.c` 48 alone first, a line | 98 SE, ME, 2000, XP, 7 and 10 x86: start, a keyboard and a stick, the log's notes; NT 4.0 and 3.51 under `WDMHOST.SYS` |
| 2 | `rdcuxhci.sys`: the thread ends and joins | the override's 1.0 on NT ends a thread the 98 way | 8 uses | a stop and a remove on 98 SE, ME, 2000, XP, on NT 4.0 hosted, and on Windows 95 under `WINWDM.386` |
| 3 | `rdcuxhci.sys`: the rest | right today on both hosts | 25 uses of (1, 0x10) | as 1 |
| 4 | `rdcuehci.sys` | loads on both by its imports; right today | 2 uses (3 with a branch not merged, below) | 98 SE, ME, 2000, XP |
| 5 | `rdcucm.sys` | run on no host yet | 25 uses of (1, 0x10) and the page's reads | its own matrix (record 0017) |
| 6 | `rdcuhlpr.sys` | loads on no winwdm host; 2000 to 10 x86 | 2 uses | 2000, XP, 7 and 10 x86: the helper bound, MSI on 7 and 10 |
| - | `msi4nt.h` | msi4nt's own repository: a system class given by its host in place of the two tests | 2 uses | there |

Of the 52 uses in `rdcu_hcd_*.c` the list then still has the ten of (6, 0), an eleventh in place of `rdcu_hcd_pool.c`'s, and the three of (1, 0x20), as section 5 says.

**Branches not merged** that change files named here: `wt/ehcipin` and `wt/q580` (`src/wdm/ehci`). The second adds one use of (1, 0x10) to `rdcu_ehci_pnp.c` (its count in the list is then 2, or the use is written with `RdcuPlatIsNt`): whichever is merged second brings the list up to date.

### 9.1 Stage 5, as built: `rdcucm.sys`

At this stage's base the list had 90 uses, 30 in `src/wdm/cm`, 24 of them of (1, 0x10): section 4's 29 less `rdcu_cm_ejectos.c`'s two, which the sources no longer hold, and with `rdcu_cm_nvlinkos.c`'s three, which came with the link-state channel after section 4 was read (one of (1, 0x10), one of (1, 0x20), one of (6, 0)). After it the list has 68, 8 in `src/wdm/cm`, none of (1, 0x10) (`scripts/check-platform.ps1`).

| Use | Now |
|---|---|
| `rdcu_cm_callwk.c`, `rdcu_cm_net.c`, `rdcu_cm_nhi.c` (two), `rdcu_cm_oscnt.c` (two: `CmRoutine`, `cmOsnNt`), `rdcu_cm_oscos.c`'s report, `rdcu_cm_power.c`, `rdcu_cm_reenum.c`, `rdcu_cm_reg.c`, `rdcu_cm_rirqos.c`, `rdcu_cm_statos.c`, `rdcu_cm_thr.c`'s join; `rdcu_cm_entry.c`'s unload and its gates of NT; `rdcu_cm_nvlinkos.c`'s `cmNvNt` | `RdcuPlatIsNt`, as the table has them |
| `rdcu_cm_qryos.c` | `RdcuPlatIsNt`, read by `cmQNt`; its own copy, `cmQIsNt`, gone: the helper's answer is kept from `DriverEntry` and may be read under the query device's lock |
| `rdcu_cm_entry.c`'s NHI role alone and its resident object; `rdcu_cm_oscos.c`'s _OSC of 98 SE and ME | `RdcuPlatIsVmm` |
| `rdcu_cm_thr.c`'s registry gate, three | `RdcuPlatIsVmm` turned about: the gate on VMM alone |
| `rdcu_cm_pool.c` | (6, 0) before the page |
| `rdcu_cm_entry.c`'s kept child of 8.1 | the page read after (6, 0) alone; before, on every NT kernel (question 1265) |
| `rdcu_cm_oscnt.c`'s (1, 0x20) and (1, 0x30); `rdcu_cm_rirqos.c`'s, `rdcu_cm_nvlinkos.c`'s and `rdcu_cm_dsdos.c`'s (6, 0); `rdcu_cm_nvlinkos.c`'s (1, 0x20) | stay, as section 5 has them: each is asked only on a path the platform answer has already taken for NT |

**`DriverEntry`.** `RdcuPlatInit` first, with the registry path it was given, or with none (0 and 0), so a 64-bit image is NT's whatever its path; then, when neither `RdcuPlatIsVmm` nor `RdcuPlatIsNt` is TRUE, the load is refused (`STATUS_UNSUCCESSFUL`; question 1264). Several of the uses above keep a two-way flag whose other side is a path one kernel alone survives (`cmNvNt` false is the VMM's registry services and the VMM's version; the re-enumeration's route, not the filter's where the answer is not NT, is CONFIGMG), so with an unsure answer they would take that path; refused, the image never runs with one. On every system where the facts were read (section 3; `docs/testing/platform-stage1.md`) the answer was sure, so this refuses nothing there.

**The page reads that stand.** On NT, the gates `DriverEntry` reads (`CmReadIrqGate`, `CmReadBreqGate`, `rdcu_cm_reg.c`: 2000 told from XP by the page's 5.0 and 5.1), the link-state channel's system (`cmNvTurnOn`, at a start that read `RdcUsbCmLinkState` 1), the tunnel id's systems (`cmChildTagOs`, 2000 to 8.1) and the filters' power relations (`cmPrOs`, 7 and later) and wake power-up (`rdcu_cm_reenum.c`, 6 and later) read the shared page with no (6, 0) before them. Each is reached only where the platform answer is NT (NT's gates in `DriverEntry`, `cmNvNt`, the filter roles, the re-enumeration's filter route), and the two gates and the channel's system ask for 2000 and XP by the page's 5.0 and 5.1, which no level tells from NT 3.1 to 4.0 under `WDMHOST.SYS` (section 5). Section 5 leaves them as they are until the page is read on NT 3.1 to 4.0 (question 742). By reading, each answers as on no system it names when the page holds 4.0 or 0.0, the values stage 1 read under `WDMHOST.SYS` on NT 4.0 and NT 3.51 (`docs/testing/platform-stage1.md`, `plat.page`); NT 3.1 and NT 3.5 not read.

**The log.** The start notes `cm.plat.facts`, `RdcuPlatFacts`, after the controller's ids (question 1266). The levels are not noted: this image writes nothing of them now (section 6).

**Built** into the image by `src/wdm/cm/sources` (`..\rdcuplat.c`, as `..\xhci_log.c` is) and staged by `scripts/build-wdm.ps1` with `rdcuplat.h` at the top of the stage. Arrival check: 29 regions and one line rule added, one region of design record 0028 changed (`CmNvlinkInit`'s `cmNvNt`), 0 differences. The readings before it is merged are its own matrix's (the table above): not read yet in a guest (`docs/testing/platform-stage5.md`).

### 9.2 Before stages 2 and 3: `rdcuxhci.sys`'s `DriverEntry` with no registry path

As stage 1 built it, `DriverEntry` (`src/wdm/rdcu_hcd_entry.c`) called `RdcuPlatInit` only when it was given a registry path. With none the facts stayed unread: both questions FALSE and `RdcuPlatFacts` 0, in a 64-bit image too, which section 3 makes NT's whatever its path. Now it calls `RdcuPlatInit` on every load, with the path's text and length or with 0 and 0, through the macro `RDCU_PLAT_INIT_PATH` of `src/wdm/rdcuplatp.h`, which the host suite `tests/host/test_platp.c` holds (question 1304). `rdcuplat.h` and `rdcuplat.c` are not changed: their bytes stay those of section 3.

**Where no path can occur.** On no system the image was read on, and on none by its documented loader:

| Image | Systems | The path |
|---|---|---|
| `rdcuxhci.sys`, x86 | 98 SE and ME, under NTKERN | given: `plat.facts` read with form 1 on both (`docs/testing/platform-stage1.md`) |
| | 2000, XP, 7 and 10 x86 | given: form 2 read on each (the same file) |
| | NT 4.0 and NT 3.51 under `WDMHOST.SYS` | given: form 2 read on both (the same file); NT 3.1 and NT 3.5 by the host's source (section 3), not read |
| | Windows 95 under `WINWDM.386` | given, in NTKERN's form, by rdc-winwdm's evidence (section 3); this image's note not read there |
| `rdcuxhci.sys`, amd64 | 64-bit XP to 11 | the I/O manager's service key, as documented for `DriverEntry`; not read |
| `rdcuehci.sys`, `rdcuhlpr.sys` | every system they load on | not asked: neither calls `RdcuPlatInit` before its own stage, 4 and 6 (question 1306) |

So the change is for a loader that gives none, another host or a later one. With a path the call is stage 1's, the same text and length, and nothing changes on the systems above.

**What a load with no path does now.** In a 64-bit image the answer is NT, as with a path, so stage 1's uses take their NT side: on 64-bit XP and Server 2003 the chipset-routed interrupt offer (`rdcu_hcd_ctl.c`, `HcdNoRouteAddDevice` and `hcdNoRouteStart`, which return at once unless `RdcuPlatIsNt`), and interrupt mode 4's system class (`rdcu_hcd_msg4.c`: NT 5 or NT 6, not VMM's, where a 4 runs as 0). Before, unread, they took the other side. In an x86 image the answer stays unsure (no path, section 3) and every use is as before; the log's `plat.facts` now holds the selector (`00080003` under NT's, `00280003` under VMM's 0x0028) where it held 0.

**No refusal at this step** (question 1305). `rdcucm.sys`'s stage 5 refuses its load when the answer is unsure (roadmap question 1264, section 9.1). `rdcuxhci.sys` does not, yet: unsure, stage 1's ten uses take the sides section 4 chose (the ACPI tables left to the system, 2000's defaults and the chipset-routed offer off, mode 4 run as 0), and its other uses still ask the level until stages 2 and 3. Whether it refuses is asked again at stage 3, once every two-way flag of the image is the platform's.

**The other images** (question 1306). Stages 4 and 6 call `RDCU_PLAT_INIT_PATH` first in `rdcuehci.sys`'s and `rdcuhlpr.sys`'s `DriverEntry`, with no path too. `rdcucm.sys`'s stage 5 (section 9.1) writes the same call out in full in its own file; the macro is not put there by this step, which changes no file of `src/wdm/cm`. Stage 4 calls it in `rdcuehci.sys` (section 9.3).

**Tested** by `tests/host/test_platp.c` on x86 and amd64 and its altered copies (`docs/testing/platform-entry-path.md`). Host-only, not visible in a guest: no system read gives the image no path, and with one the call is the same.

### 9.3 Stage 4, `rdcuehci.sys`, and `rdcu_hcd_ctl.c`'s part of stages 2 and 3, as built

At this step's base the list had 68 uses; after it 54 (`scripts/check-platform.ps1`). `src/wdm/cm` is not touched: stage 5 left it no use of (1, 0x10), and its eight others stay as section 9.1 has them.

**`rdcu_hcd_ctl.c`** (`rdcuxhci.sys`). Of its twelve uses of (1, 0x10), eleven are converted, as section 4's table has them (its line numbers are of `af914fa`; the functions are named here), and one stays: the log's note of the levels, `plat.wdm` (section 6). Its three of (1, 0x20) and six of (6, 0) stay: each is behind the platform answer already (stage 1) or is in that note. The column "unsure" is what an answer neither VMM nor NT now does (section 3: no path, or the facts disagree; `rdcuxhci.sys` does not refuse its load then, question 1305).

| Use | Section 4's row | Now | Unsure |
|---|---|---|---|
| `hcdReadValues`: the cancelled status (`XhciPipeCancelPick`'s system) | 789 | `RdcuPlatIsNt` | 98 SE's status, as with no NT |
| `hcdReadValues`: the unplug policy (`XhciPipeUnplugPick`'s system) | 801 | `RdcuPlatIsNt` | 98 SE's policy |
| `hcdReadSilent`: the silent install's gate | 972 | `RdcuPlatIsVmm` | not read |
| `hcdPswIo`: the port switchover's system | 1703, 1704 | `RdcuPlatIsVmm` (9x), then (6, 0) (NT 6, else NT 5) | NT's: the setup state read before a route (question 1337) |
| `hcdPirqIo`: an IRQ below 16 steered as the 8259's | 2218 | `RdcuPlatIsVmm` | not steered |
| `hcdHeldLine`: a line held at the start looked for | 3341 | `RdcuPlatIsVmm` | not looked for |
| `HcdCtlMsg4Location`: `DevicePropertyAddress` asked | 3498 | `RdcuPlatIsNt` | the configuration space's own reads, as on 98 |
| `hcdConnect`: a line that cannot be connected, polled below Vista | 3579, 3580 | not `RdcuPlatIsVmm`, then not (6, 0) | polled (question 1337) |
| `hcdIsoAcquire`: the connection manager's filter asked for its interface | 3975 | `RdcuPlatIsNt` | not asked |
| `hcdThread`: the chained end, `HcdThreadEnd9x` | 4407 | not `RdcuPlatIsNt` | the chained end (question 1334) |
| `hcdThreadStart`: the thread's object referenced for the stop's join | 4531 | `RdcuPlatIsNt` | no reference: the stop waits on `ThreadExited` |

On every system read (section 3; `docs/testing/platform-stage1.md`) the answer was sure and equal to the (1, 0x10) test, so each use answers there as before (section 2). On NT 3.1 to 4.0 under `WDMHOST.SYS`, which answers 1.10, each takes the NT side as before; lowered to 1.0 by rdc-winwdm's override, each now still takes it, where before it took 98's (section 1). On Windows 95 under `WINWDM.386`, which answers 1.0, each takes the VMM side as before.

**The thread's end and join** (question 1334). Section 4 names `RdcuPlatIsVmm` for the end and `RdcuPlatIsNt` for the reference. Taken as written, an unsure answer would take neither: no reference, so the stop waits on the event alone, and an ordinary `KeSetEvent` before `PsTerminateSystemThread` from the image, the order task 50.37 saw return into an unloaded copy on 98 SE (`rdcu_hcd_ctl.c`, the comment on the stop's two joins). The end is therefore asked as not `RdcuPlatIsNt`: wherever no reference was taken, the thread ends by the chained calls, and the stop's wait on the event alone always has them behind it. `HcdThreadEnd9x` chains documented calls alone, taken from the import table (section 4, "A third answer"); on NT it is what the override's 1.0 took before. The other thread ends and joins of stage 2 (`rdcu_hcd_inj.c`, `rdcu_hcd_susp.c`) are not converted at this step.

**The two uses section 4 leaves open for an unsure answer** (question 1337). The port switchover's system is the 9x one only where VMM is sure: the NT 5 path reads the setup values and the Windows PE marks before its verdict (rdc-usb-core's `xhci_psw.c`), through the same registry reads on either kernel, where the 9x path routes without them, so an unsure answer gets the verdict that asks more (by reading; the NT 5 path under VMM not run). A line that cannot be connected is polled wherever VMM is not sure, below Vista: the fact, the failed connect, decides, and a start is not failed for it on an unsure answer.

**`rdcuehci.sys`** (stage 4). Its three uses are converted and the image asks the WDM version nothing: `DriverEntry` (`rdcu_ehci_pnp.c`) calls `RDCU_PLAT_INIT_PATH` first, with no path too (question 1306), then takes its side by `RdcuEhciPlatSide` (`rdcu_ehci_pure.c`): NT or VMM when that one alone is sure, else the load is refused, `STATUS_UNSUCCESSFUL`, before anything is held (question 1335). `OnNt`, which the cancelled status, the door, the worker's end and join and the unload's keep read, is the NT side. The root hub's drop (`RootHubDrop`, issue 0029) passes `OnNt`; `usbdi.c`'s ghost start passes `RdcuPlatIsNt`. Design records 0015 (section 5.3.2) and 0016 (section 4.2) name the WDM version for these uses; the platform answer stands in its place from this stage. The start's log notes `plat.facts`, `RdcuPlatFacts`, after the line that says the image loaded (question 1336); the levels are not noted (section 6). The import list drops `IoIsWdmVersionAvailable` (`scripts/imports/rdcuehci.sys-x86.allow`; question 744). Built with `rdcuplat.c` by path from `src/wdm`, as `rdcu_dname.c` is (`src/wdm/ehci/sources`; `scripts/build-ehci.ps1` stages `rdcuplat.c`, `rdcuplat.h` and `rdcuplatp.h`).

**Arrival.** `rdcu_hcd_ctl.c`: eleven regions added, every other kept as it was (`scripts/arrival-wdm/permitted-differences.json`); `usbdi.c`: its ghost start's region's text and reason (`scripts/arrival-nt/ehci-permitted-differences.json`); both manifests' rows refreshed by the repository's tool; each check 0 differences.

**Tested** by the host suites `test_platctl` (new: `rdcu_hcd_ctl.c`'s sites read from the source as they stand, the side each asks, the one use of (1, 0x10) left, the end and join paired) and `test_ehci` (`RdcuEhciPlatSide` for each pair of answers; `DriverEntry`'s order, the facts first and the refusal before `OnNt`; no use of the WDM version in the image's own files), each with altered copies (`docs/testing/platform-stage4.md`). Not built here: the images are built by the batch's whole build. Not read yet in a guest; the readings are those of the stages' rows above: for `rdcuxhci.sys` stage 1's matrix (98 SE, ME, 2000, XP, 7 and 10 x86, NT 4.0 and NT 3.51 under `WDMHOST.SYS`) with a stop and a remove, and on Windows 95 under `WINWDM.386`; for `rdcuehci.sys` 98 SE, ME, 2000 and XP.

### 9.4 Stages 2 and 3, the rest of `rdcuxhci.sys`, as built

At this step's base the list had 51 uses; after it 31 (`scripts/check-platform.ps1`). The twenty uses of (1, 0x10) left in `rdcuxhci.sys`'s files outside `rdcu_hcd_ctl.c` are converted, as section 4's table has them (its line numbers are of `af914fa`; the functions are named here). Of the image's files only `rdcu_hcd_ctl.c` asks WDM 1.10 now, once, for the log's note of the levels (section 6; section 9.3). The image's other uses stay, as section 4's table and section 5 have them: thirteen of (6, 0) and four of (1, 0x20) (`rdcu_hcd_pdo.c`'s bus information and `rdcu_hcd_ctl.c`'s three). Outside the images of section 9's table, the list keeps `msi4nt.h`'s two (msi4nt's own) and the USB4 network miniport's three of (1, 0x10), as they arrived (`src/wdm/net/ndis5`, design record 0032), which this record's stages do not name.

| Use | Section 4's row | Now |
|---|---|---|
| `HcdDoorInit`: the door's name, `HCD<n>` for the 9x tools, else `RDCUXHC<k>` | `rdcu_hcd_door.c` 467 | `RdcuPlatIsVmm` |
| `hcdDoorNodeIoctl`: the 9x form of the extended connection answer | `rdcu_hcd_door.c` 3749 | `RdcuPlatIsVmm` |
| `hcdHubSystemDone`: the power the parent asks for after a system power request | `rdcu_hcd_hubfdo.c` 484 | `RdcuPlatIsNt` |
| `HcdInjStreamStart`, `HcdInjPswStep`, `hcdInjReader`: the test build's machine-wide key | `rdcu_hcd_inj.c` 2891, 2920, 3331 | `RdcuPlatIsNt` |
| `HcdInjReaderStart`: the reader's object referenced for the stop's join | `rdcu_hcd_inj.c` 3383 | `RdcuPlatIsNt` |
| `hcdInjReaderExit`: the reader's chained end | `rdcu_hcd_inj.c` 3274 | not `RdcuPlatIsNt` (question 1708) |
| `HcdIoRefusedInit`: the isochronous release the 9x class drivers need | `rdcu_hcd_io.c` 2415 | `RdcuPlatIsVmm` |
| `hcdMsiNt`: the NT 5 filter and the helper | `rdcu_hcd_msi86.c` 114 | `RdcuPlatIsNt` |
| `HcdPdoPresent`: a device's text folded to ASCII for the ANSI devnode | `rdcu_hcd_pdo.c` 1968 | `RdcuPlatIsVmm` |
| `HcdPdoAbsent`: the containment's carry; `HcdPdoRetireInit`: the late delete; `hcdPdoGhostStart`: the ghost start | `rdcu_hcd_pdo.c` 2244, 2415, 3303 | `RdcuPlatIsVmm` |
| `HcdStageOpen`: staging's NT rules | `rdcu_hcd_stage.c` 537 | `RdcuPlatIsNt` |
| `hcdSuspDoneCreate`, `HcdSuspCbStart`: the thread's object referenced | `rdcu_hcd_susp.c` 702, 4230 | `RdcuPlatIsNt` |
| `hcdSuspDoneExit`, `hcdSuspCbThread`: the chained end | `rdcu_hcd_susp.c` 619, 4073 | not `RdcuPlatIsNt` (question 1708) |
| `HcdTmrCreate`: the timer routine looked for | `rdcu_hcd_tmr.c` 365 | `RdcuPlatIsNt`, then the routine looked for as before |

On every system read (section 3; `docs/testing/platform-stage1.md`) the answer was sure and equal to the (1, 0x10) test, so each use answers there as before (section 2). On NT 3.1 to 4.0 under `WDMHOST.SYS`, which answers 1.10, and on Windows 95 under `WINWDM.386`, which answers 1.0, each takes the side it took before, by reading (section 3: the facts there are read from the hosts' sources and evidence, not in a guest of this image); lowered to 1.0 by rdc-winwdm's override, an NT host now still gets NT's side, where before it got 98's (section 1).

**The hub FDO's completion.** `hcdHubSystemDone` is an I/O completion routine, at or below DISPATCH_LEVEL (its own statement); `IoIsWdmVersionAvailable` is for PASSIVE_LEVEL (section 3). The platform answer is read at any IRQL, so the use no longer calls it there. By reading; no fault was seen of the call before.

**The thread ends and joins of stage 2** (question 1708). The test build's reader and the suspend workers and callback thread are paired as `rdcu_hcd_ctl.c`'s controller thread is (question 1334, section 9.3): the reference of the thread's object on `RdcuPlatIsNt`, the chained end (`HcdThreadEnd9x`) on not `RdcuPlatIsNt`, and each join on the object only where the reference was taken (`InjPollObject`, `ThreadObject`), else on the event or the flag. So the wait on the event or the flag always has the chained end behind it, whatever the answer. Section 4's table names `RdcuPlatIsVmm` for those ends; with it an unsure answer would take neither half, an ordinary end and a wait on the event alone.

**`DriverEntry` refuses an unsure answer** (question 1707, which question 1305 left to this stage). `RDCU_PLAT_INIT_PATH` first, as section 9.2 has it, then, when neither `RdcuPlatIsVmm` nor `RdcuPlatIsNt` is TRUE, `STATUS_UNSUCCESSFUL`, before the driver object is kept or anything is held, as `rdcucm.sys` (question 1264) and `rdcuehci.sys` (question 1335) do. Every two-way flag of the image is now the platform answer's, and several have on one side a path made for one kernel alone: the 9x Plug and Play order of the carry and the late delete, the wait on a thread object, the NT machine-wide key, the 9x door's names. Unsure, each would take the side its question gives it, and neither side is sure to be right on a kernel that was not recognised. On every system where the facts were read the answer was sure (the table of section 9.2), so this refuses nothing there; a 64-bit image is NT's whatever its path and is never refused. What section 9.2 says an x86 load with no path does, the answer left unsure and the selector in the log, is now a refused load.

**Arrival.** Twenty-one regions added in this branch's fragment of `scripts/arrival-wdm/permitted-differences.json` and two shared regions grown, `rdcu_hcd_entry.c`'s facts with the refusal and `rdcu_hcd_pdo.c`'s departed records with the carry, their reasons joined; 1363 regions in 73 files, 0 differences. The regions command made those of eight files; `rdcu_hcd_io.c`'s and `rdcu_hcd_stage.c`'s, one line each, were made from the source at the plan's commit with the arrival script's own `sha1_text`, since the command stops on those two files at the base too (a change spanning moved lines), and the check holds them. Ten manifest rows refreshed by the repository's tool. The import list keeps `IoIsWdmVersionAvailable`: the image still asks (6, 0) and (1, 0x20).

**Tested** by the host suite `test_platxhci` (new: each converted site read from the source as it stands, the side it asks, no use of (1, 0x10) left in those files, each thread's end and join paired, and `DriverEntry`'s refusal right after the facts and before the driver object is kept), with altered copies, and `test_platctl` as before (`docs/testing/platform-stage23.md`). Under the roadmap's split the task ticks on this code; the readings of stages 2 to 6 are task 2.12-R: for `rdcuxhci.sys` stage 1's matrix (98 SE, ME, 2000, XP, 7 and 10 x86, NT 4.0 and NT 3.51 under `WDMHOST.SYS`) with a stop and a remove, and on Windows 95 under `WINWDM.386`; for `rdcuehci.sys` 98 SE, ME, 2000 and XP; for `rdcucm.sys` its own matrix; for `rdcuhlpr.sys` 2000, XP, 7 and 10 x86. Not read yet in a guest.

### 9.5 `rdcunet.sys`, two xHCI answers and the msi4nt platform handoff

`rdcunet.sys` calls `RDCU_PLAT_INIT_PATH` first in `DriverEntry` and asks `RdcuPlatIsNt` before (1, 0x10) for the worker's reference and join, its end and the deferred upcalls; it does not refuse an unsure answer, which takes the 98 paths. `HcdPdoBusInformation` and the USBDI version ask `RdcuPlatIsNt` before (1, 0x20) and (6, 0). On NT each keeps its level; under VMM a raised level changes nothing (issue 0023).

Both consumers of the mirrored msi4nt 1.1.1 header, `rdcuxhci.sys`
and `rdcucm.sys`, zero `MSGIRQ_HOST` before filling it. They pass
`MSGIRQ_PLATFORM_NT` when `RdcuPlatIsNt` answers true,
`MSGIRQ_PLATFORM_VMM` when `RdcuPlatIsVmm` answers true, and
`MSGIRQ_PLATFORM_UNKNOWN` otherwise (record 0009, section 13.9).
The header rejects explicit VMM before probing WDM. For unknown
platform on x86 it first checks the code selector and confirms
ProductOptions after the WDM 1.10 service check. Explicit NT still
requires WDM 1.10 and skips ProductOptions. The two verbatim allowlist
entries in the mirror are (1, 0x10) in `MsgIrqpWdm110` and (6, 0) in
`MsgIrqpSystem`, one call each.

## 10. How it is tested

The build-host checks and the CONFIGMG emulator comparison are recorded
in [the platform test record](../testing/platform-answer.md#raised-wdm-levels-on-the-98-family). The comparison on
Windows 98 SE and ME with a level-publishing supplement found that the
function-drivers join fix carries the cure of the two faults in that
rig. The rdc-usb-windows change in `c6b5ba857` neither cures them nor
is needed for them there. Task 2.12-R still owes the NDIS 5 worker and
deferred upcall readings and the two xHCI client replies.

Still unread in this record are the two facts under `WINWDM.386` and
`WDMHOST.SYS` in a guest and on Vista and later x86, and
`DriverEntry`'s path for a boot-start driver on 2000 and later, which
is the I/O manager's and begins with `\REGISTRY\` as documented.

## 11. Questions

- **Q1 (740). What replaces the WDM version in a driver.** (a) The rule of section 1; (b) the platform alone, for every use; (c) the version with the winwdm host's name looked for beside it. Recommended: (a): (b) makes a platform out of what is a service, and is wrong again on the next host; (c) names a loader in every driver.
- **Q2 (741). When the two facts disagree, or there is no path.** (a) Neither question is TRUE; (b) NT; (c) the path alone. Recommended: (a), as rdc-usb-class-drivers question 180 has it.
- **Q3 (742). 2000 told from NT 3.1 to 4.0.** (a) The platform now, the shared page's major version added once rdc-winwdm's question 20 is read; (b) the page now; (c) left as it is. Recommended: (a): (b) rests on a field not read on NT 3.x; (c) leaves 825, 2416, 2518 and 2538 to the override as well.
- **Q4 (743). The order of the conversions.** (a) Section 9, by what is wrong on a host the image loads on; (b) the smallest image first; (c) all in one commit. Recommended: (a).
- **Q5 (744). The version answer as a diagnostic line.** (a) Kept in a log a driver already writes, beside the facts, and never added for itself; (b) dropped everywhere; (c) in every driver. Recommended: (a).
- **Q6 (745). Where the helper is, and the check's list.** (a) `src/wdm`, one file of the same bytes in both repositories; the list by file, arguments and count, every row with its class; (b) taken from rdc-usb-class-drivers's checkout by the build; (c) a check with no list, once all is converted. Recommended: (a): the build takes nothing else of that repository's sources, and (c) stops no new use until then.
- **Q7 (1264). What `rdcucm.sys` does when the platform answer is unsure** (section 9.1). (a) `DriverEntry` refuses the load; (b) each use takes the side its question gives it, as the table of section 4 has them; (c) NT is taken. Recommended: (a): the image keeps two-way flags whose other side is CONFIGMG or the VMM's own services, which an unsure answer would take on NT, and the answer was sure on every system read; (b) leaves those paths open; (c) is question 741's (b), which it refused.
- **Q8 (1265). Where `rdcucm.sys` reads the kernel's shared data page** (section 9.1). (a) After (6, 0) where the use asks for Vista or later alone (the pool type of 8 and later, the kept child of 8.1); where it asks for 2000 and XP, behind the platform answer as now, until the page is read on NT 3.1 to 4.0 (question 742); (b) after (6, 0) everywhere; (c) as before. Recommended: (a): (b) turns off on 2000 and XP the gates read there, which section 2 keeps; (c) reads the page on NT 3.x where nothing asks it to.
- **Q9 (1266). The platform's facts in `rdcucm.sys`'s log** (section 6). (a) One note at each start, `cm.plat.facts`, beside the controller's ids; (b) none, as the image writes no level now; (c) the facts and the levels. Recommended: (a): a reading then shows which kernel the image took, as stage 1's `plat.facts` did; the levels are not noted, since the image asks them for no question of the kernel (question 744).
- **Q10 (1304). `rdcuxhci.sys`'s `DriverEntry` given no registry path** (section 9.2). (a) `RdcuPlatInit` called with 0 and 0, through one macro a host suite holds; (b) the facts left unread, as stage 1 built it; (c) the load refused. Recommended: (a): a 64-bit image is NT's whatever its path (section 3), which (b) loses, and an x86 image's selector reaches the log; (c) refuses a load the 64-bit image can serve as with a path, and no system read gives none.
- **Q11 (1305). Whether `rdcuxhci.sys` refuses its load when the answer is unsure** (section 9.2). (a) Not at this step: asked again at stage 3, once every two-way flag of the image is the platform's; (b) refused now, as `rdcucm.sys`'s stage 5 does; (c) never. Recommended: (a): unsure, stage 1's uses take the sides section 4 chose and the others still ask the level, so (b) closes no path an unsure answer opens today; (c) decides before the uses it would guard are converted.
- **Q12 (1306). How `rdcuehci.sys` and `rdcuhlpr.sys` call `RdcuPlatInit`** (section 9.2). (a) `RDCU_PLAT_INIT_PATH`, first in `DriverEntry`, with no path too, at their stages 4 and 6; (b) each image its own form; (c) only with a path. Recommended: (a): one call, held by one host suite, in each image converted after this step; (c) is the form question 1304 left.
- **Q13 (1334). How `rdcu_hcd_ctl.c` asks the controller thread's end and its join** (section 9.3). (a) The reference on `RdcuPlatIsNt`, the chained end wherever it was not taken (not `RdcuPlatIsNt`), so an unsure answer ends by the chained calls and joins on the event; (b) as section 4's table has them, the end on `RdcuPlatIsVmm`; (c) the load refused when unsure. Recommended: (a): with (b) an unsure answer takes neither half, an event's wait with an ordinary end, which task 50.37 saw return into an unloaded image on 98 SE; (c) is question 1305's, left to stage 3.
- **Q14 (1335). What `rdcuehci.sys` does when the platform answer is unsure** (section 9.3). (a) `DriverEntry` refuses the load, as `rdcucm.sys` does (question 1264); (b) each use takes the side its question gives it; (c) NT is taken. Recommended: (a): every use of the image is converted at this stage, and `OnNt`'s other side is 98 SE's and ME's (the chained end, the event's join, the cancelled status without its error bit), which (b) would take on NT; (c) is question 741's (b), which it refused.
- **Q15 (1336). The platform's facts in `rdcuehci.sys`'s log** (section 9.3). (a) One line at the load, `plat.facts`, after the line that says the image loaded; (b) none; (c) the facts and the levels. Recommended: (a): a reading then shows which kernel the image took, as `rdcuxhci.sys`'s `plat.facts` and `rdcucm.sys`'s `cm.plat.facts` do; the levels are not noted, since the image asks them nothing (question 744).
- **Q16 (1337). The side an unsure answer takes at `rdcu_hcd_ctl.c`'s port switchover and failed connect** (section 9.3), which section 4's table leaves open ("platform, then (6, 0)"; "the fact: the connect failed; on VMM as now"). (a) NT's for both: the switchover's 9x route only where VMM is sure, the failed connect polled wherever VMM is not sure, below Vista; (b) 98's for both; (c) the switchover's 9x route unless NT is sure, the connect as (a). Recommended: (a): NT's switchover verdict reads more before it routes, and a poll keeps a start that a refused line would fail; (b) and (c) route without that reading on an NT kernel that was not recognised.
- **Q17 (1707). Whether `rdcuxhci.sys` refuses its load when the answer is unsure** (section 9.4; question 1305 asked again at stage 3, as it said). (a) `DriverEntry` refuses the load, right after the facts and before anything is held, as `rdcucm.sys` and `rdcuehci.sys` do (questions 1264 and 1335); (b) not refused, each use taking the side section 4 names; (c) NT is taken. Recommended: (a): every two-way flag of the image is now the platform answer's, and several have on one side a path made for one kernel alone (the 9x Plug and Play order, a thread object's wait, the NT machine-wide key), which (b) would take on a kernel that was not recognised; the answer was sure on every system read, and a 64-bit image is NT's whatever its path, so (a) refuses nothing there; (c) is question 741's (b), which it refused.
- **Q18 (1708). How the other thread ends and joins of stage 2 are asked** (section 9.4): the test build's reader (`rdcu_hcd_inj.c`) and the suspend workers and callback thread (`rdcu_hcd_susp.c`). (a) As question 1334 pairs the controller thread's: the reference on `RdcuPlatIsNt`, the chained end on not `RdcuPlatIsNt`, each join on the object only where it was referenced; (b) as section 4's table has them, the end on `RdcuPlatIsVmm`; (c) left on the WDM version until the refusal of question 1707 makes the side moot. Recommended: (a): one rule for every thread of the image, and with (b) an unsure answer would take neither half, an ordinary end and a wait on the event or the flag alone, the order task 50.37 saw return into an unloaded image on 98 SE; (c) leaves a level that the override lowers on NT.
