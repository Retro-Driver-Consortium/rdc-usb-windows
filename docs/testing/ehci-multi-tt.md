# rdcuehci.sys: multiple transaction translators, RdcUsbHubMultiTt (rdc-usb-core record 0046)

What was run for rdc-usb-core's record 0046 in `rdcuehci.sys` (the follow-on its section 13.4 lists for this repository; roadmap task 24.11), on branch `wt/ehcimtt`, and what was read: the build and checks with `src/wdm/ehci/core.commit` at rdc-usb-core `e5884ef`, the host suites, altered copies of the new code, and emulator readings on Windows ME and Windows 98 SE in a local QEMU build with a high-speed hub model. Every guest reading here is an emulator reading, under TCG, and each is single. Nothing was read on a real hub or machine.

## Answer

**With `RdcUsbHubMultiTt` 1, `rdcuehci.sys` put the multiple-TT hub in its multiple-TT setting and the split transactions ran on a translator per port, on Windows ME and on Windows 98 SE; with 0, the default the INF writes, the hub stayed single-TT, as before.** In each start with the setting at 1, the hub (a model of a high-speed hub with a translator per port, product 55ACh) was sent `SET_INTERFACE` to alternate setting 1 (the model's trace: `usb_hub_set_interface dev 1, interface 0, alt 0 -> 1, tt mode 2`), the core logged `device 0: hub with 8 ports, a TT per port`, and the start-splits of the full-speed keyboard on hub port 1 and the low-speed mouse on hub port 2 were both scheduled in microframe 0 (S-mask 01h, C-mask 1Ch each), each port's translator budgeted apart. With the setting at 0 no `SET_INTERFACE` reached the hub, the log line ended at `hub with 8 ports`, and the mouse's start-split moved to microframe 1 (S-mask 02h, C-mask 38h), the two devices sharing one translator's budget. Both devices worked behind the hub in every start: the keyboard's token reached COM1 typed with the USB keyboard alone, and the pointer moved with the USB mouse, the token typed while the mouse moved where the setting was 1. The model's count of split fields found wrong, `x-split-bad`, was 0 in every start, and no `usb_ehci_split_bad` line was traced in any.

- **The setting as installed:** `rdcuehci.inf` wrote `RdcUsbHubMultiTt` 0 into the controller's driver key beside the other settings on both systems (`RDSNAP.BAT`'s listing of `HKLM\System\CurrentControlSet\Services\Class\USB\0000`); a `.REG` file run with `regedit /s` set it to 1 there, read back the same way, and the next start read it.
- **A single-TT hub with the setting at 1** (98 SE, the same start: the multiple-TT hub unplugged, a model hub with one translator, product 55ABh, plugged with the keyboard and the mouse behind it): no `SET_INTERFACE`, `hub with 8 ports`, the mouse's start-split in microframe 1 again, the token typed.
- **A removal at 1** (ME): the keyboard unplugged and plugged again behind the multiple-TT hub, logged removed and enumerated again, its start-split back in microframe 0 beside the mouse's, the token typed after.

## What was built and checked

| | |
|---|---|
| This repository | `wt/ehcimtt` from `dev` at `2ac16c6`, at commit `e6a5539` (`src/wdm/ehci` as built) |
| rdc-usb-core | a detached worktree at `e5884efead15b013e20e94f3b7219b78c3628567` (its `dev`, after `0877504`, which built record 0046), the commit `src/wdm/ehci/core.commit` names, no change in it; its `src/include`, `src/common` and `src/ehci` the same as at its `dev` head `67ca322` |
| The build | `scripts\build-ehci.ps1 -CoreDir <core> -Ddk <Windows 2000 DDK>`: both flavours, 0 compiler or linker warning lines; `out\ehci\x86\release\rdcuehci.sys` 126,574 bytes, SHA-256 `e451aae469343339d785643600f5f3c14e57f26bbcd27850e00691942c1dd279`; `out\ehci\x86\qemu\rdcuehci.sys` 127,312 bytes, SHA-256 `9ea6a34eff968dc482f3c37c68432e6eb86a282bcd7eced2e0eb784d24d7b56e`, the image every start below read; `rdcuehci.inf` as staged, SHA-256 `9261a5ee57bbc4e39dfefe318dc9cfbe747e598b63922dc90e6c36a83f33dce2` |
| The arrival check | `python scripts/arrival-nt/arrival.py --core <core> --plan scripts/arrival-nt/ehci-usbnt.json check`: 1 file, 18,418 code tokens compared, 44 permitted regions, 27 rename rows, 0 differences; `usbdi.c`, its permitted differences and `ARRIVAL.tsv` unchanged |
| The import check | `scripts\check-imports.ps1` on each image: release 53 imports, qemu 55, each in `scripts\imports\rdcuehci.sys-x86.allow`, the list unchanged |
| The settings check | `scripts\check-settings.ps1`: 184 settings, each written by its driver's installation file or listed as written by the driver itself, and documented; `RdcUsbHubMultiTt` read through `rdcu_ehci_pure.h`'s list macro, written by `rdcuehci.inf` and documented in `docs/using/settings-ehci.md` |
| The text check | `scripts\check-text.ps1`: ASCII with CRLF endings |
| The host suites | `tests\run-host-tests.ps1 -CoreDir <core>` with MSVC 6.0 and, for `test_streams_map`'s amd64 run, WDK 7.1: every suite passed; `test_ehci` 708 checks, 0 failures, 29 of them new (`test_settings`) |

