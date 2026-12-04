# 0026 - The connection manager's parts that act for Stor98 by name: the class instead?

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it; design only. No line of `src/wdm/cm` is changed, nothing was run for it. Questions 764 and 765 decided under the maintainers' standing instruction by their recommended options, not by the maintainers' own choice; an independent review agreeing.

**Roadmap:** tasks 9.8, 9.10 and 9.13; questions 5 and 760. The facts and readings are in `docs/testing/nvment-connection-manager.md`; source read at `dev` `c06d146`.

Record [0219](0219-cm-nvmew9x-noirq.md) extends the 98 SE and ME start
with no interrupt to `*IOS` and `NVMEW9X.MPD`, assumed polling-capable
with no version test. The proposals and decisions below describe the earlier work.

## 1. What was asked

Two parts of `rdcucm.sys` acted only for a drive Stor98 ran, which they knew by its name. With NVMENT both did nothing. Could they act by the controller's class (`010802h`, NVMe) instead?

| Part | Systems | How it knows Stor98 |
|---|---|---|
| Wake power-up (`RdcUsbCmWakePowerUp`) | 2000 to 10 | The controller's `InfSection` (`CmPortsWpuInfSection`: `Stor98_Inst`, undecorated or with `.NTx86` or `.NTamd64`), and the driver at the top of its stack (`cmWpuTopOwner`: `\Driver\stor98`). Both must say so; one that says otherwise refuses; unread is unknown and fails closed (`CmPortsWpuOwner`). Before that the unit's service (`cmWpuMatch`) |
| Start with no interrupt (`RdcUsbCmNoIrqStart`) | 98 SE, ME | `DevLoader` `*IOS` and `PortDriver` `stor98.mpd` (`CmNiBindFlagsKind`), and the installer's record of Stor98 at 0.4.0.0 or later (`cmWkNiStor98`, `CmNiStor98Version`) |

## 2. Answer

**No, for both: the class can be a further condition and cannot be the test.** A table of known drivers, two entries long, is the smallest change that would serve NVMENT; the link-state channel's own way, a driver that has bound its entry, could serve drivers that take the channel, for the wake power-up only (section 5). It waits for plan steps P1 and P3, as question 760 has it.

## 3. The wake power-up

After a wake whose D0 for the disk unit failed, the part asks the power manager for D0 on a stack whose power-policy owner is another driver, once per wake, once the tunnel is back. Its limits (xHCI98's record 21, section 6.3.1): only a drive the bundled Stor98 runs, only after that failure, once per wake, never under Windows' own NVMe driver.

Why the class cannot replace the name:

1. `010802h` is a property of the controller; the fault is of the port driver above it. It was read with a disk unit under SCSIport left in D3. The class admits `stornvme` (8.1 and later, and 7 with the update) and any vendor's Storport driver too, where the need was not read and the limits above exclude Windows' own.
2. "Runs under SCSIport" would be the true condition, and no documented reading of it was found: a miniport's imports are not a device property, and the driver object's name is the miniport's.
3. A request wrongly made is not harmless: it asks for power on behalf of a driver that owns the policy, and Driver Verifier's answer to it is a limit the arrived record already carries.

What the class can add is a third condition: the unit's parent function read as `010802h`. Whether Stor98's INF matches other classes that a tunnel can carry is to be read first, so that Stor98 loses nothing.

The form, if P1 shows the parked unit with NVMENT:

| Entry | `InfSection` | Driver at the top | Unit's service |
|---|---|---|---|
| Stor98 (as arrived) | `Stor98_Inst`, `.NTx86`, `.NTamd64` | `\Driver\stor98` | `stor98` |
| NVMENT | `NVMe_Inst`, `.NTx86`, `.NTamd64` | `\Driver\NVMENT`, case aside | `NVMENT` |

Both readings must be of one entry: an `InfSection` of one with a driver of the other is OTHER. `NVMe_Inst` is a name any author might pick, so the driver half decides and the section half is a second witness. The entry is not limited by version: NVMENT records none for a program to read but `DriverVer`. Everything else, the epochs, the consumption, the limits, stays as it arrived.

`RdcUsbCmWakeOrder` `1` (7 to 10, off by default) acts on the order of power-up whatever runs the drive, and needs no change.

## 4. The start with no interrupt

This section describes the rule before record 0219 and the evidence for
NVMENT 3.3. Record 0219 admits NVMEW9X with no version test.

Where a tunnelled function's interrupt line cannot be routed on 98 SE and ME, the part lets the devnode start with none. The rule that names Stor98 (xHCI98's record 28, sections 1.3 and 4, rules 3 and 4) exists because a driver that does not poll would be started and never complete a request.

