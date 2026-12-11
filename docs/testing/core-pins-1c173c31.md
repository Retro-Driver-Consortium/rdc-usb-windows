# Windows xHCI and EHCI core pins at 1c173c31

(Draft wording for the maintainers.)

For Windows release 0.1.7.0, `src/wdm/core.commit` and `src/wdm/ehci/core.commit` both name rdc-usb-core `e2e4f52fcf99290d12f3ad2d38a35b806e154bd8` (the squash of rdc-usb-core 0.1.5.0, whose tree is that of `1c173c31e7c5fee3aa92710a62c7cb8628fa65b7`, the commit the readings below were made at; host contract 0.40). The change in the Windows drivers is the call sites of the core's optional port routing hook (0.39) in the xHCI image's start, stop, resume and shutdown; Windows leaves the hook unbound, and the driver does not use the optional Bus Master Enable grant (0.40) (`docs/using/release-notes.md`, "Changes in 0.1.7.0").

## Guest smoke readings

These are single emulator readings of the xHCI driver built at the pin, one install and use smoke each: install, a keyboard and a stick on the controller, a cancel, an enable, a rescan, restarts of the guest, a stick moved to another port and a cold start. Each reading is named by its queue job, `uw0170smoke-1c173c31-xhci-<system>-r<run>`. A run that ended in `exit 0` read every check of its smoke; a run that read no check is listed as not read.

| System | Run | Result |
|---|---|---|
| Windows 98 SE | r4 | Passed: every check read, exit 0. |
| Windows 98 SE | r2 | Every check read; exit 1 because the two keyboard checks after the enable and after the rescan read as failed with the rig reporting that it withheld the input and sent no key. The rig marks them incomplete, not a keyboard failure. |
| Windows 98 SE | r1 | Failed in its second boot stage: every stick check (no drive carrying the test file), `audio-uac1-file` (no `RDCUUAC1.SYS`), and the three keyboard checks incomplete (rig withheld input); then timed out at 6600 s in its third boot stage with the rig stepping through wizards and modals it did not recognise. The cause is not established. |
| Windows 2000 | r3, r5 | Passed: every check read, exit 0 each. |
| Windows 2000 | r4 | Not read: stopped at setup, the guest did not report OK on the serial line. |
| Windows 2000 | r6 (`2df0e41a4`) | Passed, exit 0. |
| Windows XP x64 | r1 | Passed: every check read, exit 0. |
| Windows XP | r3, r4, r5 | Failed the same three checks in each run, exit 2: `stick-rescan-write` and `stick-rescan-read` (no drive carrying the test file within 420 s after the rescan) and `bind-boot3` (the controller was not on `rdcuxhci`). The keyboard check after the rescan also did not complete, with the rig withholding its input. The other checks passed, including the cold start and the stick moved to another port. The cause is not established; it is not read here whether it belongs to the driver, the pin or the rig. |
| Windows XP | r6 (`2df0e41a4`) | Passed: every check read, exit 0; the r3 to r5 failures did not recur. |

The Windows 98 SE run r6 at candidate commit `2df0e41a4` had not ended when this record was written and is not read here.

## What is not read

- No Windows ME, Vista, 7, 8, 8.1 or 10 reading was made at this pin.
- No hardware reading was made at this pin.
- No `rdcuehci.sys` reading was made at this pin.
