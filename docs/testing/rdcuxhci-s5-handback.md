# Design record 0060, section 18: the xHCI hand-back at the shutdown of Windows 95, 98 and ME

What was run for design record 0060, section 18 (task 18.6's xHCI hand-back; questions 1750 to 1755), on branch `wt/xhcis5`: the build host only, no guest, no machine, no emulator. Every run once. rdc-usb-core at the pin, `4fc6603c`.

| Check | Result |
|---|---|
| `tests/host/test_s5hb.c` with `src/wdm/rdcu_s5hb.c`, gcc under WSL, `-m32 -std=c89 -pedantic -Wall -Wextra` | 381 checks, 0 failures |
| `tests/run-host-tests.ps1`, MSVC 6.0, before the last two fixes of the shutdown's thread (its join, and the pended D3's stack location copied; no suite reads either) | 104 suites, 167,786 checks, 0 failures; `test_s5hb` 381 checks; in that batch, with the other branches, 111 suite runs, 0 failures, `test_s5hb` 381 checks |
| `scripts/build-wdm.ps1`, x86 and amd64, release and qemu | the four `rdcuxhci.sys` built (x86 release 554,317 bytes, x86 qemu 651,581, amd64 release 608,256, amd64 qemu 1,183,744); no compiler warning in a line this branch changed |
| `scripts/check-imports.ps1` | 12 binaries within their lists; `rdcuxhci.sys` x86 76 imports, amd64 66: no new import |
| `scripts/arrival-wdm/arrival.py check`, in the batch that merged this branch, rdc-usb-core contract 0.24 | 160 files, 1,398 permitted regions in 77 files, 143 line rules; 0 differences |
| the arrival manifest check, in that batch | 15 manifests, 308 rows, each its file's |
| `scripts/check-suites.py` | 95 suite files, 96 rows; self-test 29 cases |
| `scripts/check-irql.py` | 32 files, 1,170 functions, 0 gaps |
| `scripts/check-platform.ps1` | 347 C files, 51 uses of `IoIsWdmVersionAvailable`, each listed: none added |
| `scripts/check-text.ps1`, `scripts/check-lists.ps1`, `scripts/gather-fragments.py check` | pass |

**The suite.** `test_s5hb` holds `RdcuS5HandBackWhy` to section 18.1: the answer 0 only with every fact held; each refusal alone; all 256 combinations of the eight facts, the first refusal in the rule's order answering; each system state from 0 to 8 and one past the range, S5 alone giving the controller back; the reasons distinct and within the note's low byte. And `RdcuS5HandBackLate` to section 18.5: in time below 10 s, late at and after it, late with no arrival recorded, across the clock's wrap at 9.999 s, 10 s and 10.256 s, a clock behind the arrival taken as a wrap, every half second from 0 to 20 s.

**Altered copies** (gcc under WSL; each copy of `rdcu_s5hb.c` built with the suite and run; not tracked): 13, each caught (failures in brackets): the gone refusal dropped (10); the VMM test inverted (281); the system state compared as a sleep (79); contained answered as kept (6); not started and not in D0 asked in the other order (16); the kept refusal dropped (4); the busy refusal dropped (2); busy answered as kept (2); not in D0 answering 0 (18); the deadline's `>=` as `>` (3); no arrival taken as in time (2); the subtraction reversed (23); the comparison without the wrap (1).

**The arrival's regions.** `arrival.py regions` stops on `src/wdm/rdcu_hcd.h` at `dev` already ("a change spans moved lines (source 631-686)"), so that header's six insertions are regions of this branch's fragment, each after its anchor line in xHCI98's `src/hcd.h`. For the five C files the command's output was taken less its regions that differ from their source lines in comments and white space alone, which the check does not read, each region the base already held kept in its place.

**Not shown by any of this.** The kernel paths of section 18: the shutdown's thread parked from the start, its hand-off of the IRP and its join; the stop on a suspended controller at the shutdown; the completion pool's bar against a grower making a worker and a completion waiting; the hand-back itself and its outcome; the D3 sent down after it; rdc-winwdm's fence against it on Windows 95. These guest readings are owed in release 1 under [roadmap task 18.6-R](../roadmap.md) on Windows 95 OSR2 under rdc-winwdm, Windows 98 SE and ME. Use the [QEMU xHCI model](qemu-models-intel-pch.md) with `x-legsup=bios` to read the ownership and SMI register changes, or use a machine with USB legacy firmware to observe the hand-back and subsequent firmware keyboard service.

For section 18.6's PCI power-state reading, stock QEMU and the current
enhanced model expose no PCI Power Management capability on either
`qemu-xhci` or standalone `usb-ehci`. There is no PMCSR to sample or D3
write to order against the hand-back. The rig records that row as
`NOT READ` on those models. The reading remains owed on a controller with
that capability for the applicable PCI power-state checks.

## Native DOS and Windows S5 matrix

| Leg | System | Controller | Status |
|---|---|---|---|
| Same-boot native DOS hand-back, where offered | Windows 95 OSR2 under rdc-winwdm | xHCI | Reading owed under task 18.6-R. |
| Same-boot native DOS hand-back | Windows 98 SE | xHCI | Reading owed under task 18.6-R. |
| ME xHCI S5 DOS exit (same-boot native DOS hand-back) | Windows ME | xHCI | NOT APPLICABLE. Retail Windows ME has no exit to real-mode DOS. |
| Windows S5 | Windows 95 OSR2 under rdc-winwdm | xHCI | Windows shutdown readings remain owed under task 18.6-R, including the host fence. |
| Windows S5 | Windows 98 SE | xHCI | Windows shutdown readings remain owed under task 18.6-R. |
| Windows S5 | Windows ME | xHCI | Windows shutdown readings remain owed under task 18.6-R. |

Retail ME's VMM lacks the return-to-real-mode path. In 98 SE, the
VMM32 loader clears paging and protected mode at file offsets 07CCh
and 07E0h before jumping to its DOS cleanup. ME's loader writes CR0 at
1790h to set those bits on entry to Windows, and the VMM's cache code
preserves protected mode. ME's WIN.COM also lacks the
ExitWindowsExec dispatcher. Where 98 SE dispatches the requested DOS
command on a return code of 44h, ME's WIN.COM returns to its caller
through ordinary DOS termination. Task 18.6-R still calls for
same-boot native DOS hand-back where offered on 95 OSR2 and 98 SE, and
separate Windows S5 readings on 95 OSR2, 98 SE and ME.