The class is already the first test (`CM_NI_KIND_NVME` is chosen by `010802h`). What it cannot say is whether the bound miniport polls. Some positive evidence is needed:

| Evidence | Stor98 | NVMENT 3.3 |
|---|---|---|
| The bound file, `PortDriver` | `stor98.mpd` | `nvment9x.mpd`, with `DevLoader` `*IOS` (its INF, read) |
| A recorded version | The installer's record | None read: no installer record and no version value in the devnode |
| That it polls when it has no interrupt | 0.4.0.0 and later, read there | Read in source, not run: `nvmemain.c` 519 to 551 takes pin and line from the configuration header and gives SCSIport level and vector 0 where the pin is 0 or the line is 0 or FFh; 611 to 613 then set `PollMode`. 3.2.0.0's source has the same tests (456, 521) |

That is the condition Stor98 uses too, so a table entry `*IOS` and `nvment9x.mpd`, admitted with no version test, would be right for 3.2.0.0 and 3.3 **by source**; earlier releases were not judged, and the entry would admit them. The xHCI kind has no version test either.

Costs for that change's record to state:

- A polled request spins in `NvmePollSrb` for its timeout less one second, at most 60 s, with no all-ones test and the timer (so the `HOTPLUG` check) shut out: a drop with such a request in flight holds the machine that long. Question 763 has it for NVMENT's author.
- NVMENT's 9x INF sets `DontLoadIfConflict` to `Y`: whether that keeps a start with no interrupt from loading is **not read**, and is P3's first question.
- A test of the file's own version resource would need ring 0 to read the file, and is not proposed.

## 5. The link-state channel's way

xHCI98's channel with Stor98 (`stor98cm.h`, as xHCI98 3.6.0.0 carries it, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`; to be brought in as an option on branch `wt/nvlink`, which does not exist yet) names no driver at all. The connection manager publishes a table of entries by bus and slot, each with a link generation; the receiver finds it through a callback object (NT) or a registry locator with a current-boot proof (98 SE and ME), and makes itself known by writing `AckGeneration` for the generation it is bound to. The connection manager waits for that answer only where a receiver has asked for the table.

So the channel's identification is the driver's own: a positive act by the receiver, for one function, in this boot. Aligned with it, the wake power-up could admit a third kind of evidence: **a function whose entry a receiver has bound** (it asked for the table and acknowledged that slot's generation) is run by a driver that speaks the channel, whose author has taken the contract. That stands in for the name without the class's error, and widens to any driver that takes the channel. It does not serve NVMENT as it is, which reads no table; an entry by name (section 3) remains the way for it.

Not settled here, for when `wt/nvlink` exists: the contract in xHCI98's copy says nothing of power at a wake or of polling, so binding proves the channel and not those two behaviours, and the contract would have to say them; the start with no interrupt decides before any miniport has loaded, so binding cannot be evidence for it at all; and how 9x's proof is read at that point. Until then this record's recommendation stands without it.

## 6. If it is built

1. P1 and P3 read the two faults with NVMENT. A fault not seen leaves its part as it is.
2. `cm_ports.c`: the owner becomes an entry of the table in place of Stor98 alone; `CM_WPU_WHY_NOT_STOR98` keeps its value. `rdcu_cm_reenum.c`: the service and driver compares take the table. `rdcu_cm_noirq.c`: `CmNiBindFlagsKind` takes it; `rdcu_cm_cfgwk.c`: the version record is asked for Stor98's entry only.
3. Host tests: the ports and no-interrupt suites, every pair of section and driver across the entries, unread halves included, Stor98's present answers unchanged.
4. The arrival check's permitted differences name each changed region.
5. The settings page then names both drivers.

## 7. Questions

**764.** The wake power-up's owner test. (a) As it arrived, by Stor98's name; a table with NVMENT's entry after P1. (b) By the class `010802h` alone. (c) By the class, Windows' own drivers refused by name. Recommended: (a): (b) and (c) ask for power where no fault was read, and (c)'s list of refusals is never complete.

**765.** The start with no interrupt. (a) As it arrived; a table with NVMENT's entry, with no version test, after P3. (b) By the class alone. (c) (a) with the version read from the file. Recommended: (a): (b) starts drivers that never complete; (c) adds a file reader to ring 0 for releases that were not judged.
