# 0206. Recover the 9x wizard after a missed observation

The numbered record 0205 and the shakedown worker in record 0203
supply the foreground and restart checks. The library can lose an
owned wizard on a single unreadable frame and can report a deferred
restart as a pending reboot.

Keep the confirmed device's title and window position across an
unreadable frame. Withhold input on that frame. Resume when a
recognized page has the confirmed title and position. A recognized
wizard at a different position invalidates the earlier ownership.
A subject page distinguishes a confirmed different device from a
heading that cannot be read, including missing OCR text on a visually
recognized subject page. An install error needs the same
ownership as any other wizard page. A foreign install error changes
the error label in the worker, which still stops the leg.

Use one wait deadline for the progress and ready variants of a
single page, including the restart and file-copy variants. An
unreadable observation leaves that deadline running. Successful
actions and other recognized page transitions can start new waits.
The special driver-ready deadline still applies while the search
page repaints.

Record a pending reboot only after affirmative input. Keep the
answered restart dialog in separate state to guard against another
key while it closes. The 98 SE worker records completion after a
declined answer without requesting a reboot or retaining the
completed wizard as a restart candidate. An accepted answer keeps
the existing reboot and reset receipt route. The worker can wait
through a transient unknown observation. Its 120-second stable-unknown
deadline stays in force. The foreground guard still checks the
whole active body immediately before each key.

The xHCI98 VM matrix uses the settled, recognized restart dialog
over the last wizard page before it answers Yes
(scripts/vm-matrix/lib/leghost.ps1:575-588 there). Keep this rig's
correlation with the confirmed wizard position and the focus
check for Yes.

Replay the archived 98 SE and ME wizard observations and the XP
foreground cases. Compare the 98 SE success sequence, accepted
restart, reset, binding, helper and shutdown to the archived
receipts. Use the archived frames for regression cases with
missing text, repaint, displaced wizard, and the restart choices.
Run the host suites and repository checks. No new guest reading.
