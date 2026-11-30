# Phase 6 settings: written by the INF and documented

A reading, made on the build host, for roadmap task 6.9 (the interrupt moderation interval and the other settings of the Phase 6 areas, written by the INF and documented). Nothing here was read on a guest: host-only; not visible in a guest, since what is read is which names two files hold. Run once.

## What was read

| | |
|---|---|
| This repository | `dev` at `e958675`, the tree the check ran on |
| The reference | xHCI98 3.6.0.0, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, `docs/using/tuning.md`, the section "Where the values are, and every value" |
| The files compared | `docs/using/settings.md`, `src/wdm/rdcuxhci.inf`, `src/wdm/rdcuxhci-amd64.inf` |

## The comparison

The section holds 100 value names. Each is taken under this project's name, `RdcUsb` for `Xhci`, or `RdcUsbXhci` where the driver's name keeps it (`RdcUsbXhciImodInterval250ns`, the interrupt moderation interval of the task's own text). A throwaway script, not tracked, took each name and looked for it in the three files.

| Group | Names | Result |
|---|---|---|
| The connection manager's, `XhciCm...` | 33 | Not Phase 6; each is documented in `settings.md` ("The Thunderbolt and USB4 driver's settings"); the connection manager's INF is not these two |
| `XhciNetMtu`, `XhciPfwNhiLine`, `XhciUasFastReset`, `XhciUasNoAtaPassThrough` | 4 | Not Phase 6, and read by other drivers (USB4 networking, the port filter, the UAS driver); documented in `settings.md` |
| The controller driver's | 63 | Each documented in `settings.md` and written by `rdcuxhci.inf`; 59 are written by `rdcuxhci-amd64.inf` too, and the other four (`RdcUsbMsiPools`, `RdcUsbMsiInputFirst`, `RdcUsbMsiInputLast`, `RdcUsbMsiInputBudget`) are the ones xHCI98's table marks `(32-bit only)` for the 32-bit 2000 and XP message-signalled test feature |

The 63 include every value of the task's areas that xHCI98 3.6.0.0 lists: the interrupt moderation interval, the interrupt mode and its polling periods, the port switchover and the routing repair, the controller quirks, the staging and the size of the event ring, the tolerance values, the device isolation and the Low- and Full-Speed polling rate.

## The settings check

`scripts/check-settings.ps1` on the same tree: `OK: settings check: 209 settings, each written by its driver's installation file or listed as written by the driver itself, and documented`, with 4 names of parts not arrived (`scripts/settings/not-arrived.allow`) and 20 sites whose value names are data (`scripts/settings/data-names.allow`). It took about 110 seconds.

## Not read

No guest read a value back from the registry after an install; that is the matrix's, not this record's.
