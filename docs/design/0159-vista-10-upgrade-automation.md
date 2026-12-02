# 0159. Vista through 10 upgrade automation

Status: included in Windows 0.1.2.0 (maintainers, option b).
Amends [0124](0124-installer-upgrade-scope.md) and
[0113](0113-release-version.md). Questions 2130 to 2139 are reserved
for this work.

## Store restage

On the supported NT systems with major version 6 or higher, Setup
automatically restages selected core packages, and the UAS package where the
RDC UAS offer exists (through Windows 7), when a verified
RDC binding has a stale installed image. It preserves newer images
and requires a complete device scan. The automatic trap route removes
an identical OEM INF with different stored files only if every
reference can be moved. It records the devices before removal and
verifies the replacement before reinstalling them. Setup retains
`/restage` as the explicit route, with the existing movability checks.
A verified pending image replacement is reused on a pre-restart run.
An OEM name reused by Windows still counts as completed work when the
replacement and device reinstall have been verified.

A refused automatic move identifies what Setup kept. The ordinary
installed-image repair remains available under its existing safety
checks. The UAS selection requires the new image or a verified update
pending restart. UAS is offered through Windows 7. Windows 8 through 10 use
their inbox UASPStor.

xHCI98: same gap: the automatic route is rdc-only; xHCI98's /restage is
the explicit form this lane keeps as the manual route.
See xHCI98 docs/contributing/design/23-install-upgrade-tool.md:2016
and :5158 (section 5.7 and D5), and
docs/contributing/runs/run-43-24.md:327 (Windows 8, 8.1 and 10).

## Release-row images

On NT major version 6 or higher, verify ownership and version
eligibility of every service binding before changing it. Stage the
selected media with SetupCopyOEMInf and verify the stored INF, image
and applicable companions against that media. Reinstall proven-owned
instances from the verified package with a single-INF compatible list.
For a present instance use DiInstallDevice. For an absent instance
use DIF_INSTALLDEVICE with DI_DONOTCALLCONFIGMG, as for an INF-only
refresh. Check the resulting OEM binding and stored files. A failed
or restart-dependent apply retains earlier media for retry. If all
bindings already refer to verified selected media, Setup can repair
a stale System32 image from that media. Video uses the same store
rule wherever the offer applies. The shipping webcam offer ends at XP.

