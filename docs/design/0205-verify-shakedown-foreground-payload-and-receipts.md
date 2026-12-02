# 0205. Verify shakedown foreground, payload and receipts

Status: agreed under the maintainers' blanket decision.

Extend record 0193 and the shared Run checks in 0165 to the XP
shakedown. Keep the two XP desktop observations before Win+R and use
the shared opener for the second and for Run confirmation. Keep the
existing command masks, edit focus, completion and key order. Use the
same frame for the edit and shared foreground checks. Use the captured
XP Run and AutoComplete layouts to check the shared recognizer. xHCI98
scripts/vm-matrix/lib/legwin.ps1, Open-LegRunBox, uses Win+R for XP
and waits a fixed interval before proceeding.

Read package bytes once and verify their pin before ZIP parsing. Check
the extracted installer and selected INF against SHA256.TXT in those
pinned bytes, and keep the existing driver pin. The current member
checks already reject dot and parent paths. Carry the manifest from
the cache's full digest verification into the leg receipt.
Compare the cold receipt's built marker and the two SHA-256 fields.
Keep the existing matching passing cold and overlay verification gates.

Write RIG receipts for pins read, decode or validation failures and
other input preparation errors after admitting a queue-owned run.
Argument errors still stop before creating a work directory, and an
existing directory is never overwritten. The result validator allows
an explicit null package hash only for RIG when no bytes could be read.
Keep an established measurement failure and its reason when a later
operation fails. Report receipt publication errors separately and require a
published result for exit zero. Read final serial output after guest
exit before reporting a missing receipt.

Use host fixtures for foreground and key order, package replacement,
extracted member mismatch, base and cold receipt checks, input errors,
late serial output and failed publication. Stage both guest pairs and
dry-run the queue round. The dry run gives no guest reading.
