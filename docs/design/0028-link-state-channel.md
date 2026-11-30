# 0028 - The link-state channel, carried from xHCI98 as an option

**Status: Agreed under the maintainers' decision in roadmap question 2029 for carrying the link-state channel.** The maintainers asked to add the existing channel (roadmap task 9.16, question 5). Questions 780 to 784 record the delegated implementation choices. The merge at `af8373fd` records independent agreement on that design.

**Roadmap:** task 9.16 (new), beside 9.11 and 9.13; questions 4, 5, 330 to 332 and 763; design records 0017 (section 3.8, change 8) and 0026 (section 5).

## 1. What was asked

Question 5 asked whether the connection manager should tell an NVMe driver the state of a tunnel's link, as xHCI98's tells Stor98. The maintainers first answered "No channel, document limits (Recommended)", then, superseding it: "Add the channel now so NVME driver can use it of it can. Can just use the code existing in xhci98." Question 763, whether NVMENT's author is told, was answered "Not now". Question 4's "Not carried" stands for Stor98 and `S98VSD.VXD`; for the channel and its interface header question 5 supersedes it (`docs/roadmap.md`, question 5).

## 2. Answer

The channel arrives as xHCI98 3.6.0.0 has it, behind one switch, `RdcUsbCmLinkState`, `0` by default. With `0` no table exists and every call of the channel does what design record 0017's removal of it did, so the image behaves as before this record; with `1` it behaves as xHCI98's connection manager with the channel, from the first start that read the `1` until Windows restarts. The interface's names, layouts and rules are unchanged, so a receiver built for xHCI98's, Stor98 among them, finds this one. No driver this project ships or points to reads it: NVMENT reads no table (`docs/testing/nvment-connection-manager.md`, "No notification"). What a receiver's author needs is `docs/using/link-state-channel.md`.

## 3. What arrives

From xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, by `scripts/arrival-wdm` (rows of `src/wdm/cm/ARRIVAL.tsv` and `tests/host/ARRIVAL.tsv`):

| Source | Lines | SHA-256 of the source | Arrives as |
|---|---|---|---|
| `src/cm/cm_nvlink.c` | 886 | `792449ca2149b5372d7aa518909339a17d44f80052dfc2d09f11532edfdb1f6c` | `src/wdm/cm/rdcu_cm_nvlink.c`, the pure half |
| `src/cm/cm_nvlink.h` | 912 | `46e56cf58f0ea5c90bdab8794054d47308596329bb10cbe12020ab62ddfa05ea` | `src/wdm/cm/rdcu_cm_nvlink.h` |
| `src/cm/cm_nvlinkos.c` | 2,198 | `3edd31d72e2857340168502f9d15134b99dcf0bf0fbe6e5944199042d3624654` | `src/wdm/cm/rdcu_cm_nvlinkos.c`, the driver half, with the gate's regions (section 4) |
| `src/cm/stor98cm.h` | 635 | `b51ccb60afcf02e7f8ac35f9e594e5ffc3cab4eeaa306a8fe91a52796c7ba31e` | `src/wdm/cm/rdcu_linkstate.h`, the interface: its definitions unchanged, its file name, include guard and comments this project's; BSD-3-Clause on its own, its notices kept |
| `test/test_cm_nvlink.c` | 1,601 | `1a9d2f8f65be2fe098d13476748c0587909858d14e891bfabbd015dbdac7cc3b` | `tests/host/test_cm_nvlink.c` (section 9) |

Line counts and hashes are of the files as `git show 044021d:<path>` prints them, with LF endings.

In the ten files design record 0017 changed for the channel's removal (`cm.h`, `cm_cfgwk.c`, `cm_eject.c`, `cm_ejectos.c`, `cm_entry.c`, `cm_nhi.c`, `cm_oscnt.c`, `cm_reenum.c`, `cm_rirqos.c`, `cm_thr.c`), its 112 regions of `scripts/arrival-wdm/permitted-differences.json` (change 8) are gone, so those files compare with xHCI98's as they stand there. `CmNvOscObject`, which the removal had moved into `cm_oscnt.c` (question 330), is back in `rdcu_cm_nvlinkos.c`. The build's `sources` lists the two C files. The arrival check scopes a record move by the source path (`arrival.py`, an entry's `scope`), because the channel's shadow has a field `Waiting` of the same name as a moved record's.

## 4. The gate in the channel

What xHCI98 does in `DriverEntry` for the channel, `cmNvTurnOn` here does at the first start of an NHI that read `RdcUsbCmLinkState` `1` (`CmNvlinkStart`): the systems the down statement is qualified on, the system for the q35 admission, the table allocated and made whole before it is published under the lock, and on NT the callback object `\Callback\Stor98LinkState` with its registration, whose load gives up the driver's unload routine. A state `cmNvGate` (0, 1 while that start turns it on, 2 after) makes it once per boot; it never goes back. Two changes follow from doing it at a start, where other NHIs' threads already run: a start that finds the state at 1 waits on an event (`cmNvReady`) until it is 2, so that no NHI exposes a function before the table exists; and a failed callback registration does not give the unload routine back, as xHCI98's does in `DriverEntry`, since another part may have taken it away for a residency of its own in between (`rdcu_cm_rirqos.c`). `CmNvlinkInit`, still called from `DriverEntry`, keeps only the lock, the cmNvReady event and the NT test.