`test_settings` reads the list `rdcu_ehci_pure.h` gives both the registry reads and the answer to the core (`RDCU_EHCI_SETTING_NAMES`): its five rows, `RdcUsbHubMultiTt` among them, and no row for `RdcUsbAmdSmbusRev`, `RdcUsbMaxPciBus` or `RdcUsbUseInterrupts`; and `RdcuEhciSettingAnswer`, which `OsGetConfig` calls: `RdcUsbHubMultiTt` not read giving the default the core asks with (0, as `usbhub.c` asks it), read as 0, 1, 2 and FFFFFFFFh giving that value unchanged (the core takes any value but 1 as 0), its row and `RdcUsbUsb3Hubs`'s kept apart, a value read once and absent at the next read giving the default again, and names close to it (a prefix, a longer name, another case, the empty name) giving the default.

**Altered copies.** Nine copies of `rdcu_ehci_pure.c` or `rdcu_ehci_pure.h`, each built with MSVC 6.0 into `test_ehci` as the runner builds it, each failing: the value answered whether read or not (4 failures); value and default swapped (15); the value answered as 0 or 1 (7); a name not in the list answered with the first row's value (5); the last row of the list not searched (6); a name matched by a prefix of it either way (2, and 1); `RdcUsbHubMultiTt` left out of the list (1); its name spelt with another case (1). The unaltered files then passed again.

## The emulator

The local QEMU build of `docs/testing/ehci-split-hs-hub.md` (branch `wt/ehcitt`), `qemu-system-x86_64.exe`, SHA-256 `b662418e7458d12aaaf23794e08b5d2ff3bc65dc92aa02d94dede3e7f8cce9d0`, run with its own runtime libraries on `PATH` and its firmware folder given with `-L`; nothing of it is in this repository. What these readings used of it, by behaviour:

