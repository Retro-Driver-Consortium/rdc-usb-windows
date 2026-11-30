# Phase 2 settings: written by the INF and documented

A reading, made on the build host, for roadmap task 2.9 (the settings this phase's code reads, written by the INF and documented in `docs/using/`, the xHCI command timeout `RdcUsbXhciCommandTimeoutMs` at 5,000 ms among them). Nothing here was read on a guest: host-only; not visible in a guest, since what is read is which names the driver's source spells and which names the INFs and the documents hold. Run once.

## What was read

| | |
|---|---|
| This repository | `dev` at `d971fedf`, the tree the reading and the check ran on |
| rdc-usb-core | the commit `src/wdm/core.commit` names, `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`, its `src/xhci/xhci_quirk.h` |
| The driver | `rdcuxhci.sys`, the files of `src/wdm` itself (not its subfolders, which hold other drivers and a program: the connection manager, the EHCI driver, the x86 helper, the port filter, USB4 networking, `usbd.sys`, and the mark service) and the core files its `sources` names |
| The files compared | `src/wdm/rdcuxhci.inf`, `src/wdm/rdcuxhci-amd64.inf`, `scripts/settings/exemptions.allow`, every `.md` and `.txt` file of `docs/using/` |

## How

A throwaway script, not tracked, took every string literal that starts `RdcUsb` in the C sources and headers of `src/wdm`, comments removed, and in `xhci_quirk.h` of rdc-usb-core at the pinned commit, whose table of the fifteen quirk names (`XHCI_QK_VALUE_NAMES`) `src/wdm` uses; of rdc-usb-core's other `src/xhci` files at that commit, none spells one. For each install section of the two INFs that installs the controller it followed the section's `AddReg` lines and took the values each row writes under the driver key (`HKR` with no subkey). It then looked for each name in the exemption list and, written whole, in `docs/using/`.

| System | Install section | `AddReg` sections | `RdcUsb` values written |
|---|---|---|---|
| 98 SE and ME | `[Xhci.Dev]` | `Xhci.AddReg` | 63 |
| 2000 | `[Xhci.Dev.NTx86]` | `Xhci.AddReg.NT`, `Xhci.BotKeep2000.AddReg` | 64 |
| XP | `[Xhci.Dev5.NTx86]` | `Xhci.AddReg.NT`, `Xhci.BotKeepOff.AddReg` | 64 |
| 32-bit Vista and 7 | `[Xhci.Dev6.NTx86]` | `Xhci.AddReg.NT`, `Xhci.BotKeepOff.AddReg` | 64 |
| XP x64 (64-bit INF) | `[Xhci.Dev.NTamd64]` | `Xhci.AddReg.NT` | 60 |
| 64-bit Vista and later (64-bit INF) | `[Xhci.Dev6.NTamd64]` | `Xhci.AddReg.NT` | 60 |

## The comparison

The driver's source spells 102 `RdcUsb` names (one, `RdcUsbIntelPortSwitchResult`, is written by the driver and never read: `rdcu_hcd_ctl.c`; its exemption row says so). Two are key names, not values: `RdcUsb`, the machine-wide key `HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb` (`HCD_MACHINE_KEY`, `rdcu_hcd_ctl.c`), and `RdcUsbIntelPortSwitchSession`, the volatile key the Intel port switchover creates (`HCD_PSW_SESSION_KEY`, the same file). The other 100 are values:

| Group | Values | Written by the INF | Documented |
|---|---|---|---|
| Written by every install section of both INFs | 59 | all six sections | each in `using/settings.md` |
| `RdcUsbIntelPortSwitchReady` | 1 | the five NT sections, not the 98 SE and ME section; its exemption row `targets` `x86,amd64` ("the check runs on 2000 and later only") | `using/settings.md` |
| `RdcUsbMsiPools`, `RdcUsbMsiInputFirst`, `RdcUsbMsiInputLast`, `RdcUsbMsiInputBudget` | 4 | the four sections of the 32-bit INF, not the 64-bit INF; their rows `targets` `9x,x86` (interrupt mode 4's input pool, read by the 32-bit image alone) | `using/settings.md` |
| Written by the driver itself: `RdcUsbReadyAtStart`, `RdcUsbIntelPortSwitchResult`, `RdcUsbMode4Refusal` | 3 | none; each has a `self-written` row | `using/settings.md` |
| The test build's, `RdcUsbQemu...` | 33 | none; each has a `test-build` row | `using/settings.md` |

So every `RdcUsb` value name of this list is written by each install section of its INFs that installs on a system where it is read, or is one its exemption list names with its reason, and every one of the 100 is named in `docs/using/settings.md`. No `RdcUsb` value either INF writes under the driver key is one the driver's source does not spell.

The command timeout of the task's own text: `rdcu_hcd_ctl.c` reads `RdcUsbXhciCommandTimeoutMs` (`HCD_VALUE_COMMAND_TIMEOUT`) at each start; `rdcuxhci.inf` writes it at 5000 in `[Xhci.AddReg]` and `[Xhci.AddReg.NT]`, and `rdcuxhci-amd64.inf` in its `[Xhci.AddReg.NT]`, each as `0x00010003` (a DWORD, not replaced where present); `using/settings.md` documents it with its default and range. It was read back from the controller's driver key on a guest once already (`testing/executor-move-timeout-setting.md`).

The 64 values the 32-bit NT sections write are the 63 of xHCI98 3.6.0.0's tuning table that the controller driver reads (`testing/settings-phase6-reading.md`) and the command timeout. They are more than design record 0001, section 6.2, counted for E1's expected set (55 on 98 SE and ME, 56 on the NT systems): those counts left out interrupt mode 4's seven values, which returned later (record 0001, section 7.1, "Later"; design record 0009), and `RdcUsbResumeKeepBot`, which that expected set took as written by an installer until its question Q7 was answered, and which the INFs now write: eight values in all.

## The settings check

`scripts/check-settings.ps1` on the same tree, with rdc-usb-core's checkout given as `-CoreDir`: `OK: settings check: 214 settings, each written by its driver's installation file or listed as written by the driver itself, and documented`, with 2 names of parts not arrived (`scripts/settings/not-arrived.allow`) and 23 sites whose value names are data (`scripts/settings/data-names.allow`); exit 0, in 91 seconds. The 214 are every driver's of the tree, not this driver's alone.

## Not read

- No guest read the values back from the registry after an install on this tree. 98 SE's first reading saw each `RdcUsb...` value of `[Xhci.AddReg]` under the controller's driver key as a DWORD (`testing/rdcuxhci-first-reading-9x.md`), on the INF of its own time.
- Whether each value the INF writes is the driver's own default was not compared here.
