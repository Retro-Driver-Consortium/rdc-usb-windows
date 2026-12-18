# 0275 - RDCUPFW.VXD on Windows 95: no interrupt-line pass, and the mailbox published at start

**State.** Proposed. Changes `RDCUPFW.VXD` (`src/vxd/pfw`), the connection manager's mailbox lookup log (`src/wdm/cm/rdcu_cm_net.c`), their host tests and the settings reference. Related: [issue 0106](../issues/0106-w95-usb4-nhi-line-and-mailbox.md), [design record 0017](0017-connection-manager-arrival.md) section 3.5, [design record 0267](0267-native-ndis-usb4-networking.md) section 3.3, roadmap task 25.13.

## 1. Why

Two faults stop USB4 networking on Windows 95 OSR2 under rdc-winwdm. Both were seen in emulator readings of the rdc-winwdm USB4 networking rig (QEMU, OSR2, `WINWDM.386` of rdc-winwdm v1.5; issue 0106).

1. **The interrupt-line pass takes the NHI's IRQ away.** With `RdcUsbPfwNhiLine` at `1`, the value Setup writes, `RDCUPFW.VXD` writes `FFh` into the NHI's Interrupt Line at `Sys_Critical_Init`. On OSR2 the configuration manager then gives the NHI no IRQ and `rdcucm.sys` gets no interrupt resource. With the value at `0` the line stays `0Bh`, the configuration manager gives IRQ 11, `WINWDM.386` passes it raw and translated, and `rdcucm.sys` logs `cm.irq.resource=00011001`.
2. **The connection manager does not find the mailbox.** In native-client mode (`RdcUsbCmNet` `2`, Windows 95 only) the NHI thread publishes the network table in `RDCUPFW.VXD`'s mailbox before the first BusRelations answer that lists the network PDO (record 0267, section 3.3). The rig's trace has `cm.net.mbox.none=00000000`: the lookup gave no usable mailbox for ordinal 0. The thread returns before it publishes, so it never asks for BusRelations and the network adapter never appears.

### 1.1 Why the pass exists, and what it is for on 98 SE and ME

