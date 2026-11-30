# 0107 - Function driver decisions and withdrawal

**Status.** Implementation of the agreed function driver behavior in
design record 0002, section 9.7.

**Basis.** Task 11.30 and design record 0002 section 9.7 specify
decisions before consent, owned update and withdrawal, and journal recovery.
The installer paths were read in rdc-usb-windows at c247bea4.

On Windows 98 SE and ME the resident replacement preview reads the validated
package image. A readable difference and a restartable placement justify
the replacement line. An existing rename uses the same exact payload check
as placement. A matching image needs no new replacement. An existing
exact replacement still carries its restart requirement.

Reuse a completed storage selection when its mode, package files, private
copies, published pair and bridge agree, the journal contains only the
Selection value and has no subkeys, and the rename state is clear. Recover
or repair through the existing transaction otherwise. Publish the image
before the INF and count actual copies as changes.

On NT, untick and uninstall both withdraw recorded UAS staging before
removing the owned service and installed image. Retain the selection when
staging, a dependency, service state or file ownership prevents withdrawal.
Untick checks for present devices. A phantom by itself does not prove use,
and the operating system may still refuse to remove an OEM INF. Keep its
record and dependencies on that refusal, as section 9.7 specifies. Untick
leaves the host controller alone. NT uninstall uses the inventory already
verified after device removal. If the service or image is still in use,
verify deletion is pending for the owned assets, report the restart, and
continue with the remaining uninstall steps in the same pass. Uninstall
previews recorded function rows before consent and reports their outcomes
after attempting withdrawal.

For NT UAS, the install preview uses the same selection proof as the run
to show reuse of a matching CLASS pair. On untick it reports that the
driver is removed only if no device still needs it. The test covers a
matching repeat, changed package bytes and the conditional untick preview.

Host fixtures check resident preview and execution for differences,
matching bytes, unread files and queued renames, including a conflicting
entry. Storage controls cover an intent, a stale transaction, other or
unread journal contents and changed bytes. NT withdrawal controls cover
stopped and running services, locked files, present and phantom devices,
foreign images, and a fresh inventory required only for untick.

## Windows 98 SE and ME withdrawal and reuse preview

This corrects the implementation of section 9.7 and record 0063.
On 98 SE and ME an untick withdraws the owned UAS selection. Remove
stale UAS and IOS units and related disk entries before withdrawing the
hash-matched published UAS INF and its PNF. Use the existing bridge
removal order, then remove the owned resident image and its placement
value. Leave active devices, unproved files and unrelated driver rows
alone. Retain the Selection and its private copies for retry when a
required removal cannot finish. An owned queued replacement must be
withdrawn before deleting the image. Report a restart for files in use
and use the conditional withdrawal wording before consent.

Use the resolved CLASS destination for the reuse decision shown before
consent, including a folder chosen with /to or on the Components page.
Reuse checks the completed Selection and the INF and image hashes on
98 SE, ME and NT. The result log reports withdrawal of the private
selection and says when the resident file is queued for deletion.

Host fixtures cover an owned ME untick, in-use retention and retry,
and identical and changed package previews on 2000 and 98 SE, including
a different destination. The lifecycle readings that prompted the
corrections do not verify the corrected installer.

### Withdrawal retries and published INF scope

A completed Selection with a valid owned CLASS path and no Intent makes
a missing CLASS pair eligible for a withdrawal retry. A journal that
cannot be read or decoded cannot establish an installed selection or
authorize removal. A WININIT.INI conflict keeps the files and the
Selection and asks for a restart.

The published INF withdrawal covers the current Selection's INF hash.
An earlier build's published INF and PNF can remain after an update.
The withdrawal log names each readable retained RDC UAS INF and its
hash. If an INF cannot be read, an enumerated size different from the
verified CLASS INF rules out a hash match. With no size proof, the
unreadable candidate keeps the Selection for retry. Directory
enumeration failures still stop withdrawal.

After withdrawing devices, published INFs and the bridge, Setup queues
an owned resident image that could not be deleted for deletion at the
next start. Setup checks the resident hash again before touching the file.
The Selection and private pair can be cleared once the deletion is
queued. Setup writes the internal token `;RDCUINST UAS delete ` with the
exact short-path NUL entry in the same WININIT.INI update. It recognizes
the paired lines only when no other rename names the image or its
staging file.

On untick, an unmarked deletion of rdcuas.sys stays in WININIT.INI.
Setup refuses withdrawal and asks for a restart, including when the
deletion appears after the initial withdrawal check and the queue
writer refuses it. If this run would place UAS and Setup already queued
its deletion, Setup asks the user to leave UAS out or restart first.
A stop before the package copy returns exit 1 (nothing changed).

If an unmarked deletion of rdcuas.sys is present at placement time,
Setup leaves the entry in place, marks the placement failed and stops
before the helper runs. Setup tells the user to restart Windows first,
using the same diagnostic as untick. The placement keeps its failed
outcome. The host fixture checks a deletion appearing after preflight.

Uninstall takes back an unreferenced staging file and clears the
placement hash for a resident image whose owned deletion is already
queued. If the image is already absent, uninstall clears the hash
without reporting a pending deletion. A queue failure retains the
Selection for retry. A placement-value deletion failure reports the
record that remains.

Host fixtures exercise the retry, journal refusal, queued replacement,
present node, unverifiable image, placement delete failure, published
INF scope and held image. The Windows 9x lifecycle snapshots must
compare the published and CLASS INF hashes before untick and record the
published INF, PNF and UAS service key disposition afterwards. The
uninstall inventory also compares the remaining PNF rows with stock.
