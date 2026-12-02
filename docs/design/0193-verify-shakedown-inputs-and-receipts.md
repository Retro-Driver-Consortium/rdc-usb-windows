# 0193. Verify guest shakedown inputs and receipts

Status: proposed under the maintainers' blanket decision.

Build both launches from the same hardware arguments used for cache
identity, including device topology, PCI IDs, boot settings and placement
accelerator. Hash a canonical inventory of relative paths and each file's
content SHA-256 under QEMU's data directory. Exclude transient host paths
and ports from the hardware identity. Continue to hash the CD, executable
and base. Use the verified probe digest returned by medium preparation.
After pin verification, reject rooted or drive-qualified ZIP paths, parent
components, backslashes, reserved names, links and aliases before extracting.

Use the placement policy in record 0156 for each leg. The default queue
placements remain box3 for 98 SE and local for XP. An override must agree
with its queue machine. Remote-tcg maps to box3; local and box2 map to
themselves. The wrapper is staged on local and box3. Queue legs on box2
would need a staged wrapper and inputs. Cache-bound launches
request exactly the resolved accelerator without fallback. Refuse a QMP
accelerator mismatch. This narrows record 0156 for cache-bound legs.

Preserve the first shutdown receipt for each phase and name subsequent
cleanup separately. Include available receipts under their own phase names.
Only the measurement's guest can supply its shutdown result. Wait within
a bound for QEMU
and its log writers to exit, close the reader for its final scan, then drain
and judge. Every path, including FORCE-FAILED, attempts bounded cleanup before the
reader's final scan if the guest may still be running. An unconfirmed exit
is a rig error. Scan available logs and record cleanup or reader errors
alongside any original failure. Guard missing volume receipts.

Recognize the foreground Run dialog and its Open field from captured
screens. Prove edit focus by observing its selection or blinking caret and
recheck before each key. Clear the edit and require the complete command text
in the visible field before Return. Withhold Return if the text is clipped,
obscured or unreadable. Compare the complete ink mask with the expected
fixed command. Both shutdown masks match the captured Run text. Host
Windows OCR misread full paths and shutdown arguments on the same layouts.
Adopt the XP autocomplete border observations from
record 0150 and withhold Return while the suggestion list is open.

Run the library, placement, adapter and screen host tests. Check rejected
archive names, hardware and data-file identity changes, preserved shutdown
evidence, late helper records, missing volume receipts, and Run focus and
text checks on both screen layouts. Keep the installer and wizard gates of
records 0202, 0200 and 0192. Stage and verify the two hosts and dry-run the
four queue jobs. No guest reading yet.
