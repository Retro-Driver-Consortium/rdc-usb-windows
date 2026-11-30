# 0109. USB Tree uninstall on Windows 98 SE, ME and 2000

Status: Restart behavior follows question 1146(a) and record 25 section 8.
The new user-visible wording is draft.

Written from the three QEMU transcripts in testing/tree-uninstall-readings.md,
the Tree version resources (including commit 25fe42d5), and roadmap
questions 1146 to 1148.

The three Tree settings readings invoke /uninstall with /notray. The
parser refuses it before opening the log or reading Setup's records.
Accept it on uninstall because the Tree's login entry is already among
the things uninstall removes. The switch has no uninstall effect. The devices and eject
commands still refuse it.

The preview prints each HKCU path and its disposition together on a
line that fits the console. Setup reads the same current-user hive as
the Tree. This is the shared default hive on 98 SE and ME without
profiles, the current profile on 9x with profiles, and the caller's
hive on NT. Only the two Tree keys are removed, after live copies have
closed. Leave a key with subkeys for another run and report the error.
The preview also reports that a blocked key stays.

Look for the legacy executable in the recorded install and move-from
directories. Confirm that its version resource identifies an RDC USB
Tree before closing it or altering the file. A genuine x86 Tree copied
under the legacy name qualifies, including the early RDC build whose
resource description was xHCI98 USB Tree and whose original filename
was RDCUTREE.EXE. The original reading planted a foreign executable
under that name. Setup keeps it.

Delete the legacy executable immediately when possible. Queue deletion
through MoveFileExA on NT for a sharing failure and through WININIT.INI
on 9x, where a running executable can also give access denied after its
window closes. Successful scheduling requests a restart (exit 3 when
no other steps are owed). NT queues the directory after the file so
Windows can remove it if empty. WININIT.INI handles files only
(Microsoft KB 140570), so on 9x tell the user the directory can be
removed after restart if empty. The WININIT.INI exception applies to
the legacy name in record 25 section 8. If the Tree may still be running,
retain Setup and its records for another pass over the settings, which
the running Tree can write when its window closes.

Host checks replay the arguments for both families and verify that
the preview path and disposition fit together. Exercise the resource
identity checks, blocked keys, the deferred deletion routes, and exit
codes with host fixtures. Read the installed package again on 98 SE, ME
and 2000 with a genuine Tree image at the legacy path. Check both keys
and the file before and after preview and uninstall. Repeat with the foreign fixture and verify it stays.
