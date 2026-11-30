# Local QEMU models of the Intel 7, 8 and 9 series PCH: D20IR, the firmware's USB ownership, the port switchover

The emulator models built for roadmap tasks 6.3 and 6.4 (the maintainers: build all models; each checked first with a Linux guest and, where it applies, Windows 10's own drivers), what was checked of them, and the readings of this project's drivers they are for. A local QEMU build, as `ehci-multi-tt.md` and `ehci-split-hs-hub.md` used one; nothing of it is in this repository. Every guest reading here is an emulator reading and each is single. Nothing here was read on a real machine.

## Answer

- **Three models, each off unless asked for**, in a local branch of QEMU 11.1.2: the PCH's xHCI interrupt routing registers D20IP and D20IR in the q35 machine's ICH9 LPC bridge, with a settable LPC identity (task 6.4, case a); a stand-in for firmware that serves USB through SMM, behind the USB Legacy Support capability of the EHCI and xHCI controllers (tasks 6.3's firmware hand-back, and rdc-usb-dos tasks 1.3 and 1.5, which name the same need); the port switchover registers XUSB2PR, XUSB2PRM, USB3_PSSEN and USB3PRM with a connector moved between an EHCI and the xHCI (task 6.3).
- **Each model was checked with a Linux guest for the cases recorded below** (section "Checks of the models"): with D20IR at its wrong reset value the xHCI's line interrupt never arrived, and after D20IR was written from the guest it did; Linux's early handoff was answered by the stand-in, or not where it was told not to answer; the switchover moved the connectors where the registers said. Windows 10's own drivers met the models as the recorded cases say: no stick with D20IR wrong and the stick with D20IR right, the handoff answered or not, and no switchover written by Windows itself.
- **The D20IR model was read with `rdcuxhci.sys` on XP SP3** in two single emulator readings using the later `rdc-models2` build. The repair wrote D20IR with routing enabled. With repair off, D20IR writes stayed at zero and delivery switched to polling (PASS after rejudging the saved run). See the [post-split xHCI record](post-split-xhci.md#xhci98-issue-cases-and-controller-coexistence).
- **Task 6.4, case b** (a function the firmware gives no interrupt) needs no model: usb4-emu's own notes (its `docs/WIN98-TEST.md`) record Interrupt Line 0 and no `$PIR` entry for a function hot-added behind a tunnel port on Windows 98 SE when the root bridge is at 00:1c.0. The condition is set up as a job, not read yet; the driver's reading of it is to come.

## The emulator

| | |
|---|---|
| Source | QEMU 11.1.2 (the tree usb4-emu keeps beside its patch), local branch from the high-speed hub branch of `ehci-split-hs-hub.md` at `4cb9ba4e02e8cc6f5c7138c474d29ad5c129331c`; never pushed, not in this repository |
| Commits | `5672e00` (D20IR, LPC identity), `0be78dd` (the stand-in owner and the switchover), `47812f2` (the xHCI's settable PCI identity, taken from another model branch), `a0e9d21`, `4f2e701`, `e4d1306`, `1a64924`, `81d9613`, `03a8c68` (fixes) |
| Build | `qemu-system-x86_64.exe` at `03a8c68`, SHA-256 `aa1673780aae2dd69bb11cdc90d91471995bea60aa6906588fb1edb3ae78898b`, x86_64 target only, MSYS2 UCRT64 toolchain (usb4-emu's), its own runtime libraries on `PATH` and its firmware folder given with `-L` |

### The models, by property

**ICH9 LPC (`-global ICH9-LPC.<property>`)**

| Property | What it does |
|---|---|
| `x-d20ir=on` | D20IP at RCBA+3128h and D20IR at RCBA+3160h, live as QEMU's D25IR to D31IR are: device 20's INTA reaches the PIRQ D20IR's IAR field (bits 2:0) names. Off (the default), device 20 keeps QEMU's own route and both registers read 0 |
| `x-d20ir-reset` | D20IR at reset, the value the firmware is taken to have left (default 3210h: INTA to PIRQA, while QEMU's ACPI `_PRT` tells the system slot 20's INTA is on PIRQE) |
| `x-d20ip-reset` | D20IP at reset (default 1, INTA). Storage only: the device's pin is its own, whatever D20IP says (a limit) |
| `x-pci-vendor-id`, `x-pci-device-id`, `x-pci-sub-vendor-id`, `x-pci-sub-device-id`, `x-pci-revision` | The LPC bridge's identity, applied when the MCH's PAM0 makes F0000h read-only, the end of SeaBIOS's start (which looks for 8086:2918 to set the bridge up), or at reset with `x-pci-ids-at-reset=on`; `x-pci-ids-live` reads whether it is applied |

A D20IR write moves a pin the device holds asserted to its new PIRQ (unless the device's INTx is disabled), as a level interrupt on the chipset would; counter `x-d20ir-writes`; trace `ich9_cc_d20ir`, `ich9_cc_d20_move`, `ich9_lpc_ids`.

**The stand-in firmware owner (`x-legsup` on `usb-ehci`, `ich9-usb-ehci1` and the other PCI EHCIs, and on `qemu-xhci`)**

| Value | What it does |
|---|---|
| `off` | as QEMU: no change (the default); the xHCI then has no USB Legacy Support capability |
| `bios` | HC BIOS Owned set at reset, with USBLEGCTLSTS's USB SMI Enable and SMI on OS Ownership Change Enable (2001h). When the system sets HC OS Owned with that enable set, BIOS Owned is cleared `x-legsup-delay-ms` later (default 5); when the system clears OS Owned with that enable set and BIOS Owned clear, BIOS Owned is set again: the hand-back taken |
| `stuck` | BIOS Owned set at reset and never cleared: a firmware that does not answer; a hand-back is taken as under `bios` |

USBLEGCTLSTS bit 29 records every change of OS Owned; bit 13 alone decides whether the stand-in acts (EHCI 1.0 section 2.1.8, xHCI 1.1 section 7.1.2). No SMI reaches the processor. On the EHCI the capability is the controller's own at configuration offset 68h; on the xHCI it is put at BAR offset 400h (in the operational block's reserved space, which the USB 3.0 protocol capability's next pointer can reach) in a region of its own that takes byte to quadword accesses (xHCI 1.1 section 7.1.1). A controller reset by its own register (HCRESET, HCRST) leaves it alone; a machine reset sets it back. Counters `x-legsup-os-requests`, `-releases`, `-os-returns`, `-takebacks`, `-unseen`; trace `usb_legsup`.

**The port switchover (`qemu-xhci`)**

| Property | What it does |
|---|---|
| `x-intel-psw=on`, `x-psw-ehci=<EHCI id>` | XUSB2PR (D0h), XUSB2PRM (D4h), USB3_PSSEN (D8h) and USB3PRM (DCh) in the xHCI's configuration space, bits 14:0 and 5:0 writable; connector `i` is the EHCI's port `i` and the xHCI's port pair `x-psw-first-port + i`, `x-psw-ports` connectors (default 4). The EHCI must be given before the xHCI |
| `x-xusb2pr-reset`, `x-xusb2prm-reset`, `x-pssen-reset`, `x-usb3prm-reset` | the four registers at reset (0, Fh, 0, Fh) |

A connector's device is with the xHCI while XUSB2PR's bit for it is set, or while USB3_PSSEN's bit is set and the device can run SuperSpeed on a port pair that has a USB 3 port; else with the EHCI. A change of route is a disconnect on one controller and a connect on the other. The xHCI then has no PCIe capability (version 2's would cover D0h to DBh; the Intel PCH's xHCI has none); the muxed ports take no device of their own. Counter `x-psw-writes`; trace `usb_xhci_psw`, `usb_ehci_mux`.

Each model blocks migration while it is on.

## Checks of the models

**Without a system** (TCG, the firmware alone, each on the build of the commit that brought what it checks): after SeaBIOS's start the LPC bridge read 8086:9CC3, subsystem 1028:062D; D20IR read 3210h and D20IP 1 at FED1F160h and FED1F128h (SeaBIOS puts RCBA at FED1C000h); the xHCI's capability chain read `0300F402h` at 30h, leading to `00010001h` / `00002001h` at 400h, and the same at byte, word and quadword widths; a device asked for on a muxed xHCI port was refused (`usb port 5 (bus xh.0) not found (in use?)`); a migration was refused (`x-intel-psw: the port mux is not migratable`).

**A Linux guest** (the Kubuntu 26.04.1 desktop live medium, `kubuntu-26.04.1-desktop-amd64.iso`, SHA-256 `831e4d4bb85098339ba43d3502cd6619b27e76daf37246a084cd68a6413090b8`, read only, its kernel 7.0.0-30 and initrd, SHA-256 `0ad39b13e289e1a5cf806d14541ac8f221eefe849017f5915e0846917ed67785` and `0d34300a307d5dd3fbb0ff61e5b43ee3887bcc2d0f6523d600714767f6df4092`, started directly; q35, WHPX, one start per case; the commands typed on the serial console and QEMU read over QMP). Every row is from the runs on the final build (its copy checked equal to it); the same cases had passed on the earlier builds of the fix commits:

| Model, case | What was set | What was read |
|---|---|---|
| D20IR, stock | no `x-d20ir` | the xHCI on IRQ 20 (I/O APIC), 403 interrupts, the keyboard and the stick listed; D20IR read 0 |
| D20IR, right | `x-d20ir-reset=0x3214` | the same: D20IR 3214h, 402 interrupts, both devices |
| D20IR, wrong | default 3210h | D20IR 3210h, D20IP 1: the xHCI's IRQ 20 counted 0 interrupts and no device was listed. D20IR written to 3214h from the guest through `/dev/mem`: the trace `asserted 20.0 pin 0 moved PIRQ0 -> PIRQ4`; the xHCI driver bound again: 235 interrupts, both devices |
| D20IR, identity | as wrong, LPC 8086:9CC3 sub 1028:062D | the identity read by `lspci` as "Wildcat Point-LP LPC Controller [8086:9cc3]", subsystem 1028:062D; SeaBIOS saw 8086:2918 (trace); the wrong route and its repair as above |
| Owner, stock | none | no capability past 30h on the xHCI; the EHCI's 68h `00000001h` |
| Owner, bios | `x-legsup=bios` on both | Linux's early handoff asked on both (`os-requests` 1) and was answered (`releases` 1), no handoff warning, both sticks listed; a hand-back made from the guest (SMI on OS Ownership Change Enable set, OS Owned cleared) taken on both (`takebacks` 1, BIOS Owned read 1 again) |
| Owner, stuck | `x-legsup=stuck` on both | `xHCI BIOS handoff failed (BIOS bug ?) 00010001` and `EHCI: BIOS handoff failed (BIOS bug?) 01010001`, Linux's early handoff quirk taking 2.9 s and 1.1 s; Linux took both controllers and both sticks were listed. Linux's forced take-over of the xHCI writes OS Owned 0 with BIOS Owned 0 in one write, which the stand-in takes as a hand-back (`takebacks` 1, BIOS Owned 1 after): as the model is written, read so here |
| Switchover | xHCI as 8086:9CB1 sub 1028:062D, two sticks on EHCI ports 1 and 2 | see below |

The switchover check (an ICH9 EHCI at 00:1d.0 with a stick on each of its ports 1 and 2, the xHCI at 00:14.0 as 8086:9CB1, subsystem 1028:062D, `x-intel-psw=on`; the registers then written from the guest with `setpci`, the sticks found by `lsusb -t` 8 s after each write): Linux at its start wrote USB3_PSSEN and XUSB2PR from USB3PRM and XUSB2PRM (all four read Fh after the start), and both sticks were on the xHCI at 5000M; USB3_PSSEN 0 left both on the xHCI at 480M; XUSB2PR 0 brought both back to the EHCI at 480M; XUSB2PR 1 with USB3_PSSEN 1 put connector 0 on the xHCI at 5000M and left connector 1 on the EHCI; USB3_PSSEN 2 then put connector 1 on the xHCI at 5000M by its SuperSpeed pins alone and connector 0 on it at 480M. Each of the five as the registers say, on the final build as on the one before it. Two earlier runs were not: the first because the xHCI's PCIe capability covered D0h to DBh, so the writes did not hold; the second because the xHCI did not find a muxed device at Address Device (completion code 5); both fixed in the model (`e4d1306`, `81d9613`) before this run.

**Windows 10's own drivers** (Windows 10 Pro 22H2 x64, build 10.0.19045.2965, a clean base installed on the i440FX machine (SHA-256 `6ceaadee93418bb8ddd90b099c45878256403b5c4ae515b087f9c0f971cbe2a5`), booted on q35 with its disk on a `piix3-ide` at 00:1e.0, WHPX, one start per case, the overlay deleted after; at the desktop `pnputil /enum-devices /connected` for the USB and disk classes sent to COM1, QEMU's view and counters read beside it, then a shut down from the guest with the counters read until QEMU ended):

| Case | What was set | What was read |
|---|---|---|
| D20IR, wrong | `x-d20ir=on` (3210h), the xHCI at 00:14.0 with MSI and MSI-X off, a stick on it | the controller started, its root hub "USB Root Hub (USB 3.0)" at problem 43 (status C00000BBh), no stick: as a lost line interrupt leaves it |
| D20IR, right | the same with `x-d20ir-reset=0x3214` | the controller and root hub started, the stick listed as a started disk; no problem code |
| Owner, bios | `x-legsup=bios` on an ICH9 EHCI at 00:1d.0 and on the xHCI, a stick on each | Windows' EHCI and xHCI drivers each asked (`os-requests` 1) and were answered (`releases` 1); the xHCI driver then cleared SMI on OS Ownership Change Enable, leaving USB SMI Enable (USBLEGCTLSTS 20000001h); both sticks started; no hand-back at the shut down (`os-returns` 0 when last read before QEMU ended) |
| Owner, stuck | `x-legsup=stuck` on both | both asked and were never answered; neither cleared BIOS Owned itself; both sticks started all the same |
| Switchover | the xHCI as 8086:9CB1 sub 1028:062D with `x-intel-psw=on`, two sticks on the EHCI | Windows wrote none of the four registers (`x-psw-writes` 0): both sticks stayed on the EHCI at 480 Mbit/s and started there |

## The rig

`tests/guests/rdcu-nt/run_rdcu.py` gained, for these readings: `--xhci-props` (properties added to the controller's own `-device`), `--xhci-id` (the controller's hardware id written to the medium, which `RLEG.CMD` reads in place of `PCI\VEN_1B36&DEV_000D`), `--xhci-root` (q35: the controller at 00:14.0), `--piix-ide` (q35: the disk and medium on a `piix3-ide` at 00:1e.0, for the Windows 10 bases installed on the i440FX machine) and `--qemu-arg` (one argument before the controller). Host checks: the argument lists of all 13 profiles, with USB 3 ports and without, were built by the branch's script and by `dev`'s and found the same (26 compared); 11 checks of the new options' arguments passed. The XP SP3 D20IR readings used the xHCI98 issue rig.

## Readings to come

The port switchover and stand-in owner still await readings with this project's drivers. The D20IR and tunnel cases below also remain owed.

- **Task 6.4, case a:** `rdcuxhci.sys` on Windows 10 x86 and x64, the xHCI at 00:14.0 as the Dell Latitude E7250's (8086:9CB1, subsystem 1028:062D), the LPC as 8086:9CC3, MSI and MSI-X off, D20IR at 3210h: `RdcUsbIntelIrqRoute` 1 (the default) is to write D20IR's IAR to PIRQE (the trace `D20IR=0x3214 INTA->PIRQ4`) and the stick to be served on the line. XP x64 and 7 x64, xHCI98's systems for this repair, and 98 SE and ME (the 8259 path, with `x-d20ir-reset=0x3212` so that the wrong PIRQ is on another IRQ than the right one) wait for bases of those systems on the q35 machine.
- **Task 6.4, case b:** Windows 98 SE on usb4-emu, a function hot-added behind a tunnel port whose root bridge is at 00:1c.0 (no `$PIR` entry, so Interrupt Line 0): the condition with Windows' own view as a queued job. On the i440FX machine of usb4-emu's 98 SE image the tunnel bridge inserts an NVMe function only (a first start with `dock=on` showed only an NVMe function, `1B36:0010`, behind the tunnel bridge, with Interrupt Line 0 before Windows had handled it; usb4-emu's source builds a dock only below a PCIe tunnel port), so this project's driver on such a function (the CM's memory-only configuration, `rdcuxhci.sys` started with no interrupt and polling, a stick copied) needs the q35 machine with a PCIe tunnel port, by hand.
- **The stand-in owner:** `rdcuxhci.sys`'s handoff on XP and 7 x64 with `x-legsup=bios` (answered, no `handoff.bios.held` note) and on XP with `stuck` (the note, and the start going on); `rdcuehci.sys`'s hand-back on 98 SE, ME and 2000 SP3 (`rdcuehci-hand-back.md`'s machines) with `x-legsup=bios`, the trace to show the hand-back taken at S5 and at a removal, which task 6.3's text calls "a reading of a firmware taking a controller back". rdc-usb-dos's tasks 1.3 and 1.5 can read the same model in that repository's rigs.
- **Task 6.3:** `rdcuxhci.sys`'s switchover on XP and Windows 10 x86, a stick on an EHCI connector moving to the xHCI, and what the driver writes back at disable, removal and shutdown. The maintainers' own reading on a bench machine with an Intel 7, 8 or 9 series PCH is a second source beside it.

## Limits

- The models are this project's reading of the specifications and datasheets: a driver and a model written from the same reading can agree and both be wrong. The Linux and Windows 10 checks provide an independent comparison for the recorded cases.
- D20IP is stored, not obeyed: the xHCI's pin is its own (INTA), whatever D20IP says.
- A hub behind a muxed connector is not modelled: the xHCI finds only a device on the connector itself. Behind the EHCI, a device the EHCI cannot run at high speed is not seen until routed (no rate matching hub is modelled).
- The stand-in owner answers through the capability's registers only: it runs no USB of its own while it owns a controller.
- None of the three is migratable.
