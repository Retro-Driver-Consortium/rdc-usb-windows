# x98sim g266can on XP: the guest stops answering after a held Stop Endpoint

Testing record 0222. The x98sim leg g266can (X26.6) on XP SP3 was left
"not read" by record 0219 because the guest stopped making progress after the
controller reset, with vCPU 0 at `F78D92AA` in every register sample. This
record says what that address is, whether it repeats, what is stuck, and what
was changed. Every result is a single emulator reading.

## Result in short

- `F78D92AA` is `amdk7.sys+22AA`, a Microsoft processor driver's idle routine.
  Both vCPUs are idle (the second CPU's sample is a HLT, the first sample
  moves between this address and `hal.dll` idle code). It is not a spin in
  rdcuxhci.sys, rdcuas.sys or any of our code. The guest is not frozen: it is
  waiting.
- It repeats: every start of g266can on XP that armed the held Stop Endpoint
  ended there (RC4 package 4 of 4 starts, original package 2 of 2 starts).
- What waits: the read or write on D: of the test (cmd.exe in Fastfat), and the
  Plug and Play worker (ftdisk.sys, PartMgr.sys: a synchronous request to the
  same disk). One SCSI READ(10) (LUN 0, LBA 0xE58, 8 blocks) is never
  completed to Windows. It is an rdcuas.sys defect, a lost completion, not the
  xHCI driver: rdcuxhci.sys completed every lower IRP (status
  STATUS_DEVICE_NOT_CONNECTED, USBD DEVICE_GONE) and its threads are idle.
- The cause is in rdcuas.sys with its Windows adapter (function-drivers
  `src/adapt/rdcuclaw.c`, `src/basic/uas/rdcuaspd.c`): see "Cause".

## Inputs

| Input | Value |
|---|---|
| Rig tree | branch wt/xphang, `b1cc096a8` and later (hang capture, the screens flag fix below) |
| QEMU | rdc-models `6880695` (includes `9a6e988`), built under `E:/rdc-usb-scratch/xphang/qbuild`; qemu-system-x86_64.exe copied into the gatebound bin folder, manifest of 391 files |
| Original package | the x98sim pkg3 package (Windows `bc5d50d08`, core `d7880a3b`, FD `ed39bc44`), rdcuxhci.sys `da149540152e16cad5859ff9a47d96b416c9cc81888a7efb5c7c025f756c9e44`, rdcuas.sys `222286b25ae2c81c9cd1766e809d5ff87e2bab56fee7f0665a990bdffe0971f0` |
| RC4 package | qemu-flavour component build of the RC4 sources (Windows `8fa92d85a` = the RC4 base, core `b67d9ff9`, FD `5a131487`), test-signed x64 part unused; rdcuxhci.sys `b0e5ca1bd39bf48d6d188be19db83ba4edff73b1c0d1d946744aa59977a4c095`, rdcuas.sys `786a8aa7bdd95b3a962306b892b46e3c16241834eb9de3da19218529cdd7a600`. Not the RC4 zip itself: that zip is the release flavour, which does not print the debug console |
| Guest | winxp-base.qcow2 (the xhci98 t28pre base), WHPX, 2 vCPUs, StoreJet UAS on root port 4 |
| Machines | this machine and box 2 |

## Rig changes (wt/xphang)

1. The XP legs could not start at all on the merged 0.1.2.0 rig (record 0219,
   `8e69ca548`): the runner sets `screens.X98SIM_DESKTOPS`, but `run_e0.py`
   loads its own copy of `screens.py` (module `e0_screens`) and reads the flag
   there, so the guarded Run box said "no matching desktop-xp template" and
   `E0SETUP` never answered (four of four starts, local and box 2). The runner
   now sets the flag on `run_e0`'s module too (`b1cc096a8`).
2. Opt-in hang capture (`RDCU_HANG_CAPTURE`, `RDCU_HANG_RAM`, `RDCU_HANG_QUIT`,
   `RDCU_SILENT_S`): at a silent guest the runner saves the full register dump,
   and optionally the guest's physical memory, and ends the start when the
   first CPU's samples did not move. Off by default.

