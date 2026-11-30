# Record 0082: the readers' pair Q1

The Windows half of core record 0082 Q1, based at Windows
`b705f64e6ddae71a8ccd679fbd763ce8028eeb7c`, built against the changed
core working tree based at `27ddb7da7b4482f722ec2cb8e46470887c4941dd`.
The core's record of the same name gives the move and host vectors.
These changes are uncommitted. No guest or real-controller reading was
made; the lane owns the final combined guest regressions.

HcdQuirkStart keeps raw non-MSI setting reads, then hands the core and
cached early identity by value to HcdQuirkStartRun. The moved revision,
matching, notes, publication, ASMedia write and stream decision have one
portable implementation. HcdCtlStartValues keeps tolerance and firmware.
Its old hcdStreamDeqApplies call is gone. The new HcdCtlStartStreamHook
runs the existing injection milestone in QEMU and mirrors its resulting
stream decision; release does nothing. All functions retain explicit
IRQL and lock statements. The door is unchanged.

The three old note/publication/ASMedia call regions at pinned quirk lines
464, 466 and 467 are removed because that suffix is now core-owned.
Three new regions are in the branch fragment. The existing start-values
region changes in place. Field-move groups 1, 2 and 4 lose respectively
1, 1 and 3 retained source sites in hcd_ctl.c. Two manifest hashes are
refreshed in the branch fragment. The comparison's Moves reader now
loads the core map with the core root, so its fragments are gathered.

| Reading | Observed result |
|---|---|
| arrival-wdm check | 160 files, 587168 code tokens, 1428 regions in 79 files, 143 line rules, 0 differences; 15 move sources, 3 whole moves, 228 moved ranges |
| arrival-wdm self-test | 0 failures |
| build-wdm.ps1, default four images | x86 release 571709 bytes; x86 QEMU 669325; amd64 release 625152; amd64 QEMU 1214464; all built, exit 0 |
| Supplemental native amd64 objects | both flavours built with FORCENATIVEOBJECT=1 for symbol inventories; the default output images above were retained |
| Imports, release and QEMU | 12 binaries in each flavour, each within its import list; rdcuxhci: x86 76/77, amd64 66/67 imports |
| Remaining Windows host suites | 114 legs passed, 0 failed, rebuilt with run-host-tests.ps1 |
| Settings | 194 settings, each written or exempted and documented; 2 not-arrived names, 31 data-name sites |
| IRQL check | 33 files, 1202 functions, 0 missing IRQL tags, 0 missing lock statements, 0 gaps |
| Surface, each flavour/width | 51 driver objects, 67 core objects; release 393 names, QEMU 484; 0 names outside contract plus part list |
| State inventory and part check | 33 files, 6336 accesses, 1401 distinct pairs, 0 outside the part; regenerated core lists hold 459 entries and 796 state rows |
| Fragments and text | 35 fragments across 11 shared lists, all gather; 1594 text files, 0 faults |

The state and surface self-tests required temporary directories with
inherited parent permissions: restrictive automatically created directories
could not create children under the sandbox. With inherited permissions,
all state cases (139 access, 20 list, 6 part-list, 1 header), the surface
self-test and arrival self-test passed; no assertions were skipped.

Git refused the core index lock. The pair is left for the lane to commit:
core first, then this tree after core.commit is changed from the base
above to the new core Q1 commit. The four-image build warned that the core
working tree differed from its base pin and built those files. This is
not evidence for a committed Q1 pin. Q2-Q4 remain unstarted. Other
repositories' pinned-host builds were outside the authorized worktrees
and were not run.
