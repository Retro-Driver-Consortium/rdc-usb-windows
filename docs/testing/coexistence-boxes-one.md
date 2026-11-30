# The coexistence rule's pure half, and the UHCI, OHCI and EHCI boxes acting as one

What was run for design record 0061's step 2 (section 10; roadmap questions 1433 and 1435), and what was observed. Host-only: nothing here was read in a guest. The give-back at an update (step 4) and the drivers' own check beside WINUSB (step 5) are other lanes.

## What was run

| What | Where | Result |
|---|---|---|
| `tests/host/test_stk.c` with `src/installer/rdcu_inst_stk.c` and `rdcu_inst_core.c`, gcc, `-std=c89 -pedantic -Wall -Wextra -Werror` | the build host, under WSL, x86 and amd64 | 684 checks, 0 failures each |
| `tests/host/test_ntinst.c` with `src/installer/rdcu_inst_nt.c`, gcc, `-std=c89 -pedantic -Wall -Wextra -Werror` | the same, x86 and amd64 | 292 checks, 0 failures each |

`rdcu_inst_core.c`'s settings tables carry warnings under gcc's strict build flags but not under the MSVC build (`missing-field-initializers` of the value rows, one static function unused by this link, and `test_stk`'s `test_first` passing an array it then fills); those were suppressed for this run.

## What the suites hold

- **The rule's boxes, unchanged**: a controller another driver serves keeps it unless the box is ticked, nothing served offered ticked, a disabled controller left, the box's first state from the detection (design record 0002, section 8). These cases were already held and stay held.
- **The three USB 1.1 and 2.0 boxes as one** (question 1435, `inst_stk_boxes_one` and `inst_stk_boxes_one_note`): with no switch, ticked only where all three first states are ticked, so a type a stack holds does not split one device's controllers; a tick of any of the three (`/uhci`, `/ohci`, `/ehci`) ticks all three; an untick of any unticks all three; a tick and an untick of the three together are refused, both named; the note under the list says the three act as one. The xHCI box takes no part.
- **`inst_nt_boxes`** (the NT 3.1 to 4.0 and Windows 95 install): the same three act as one over the rule, the switches and the carried types; `/nouhci` unticks all three and not xHCI; `/ohci` ticks the three over a type the rule leaves unticked; a type the rule holds unticks all three; a tick and an untick of the three together are refused with the two switches named; `/noxhci` and `/xhci` stay the xHCI box's own. A tick of a type not carried, and both switches of one box, are still refused as before.

## Altered copies

Six altered copies, each a one-line change of the new rule built with the unchanged suite (gcc, WSL), each failing it: a held type no longer unticks the three (1 failure); a tick of one no longer ticks the three (5 failures); a tick and an untick of the three together not refused (2 failures); in `inst_nt_boxes`, only UHCI's tick reaching the three (1 failure); a held type no longer unticks the three (1 failure); a tick and an untick of the three together not refused (1 failure). Six of six caught.

## Not read

No guest: the older systems' install behind these rules is read in the release round (design record 0057's steps 6 and, for Windows 95, 5). The Windows 95 stops of design record 0061, section 3 (WINUSB, rdc-usb-dos's driver) are step 3's and task 19.8's.