So the image publishes nothing until a controller's start reads the `1`, and once one has, every controller of the boot shares the one table, as in xHCI98. A later start that reads `0` does not take it away: a receiver may hold the pointer (`rdcu_linkstate.h`, "Owner and lifetime").

## 5. With the gate at 1: what a receiver gets

As xHCI98 has it, read in source here and not changed:

- **Systems.** Interface 2 (the table by the callback object) on 2000 to 10, 32- and 64-bit; interface 3 (the table by a registry locator `HKLM\System\CurrentControlSet\Services\stor98`, value `LinkState`, and a proof in `HKEY_DYN_DATA\Stor98LinkState` answered from the image) on 98 SE and ME.
- **Up.** An entry `IN_USE | UP` with a new `LinkGeneration` for each NVMe function (class `0108h`) found behind a tunnel the domain owns alone, before Windows can enumerate it; the same tunnel published again keeps its generation.
- **Down and closed.** `IN_USE | DOWN_QUIESCED`, and a wait of at most 5 s (NT) or 3 s (9x) for the receiver's `AckGeneration` before the removal starts, only where a receiver has asked for the table, and only when the verdict says `CM_NVLINK_SEND`, by one of two admissions: one member (under a firmware connection manager, `CmNvlinkIcmVerdict`) or a known member (under the driver's own USB4 connection manager, `CmNvlinkU4Verdict`) behind an emulator's SHPC tunnel bridge (QEMU's `1B36h`), on a system qualified by gate G3, 2000, XP x64, 98 SE and ME (`cmNvOsQualified`); or, under the driver's own USB4 connection manager alone, a q35 PCI Express port of the emulator in a root port's case D1 of xHCI98's record 34, section 3.11 (`CmNvlinkU4VerdictQ35`, `cmNvQ35Table`), on 98 SE, ME, 2000, XP and XP x64. Elsewhere the verdict is `CM_NVLINK_HARDWARE`, `CM_NVLINK_SEVERAL` or `CM_NVLINK_UNQUALIFIED`, nothing is stated, and an entry whose function reads absent has its `UP` cleared, `IN_USE` alone.
- **98 SE and ME's orderly removal.** The `REMOVE_PENDING` transaction (R9) in the CONFIGMG worker's removal step, for a function whose entry reads `UP`.

So on Thunderbolt and USB4 hardware the channel gives a receiver the binding and the generation, and no down statement. Whether to widen that is question 782.

## 6. The setting

`RdcUsbCmLinkState`, a `DWORD`, read in `CmReadValues` (`rdcu_cm_reg.c`) with the values outside the rule table, machine-wide key first, then the driver key, as the others (the machine-wide key the image reads is `Services\USB`, `CM_MACHINE_KEY`, not the `Services\RdcUsb` that `docs/using/settings.md` names for the connection manager: `docs/testing/link-state-channel.md`, "Where the value was set", left to the maintainers); `1` alone is on, absent and every other value `0`. It is kept with the NHI (`CM_NHI.LinkState`) for `CmNvlinkStart`. `rdcucm.inf` and `rdcucm-amd64.inf` write `0` with the other `RdcUsbCm...` values. `docs/using/settings.md` documents it. The installer and the USB Tree neither write nor show it (question 784). The name follows `AGENTS.md`: `RdcUsbCm` and a name of the channel's, there being no xHCI98 setting for it.

## 7. With the gate at 0: what the removal did

No table: every function of `rdcu_cm_nvlinkos.c` that reads or writes it returns first. Where xHCI98's own answer with no table differs from the image's with the channel removed, a region makes it answer what the removal's replacement did (each region's reason in `permitted-differences.json`):

