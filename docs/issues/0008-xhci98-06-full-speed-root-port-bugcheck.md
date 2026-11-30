# 0008 - Carried from xHCI98: a Full-Speed device on a root port stopped Windows 98 and 2000

**State:** closed in xHCI98, moot from its version 2.0.0.0; does not apply here. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/06-full-speed-root-port-bugcheck.md` (xHCI98's issue 6).

## What xHCI98 recorded

Under usbport, a Full- or Low-Speed device on a root port made usbport look for a transaction translator the root hub does not have, and Windows 98 SE and 2000 stopped at the first such device. xHCI98's miniport reported every root port as High Speed, which had costs from XP on: a USB 1.1 hub on a root port stopping Vista and 7, a Full-Speed audio device on a root port playing nothing, and wrong bandwidth figures on the controller's Advanced tab.

## Whether it applies here

No. The fault is inside usbport, which the driver in `src/wdm` replaces; that driver enumerates each device at the speed its port reports and reports to no usbport.