The pass arrived from xHCI98 3.6.0.0 (its design record 32, section 12, owner's answer to its Q1, coded in its section 12.10). On a board read with an ASMedia ASM4242, 98 SE without ACPI reported IRQ steering disabled, so every PCI function kept the line the firmware wrote. The firmware had put the downstream port in front of the NHI, and the NHI, on an IRQ an ISA serial port held. The port got problem 12 and nothing behind it was listed. `FFh` names no IRQ, so the configuration manager asks none, and both functions start on their memory windows alone. This was safe on 98 SE and ME because neither function's interrupt was used there: a bridge only forwards, and the connection manager polls by default (`RdcUsbCmRingInterrupt` `0`).

### 1.2 Why Windows 95 is different

On Windows 95 the NHI's driver is `rdcucm.sys` under `WINWDM.386`. That host gets the IRQ the configuration manager routes and passes it to the driver. The reading above shows that on OSR2 the configuration manager routes the firmware's line when it is left alone, and that `FFh` takes the interrupt away. The fault the pass works around was read on 98 SE only, on one board. It was never read on 95.

### 1.3 Why the mailbox is not found

`rdcucm.sys` reads the mailbox address from `RDCUPFW.VXD`'s device block, field `DDB_Reference_Data` (offset `2Ch`). The image fills the field by a link-time fixup, and `PfwMboxInit` fills in the header at `Sys_Critical_Init`. The Windows 95 DDK's `VMM.H` calls the field "Reference data from real mode", and its EBIOS sample (`BASE\SAMPLES\EBIOS\EBIOS.ASM`, lines 49 and 510) reads in protected mode, from that field, the value its real-mode initialization returned in `EDX`. So the loader writes the field from the real-mode stage's result. `RDCUPFW.VXD` has no real-mode initialization, so the loader can write `0` over the fixed-up address. Against this, the same `VMM.H` lets a VxD give a static `Reference_Data` in `Declare_Virtual_Device` (lines 4689 and 4736 to 4740), so VMM may keep a static value when there is no real-mode initialization. The cause is therefore not confirmed. `cm.net.mbox.why` (section 2, item 3) tells the causes apart in the guest reading. rdc-winwdm's own Windows 95 anchor, `WDMKIT`'s reference data, is set at run time by its loader and is not overwritten (rdc-winwdm design record 0030, section 3.5).

The connection manager logs `cm.net.mbox.none` for every refusal, so the trace cannot tell a field left `0` from a header that does not match. A version mismatch between the kit's `RDCUPFW.VXD` and `rdcucm.sys` would show in the header. Release 0.1.8.0 shipped the mailbox, and every package since has carried it beside `rdcucm.sys` from the same build. The host test `test_n3mbox` checks the two layouts against each other (464 bytes, four slots, the same offsets). The size the 32-bit build of `rdcucm.sys` computes is also 464.

Windows 98 SE and ME are not affected. The connection manager looks up the mailbox only when `RdcUsbCmNet` is `2`, and Setup writes `2` only on Windows 95. On 98 SE and ME it writes `1`.

## 2. What changes

1. **No line pass on Windows 95.** At `Sys_Critical_Init`, `RDCUPFW.VXD` reads VMM's version with `Get_VMM_Version` (VMM service 0, `VMM.H` of the Windows 95 DDK, line 1235). Below 4.10 it makes no write to any Interrupt Line. Each NHI and port the pass selects is still recorded, with outcome `PFW_LN_LEFT`, or `PFW_LN_NODECODE` as before where the function's memory and I/O decode are off. The result gains bit `PFW_RES_LINE_95` (`800h`), "the pass is not made on Windows 95". `RdcUsbPfwNhiLine` is still read and recorded in `RdcUsbPfwLineSwitch`, but it has no effect on Windows 95. On 98 SE (4.10) and ME (4.90) nothing changes. The decision is the pure function `PfwLineSystem(version)` in `rdcu_pfw_line.c`. `PfwLines` takes the VMM version as a second argument and keeps the rest of its selection.
2. **The mailbox published at start.** `PfwMboxPublish(ddb, storage)` in `rdcu_pfw_mbox.c` calls `PfwMboxInit` and then writes the storage's address into `ddb->ReferenceData`. `PfwCtrl` calls it at `Sys_Critical_Init` in place of `PfwMboxInit` (`rdcu_pfw.c`). `rdcucm.sys` reads the address later, on the NHI thread, through `Get_DDB` (`cmNetMboxGetBox` in `rdcu_cm_net.c`). On 98 SE and ME the write stores the address the fixup already put there.
3. **The lookup says why.** `cmNetMboxGetBox` reports whether `Get_DDB` found the block. After `cm.net.mbox.none` (unchanged, value the ordinal), the connection manager logs `cm.net.mbox.why` with one code: `1` no device block; `2` a block whose reference data is `0`; `3` magic; `4` version; `5` size; `6` slot count; `7` ordinal out of range (the validator's value; the initial lookup always asks for ordinal 0, so the connection manager does not log it today). The decision is the pure function `cmMboxWhy(box, ordinal, ddbFound)` in `rdcu_cm_mbox.h`. `cmMboxSlot` returns a slot exactly when it gives `0`.

Nothing else changes: the window step, the pass's selection on 98 SE and ME, the switch's reading, the values written at `Device_Init`, the mailbox layout and the slot protocol. `RDCUPFW.SYS` does not link the line pass and is not changed.

The VxD's service list gains one row, `VXD!0001.0000` (`Get_VMM_Version`), with its `VMM.H` line in both DDKs. A new VMM call in this VxD needs a record (`src/vxd/pfw/README.md`; record 0135), and this is that record.

### 2.1 What stays open on Windows 95

A Windows 95 board whose firmware puts the NHI or its port on an IRQ an ISA device holds keeps the fault that section 1.1 describes. Steering on OSR2 and such a board have not been read. A later record can give Windows 95 a pass of its own if a reading shows the fault there.

### 2.2 User documents

`docs/using/settings.md` and `docs/using/thunderbolt-usb4.md` gain one sentence each, approved by the maintainers: "On Windows 95 the value has no effect: the IRQ is left as the BIOS gave it, because the connection manager uses it there." The later wording for 0.1.9.0, the rdc-winwdm 1.5 minimum, the adapter's install step, and the readme and release-notes bullets, is approved in its places and listed in the [wording register](notes-user-wording-drafts.md), section "Windows 95 USB4 networking (design record 0275)". No installer program or USB Tree string changes. Setup still writes `1` on every 9x system, so a later move to 98 SE keeps the default.

## 3. How it is tested

Host tests, each failing before the change:

- `test_pfw`: with an NHI and its own port selected and the switch on, version `0400h` writes no line, records both as `PFW_LN_LEFT` and sets `PFW_RES_LINE_95`; versions `040Ah` and `045Ah` write `FFh` as before; `PfwLineSystem` at `0000h`, `03FFh`, `0400h`, `0409h`, `040Ah` and `045Ah`.
- `test_n3mbox`: `RDCUPFW_DDB.ReferenceData` and the mailbox header set to `0`, as the loader may leave them, then `PfwCtrl(PFW_SYS_CRITICAL_INIT)` with the VMM services supplied by the test, at versions `0400h` and `040Ah`, publishes the mailbox's address with the header filled in; `PfwMboxPublish` is also called directly.
- `test_nc_mbox` (or the connection manager's mailbox suite): `cmMboxWhy` for a NULL box and for each header field changed alone. `cmMboxSlot` agrees with it.
- Unchanged regression suites run with them: `test_n3w95`, `test_n3lk95` and `test_n3mbx95`.

Image checks: `scripts/build-pfw.ps1` and `scripts/pfw` pass with the new service row. The import check fails without the row.

Guest readings (task 25.13-R), one batch through the guest queue, emulator readings. The readings come from the n3pair rig, `tests/guests/n3pair` of branch `wt/ndis3net2` at commit `edddf70f9`. That commit carries two changes to the rig's Windows 95 profile for these readings: the adapter-install start (made at `f2b1eedb2`), and the answer to Windows' Network box asking for a computer and workgroup name on the first network adapter (`edddf70f9`). That branch, and the rig with it, is not part of 0.1.9.0 (maintainers: deferred to the next release); the commit keeps the readings traceable. With the mailbox found, the network PDO reaches Windows 95 late in the third start, and Windows installs the adapter there from `INF\OTHER`. The profile therefore gains an adapter-install start between the bind start and the TCP/IP start. That start waits for the device's `Driver` value and answers Windows' Update Device Driver Wizard or New Hardware Found box by its window. The TCP/IP, address and test starts move one later, and the binding check reads that start's `Class\Net` export and accepts `rdcun95`:

1. Expected, until read: Windows 95 OSR2, the rdc-winwdm USB4 networking rig with the `WINWDM.386` of rdc-winwdm 1.5 (the cut kit's, SHA-256 `1a54f2b7287943a9842fb1ce3a51a8e5153538e8a013376f6518268b115727c2`), default settings (`RdcUsbPfwNhiLine` `1`): the NHI's line stays as the firmware wrote it, `RdcUsbPfwResult` has `800h`, `rdcucm.sys` logs `cm.irq.resource`, no `cm.net.mbox.none` is logged, the network adapter binds `rdcun95.sys`, and the pair passes traffic both ways (address, pings and N3XFER in both directions). A `cm.net.mbox.why` code is evidence of a failed lookup, never of success: with one logged, the reading fails, and the code names what to fix next.
2. Windows 98 SE, the connection manager rig with the same default: the line pass writes `FFh` as before (`RdcUsbPfwResult` has `80h`, not `800h`) and the connection manager starts as before.
3. Windows ME, the same as 2.
