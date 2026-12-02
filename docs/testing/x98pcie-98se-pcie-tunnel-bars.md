# Windows 98 SE USB4: why nothing behind the tunnel got a BAR

Testing record 0221. This record gives the cause of the X18 placement
failures that [record 0220](x98usb4-98se-nhi-install.md) read on Windows 98 SE
(the tunnel's bridge windows closed and no endpoint BAR assigned), the
comparison with xHCI98 3.6.0.0, the rig fix, and the X18 readings after it. It
replaces the "product behaviour on Windows 98 SE" classing in record 0220's
Readings section for the placement rows.

## Result in one paragraph

The connection manager was not at fault. Two things the guest rig did not do
were the cause. (1) Windows 98 SE opens an Add New Hardware wizard for each new
"PCI standard PCI-to-PCI bridge" a plug brings; nothing answered them, so
PCI.VXD left the chain unconfigured and closed the upstream port's window and
command register. (2) The enclosure's endpoints (the NVMe 1B36:0010 and the test
function 1B36:0005) have no Windows 98 SE driver, so even with the bridges
installed they stay at problem 28 with no resources, and PCI.VXD gives a
function its BAR only when its devnode is configured. With the wizards answered
and a driverless test INF for the two endpoint ids, X18.1 and X18.4 read PASS.
The change is in `tests/guests/cmrig` only; `src/` is unchanged.

## Reading 1: the head's connection manager, no rig change

`rdcucm.sys` built from the 0.1.2.0 head (core pin `b67d9ff9`), QEMU flavour,
x86, on the 98 SE q35 base: X18.1 alignment FAIL with the same checks as
record 0220 (initial-numbering PASS; logged-bridge-windows, upstream-window,
ep-bar, ep2-bar, ep3-bar FAIL). The final emulator state has the upstream port
at Command 0 and window `0xFFF0` (closed), the three downstream ports at Command
6 with their windows as logged, and the endpoints' BARs 0 (the NVMe's 4, the
type bits alone). The plug-time devnode export lists no enclosure bridge at all.

## The writer of the closing writes

