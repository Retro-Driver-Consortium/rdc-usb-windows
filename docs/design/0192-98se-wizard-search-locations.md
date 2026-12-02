# 0192. Advance the Windows 98 SE search-locations page

Status: requested implementation. Independent verification pending.

The shipped 0.1.1.0 control installer recorded a change and requested
a restart. The first boot then stopped on the Windows 98 SE Add New
Hardware Wizard's search-locations page. Its foreground title and page
recognition succeeded. OCR misread the Specify a location checkbox
label, which the shakedown adapter used to confirm the search page a
second time. The confirmation rejected the frame without sending a key.

The Windows 98 SE shakedown will confirm the search page using its
instruction to click Next to start the search and its CD-ROM drive
label. The shared wizard still requires an owned device, a matching
foreground before confirmation, and a matching foreground before it
sends Enter. Leave the search selections as observed. The package
installer publishes the INF for the default search. xHCI98's
docs/contributing/runs/run-26.md uses Specify a location for its
manual INF install. The shakedown has already run the package installer.

Test with the archived foreground title and OCR body. Require both
anchors and the matched search-locations page. Cover a preceding owned
welcome page, no ownership, and a changed or moved foreground before
Enter.
Replay the saved frame with the adapter's foreground detector and OCR.
A guest reading is still needed for wizard completion, live binding,
measurement, and the snapshot leg.
