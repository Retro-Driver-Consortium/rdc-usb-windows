# NUSB storage matrix on Windows 98 SE

Tasks 11.27 and 11.24, design record 0002, sections 7.4 to 7.7 and
7.8.3. Ten ordinary legs and four focused legs passed, each a single
QEMU emulator reading on Windows 98 SE.
The [rig instructions](../../tests/guests/nusbmx/README.md) give the
setup, commands and case table. The ordinary legs used an emulated
xHCI controller, a Bulk-Only USB stick and a USB hub. The focused
legs used root ports, with the StoreJet and `usb-storage-kbd` models
for the UAS fallback and composite cases. Each leg started on a
fresh overlay of the clean base or the English NUSB 3.3 base. The 3.6
leg used NUSB 3.3's own uninstall, a restart, English 3.6 setup and
another restart.

## Passing readings

Round 3 supplied the two clean-base readings, using the package and rig
from `ffbb43bd`. Round 4 used the same package with rig `9a36a792`.
All eight Round 4 guests reached `E0 END`. Each original evaluator
verdict had two failed assertions, `choice-install` and `choice-update`.
The evaluator at `fcf029ce` was applied offline to each full capture
(installer logs, per-boot COM1 blocks and saved stick readback hashes).
Both choice checks then passed on each leg, with zero failed or unread
required checks. The replay used the original guest runs.

| Leg | Round | Checks passed | Guest observation |
|---|---:|---:|---|
| `s-clean` | 3 | 91/91 | Cleanly absent throughout, including after install and update with RDC storage bound. The install log recorded `NTMAP.SYS` absent. |
| `s-usb20u` | 3 | 92/92 | Cleanly absent with only the USB20U uninstall key planted. RDC storage bound. |
| `s-nusb33` | 4 | 91/91 | English 3.3 supported and coherent. NUSB served the disk and its hashed files were kept. |
| `s-nusb36` | 4 | 91/91 | English 3.6 supported and coherent. NUSB served the disk and its hashed files, including `USBD.SYS`, were kept. |
| `s-left` | 4 | 91/91 | Storage left by NUSB's own uninstall. The RDC storage row stayed unselected and NUSB storage worked. |
| `p-file` | 4 | 81/81 | Unknown or inconsistent. `USBSTOR.SYS` remained missing through update and uninstall. No live storage binding. |
| `p-inf` | 4 | 82/82 | Unknown or inconsistent. `USBNTMAP.INF` was missing. Install and update warned about the lone `USBSTOR.INF` and returned 4. No live storage binding. |
| `p-rename` | 4 | 91/91 | The identical `OEMNUSB.INF` alongside the original `USBSTOR.INF` was recognized. 3.3 stayed coherent and served the disk. |
| `c-mix` | 4 | 81/81 | Unknown or inconsistent. The foreign `USBSTOR.SYS` kept its hash. No live storage binding. |
| `c-filter` | 4 | 83/83 | Unknown or inconsistent while the live filter named missing `USBCCGP.SYS`. After host removal the classifier read coherent 3.3. No live storage binding during the matrix. |

The ordinary sequence ran `/list`, install, restart, the stick checks,
same-package update, and uninstall followed by a restart. The two clean
legs staged `rdcumsc.sys` and `rdcumsio.pdr` and bound the disk through
them. The eight NUSB-base legs left the RDC storage row unselected
on install and update, with no RDC storage front-end copy. The hashed
NUSB files and effective INF copies were preserved. The four damaged
fixtures had no drive during the I/O steps. In the six serving legs the
new, known, hub and restart read/write comparisons passed, the unplug
occurred during a copy, the stick was read again after a restart behind
the hub, and the host readbacks for the new, known and hub writes matched.
After uninstall, removal of the RDC xHCI controller left no live stick
binding in any leg. The post-uninstall checks covered that binding state
and preservation of the NUSB files. Continued NUSB I/O is outside this
matrix because it requires a separate controller that still serves the
stick after RDC uninstall.

## Focused readings

Each leg reached `E0 END`, passed its required checks and returned
exit 0. Each used one fresh base overlay.

