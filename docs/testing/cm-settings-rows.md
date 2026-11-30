# The connection manager's settings rows

A host reading for roadmap task 9.12 (the settings of the connection manager, written by the INF and documented; design record 0017, sections 5 and 6): each value the connection manager's INFs write held against `docs/using/settings.md`, the USB Tree's settings row and the installer's. Read from the files of this repository at `06cc0474`; host-only, nothing run in a guest. Task 9.12 is not ticked on it (below).

## What was read

- What each INF writes: every `HKR,,RdcUsbCm...` line of `src/wdm/cm/rdcucm.inf` and `src/wdm/cm/rdcucm-amd64.inf`, with the `AddReg` section it is in.
- The settings page: the row of each value in "The Thunderbolt and USB4 driver's settings", its "Default" column.
- The Tree's row in `src/tree/rdcu_tr_set.c`: the driver's value when none is set and the value the INFs write (`TRS_ROW`'s `AbsentDef` and `InstallDef`).
- The installer's row in `src/installer/rdcu_inst_core.c` (`instValues`): there or not.
- The settings check, `scripts/check-settings.ps1`, run on the same tree: "OK: settings check: 212 settings, each written by its driver's installation file or listed as written by the driver itself, and documented", exit code 0.

## What was found

All 34 values the two INFs write agree across the four: each INF's value, the page's default and, where the Tree has a row, both of its numbers. `RdcUsbCmTunnelBridge` is a `REG_SZ`, `auto`, which the Tree's row shows as written (`TRS_EFF_ASIS`, its numbers unused). Two values have no row in the installer or the Tree, each by a decision: `RdcUsbCmLinkState`, set by hand (roadmap question 784, (a)); `RdcUsbCmNet`, which the installer's networking choice writes and removes itself (`rdcu_inst_eng.c`), not from a row. `RdcUsbCmBridgeNumbering` and `RdcUsbCmNoIrqStart` are written by the 98 SE and ME section alone (`Cm.Values9x`), so `rdcucm-amd64.inf` has neither, as the page says.

| Value | `rdcucm.inf` writes (section) | `rdcucm-amd64.inf` writes (section) | The settings page | The Tree's row (absent / installed) | The installer's row |
|---|---|---|---|---|---|
| `RdcUsbCmApprove` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmApproveTimeoutMs` | `10000` (`Cm.Values`) | `10000` (`Cm.Values`) | `10000` | `10000` / `10000` | yes |
| `RdcUsbCmAsm4242Handover` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmAsm4242Reads` | `0` (`Cm.ValuesNt`) | `0` (`Cm.ValuesNt`) | `0` | `0` / `0` | yes |
| `RdcUsbCmAsm4242Structural` | `0` (`Cm.Values`) | `0` (`Cm.Values`) | `0` | `0` / `0` | yes |
| `RdcUsbCmAsmediaPcie7Credits` | `0` (`Cm.Values`) | `0` (`Cm.Values`) | `0` | `0` / `0` | yes |
| `RdcUsbCmBridgeNumbering` | `1` (`Cm.Values9x`) | none | `1` | `1` / `1` | yes |
| `RdcUsbCmBridgeReq` | `1` (`Cm.ValuesNt5`) | `1` (`Cm.ValuesNt5`) | `1` | `1` / `1` | yes |
| `RdcUsbCmCmdTimeoutMs` | `5000` (`Cm.Values`) | `5000` (`Cm.Values`) | `5000` | `5000` / `5000` | yes |
| `RdcUsbCmGen4LinkRecovery` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmInferAtStart` | `0` (`Cm.Values`) | `0` (`Cm.Values`) | `0` | `0` / `0` | yes |
| `RdcUsbCmLaneBonding` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmLinkState` | `0` (`Cm.Values`) | `0` (`Cm.Values`) | `0` | none | none |
| `RdcUsbCmLogDebugView` | `0` (`Cm.Values`) | `0` (`Cm.Values`) | `0` | `0` / `0` | yes |
| `RdcUsbCmLogVerbosity` | `2` (`Cm.Values`) | `2` (`Cm.Values`) | `2` | `2` / `2` | yes |
| `RdcUsbCmMode` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmNet` | `0` (`Cm.Values`) | `0` (`Cm.Values`) | `0` | none | none |
| `RdcUsbCmNetE2E` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmNetInterrupt` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmNetPollMs` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmNetRxFrames` | `128` (`Cm.Values`) | `128` (`Cm.Values`) | `128` | `128` / `128` | yes |
| `RdcUsbCmNetTxFrames` | `128` (`Cm.Values`) | `128` (`Cm.Values`) | `128` | `128` / `128` | yes |
| `RdcUsbCmNoIrqStart` | `1` (`Cm.Values9x`) | none | `1` | `1` / `1` | yes |
| `RdcUsbCmPollIdleMs` | `200` (`Cm.Values`) | `200` (`Cm.Values`) | `200` | `200` / `200` | yes |
| `RdcUsbCmPreOsCleanup` | `0` (`Cm.Values`) | `0` (`Cm.Values`) | `0` | `0` / `0` | yes |
| `RdcUsbCmReenum` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmRingInterrupt` | `0` (`Cm.Values`) | `0` (`Cm.ValuesNt`) | `0` | `0` / `0` | yes |
| `RdcUsbCmSafeEject` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmSleepEntry` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmTunnelBridge` | `auto` (`Cm.Values`) | `auto` (`Cm.Values`) | `auto` | text, as written | yes |
| `RdcUsbCmUsb3Tunnel` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmUsb4V2` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |
| `RdcUsbCmWakeOrder` | `0` (`Cm.Values`) | `0` (`Cm.Values`) | `0` | `0` / `0` | yes |
| `RdcUsbCmWakePowerUp` | `1` (`Cm.Values`) | `1` (`Cm.Values`) | `1` | `1` / `1` | yes |

## What is not read

The INFs' writes in a guest's registry after an install. The connection manager installs on a Thunderbolt or USB4 controller, which QEMU has only under usb4-emu, so that reading waits for it; until then task 9.12 stays open. Nothing here was read on a running system.
