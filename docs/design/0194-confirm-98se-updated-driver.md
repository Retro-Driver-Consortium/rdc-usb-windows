# 0194. Confirm the Windows 98 SE updated-driver selection

Status: proposed under the maintainers' blanket decision.

The Windows 98 SE round-4 emulator cold leg passed the search-locations
page in record 0192. The next page showed the recommended RDC driver
selected. OCR read the recommendation as "updated driver", which also
appeared in the explanatory text. The shakedown adapter rejected the
ambiguous substring match before the live binding probe.

Require one OCR row per option, with its label at the start of the row.
Allow the leading "The" to be absent from the recommendation. Anchor
each search on the row's first word. Look for the classic radio ring's
top left 13 to 40 pixels to the left and 2 to 9 pixels above the word's
vertical midpoint, and read its center from the same frame. Require one
ring per row, in the same column, and exactly one selected. Keep the
shared ownership and fresh foreground checks. Send Enter when the
recommendation is selected. Otherwise use Alt+T to select it, then
observe the selection before Enter. Keep the live binding gate and
shipped control pins of record 0202.

xHCI98's docs/contributing/runs/run-50.md, lines 14269-14271, reports
accepting the updated driver after searching the hard disk's driver
database. The Windows 9x reading in tests/guests/rdcu-9x/README.md
records Alt+T when the recommendation is not selected.

The one archived frame, dialog-8krqk5pt/screen.png, SHA-256
400cfcceab862179d1ee1bdad7c0ebff1c649fb3b0395ee41633112451d5c6e1,
shows both radio states: selected recommendation, unselected alternative.
Run OCR again on that frame and compare it with the archived transcript.
Replay the frame through both adapters. Use both captured styles of radio
mark in host fixtures with each selection, missing and duplicate labels,
misaligned or ambiguous marks, foreign ownership and changed foreground.
Verify the 98 SE cold and snapshot input preflights and dry-run the
matching queue pair. Guest completion awaits the next emulator reading.