| Call | With no table, as the removal had it |
|---|---|
| `CmNvlinkStep` | `CmEjectService(nhi, TRUE)`, the 9x eject's work at the same servicing points |
| `CmNvlinkPending` | `CmEjectPending()` |
| `CmNvlinkIdleMs` | The idle period held to 50 ms while a 9x eject wait is pending, else as read (the removal's `CmThrIdleMs`) |
| `CmNvlinkHeld` | The 9x transactions and sweeps hold the member, stepped first |
| `CmNvlinkU4Up` | `CmEjectLinkUp`, and nothing else (the removal's `cmU4UpHook`) |
| `CmNvlinkStart` | Nothing, and no log note |

The rest return what the removal wrote in their place: `CmNvlinkPortDown` and `CmNvlinkIcmDown` `CM_NVLINK_NO_CHANNEL`, so `CmNvlinkU4Down` withholds the statement; `CmNvlinkReleaseBus` 0, so the bus is released; `CmNvlinkLost`, `CmNvlinkRetireMember`, `CmNvlinkExpose` and the service and stop calls nothing; `CmNvlinkUpCount` 0; the 9x removal transaction's calls no candidate. `CmNvlinkShpcBridge` and `CmNvlinkEmulatorMember`, which read the bridge and no table, answer as the removal's `CmShpcEmulatorBridge` and `cmEjEmulatorMember` did, read by comparing the code. This is a reading of the code, held by the arrival check to xHCI98's text plus the regions. Section 9's G1 reads only that no table is published at `0`; no reading of `dev`'s image was made beside it.

One difference from xHCI98 at `0` is deliberate: xHCI98 always allocates the table, so with no Stor98 its publication path still runs (question 332's waits for a silent bus, the late rescans on 98 SE and ME); here at `0` it does not, as with the removal. At `1` it runs as in xHCI98.

## 8. Names

The interface keeps xHCI98's names: the callback object, the locator key and value, the proof key, `STOR98LS_*`, the signature `'S98L'` and version 4 (question 780). They are the interface's, not a setting's or a file's, so `AGENTS.md`'s rules on names do not rename them; the image then carries `Stor98` in strings, which the names check, holding only the names of xHCI98's own parts, does not refuse. On 98 SE and ME with the gate at `1` the image writes the locator under `Services\stor98` whether or not Stor98 is installed, as xHCI98 does (read in source, `cmNvWriteRecord`; not run). The files take this project's names (`rdcu_` and `rdcu_linkstate.h`), and the driver's own identifiers stay xHCI98's (`CmNvlink...`).

## 9. How it is tested

- **Host.** `test_cm_nvlink`, xHCI98's suite of the pure half, arrives unchanged in code and runs in `tests/run-host-tests.ps1` with MSVC 6.0 (`/W3 /WX /Za`), the half and tier A's `tbt_topo.h` staged as `include\cm`: the table written by the entry protocol and read back by a modelled receiver, the statement conditions of both profiles, interface 3's locator and proof, the removal request, the publication order and the two waits. It does not test the gate, which is in the driver half. `test_cm_eject`'s link-state cases come with that suite when it arrives (design record 0017, section 11.2).
- **Arrival.** `arrival.py check`: the five files and the ten changed back against xHCI98, the gate's regions with their reasons; `--self-test`.
- **Build.** `rdcucm.sys`, x86 and amd64, release and qemu, with its import lists and the names check.
- **Guests** (emulator readings, usb4-emu; `docs/testing/link-state-channel.md`), with a test receiver of `tests/guests/linkstate` that opens the callback object, reads the table and acknowledges as the header says:
  - **G1** gate `0` on XP SP3: the receiver found no table through a plug, a pull and a plug again. Read, single. That no object is made at `0` is read from the code (section 7), not from this reading.
  - **G2** gate `1` on XP SP3: the object and the table; an entry `UP` for the drive's bus and slot after a plug, its generation advanced at a second plug; the pull's outcome as section 5 predicts (no `DOWN_QUIESCED` under a firmware connection manager on 32-bit XP). Read, single, as predicted.
  - **G3** gate `1` on 2000, on a model whose tunnel bridge the verdict admits: whether a down statement is made and acknowledged. Not read.
  - 98 SE and ME (interface 3) wait for `RDCUPFW.VXD` and the connection manager there (the NVMENT record's P3).

## 10. Order of work

1. The files arrive, the removal's regions go, the gate's regions come (sections 3, 4, 7); the arrival check passes.
2. The setting, its INF rows and its documentation (section 6); the settings check passes.
3. The host suite; the build with the import lists and the names check.
4. `docs/using/link-state-channel.md`, the guide for receivers.
5. The test receiver and G1 to G3.

## 11. What is not decided

Each decided under the maintainers' standing instruction by its recommended option, not by the maintainers' own choice (`docs/roadmap.md`, questions 780 to 784).

**780.** The interface's names. (a) xHCI98's, unchanged. (b) This project's (`\Callback\RdcuLinkState` and the rest), a new interface. Recommended: (a): the maintainers asked for xHCI98's code as it is, and only (a) serves a receiver that exists.

**781.** The gate. (a) `RdcUsbCmLinkState`, `0` by default, read at each start, the first `1` on for the boot. (b) On by default. (c) No gate, as xHCI98. Recommended: (a): no driver here reads it, and at `0` the image is the one read so far.

**782.** Where the down statement is made. (a) As xHCI98 qualified it (section 5). (b) Widened to hardware or to other systems now. Recommended: (a): widening needs readings of its own, xHCI98's gate G3 having been read only there.

**783.** Record 0026, section 5's third evidence, a bound entry admitting the wake power-up. (a) Not now; left to record 0026's plan. (b) Now. Recommended: (a): the contract says nothing of power at a wake (record 0026, section 5).

**784.** The installer and the USB Tree. (a) Neither writes nor shows `RdcUsbCmLinkState`; it is set by hand. (b) A choice in the installer. Recommended: (a): a user-visible choice is the maintainers' wording, and no driver to choose it for is offered.

## 12. Left to other records

The wake power-up's and the no-interrupt start's owner tests (record 0026); NVMENT's author (question 763); a channel for Windows 95 or NT 3.1 to 4.0, where this connection manager does not run (Phase 18).
