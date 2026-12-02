# 0148. Delete the CM network PDO once

## Defect

A policy change or NHI surprise removal can clear Report while the last
successful BusRelations answer still lists the network PDO. REMOVE in
that interval can delete the PDO before PnP learns it is missing. Keeping
the PDO through that REMOVE can strand it if its platform sends no
second REMOVE. This record amends the CM network PDO line of the survey
in record 0147.

## Lifetime rule

At NHI network initialization, at PASSIVE_LEVEL, RdcuPlatIsNt gates
RdcuCoexNtMajor. A readable NT major of 5 or later selects final REMOVE.
Windows 98 SE and ME, Windows 95 and NT 3.1 to 4.0 under rdc-winwdm, and
an unreadable NT version use the later-answer rule. The path and x86
code selector in rdcuplat.c identify an NT kernel. A WDMHOST.SYS client
on NT also satisfies this test. RdcuCoexNtMajor reads the underlying NT
registry version. The supported rdc-winwdm NT host is installed on NT
3.1 to 4.0. On Windows 2000 the kit offers native-stack supplements and
does not install WDMHOST.SYS (rdc-winwdm, src/installer/desktop.nsi and
setup_level_data.nsh). The host loader itself has no NT 5.x version
rejection in its startup path. A manually installed host on NT 5.x is
outside this rule's supported configurations and would select final
REMOVE if the registry version is readable.

While the NHI owns the PDO, REMOVE keeps a reported PDO until a
successful BusRelations answer actually omits it. The lower driver's
returned list decides omission. Omission retires the PDO under PdoLock.
On native NT 5 and later, a REMOVE after omission unlinks it and
deletes it if rundown succeeds.
On the later-answer path, REMOVE completes before publishing its
completion under the PDO lock. START invalidates the completion mark
under the same lock, even if the PDO gate cannot be entered.
Omission or REMOVE requests a follow-up query when it observes both
conditions. A later query can reap the PDO if it starts with both
conditions met, succeeds without returning the PDO, and the same
completion mark still holds when it unlinks the PDO under PdoLock.
On Windows 98 SE and ME, this assumes that trailing CONFIGMG relations
and ID requests for the old PDO finish before the later answer reaps it.
Guest proof requires the ordering trace described below. The same
later-answer rule handles rdc-winwdm's NT host, which can release its
devnode without a second REMOVE after omission.

A lower driver can return a retired PDO again, and PnP can then send it
START. START clears the old completion mark, while CM keeps the slot
retired. CM contributes neither that PDO nor a replacement to
BusRelations while the slot is occupied. The lower driver can still
return the old PDO. When a later answer omits it, the new REMOVE
completes and requests a follow-up query. A successful omitting
follow-up can then unlink and delete it once.

The reaper waits for rundown with the gate open. It takes PdoLock and
then the PDO lock to check the completion mark and the holds. An
interface client that copies the table already holds a reference.
Fresh interface grants, including the Windows 98 SE and ME fallback,
rely on PnP and miniport initialization ordering around the completed
REMOVE and the later query. The PDO's Lock serializes gate users.
The reaper closes the gate and unlinks the PDO in that hold. If START
invalidates the mark before unlink, or a hold outlasts the wait or arrives before
closing, the reaper leaves the gate open. A timeout followed by idle
is a known bounded leak of one retired PDO per affected NHI. Even when
the hold drains, the PDO stays linked with its gate open. A subsequent
BusRelations query or NHI teardown can try to release it. The timeout
sends no invalidation, since a held reference could cause repeated
queries and waits. Successful later-answer rundown clears the retired
slot before deletion and requests a replacement if policy wants one.

Native final REMOVE clears Retired and can request a replacement
before waiting for interface references. The gate is closed and its
users are drained first. If an interface reference outlasts the wait,
the unlinked PDO stays allocated. The last interface release only drops
the reference, and later BusRelations and NHI teardown have no slot
from which to find the PDO. This is a known bounded end-state of one
unreleased PDO per timed-out final REMOVE, inherited from the 0.1.2.0
base (src/wdm/cm/rdcu_cm_net.c:1377-1400, :2121-2131 and :2422-2488;
base :1366-1389, :2027-2037 and :2274-2308). The allocation is retained
rather than deleted under a held interface reference.
The existing interlocked delete claim, NHI teardown and interface
rundown rules still apply. NHI removal can release already-removed
children after rundown and orphan the others. An already-orphaned
reported PDO on the later-answer path has no NHI relations query to
release it. This is a known bounded leak of one reported network PDO per
affected NHI teardown on Windows 98 SE, ME and other later-answer hosts
(src/wdm/cm/rdcu_cm_net.c, CmNetPdoPnp, final REMOVE guard). The
networking interface, report policy and NHI hardware operations stay as
before.

xHCI98: same gap. The interlocked claim in cmNetDelete
(src/cm/cm_net.c:1886-1892) limits deletion to one call. Its REMOVE arm
(src/cm/cm_net.c:2067-2138) can delete a Report-off PDO before omission
(the keep decision is at lines 2093-2108). The network PDO has no later
relations deferral on Windows 98 SE. The CM follows the deferral that
xHCI98 applies to its other PDOs in src/hcd_pdo.c:470-545.

