# 0110 - USB Tree: three lines of an xHCI start-failure record say something else than the driver saw

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: closed in the source. Found by reading the code; no report names it. The values in the record are right. Only the text that `src/tree/rdcu_tr_lgx.c` prints for them is unclear.

## The lines

1. **"Waited".** The value is the sum of the waits the driver asked for in the step that failed. The time that passed can be longer, and the steps before it are not in the sum.
2. **"PSI truncated".** Since rdc-usb-core 0.1.7.0 the core also gives this outcome when only the slot type word of the capability could not be read. The speed entries (PSI) can then be complete, or there can be none.
3. **USBLEGCTLSTS of all ones.** Since rdc-usb-core 0.1.7.0 the record can hold the read that ended the firmware hand-off, FFFFFFFFh. The Tree prints its bits as SMI enables and SMI status, though the register did not answer. USBSTS of all ones is printed the same way.

## What would close it

New words for the three lines, which are the maintainers' wording, and a case for each in `tests/host/test_trlgx.c`.

## Changed

The three lines have new words, each with a case in `tests/host/test_trlgx.c`: "Waits asked for in this step", "kept, speed list or slot type not fully read", and "the controller did not answer" for USBLEGCTLSTS and USBSTS of all ones. USBLEGSUP and USBCMD of all ones, not named above, say the same.