| Leg ID | Starting state | Rig commit | Guest observation |
|---|---|---|---|
| `wininst-nusbmx-nusb-after-r6` | Clean 98 SE, then English NUSB 3.3 after RDC | `798c13d2bfe9f2cc5ed10cdababfaec4ca4871fd` | The initial classification was cleanly absent and RDC storage staged. The same stick stayed on RDC before NUSB setup and after the restart, with passing guest comparisons and both host readbacks. The read-only `/list` saw the 3.3 storage and USB 2.0 files, including the expected `USBSTOR.SYS` hash, and reported unknown or inconsistent with the unrecorded RDC binding. |
| `wininst-nusbmx-safe-eject-r6` | English NUSB 3.3 | `798c13d2bfe9f2cc5ed10cdababfaec4ca4871fd` | USB Tree's `/eject` stopped the stick and Windows reported that it could be unplugged. The volume and active binding were gone while the model was still attached. After detaching and replugging, the stick rebound to NUSB. Guest I/O before eject and after replug and both host readbacks passed. |
| `wininst-nusbmx-uas-fallback-r8` | English NUSB 3.3 | `babdeeef1453ade6e0ac791ba7ad55f8cf7280c7` | The dual-protocol StoreJet was on SuperSpeed port 3. USB Tree reported forced Bulk-Only and the capture showed Bulk-Only I/O at alternate 0. NUSB served the disk, guest comparisons and host readback passed, and the final classification stayed coherent 3.3. |
| `wininst-nusbmx-composite-storage-r9` | Clean 98 SE | `aa04bf0bafa4b93c021324cbf421e2ec9a015f54` | One serialled `usb-storage-kbd` configuration exposed Bulk-Only storage and a boot keyboard. RDC storage bound, the guest write and compare and host readback passed, and Windows received a key also observed on the same device's HID endpoint. |

All four used the release package from `ffbb43bd` (core `d3ac1e4f`,
function drivers `ff11b329`), with the x86 USB Tree from `add85ea9`
added separately. `PACKAGE.TXT` omits the added Tree executable, whose
hash is included below. The package carried no UAS driver files in
`98-me`. Task 11.26-R covers UAS-driver I/O and IOS binding.

| Package file | SHA-256 |
|---|---|
| `PACKAGE.TXT` | `0472ecf0248567e06dd952433183b78795a78435a1b58c3cdd4b65a554de2db4` |
| `tools/rdcuinst/RDCUINST.EXE` | `719f28c1920702195a9ec49bf9554dc42171388dda4223ea01915dff9a77336f` |
| `SETUP.EXE` | `b4de188ac536d612e798118c4a7897b474c94f60621ad0b93362f439fedbd60f` |
| `98-me/rdcumsc.sys` | `6e35f75c47d06c762c0d102c3f6d7c2f6c126ab7e9cc573f4d0e9bd363eea431` |
| `98-me/rdcumsio.pdr` | `3657f894ad85fcef1b8499d6bf7b09ce5fac0d72a20ad3b2f4fff3f4a8d2a19c` |
| `98-me/rdcumsc.inf` | `4e650ac2ffa4ead0e6b4e8260586c9152aa1703de315f65b1b4747394d8ac53b` |
| `98-me/rdcuxhci.sys` | `91d2bd82b4b3662c2bac12765c9f319e0a6c49e5860b5f02971a64a69419bf4f` |
| `98-me/rdcuehci.sys` | `4535910603ed5e83dc1a13c67d52bccb2d46983d11e062cc5dda37dd71ccee4d` |
| `tools/rdcutree/RDCUTR32.EXE` | `a970b22b314ca4e40aaa317fa9c9ce3d5556df3464cdb53c50b7c0c973fbf27e` |

| Leg suffix | `qemu-system-x86_64.exe` SHA-256 or build identification | `E0CM.EXE` SHA-256 |
|---|---|---|
| `nusb-after-r6`, `safe-eject-r6` | 11.1.0, commit prefix `e470268ff4` (executable SHA-256 unavailable in the saved evidence) | `83b387bad90961eaf812867254a4312b478551617a179b12b06639a8efdb555f` |
| `uas-fallback-r8` | `4d7db3b00c2a5f497e6e7eb4861132a7c6a766d673ca7e17fdbc9e17a0adecc6` | `55ed22d4b1cc776b4d76bd132bf5eb488799d952496a6a481f23f8a51485fa47` |
| `composite-storage-r9` | `0c165061b33f059a4eb40fd437634fbd270ca933213906b04792431c0d8a9588` | `1f59fde1e5835c6b10f73f37d071dae96ca20cd03a8bd3b04ddf1e953c435780` |

The StoreJet and composite bundles' `qemu-img.exe` hashes were
`ba917a7dc87e106da966c8f532252c095aa95109df3e2fccd41bac8b9a7e00e8`
and `5f63177f77103a7c4ae90474b74bb1558b2154334850ddb765caced83127b6c3`,
respectively.

## Findings and fixes

- Round 1 (`eb12c920`) exposed a classifier error on the clean bases.
  The installer's own `rdcumsc.inf` was counted as a foreign
  `USBSTOR.INF`, so update classified the system as inconsistent and
  skipped storage staging. `cda9d3e1` excludes the RDC storage INF and
  incorporates rig fixes for the log timestamp prefix, the post-uninstall
  binding expectation, NUSB licence and restart handling, the cached
  `USBSTOR.SYS` in the missing-file fixture, the lone-INF exit code and
  the live filter plant. The two Round 3 clean-base legs kept the
  clean-absence classification.
- Round 2 (`59da741b`) exposed a section 9.7 first-run journal failure.
  The reader treated the missing storage-row key as unreadable and
  stopped before copying the front end. `4abafd5b` treats file- and
  path-not-found as an absent key and retains error handling for other
  statuses. Both clean-base legs passed on fresh Round 3 overlays,
  including staging, I/O, update and uninstall.