## Verification

The host suite drives the CM dispatch paths for native NT 5 and later,
NT 4.0 under rdc-winwdm, Windows 98 SE and ME, and an unreadable NT
version. Exercise REMOVE before and after omission, unsuccessful and
non-omitting answers, START during REMOVE completion and after a
re-listing, rundown timeout followed by idle or retry, unlink before
once-only deletion, platform selection and an unreadable NT version
during initialization, replacement invalidation and orphan handling.
Check reference balance when the follow-up answer fails or still lists
the child, and check a further omission after the reap. Inject START and a new gate user at the final rundown check.
Build the CM at both widths and check its imports.

The guest verification procedure uses a bound network child on
Windows 98 SE and Windows XP. Exercise Safely Remove or disable, unplug,
replug and repeat. For the Windows 98 SE ordering assumption, trace the
retired PDO's identity across REMOVE completion, the first successful omission,
the separate successful omitting query and the delete. Capture entry
and completion of trailing QueryId and PDO relations requests, and
check that all finish before the reap and that no request enters after
it. Check that the old devnode leaves and the child returns on replug.
Repeat on XP with Driver Verifier.
Record the package and driver SHA-256 values for each guest run.

## Guest proof

The host suite exercises the retire logic (maintainers). It does not
show Windows PnP ordering. A successful BusRelations answer from a
living NHI omits a previously reported network PDO and retires it under
PdoLock. Native NT reaps it on final REMOVE if rundown succeeds. The
later-answer path reaps it after REMOVE has completed and a separate
successful answer omits it. In the guest runs, the available
stimuli, NHI disable/enable and NHI surprise removal, both removed the
whole NHI stack. No omitting answer came from a living NHI, and the
guest log contains no `cm.net.pdo.retired` entry. The rig has no way to
force a resource rebalance on the same NHI. In
`src/wdm/cm/rdcu_cm_nhi.c:4864-4911`, surprise removal calls CmNetGone
and final REMOVE calls CmNetRemove. The former clears Report and the
latter unlinks the child slots
(`src/wdm/cm/rdcu_cm_net.c:1885-1891` and `:2218-2237`). The retirement
trace comes from the successful omission in CmNetBusRelations
(`src/wdm/cm/rdcu_cm_net.c:2055-2075`).

In `tests/host/test_cm_pdo_lifetime.c`, the `remove_then_omit` group
checks that early REMOVE and a failed answer keep the reported
PDO, successful omission retires it, native NT waits for final REMOVE,
and the later-answer platforms reap once after rundown without a second
REMOVE. The lower-answer checks show that returning the PDO
keeps it current, stripping it retires it, and REMOVE during omission
requires a separate query. The 98/ME follow-up group requires
completed REMOVE and rejects failed or still-listing answers before a
successful omitting answer reaps the PDO. The restart and rundown groups
cover timeout and idle, re-listing and fresh REMOVE after
START, a stale completion mark, a late gate user, and once-only deletion.

Two revisions of the host suite caught all 15 mutations on both x86
and amd64. Every mutated run failed an assertion. The earlier suite
caught skipped propagation of the final-REMOVE rule
to the PDO, skipped native replacement invalidation, skipped START
epoch update, skipped final gate-user check, skipped rundown wait,
and premature deletion of a reported orphan. The later suite caught
replacement while the retired slot was occupied, ignoring a fresh
REMOVE, leaking reap references on failed, still-listing or
allocation-failed answers, retrying after timeout, restoring the slot
after deletion, bypassing the deleted-PDO guard, and selecting final
REMOVE after a failed NT version read.

The expanded suite passed 1,325 checks per width with no skips. It
observes the reap reference during the lower answer or failed allocation
and checks that every path balances it. It checks REMOVE publication
against each IRP's completion, teardown of current and retired PDOs,
and reaping after a fresh REMOVE following an invalidated one. On each
width, nine targeted mutants failed the expected assertions. Making
the CM extractor unconditional again also failed the EHCI-only staging
check for absence of the generated CM fixture.

Windows 98 SE and ME have no guest proof of the later-answer path
(maintainers). The reap assumes that no PnP IRP reaches the old PDO
after the follow-up relations answer. That assumption remains unproven.
Only the host suite exercises it, using a synthetic PnP sequence. The CM
guest rig provides the USB4 emulator host only on q35. Its Windows 98 SE
image was set up on i440fx and stops on q35 with fatal exception 06 before
the desktop with both AHCI and PIIX3 IDE. The i440fx boot control has no
USB4 host. ME has the same q35-only USB4 host constraint in this rig and
no guest proof of that ordering.

See the [Windows XP guest readings](../testing/cm-network-pdo-guest.md)
and [issue 0070](../issues/0070-cm-nhi-removal-keeps-dma-adapter.md)
for the separate DMA adapter failure under Driver Verifier.