- `usb-ehci` with `x-split=on`: each split the controller runs is checked against the hub and device it reaches (the hub's address and port, the speed, the S-mask and C-mask, the maximum packet) and counted: `x-split-checks`, `x-split-bad` (a field wrong), `x-split-tt-nak`, `x-split-tt-err`, read by `qom-get`; trace events `usb_ehci_split_ok` (the queue head's device, endpoint, hub, port, speed and masks, each split checked), `usb_ehci_split_bad`, `usb_ehci_split_tt`.
- `usb-hub` as a high-speed hub with a transaction translator, `tt=single` (product 55ABh, device protocol 1) or `tt=multi` (product 55ACh, device protocol 2, interface 0 with alternate setting 1 of protocol 2), full-speed and low-speed devices behind it reached only by splits; `SET_INTERFACE` answered and traced (`usb_hub_set_interface`, with the hub's translator mode after it: 1 one translator, 2 a translator per port), the translator requests counted (`x-tt-requests`, `x-tt-bad`, `x-tt-clears`, `x-tt-stuck`) and traced (`usb_hub_tt_*`, `usb_hub_mtt_alt_fault`).
- `usb-kbd` and `usb-mouse` with `usb_version=1` (full speed) and, for the mouse, `x-low-speed=on` (low speed).

The overlays and sticks were made by `qemu-img` of QEMU 11.1.0.

## The guests

| | |
|---|---|
| Windows ME | xHCI98's `vm/t37me/winme-stock-base.qcow2`, SHA-256 `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` (checked before the reading), only read, through one new overlay, deleted after |
| Windows 98 SE | the base `w98se-nonusb.qcow2` of `ehci-base-images.md`, SHA-256 `4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9` (checked), only read, through one new overlay, deleted after |

The guests were run by `tests/guests/rdcu-9x/vm9x.py` as `wt/ehcitt` carries it (its `start --controller-props` and `--qemu-arg`, and `plug hub` with `--at` a hub's port path and `--props`), copied outside this repository for the reading. The machine is the earlier EHCI readings' (`-machine pc -cpu pentium3 -m 256`, standard VGA, no network, `isa-debugcon` on port E9h), `usb-ehci` alone, no companion controller. With the build named by `RDCU_QEMU` and its libraries on `PATH`:

```
python vm9x.py new --base <image> --dir <work>\me --driver <folder of the qemu rdcuehci.sys and rdcuehci.inf>
python vm9x.py --port <qmp> start --dir <work>\me --tag a3 --controller ehci --controller-props x-split=on --qemu-arg=-L --qemu-arg=<firmware folder> --qemu-arg=-trace --qemu-arg=usb_ehci_split_bad --qemu-arg=-trace --qemu-arg=usb_ehci_split_tt --qemu-arg=-trace --qemu-arg=usb_hub_set_interface --qemu-arg=-trace --qemu-arg=usb_hub_mtt_alt_fault --qemu-arg=-trace --qemu-arg=usb_hub_tt_*
python vm9x.py --port <qmp> plug hub --at 1 --props tt=multi
python vm9x.py --port <qmp> plug kbd --at 1.1 --props usb_version=1
python vm9x.py --port <qmp> plug mouse --at 1.2 --props usb_version=1,x-low-speed=on
python vm9x.py --port <qmp> hmp "trace-event usb_ehci_split_ok on"
python vm9x.py --port <qmp> hmp "trace-event usb_ehci_split_ok off"
python vm9x.py --port <qmp> hmp "qom-get /machine/peripheral/xh x-split-bad"
```

`usb_ehci_split_ok` was turned on for 4 s in each reading and its lines counted by queue head; the counters were read at that point. The setting was changed with a file on the medium, `MTT1.REG`:

```
REGEDIT4

[HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\USB\0000]
"RdcUsbHubMultiTt"=dword:00000001
```

run as `regedit /s D:\MTT1.REG`, read back with `RDSNAP.BAT`, then a shut down and a cold start (the driver reads its settings at the controller's start). The keyboard's token is `RDKBD.BAT` typed with the USB keyboard alone (`ukeys`, `utype`), as `tests/guests/rdcu-9x/README.md` gives it.

## The readings

### Install

ME: the controller's wizard pointed at `D:\RDCU`, a restart. 98 SE: the same, then `USBD.SYS` extracted from the system's own cabinets in `C:\WIN98` into `SYSTEM32\DRIVERS`, as `ehci-split-hs-hub.md` found 98 SE needs on a machine whose only USB controller is this one, and its listing read on COM1; the HID wizard for the keyboard and for the mouse at their first plug (`C:\WINDOWS\INF\HIDDEV.INF`), no restart asked. On both, the driver key held the five settings at their defaults, `RdcUsbHubMultiTt` 0 among them.

### The split fields and counters

| System, start | `RdcUsbHubMultiTt` | Hub | `SET_INTERFACE` | Hub's log line | Keyboard, hub port 1 | Mouse, hub port 2 | `x-split-checks` | `x-split-bad` | Token |
|---|---|---|---|---|---|---|---|---|---|
| ME, 3 | 0 (as installed) | multiple TT | none | `hub with 8 ports` | S-mask 01h, C-mask 1Ch | S-mask 02h, C-mask 38h | 7,524 | 0 | `ME0KBD` |
| ME, 5 | 1 | multiple TT | alt 0 to 1, tt mode 2 | `hub with 8 ports, a TT per port` | S-mask 01h, C-mask 1Ch | S-mask 01h, C-mask 1Ch | 8,810; 35,773 after the keyboard's removal and return | 0 | `ME1KBD` (the mouse moving), `ME1AGAIN` after the return |
| 98 SE, 2 | 0 (as installed) | multiple TT | none | `hub with 8 ports` | S-mask 01h, C-mask 1Ch | S-mask 02h, C-mask 38h | 16,003 | 0 | `SE0KBD` |
| 98 SE, 4 | 1 | multiple TT | alt 0 to 1, tt mode 2 | `hub with 8 ports, a TT per port` | S-mask 01h, C-mask 1Ch | S-mask 01h, C-mask 1Ch | 8,706 | 0 | `SE1KBD` (the mouse moving) |
| 98 SE, 4 | 1 | single TT | none further | `hub with 8 ports` | S-mask 01h, C-mask 1Ch | S-mask 02h, C-mask 38h | 34,400 | 0 | `SE1STT` |

In each reading both queue heads were traced the same number of times in the 4 s (524 to 535 each), so both devices were polled through the hub at once; each line named hub 1 and the device's own port (`hub 1 port 1 eps 0` for the keyboard, `hub 1 port 2 eps 1` for the mouse). `x-split-tt-nak`, `x-split-tt-err` and the hub's four counters were 0 in every reading: nothing failed, and no Clear TT Buffer was sent. No `usb_hub_mtt_alt_fault` or `usb_hub_tt_*` line was traced in any start. The pointer moved with the USB mouse in each start (`info mice`: the HID mouse the active one; screendumps before and after each `move`).

The C-masks are the core's, three microframes from the S-mask's plus two (EHCI 1.0, section 4.12.2.1); the model checked each against its rule. That a start-split's microframe is chosen per translator is the core's budget (rdc-usb-core record 0046, section 4); the model of this build checks each split's fields, not a translator's budget, so the budget is read here only through where the core placed the second start-split.

## Not read

- Windows 2000 and XP: no EHCI guest script for them is in the repository.
- The selection's failures (`x-mtt-alt=stall`, `fail`, `fail-all`): the core's own reading covers them (rdc-usb-core `docs/testing/multiple-tt.md`), and nothing of them is this host's.
- Clear TT Buffer on a translator per port (no transfer failed; `x-tt-stick` was not used), isochronous and bulk splits, a hub behind a hub.
- A high-speed device beside the split devices, the release flavour, the interrupt mode (`RdcUsbUseInterrupts`), suspend and resume with the hub in its multiple-TT setting.
- Any real hub or machine.

## Questions

Questions 550 and 551 in `docs/roadmap.md`.
