# 0284 - Place the Windows 95 HID class stand-in beside WINWDM

rdc-winwdm question 260 and design record 0031, section 3.4, put the
Windows 95 HID class stand-in in the folder named by WDMKIT's StaticVxD.
WINWDM loads library dependencies there. The hosted minidriver itself
still goes in SYSTEM32\DRIVERS, as does the stand-in on the NT route.

Setup's hosted install still requires WINWDM. The Windows 95 HID step
checks StaticVxD again before staging USB HID. The value must be REG_SZ
and the full stand-in path must fit in the installer's path buffer. The
rest of the route continues when the HID dependency is unavailable.

Question 2260 records the ownership rules. Upgrade and uninstall remove the
legacy SYSTEM32\DRIVERS copy only when its bytes match a saved hidclass.sys
SUM row. The recovery names hidclass.RD~ and hidclass.RD$ beside it are
checked by the same rows. The rows are dropped after all three names are
checked and any required removal is complete. A changed copy is kept. An
upgrade does this last: the stand-in must be usable in WINWDM's folder, and
the package's SUM rows and the receipt saved. Until then the legacy copy and
its rows stay. The install plan lists the legacy removal when a SUM row
exists and the stand-in is usable, the uninstall plan when a SUM row exists.
If removal fails during installation, Setup reports why USB HID is skipped;
the new stand-in and its receipt stay for the next run.

An existing destination is usable when its hash matches the package or
the receipt. Setup leaves an unreceipted file in place and skips staging
rdcuhdu.inf and rdcuhdu.sys if its bytes do not match either hash. Usable
bytes are not ownership: only a file at the recorded path with the recorded
hash is Setup's. A long and an 8.3 name of one folder are one path. Setup
refreshes a copy it owns when the package bytes change.

The record's HID row is the receipt: path and SHA-256. A HIDN row of the same
form is saved before the first file of a publication is written. The new
bytes then go through put_file_checked: copied to .RD$ and verified, the old
file renamed to .RD~, the new one renamed into place, and the old one put
back if that fails. When WINWDM has moved, the earlier receipted copy is
checked and removed only after the new one is in place. HIDN then becomes
HID. A file is Setup's when either row matches it, so a run stopped at any
point, or a failed save, leaves nothing unowned. The next run, or an
uninstall, settles an open HIDN row first: it puts back a receipted .RD~ whose
place is empty, removes Setup's own leftovers and keeps the row that
describes the file. A copy that cannot be removed keeps both rows. A stop
between the two renames leaves the destination empty until Setup runs again,
as for every file put_file_checked places.

Limit: an open HIDN row shows what Setup set out to write, not that it did. If
a run stops before it writes, and the user then puts a file at .RD$, or the
package's own bytes at the destination, before Setup or the uninstall runs
again, that file is taken for Setup's; a cut copy matches no hash, and equal
bytes cannot be told apart.

A .RD$ or .RD~ in WINWDM's folder that no row covers is not Setup's. It is
left, and nothing is published over it: a receipted copy stays in use, and
otherwise USB HID is skipped. If StaticVxD names SYSTEM32\DRIVERS, the
legacy copy is the stand-in itself: its SUM row proves the same path and
bytes and becomes the receipt.

Matching bytes at a new path do not move the receipt, since a hash alone does
not show that Setup wrote the file. If the user moved the WINWDM folder with
the stand-in in it, that copy is used and stays at uninstall.

With one of this project's controllers installed, Setup run again counts as
work an open HIDN row, a stand-in to put or refresh, a legacy SUM row beside a
usable stand-in, and an rdcuhdu.inf or rdcuhdu.sys that is missing or not the
package's. A stand-in that cannot be used is not work.

Uninstall uses the saved path even after WINWDM moves or is removed.
The stand-in, its receipt and the record stay while rdcuhdu.sys does, in use
or with changed bytes; the next uninstall removes them once it is gone. The
same holds for a stand-in that cannot be read, a legacy recovery copy a SUM
row covers and an open HIDN row.
An open publication is settled at uninstall only once rdcuhdu.sys is gone,
and a leftover that cannot be looked up keeps its row.
Once the new bytes are at the path, a .RD$ beside them is left alone, and a
.RD~ counts as Setup's only beside the path the receipt names.
That is the rule for settling a publication. The legacy cleanup in
SYSTEM32\DRIVERS goes by bytes, as Setup's removal of its other files does: a
hidclass.sys, .RD~ or .RD$ there that matches a SUM row is removed, a copy a
user saved under one of those names included.
It keeps changed files and attempts to remove the receipted folder if
empty, excluding Windows and SYSTEM. To reinstall WINWDM (rdc-winwdm
design record 0031, section 3.1), uninstall RDC USB first, then uninstall
WINWDM. Reinstall WINWDM before reinstalling RDC USB.

Host fixtures cover the StaticVxD type and path limits, missing WINWDM,
legacy SUM cleanup on both routes and its recovery names, both rows' round
trip, owned refresh, a moved WINWDM, incompatible and compatible kept files,
foreign files beside the stand-in, late destinations, empty folders and
package SUM failures. They set up each state a stopped publication can leave,
with a rerun, a rerun without WINWDM and an uninstall after it. They also
cover failed saves, copies and renames, a former copy in use, 8.3 names, a
StaticVxD in SYSTEM32\DRIVERS, a minidriver that stays at uninstall, legacy removal plans and failure, and both
no-work checks. The x86 installer programs are built and their imports
checked against baseline.

Messages (approved by the maintainers):
- "USB HID is skipped because WINWDM or its StaticVxD path is unavailable."
- "%s could not be read: USB HID is skipped."
- "hidclass.sys: kept (%s)."
- "hidclass.sys: put in %s."
- "hidclass.sys: refresh in %s."
- "USB HID is skipped because the legacy hidclass.sys could not be removed."
- "  the legacy hidclass.sys in %s\SYSTEM32\DRIVERS will be removed where its bytes match the install record"
- "hidclass.sys: kept (%s). Its bytes do not match the package or install record. USB HID is skipped."
- "hidclass.sys could not be put in %s: USB HID is skipped."
- "  hidclass.sys (%s), where its bytes match the install record"
- "hidclass.sys: removed (%s)."
- "%s could not be read: left as it is."
- "%s could not be removed (error %lu): delete it after the restart."
- "%s could not be read. Setup stopped."
- "Cannot continue: the install's record cannot hold every file of this update beside the older copies still installed. Uninstall this package first, then run Setup again."