- The eight NUSB-base Round 2 runs stopped at the Windows 98 SE Setup
  source prompt. The same stop recurred in Round 3. Both dialogs had
  the title Insert Disk, so the watcher kept acknowledging the
  file-location box while its source still pointed to `D:\WIN98` on
  the package disk. Rig `9a36a792` supplied `E:\WIN98` from the attached
  CD in the editable field. All eight Round 4 legs passed that step.
  Seven legs acquired Windows' `USBD.SYS` during controller setup. The
  3.6 leg kept its existing file.
- The stale choice assertion expected the former storage-stage diagnostic.
  With section 9.7 the unselected row can skip that path entirely.
  `fcf029ce` reads the expected classification, the storage-unchanged
  diagnostic and the unselected `rdcumsc` plan row. The separate copy
  and hash checks still apply. The full Round 4 captures reproduced
  all 16 original failures and passed with the corrected checks.
- The Round 2 package carried unstamped class INF `DriverVer` tokens.
  Manual stamping removed the tokens for the Round 3 and 4 package,
  leaving mixed `DriverVer` dates and pre-stamp hashes in `PACKAGE.TXT`.
  Those class INFs were unused by the matrix. The guest package maker
  was subsequently fixed in `5a7961b6` to stamp the class INFs to the
  package date before writing the manifest and to reject leftover
  tokens. The passing readings used the earlier package.
- In Round 4, `c-mix` recovered on the next boot after an E0POLL
  illegal-operation dialog was mistaken for a file-source prompt.
  The watcher at `fcf029ce` detects the crash before file-source
  handling. `c-filter` reached ScanDisk after a shutdown timed out,
  then recovered and planted the live filter. The underlying causes
  of the crash and shutdown delay remain unread.

### Earlier focused attempts

- Both `composite-storage-r6` and `uas-fallback-r6` stopped before
  guest startup because the emulator bundles lacked the `en-us`
  keymaps. Adding the keymaps let the next attempts start.
- `composite-storage-r7` failed `binding-composite`,
  `composite-write`, `composite-read` and `hid-input`.
  `uas-fallback-r7` reported forced Bulk-Only transport and coherent
  NUSB 3.3, but failed `bulk-only-io`, `binding-fallback`,
  `fallback-write`, `fallback-read` and `fallback-order`. Rig `babdeeef` used
  PS/2 keyboard input for the Windows wizards and waited for PnP to
  settle before taking the device snapshot. With these changes and the added
  keymaps, `uas-fallback-r8` passed all checks.
- `composite-storage-r8` passed all checks except `hid-input`. The
  composite key step returned exit 2 after waiting 120 seconds.
  Rig `aa04bf0b` made the E0CM key gate accept the Windows Script Host
  caption. `composite-storage-r9` passed with that change, the PS/2
  wizard input, the PnP gate and the added keymaps.

## Host checks for the release 1 information line

The installer host suites passed the checks for question 2037. The checks
use the installer and wizard logic with fixture inputs. A coherent result
shows one plain line in Components, Summary and the console plan, with
no storage choice. Both storage switches are logged and skip the storage
transaction. Clean absence selects the RDC storage front end by default.
An incomplete or mixed result still reports what was found and does not
stage that front end. The new checks in `test_wizchoices`, `test_help`
and `test_nusb` failed against the previous installer. The checks in this
section are host readings.

### Earlier RDC storage and Components layout

The host engine fixture exercised a verified earlier RDC selection and
an interrupted update on a system classed as coherent NUSB. Recovery
took the existing hold before planning. The plan and Summary reported a
retained selection or a recovery failure, as applicable. The list case
left the interrupted update alone. Neither storage switch starts a
new transaction, and the console keeps a blank line after the NUSB line.

The Components host fixture measured and placed the sentence between two
visible boxes. The geometry check included the sentence's top, height and
gap to the next row. The matrix evaluator's host fixtures passed with the
information line for coherent NUSB and rejected the obsolete choice row.
These were host fixture readings.

## Unread coverage

Task 11.27-R tracks the second-language 3.3 and 3.6 profiles, two
recognized profiles mixed, and the remaining serving branches for
composite storage, UAS fallback and safe eject. The `c-mix` leg used a
foreign file. The renamed-copy leg left the canonical INF in place.

Recovery of an overlay left in the earlier first-run journal failure
state also remains unread under task 11.27-R.

## Release 2

The English 3.3 reverse-order reading covers the installation order and
the next classification under task 11.24 (R4). Task 11.24-R carries
English 3.6 and the second-language reverse orders, along with NUSB's
own uninstall while the stick is on the RDC driver (R5). The next-run
migration offer, mode retention on update, migration and reverse
migration with their reruns, and failed migration rollback still need
the release 2 transaction (tasks 11.23 to 11.25, 11.24-R and 11.25-R).