A QEMU build of the pinned emulator source with one added line (not tracked,
not a product file: each guest PCI configuration write below bus 2 logged with
the guest's registers and stack) read the same leg without answering the plug
wizards. The writes that close 03:00.0 are Command 0, both BARs 0, the prefetch
and I/O upper words 0, I/O base/limit closed, memory and prefetch base 0xFFFF
over limit 0, bridge control 0. Their writer is PCI.VXD's own configuration
routine (the `out` instruction at its object 4 offset 0x911; the frame chain
runs through PCI.VXD's routine at offset 0x24C2 and its message dispatch at
0x2DF9 and 0x26E8, message value 9, for the upstream port's devnode). Its stack holds the
message value 9 and the devnode pointer of the upstream port beside the
return addresses; the frame chain ends inside PCI.VXD (a RAM dump of the same
leg shows the one non-PCI.VXD value that looked like a caller, `C1401F64`, is
data, not code), and no frame is in the range of `rdcucm.sys` (its image sits
at `FF0xxxxx`). Which CONFIGMG operation sent message 9 is not read. The connection
manager's own writes to the same function (bus numbers, windows, Command 6,
interrupt line) have a different chain: `rdcucm.sys` through PCI.VXD's
`_PCI_Write_Config` entry, ending in the ring 0 thread start. In the guest the
CM's writes all come before the closing sequence and the window it wrote
(`FB70FB00`) was read back.

## Comparison with xHCI98 3.6.0.0 (read only)

- Code. xHCI98's `src/cm/tbt_brnum.c` and this repository's
  `src/usb4/tbt_brnum.c` differ only in comments. `src/cm/cm_cfgwk.c` and
  `src/wdm/cm/rdcu_cm_cfgwk.c` differ only in include names and comments after
  the names are mapped. The 9x worker that numbers, windows and wires the chain
  is the same code.
- Behaviour it recorded for the same case. Its run record 41 ("The final
  build in the emulator", first plug with devnodes new): "a wizard and a
  restart request for each new bridge location, declined; then Stor98: the NVMe
  started with BAR FE900000". Its design record 28 section 14.1 records the
  same wizard and restart for a first-plugged chain, and says a function
  below a bridge Windows has not installed yet appears only after it. Its
  run record 41 ("pci.sys: numbered, nested, started, no restart") reads the
  NVMes with no driver at Code 1 once the wizard is cancelled, BAR unassigned.
  So on 98 SE the BAR of a function behind the tunnel was always read after the
  bridges' wizards were finished and a driver was bound to the function.
- Re-enumeration. xHCI98 calls Reenumerate_DevNode on the tunnel port after
  setting windows as this driver does; it does not avoid PCI.VXD's later work
  by reserving resources, and none is needed once the bridges are installed.

No xHCI98 control leg was run: the code is the same and its records already
read this flow.

## Fix (rig only)

In `tests/guests/cmrig`:

- `run_cm.py` `x18_drive_wizards`: after the plug the X18 legs answer the
  wizards as the install phase does (Enter to the wizard, No to a restart)
  until nothing has been answered for 75 s (at least 90 s, at most 1200 s), and
  keep a screenshot before and after (`c-plugged`, `c-after-plug`). The note
  `plug wizards: N screens answered` records the count. Setting
  `RDCU_X18_NOWIZ` to `1` skips it, for the no-wizard reading above.
- `run_cm.py` `X18EP_INF`: a test INF for `PCI\VEN_1B36&DEV_0005` and
  `PCI\VEN_1B36&DEV_0010` that loads nothing (an AddReg only), written to the
  medium for the X18 legs.
- `guest/CMLEG9.BAT` `:copy`: copies it into the system INF folder next to
  `RDCUCM.INF`, and fails the step when an X18 leg's copy is missing.

The 98 SE wizard then installs "X18 test endpoint" and the endpoints start.

## Readings

Emulator readings on 98 SE (`98se-q35-base.qcow2`, private overlay per job),
TCG, the pinned usb4-emu build, `rdcucm.sys` of the 0.1.2.0 head. One reading
per case.

| Case | Verdict | Check output |
|---|---|---|
| X18.1 alignment | PASS | initial-numbering, logged-bridge-windows, upstream-window, ep-bar, ep2-bar, ep3-bar PASS |
| X18.1 alignment, rerun on the committed files | PASS | the same six checks PASS |
| X18.4 budget | PASS | rounded-need (12 MiB), bridge-bar, initial-numbering, logged-bridge-windows, upstream-window, ep-bar, ep2-bar PASS |
| X18.4 budget-dsp | PASS | the same checks PASS |
| X18.5a overlap | NOT READ | no retained-topology transaction on the tunnel port |
| X18.5b hide | NOT READ | the same |
| X18.6a active | NOT READ | the same |
| X18.6b norestore | PASS | expected ACCESS with UndoFailed and DSP MEM clear |
| X18.7 idswap | FAIL | cmd-writes-after-idswap 1, window outcome 1 at the re-plug (not 5) |

X18.7 FAIL is read with the wizards answered, where PCI.VXD also starts and
restarts the bridges at the re-plug. The record keeps the verdict as the judge
gave it. The state shows the identity swap taken (`id-swapped` true) and one
Command write after it, and the connection manager's log shows window outcome 1
and no outcome 5, so the connection manager did not meet the swapped identity
in its window check. The most likely reading is that the model's `nth=1`
trigger on the downstream port's Command register was consumed by a PCI.VXD
write, not the connection manager's; that is not proved (no guest trace of that
leg), and X18.7 is not treated as a product defect or as passed.


Readings made on the way, all X18.1 alignment: head's CM with no rig change
FAIL (above); wizards answered, no endpoint INF: logged-bridge-windows and
upstream-window PASS, ep-bar, ep2-bar, ep3-bar FAIL (the endpoints at problem
28, resources empty); wizards answered with the endpoint INF: all PASS (read on
the logging build of the emulator, then on the pinned one).

## Not changed

X18.5a overlap and X18.5b hide read NOT READ (no retained-topology transaction
the judge accepts on the tunnel port) and X18.6a, X18.7 are as record 0220 gives
them; those are rig and model matters of the re-open legs, not of the first
plug.

## Identities of the inputs

| Item | SHA-256 |
|---|---|
| `98se-q35-base.qcow2` | `ab1d4d65d562ae6d326f3af209861b22c3ad9184021113f5366e23f29abe5c8a` |
| `win98se-4.10.2222.iso` | `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584` |
| `qemu-system-x86_64.exe` (usb4-emu-patch `6535690`) | `9463e28f32ff198abc7a9dc27a87d697303784795e46439a03a86e13f18633f1` |
| `rdcucm.sys` (QEMU flavour, 0.1.2.0 head, DriverVer 0.1.2.0) | `38f433de01245076a632d60fcf8fa3ff2c08b3f6fc307d758e5c1aaa5200fa40` |
| `rdcuhlpr.sys` (same build) | `8999fa593576fbaba1af7f7c6496d927fdc1d1c141c9a72e8b966dd87fe67486` |
| `rdcucm.inf` (same build, before the rig's edit) | `6c0ed553324b6030997766a2b0b95e254fc0fc0a49a10a3bafb2480a57fb0f97` |
| `launch-q35.ps1` (the cxG2 launcher with staged paths) | `5769ff5a02b57b6d1a592100ee4e8579eea802299513429e8d006d7b629c3624` |
| `cm_eval.py` | `2ad37dafac3ee6168a7370d9e2011d4a130bf6526b0fb75666c0560919191535` |
| `run_cm.py` as committed | `9c7c781522e6425466d26c4d3549bd4ac47a47f71c51448b9d6c9ac58e83f28b` |
| `CMLEG9.BAT` as committed | `0ec4df14dde9b1974e45206579b12548e12ff59e61902359134cfe46b6daa02a` |

The legs of the table, apart from `final-alignment` below, ran from files that
differed from the committed ones only in three small changes (the count in the
wizard note, a liveness check after the wait, a failure test after the batch
copy); the leg `final-alignment` ran the committed files.

Limits: emulator readings, one per case; the endpoint INF is a test aid, and
what PCI.VXD does for a real NVMe or other function without a 98 SE driver is
that same problem 28 (read here on the emulator's two models only).