## Readings

| Start | Package | Where | Result |
|---|---|---|---|
| orig-p | original | box 2 | EIP `F78D92AA`, the other CPU halted |
| rc4-p | RC4 | box 2 | EIP `F78D92AA` |
| rc4-q | RC4 | this machine | EIP `F78D92AA` |
| rc4-r | RC4 | box 2 | EIP `F78D92AA` and once `hal.dll` idle: the guest idles, it did not stop |
| ram2 | RC4 | this machine | EIP `F78D92AA`; memory image taken |
| exp5a | RC4, FastReset 0 | box 2 | same hang: FastReset is not the cause |
| exp6a | RC4, no held Stop | this machine | the leg ran to its end: the hang needs the held Stop and the controller reset |

## Cause

Read from the memory image (module list from the kernel debugger data block;
thread stacks; IRP and rdcuas structures decoded by hand, the offsets checked
against disassembly):

- READ(10) tag 26 got its final CHECK CONDITION while its data-in transfer
  was still busy with a cancel pending (the emulator holds the Stop Endpoint
  that cancel needs). The FastReset deadline passed; recovery ran
  `uasResetDevice`, which drains the adapter (`AwDrain`, `rdcuclaw.c`).
- `AwKeep` marked the adapter slot `AW_S_KEPT` because the lower IRP had not
  returned, and the engine reported the transfer once as `RDCUCL_E_KEPT`.
  `uasFinish` chose `SRB_KEPT`; `PdDone` (`rdcuaspd.c`) takes its Kept branch,
  retains the command and returns without `UasFeComplete`, because the
  buffer may still belong to the lower IRP.
- The xHCI driver then timed out the command, reset the controller and
  completed the lower IRP with DEVICE_NOT_CONNECTED. `AwSlotDone` records
  `Ended=1` on the already KEPT slot and `AwQueue` only acts on a BUSY slot,
  so nothing tells the engine. The retained SRB, and with it the upper IRP,
  is never completed. The tag stays quarantined (`Quarantined` 0x02000000,
  instance Gone, Dead, Kept all 1; no request in the engine, `Active` 0).
- Windows waits on that IRP from Fastfat and from the Plug and Play worker,
  so Plug and Play never queries the root hub again and the new device is
  never shown.

xHCI98 3.6.0.0: not applicable to the missing completion. It has no UAS class
driver; its command-abort and reset path (`xhci_cmd.c`) and its Stopped Transfer
Event handling (`xhci_xfer.c` `XhciXferQueueStopped`) end outstanding requests
by draining the old pipes in software, which rdcuxhci.sys also does.

## Fix

The fix is in the function-drivers repository, branch wt/xphang-fd (record 0086, "late
handback of kept UAS transfers"): the adapter hands a kept transfer's request
back once its lower IRP has returned, and the engine completes the retained
request exactly once with zero bytes and the recorded failure (or NO_DEVICE on
device loss or teardown), then releases the tag and references when safe. A
lower IRP that never returns still keeps the buffer and the command retained.
The host suites (engine on MSVC 6.0 and Open Watcom 2, front end and adapter
including WDK 7.1 amd64 and the 318 altered copies) pass with new cases that fail
without the change; a second review round is recorded in the function-drivers
tree (see its record 0086 and `docs/testing/uas-front-end.md`).

XP g266can with the fixed rdcuas.sys (RC4 package with only rdcuas.sys
replaced, rdcuas.sys `706bef5d0b45e7530bd4c2e8ba3603e21ae6343474891f0ee0ef3d54ffc322d6`):
three starts (fix-a, fix-b on box 2, fix-c on this machine), each
`PASS g266can (x26-fastreset): FastReset record, 1 port reset(s)`; none
stopped. The unfixed RC4 package hung in 4 of 4 starts.

## Not covered

- Windows 7 x64: its g266can start still stops at the Start-search window
  (record 0219).
- The hang is built by an emulator that never answers one Stop Endpoint. A real
  controller that does that is faulty; the defect is that Windows is then left
  waiting for good, not that the controller misbehaved.
