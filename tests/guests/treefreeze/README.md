# treefreeze rig

Guest rig for the Tree's Safely Remove readings on Windows 98 SE (UAS and Bulk-Only disks, held and late stops, descriptors, the xHCI98 to RDC upgrade legs). It stages the candidate package and the rig files, runs the legs through the guest queue, drives the hardware wizards of the first boots, and judges the result (`verdict.py`). Documentation of the readings is `docs/testing/tree-guest-readings.md`.

Files: `run_treefreeze.py` and `run_usbdrv.py` (runner), `tree_wizard.py` (hardware wizard driver on `rigcore`'s `wizard9x`), `wizard_font.py` (exact glyph reader for the 8-point dialog font), `stage.py`, `leg.ps1`, `verdict.py`, `helper_stream.py`, `stuck.py`, `guiej.c` and `w32hb.c` (guest helpers; `GUIEJ.EXE` is built by `build-guiej.ps1` and pinned in `guiej.sha256`), the pins (`package.pin`, `package.pin.c`, `helper.pin`), `rig/` (staged copies of the guest modules) and `rigcore_vendor/` (pinned copy of `tests/guests/rigcore`).

## The INF safety rule

The wizard's driver-ready page shows the INF path in a control that clips the last glyph of a long staged path. `wizard_font.read_candidates(..., clip_tail=True)` returns every complete reading of the line, the last glyph possibly cut off (`.INF`, `.INP` and `.INR` share their visible columns). `tree_wizard.require_inf` presses Next only when exactly one candidate is an expected staged INF and every other candidate differs from it in the last character alone. Zero matches, several matches or a wrong INF stop the leg as RIG, with the raw reading kept as evidence. Nothing is guessed.

## Selftest

`python -I selftest.py` (Python 3, standard library). The suite replays retained screenshots and run folders and expects this folder at `treefreeze/rig` beside the evidence folders (`tf-fail`, `pkg4`, `pkg5`) and the guest binaries `GUIEJ.EXE` and `E0HELP.EXE`; none of those is committed. Without them most tests cannot run. The five tests that replayed the retired visual-hash wizard against deleted run images were removed; the retained `archive/` files are only what the remaining tests load.
