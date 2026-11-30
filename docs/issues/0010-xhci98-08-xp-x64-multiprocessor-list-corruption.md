# 0010 - Carried from xHCI98: Windows XP x64 on four processors stopping inside usbport

**State:** closed in xHCI98 before its first published release; does not apply here as recorded. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/08-xp64-smp-usbport-list-head-low-dword.md` (xHCI98's issue 8).

## What xHCI98 recorded

On Windows XP x64 in the emulator with four processors, usbport rarely stopped the system (bug check `D1`) on a list whose head had half of a pointer overwritten; on 32-bit XP the same cause showed as a hang. xHCI98's miniport had moved a transfer to usbport's done list without the transfer's endpoint lock, which usbport leaves to its caller. xHCI98 then delivered completions only from usbport's calls for the transfer's own endpoint.

## Whether it applies here

Not as recorded: it lay between a miniport and usbport, which the driver in `src/wdm` replaces. The lesson stands: a guest with several processors finds what a single processor cannot, so the test plan's readings on more than one processor (`docs/testing/test-plan.md`) keep their place.