Windows installs and reinstalls devices from their driver-store
packages. Accepting an older bound store package and replacing only
System32 would let a subsequent PnP install restore the old binary.
See [Driver Store](https://learn.microsoft.com/windows-hardware/drivers/install/driver-store)
and [Preinstalling Driver Packages](https://learn.microsoft.com/windows-hardware/drivers/install/preinstalling-driver-packages).
Windows reports an existing OEM name with SP_COPY_NOOVERWRITE. A
non-forced removal protects packages used by present or absent
devices.
[SetupCopyOEMInf](https://learn.microsoft.com/windows/win32/api/setupapi/nf-setupapi-setupcopyoeminfa)
[SetupUninstallOEMInf](https://learn.microsoft.com/windows/win32/api/setupapi/nf-setupapi-setupuninstalloeminfw).

The Windows 2000 and XP image path and the 98 SE and Me image and
WININIT paths retain their existing rules. The INF-only refresh,
gamepad's NT restart receipts, pinned FD-signed x64 UAS set and
Setup's FD certificate installation retain their existing rules.

## Store and restart follow-up

Treat a successful rebind that requires restart as accepted work.
Keep its package and earlier media. A volatile service marker covers
that boot even when Windows reports restart without a queued file
rename. After restart, read the bindings and store again. A verified
pending copy also prevents another install. Cancellation leaves the
work already done and retains the prior media.

A new package that cannot be verified or applied is removed without
force if Windows permits it. Setup logs the OEM name when it must be
retained. A retry can reuse that name through SetupCopyOEMInf. Reused packages and packages with a successful reboot-
dependent install are retained. An older binding may use an identical
INF, a compatible DriverVer-only change, or the INF from a complete
earlier release copy. A different older INF must agree with the INF
in its store before Setup may rebind the device.

The automatic trap route rescans and rechecks its references before recording or
forcing removal. An x64 UAS reuse requires the pinned INF, SYS and CAT
to match the store. Exercise the Vista routes on NT 6.0, with separate
older-system and Windows 7 controls. On Windows 8 through 10 the inbox
UASPStor remains outside the RDC UAS package route.

## Verification

Host fixtures need a Vista automatic trap and no-trap install, an
explicit control, an older-system control, a reused OEM name, a refused
move, and a pre-restart rerun. The release-row fixture starts with the
device bound to the old OEM INF and older bytes in both the store and
System32. It checks staging, per-instance selection, readback,
failure and retry. The preview runs without installing. Compare each
gate and the stale-store repair with a mutation that fails its
named assertion.

Guest readings are owed for upgrades from 0.1.0.0 and 0.1.1.0 on
Vista through 10 and for the legacy controls on 2000, XP, 98 SE and
Me. Read the old and new OEM binding, the store and System32 image
hashes, and the device start and repeat-Setup results after restart.
Read UASPStor on Windows 8, 8.1 and 10, a fresh UAS install with Setup adding
the FD certificate on Windows 7 x64, an INF-only refresh and the
storage WININIT fallback. Record the package and driver digests with
the readings.

## Findings

| Finding | Disposition | Host case |
|---|---|---|
| Release apply 1 | Fixed. Stage and select the verified new package before applying its image. | Older OEM package, present and absent binding, failed stage and retry. |
| Release apply 3 | Fixed. Preserve coverage when a completed trap reuses its OEM name. | Settle a verified UAS trap, then test coverage and selection. |
| Release apply 7 | Fixed. The NT 6 video path uses verified store media. | Video with a stale store, with the XP stamp-only reuse control. |
| Release apply 16, restage 1 | Fixed. Describe each refusal before promising a reinstall, and identify the manual option when it can help. | Phantom, unowned reference and no runnable trap device. |
| Release apply 17 | Fixed. Use Setup for automatic progress and recovery wording. | Ordinary and explicit trap staging. |
| Release apply 18 | Fixed. Reuse a verified final pending rename. | A pending PnP copy suppresses another store install and raw replacement. |
| Restage 2 | Already fixed. A no-trap verification failure skips that INF. | No-trap staged store becomes unreadable. |
| Restage 3 | Already checks the no-trap target. Require the new UAS image or queued replacement before recording the selection. | No runnable device, a failed store route and an old image under a planned store route. |
| Restage 4 | Already fixed. Legacy EHCI callers report a completed action or the replacement result. | Lock failure and an existing WININIT entry. |
| Restage 5 | Fixed for equal bytes. An unverified comparison or an unrelated WININIT entry leaves ordinary installation available. | Unread media, equal image with an unread or conflicting entry, and conflicting entry with different bytes. |
| Restage 6 | Already fixed. An installed image newer than the package cannot request restage. | Same-version mismatch and a higher live version. |
| Restage 7 | Already fixed. The NT 5 EHCI plan reports the update and reuses the verified queue. | Plan confirmation, queue reuse and a changed plan after waiting. |
| Restage 8 | Fixed in the fixtures. Test an unowned present trap reference and a foreign OEM INF outside the trap. | Automatic refusal and no-trap ownership. |
| Restage 9 | Covered by the EHCI callers, shared-helper and UAS coverage cases. | EHCI OS, service, version, comparison and queue cases plus shared helper and UAS tests. |
| Vista advice and release notes | Replaced manual-only image advice with a preview. Equal stamps can use a verified new package. A missing binding or store read is reported within the console width. Historical 0.1.1.0 text names 0.1.2.0 and record 0002 points to both policies. | Equal-stamp package, once-per-row preview, skipped newer images and unread bindings. |

## Follow-up findings

Engine locations below refer to `src/installer/rdcu_inst_eng.c`. Host
locations refer to `tests/host/test_ext_eng.c` unless specified.

| Finding | Disposition and evidence | Host case |
|---|---|---|
| Part 1 missing implementation | Set aside as requested. The reported missing input is outside the candidate. The engine and host fixtures are present. | |
| Part 1 pinned x64 UAS | Fixed with M5 below. | Signed media availability controls. |
| Part 1 inbox UAS | Host coverage added. The RDC UAS offer ends at NT 6.1 (`src/installer/rdcu_inst_cls.c:545`) and the automatic path checks the bound service (engine line 10219). Windows 8 and 8.1 guest observations are deferred to the upgrade matrix. | Inbox UASPStor controls at line 9719 for 6.2, 6.3 and 10.0. |
| H1 pending rebind | Fixed. Engine lines 39667 and 39793 carry the accepted result. In the prior code the video caller returned before it recorded the OEM name. It now records the new name and keeps earlier media at line 40782. | Lines 5348 and 5383 check the recorded name, retained package and restart result. |
| M2 version-bumped older package | The stamp-only case already passed ownership at engine lines 38549 and 38588. A changed INF also passes when matched to a complete older tag (lines 38602-38623). Setup now checks that this older OEM INF matches the actual store before classifying it as eligible (line 39637). An unmatched INF stays protected. | Lines 5362 and 5402 exercise the version bump with changed models and the mismatched store copy. |
| M3 failed rebind publication | Fixed. Engine lines 39595-39632 distinguish new publication from reuse, remove the new OEM without force and report a retained OEM name. Line 39738 applies this on failure. Previous packages are retained for retry and bound instances. | Lines 5410-5417 exercise successful cleanup, refused cleanup and reuse. |
| M4 UAS stale-image check | Coverage alone cannot prove the installed bytes. Fixed the pending-copy gap at engine lines 40159 by checking the UAS rename when the store route handled the device. | A settled trap and verified PnP copy at line 9766. The store-plan-only control still checks refusal. |
| M5 missing signed fixture | Fixed. `tests/host/stage_ext_routes.py:413` loads the exact release pin. Both dependent cases visibly skip without the set (lines 8290 and 9778). | Control run with the pin, then run with the signed-media header disabled. |
| M6 stale-store preview | Fixed. Engine lines 39757-39770 distinguish an eligible stale store, an unverified RDC binding and a readable foreign INF. | Line 5539 checks the stale-store hint with current resident bytes. Line 5546 checks the unrecognized RDC package. |
| L7 video preview scan | No shipping Vista video offer (`src/installer/rdcu_inst_cls.c:568`). The Vista shared apply preview now fills a missing inventory (engine line 39814). | The direct video route at line 5339. |
| L8 EHCI predicate | No replacement defect. The matching image falls through without touching an unrelated or unreadable WININIT entry (engine lines 10558-10568). Exact owned entries retain their handling. The differing-image conflict still fails at line 10588. | Equal, conflicting and unread cases in the 9x caller at line 10039. |
| L9 downgrade protection | No defect. The installed version check precedes the mismatch return at engine lines 10278-10287. | The higher live version control in `test_windows_restage`. |
| L10 journal recovery preview | Fixed the missing plan line. A journal-only device already qualifies to run (engine line 4591) and now also gets the reinstall line (line 4724). | Line 9909 exercises both decisions from a journal-only device. |
| L11 manual advice | Fixed. Engine line 10365 chooses the Components page for an interactive window and the batch switch for console or unattended use. | Both output routes in the trap refusal cases around line 9736. |
| L12 video catalog | No defect for the carried media. The offer is x86 (class table line 568) and the package contains INF and SYS only (`releases/0.1.1.0/USBDRV/video/nt-x86/` and `src/wdm/class/rdcuvdu.inf:37`). | The video row checks both members. |
| L13 cancellation | Fixed. Engine line 39702 keep cancellation distinct from a failed install and callers retain earlier media. | Line 5399 checks cancellation before staging. |
| Vista 6.0 boundary | Fixed fixture coverage. The version gates are exercised at Vista as well as Windows 7. | Lines 5178, 7881, 8249, 9649, 9782 and 9855. |
| Still-bound device removal | Fixed fixture and execution check. Engine line 10888 rescans and rechecks movability before journalling or forcing removal. | Line 9617 requires the present binding in the journal at removal. Lines 9728 and 9752 cover disappearance and settlement. |
| Pending retry | Fixed. Engine line 39573 records a volatile restart marker, read at line 39833 before another apply. | Lines 5383-5395 require one copy and one install across the rerun and restart. |
| x64 UAS reused and automatically restaged | Fixed the reuse check at engine lines 38150-38159. Automatic restage uses the detected architecture for the catalog at line 10599. | The pinned catalog-only trap at line 9714 and mismatched SYS and CAT cases at lines 8284-8288. |
| Serial release row | Serial media ends at XP (`src/installer/rdcu_inst_cls.c:519`). The shared store apply now refuses rows without applicable media (engine line 39807). | Line 5358 checks Vista refusal and earlier modes retain the XP coverage. |
| Scanner coverage | Fixed fixture. The actual plan scan computes the restage request (engine line 10756). | Line 9874 calls the production scanner before querying coverage. |
| EHCI unread entry | No replacement defect. When bytes match, engine line 10560 leaves the entry and side file alone. Added checks for that effect and retained the differing-image conflict control. | Line 10137 checks the unread file, released lock, untouched image and absence of a side file. |
| Fixture INF leaf | Fixed. The fixture uses the shared leaf function, which handles a bare name. | Line 5140 invokes the fixture with a bare INF. |

## Staging-time verification

Before automatic forced removal, read the devices and store again, recompute
the plan, and require the same verified OEM trap. A changed or unreadable
store leaves that INF for another run. Explicit /restage keeps its existing
selection rules.

Read the OEM name from the destination path, with SetupAPI's filename
component as a fallback. A result without a valid OEM name leaves
the package alone. Arm the volatile marker before the first instance install
and clear it if no instance accepts a restart. Failure to create the marker
stops before installing. A later stop preserves an earlier accepted restart.
Read back the old and new packages in the host cases, including a denied
marker, a changed trap, and a later unread binding, cancellation or failed
install. Keep the unsigned synthetic trap and requeue cases runnable when
the signed media is unavailable.

| Finding | Disposition and evidence | Host case |
|---|---|---|
| Stale automatic trap | Fixed. The staging scan recomputes the store trap, movability and plan and compares the OEM name with the confirmed plan before recording or removing it. | Current store, unreadable store and a different OEM name at staging. |
| Plan fixture linkage | The plan excerpt calls the fixture's own restage_listed definition. The extracted body uses that same definition for the journal. | Journal-only device in the plan and automatic trap journal. |
| OEM filename conversion | Fixed. The full destination identifies a new package when the filename component fails validation. A valid name allows non-forced cleanup. A result with no validated OEM name cannot identify a package for removal. | Malformed component, valid destination and failed rebind. |
| Restart marker creation | Fixed. The marker is armed before installing, and is cleared if no install reports restart. Creation failure leaves no accepted work and permits new-package cleanup. | Marker access denied, failed install cleanup and successful non-restart reuse. |
| Later device stops after restart accepted | Fixed. A later read failure, install failure or cancellation preserves the accepted restart result and old media. A later failure is also reported. | Two devices, with a restart from the first and each stop from the second. |
| Release-file guard and UAS | The guard applies to the release rows from gamepad to serial. UAS uses its own install and store-reuse routes and has no shared image entry. | Serial applicability plus UAS store and requeue cases. |
| Existing OEM output | The SetupCopyOEMInf contract explicitly supplies the existing name on ERROR_FILE_EXISTS with SP_COPY_NOOVERWRITE. Setup verifies the returned name and the stored files. | Existing publication followed by a failed rebind keeps the existing package. Vista and Windows 7 retry observations are owed in the upgrade matrix. |
| Non-forced removal | SetupUninstallOEMInf with flags zero protects packages used by installed devices, including absent devices, per its contract. | The fixture requires flags zero and checks a refused cleanup. Vista and Windows 7 present and absent binding observations are owed. |
| Image cancellation callers | The live store callers keep prior media for result 3. The remaining video tests of sign alone run on NT 5.x, and the other calls are previews or use the 9x path. | Cancel before staging and after an accepted restart. |
| UAS architecture | Setup sets the environment architecture from the binary and refuses the x86 process under WOW64 before staging. The installer batch file selects the native binary. | The x86 host fixture can explicitly exercise the AMD64 catalog route. |
| Missing pinned media | Fixed. Run the common trap, surviving-binding and requeue cases with synthetic INF, SYS and CAT hashes when the pinned files are absent. | Unpinned control and requeue regression check. |
| Fixture CAT scope | The exercised x86 video image consists of INF and SYS. The applicable MIDI and Audio catalog members are x64. | Video two-member stage plus x64 catalog mismatch. |
| Package retention and cleanup assertions | Mode 11 is a successful equal-stamp rebind and keeps the new package. Mode 12 loses ownership during staging and removes the new package. Both effects are checked. | Retention and cleanup regressions. |
| INF leaf fixture | The bare-leaf case protects fixture path handling. The production apply and cleanup cases separately exercise drivers staged from full paths. | Bare-leaf control, store apply and cleanup. |
| INF allocation and ownership | Reset owns and frees the duplicated INF text. The scanner and controller cases check their allocations before use. | UAS and XHCI scanner cases. |
| XHCI store fixture | The prior no-trap case did not enumerate an OEM INF. The fixture now enumerates its matching INF and supplies the XHCI store for oem1.inf. | The scanner reads a matching XHCI package and finds no trap. |
| Earlier media tag | tag_file XORs each member's name and file hash into the running tag, as the release reader does. | The mode 17 INF, SYS and CAT reconstruct the archived release tag. |
| UAS reuse query | The reuse query reads the selection, store and pending rename. The pending buffer is a local copy freed by the reader. | A CAT mismatch refuses reuse, restoring it accepts reuse again, and a SYS mismatch refuses reuse. |

### Staging and restart follow-up

| Finding | Disposition and evidence | Host case |
|---|---|---|
| Restart marker on rerun | Existing guard covers reruns. The only caller of line 39739 is line 39945. The marker read and early return at lines 39917-39923 precede that call. The Vista video route also checks at lines 40829-40833 before staging. | Rerun with no new restart request. Require the same marker, one stage and one install. |
| Explicit restage selection | Existing selection applies. The first OEM comparison at lines 10877-10878 tests `!opts.Restage`. The staging rescan and the second comparison are both inside that condition at lines 10890-10904. | The explicit UAS trap uses the journal selection in the three-member stage case. |
| Movability after scan | Existing check applies. Line 10895 recomputes the plan. Lines 10762-10766 clear and recompute `restageOk` using `restage_movable`. The guard at line 10898 calls `restage_trap_ready`, which requires `restageOk` at lines 10344-10350. | A device that disappears during the scan leaves the old package in the store and writes no journal. |
| Missing OEM filename component | Existing NULL handling applies. `src/installer/rdcu_inst_cls.c:219-222` clears the output and returns zero on NULL. The fallback at lines 39696-39701 then leaves the unidentified package alone. | Destination path with an invalid filename component and failed rebind cleanup. |
| Failure with an accepted restart | Existing reporting applies. Lines 39813-39817 report state zero before returning 2. Lines 39628-39630 print the failure and set `flagFailed`. The caller reports pending restart at lines 39945-39950. | Both later failures require the failure text and both flags. Cancellation requires neither failure text nor failure flag. |
| Later-stop fixtures | Strengthened each assertion. The fixture supplies one unread second binding after the first install, and the per-instance binding check at lines 39766-39773 reads it even when the first install requested restart. | Each case checks its own outcome and retains both packages. Restoring the rebind function from before staging-time verification fails all three assertions. |

### Identical-INF release-row update

| Finding | Disposition and evidence | Host case |
|---|---|---|
| Vista x86 MIDI with the same INF and a newer SYS | Deferred to Device Manager (maintainers). The single Vista x86 emulator reading bound MIDI A to oem5.inf, with the old SYS in the store and loaded. Before the manual-steps outcome, the normal Setup run with MIDI B copied the media, then failed store verification and exited 2. SetupCopyOEMInf with SP_COPY_NOOVERWRITE can return the existing OEM name on ERROR_FILE_EXISTS. Verification compares the stored members to B and rejects the old SYS. | Existing owned OEM name returned by the stage call, byte-identical OEM and store INFs, and differing SYS files. Check present and absent devices and a repeat run. |

For the shared Vista-through-10 release-row apply, report manual steps
when Windows returns the bound OEM package and Setup can verify the
identical INF and differing SYS. Keep earlier media and the binding.
Print one line (its text is in the draft register) directing the user to Device Manager's Update Driver
with the package folder. Use the existing manual-steps outcome (exit 4
when no refusal or failure takes precedence). The result still requires
an update.

Non-forced removal can refuse a bound package, including one used by
an absent device. The core restage journal identifies its own INF slots
and reinstall plan. The generic release-row path has no equivalent
recovery after removal or interruption. Automatic replacement would
need a release-row journal and a verified recovery plan for every device
using the OEM package, so use the manual route in this change
(maintainers). The same mechanism continues to stage different INFs.
A read failure that cannot establish the identical-INF case keeps its
existing verification failure. The manual route is owed a guest reading.

## Rebinding models installed by hand

| Finding | Disposition | Verification |
|---|---|---|
| Vista x86 MIDI with a different INF and newer SYS | Use the staged package's class list when its compatible list is empty (maintainers). The single Vista x86 emulator reading staged and verified oem8.inf, then returned ERROR_NO_COMPAT_DRIVERS for the MIDI device on oem5.inf. Setup removed oem8.inf and exited 2. At 864fadb88, engine lines 39091-39107 build and select only from the single-INF compatible list. The published rdcumidi.inf lines 42-50 put the USB class ID in the legacy models and offer only RDCUMIDI_BY_HAND on NT 6 and later. | Exercise a different staged INF, an empty compatible list, and unique, ambiguous and empty class lists. Verify the binding, cleanup, restart and manual-steps outcomes. |
| Class node INF path spelling (maintainers) | The second Vista x86 emulator reading on the class-list route stopped with ERROR_INVALID_DATA (0x0000000D) after oem8.inf was staged. That code is what the guard raised when it compared the class node's reported INF path with the staged path text; the log carried neither the failing call nor the two paths, so the match is inferred until the next guest reading. The guard refused a node that the single-INF list had already confined to the staged INF. Setup now logs the difference, with both paths, and keeps the node. A review had flagged the guard and the first triage called it harmless; the guest reading showed it was not. | Exercise a class node that reports the INF under the published name; the host case selects the node, rebinds and logs the difference. |

On Vista through 10, for a present device with a verified owned binding, try
the existing compatible selection first. When the single-INF list has no
node, build a per-device class list from the verified staged store INF.
Check each node's actual install section for the row's associated service.
Prefer a unique match of the bound InfSection and DriverDesc when available.
Otherwise require a sole node for that service. If the class list has no
unambiguous candidate, retain the binding, discard the unused newly staged
package under the existing rules and print one manual-steps line. Install
a selected node through the existing DiInstallDevice call and trust prompt.
The gamepad, NT 5.x, 9x, absent-device and identical-INF paths keep their
selection rules. The pending restart, journal and retirement rules still
apply.

In the 0.1.1.0 media, MIDI is by hand on NT 6 and later. RDC audio has USB ID
models and a manual model on Vista through 8.1, and only the manual model
on 10. Gamepad exposes USB ID models and keeps its separate selection.
Video has USB ID models and is offered by Setup on 2000 and XP. RDC serial
is manual and is offered through XP. CDC rdcucdc.inf has NT USB ID models
and uses usbser. The manufacturer-ID rdcucdcm.inf has empty decorated NT
models. RNDIS, UAS and the NT floppy INF expose USB class IDs and use
separate Setup routes. RDC printer, storage and the UAC1 test row use the
9x image route.

The engine host fixture uses the MIDI legacy USB ID and a decorated by-hand
model, with a changed DriverVer and different SYS. It exercises a unique
service node, a preferred binding among two nodes, ambiguous and empty
lists, and a model that names the service only as a filter. It also checks
the rejected-install diagnostic and cleanup, and an install accepted pending
restart. The class-list route is owed a Vista guest reading. The fixture also reports a class node whose INF is named by another path than the staged one.

The service scan reads direct AddService lines of the node's install section only. A model that takes its associated service through Include and Needs is not counted. The result is the manual-steps outcome, never a wrong binding. The published MIDI and audio INFs declare their services directly.

## Maintainers' decisions on the open choices

1. The manual-steps outcome for a function driver whose INF is byte-identical to the installed one while its driver file differs is accepted for 0.1.2.0 (maintainers). A Vista reading of it is owed in 0.1.3.0; until then it has host tests only.
2. The class fallback counts only direct AddService lines of the node's install section (maintainers). A model that inherits its service through Include and Needs gives the manual-steps outcome.
3. The release-notes line for Vista through 10 upgraders is approved (maintainers) after a wording check of the sentence against the behaviour above. It names the one case that still needs Device Manager.
