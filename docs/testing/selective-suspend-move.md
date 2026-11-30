# Selective suspend move (core record 0083)

## Step 1

The Windows executor calls the common xHCI lifecycle and predicates.
Windows reads the same selective suspend setting and provisions its
completion workers before passing readiness to Configure. It retains that
readiness for the second settings read. The initial Read, Commit and
Publish implementations return an empty client set or receipt. The mixed
executor continues to use its existing Windows client slots.

| Check | Reading |
|---|---|
| Arrival | 153 files, 569562 tokens, 1741 permitted regions in 76 files and 143 line rules, 0 differences. The core map covers 20 sources with 299 moved ranges. Arrival self-test 0 failures. |
| WDM build | All four release and qemu images built on x86 and amd64. Warning line counts match the starting images at 270, 272, 0 and 12 respectively. |
| Imports | 12 binaries within their lists in each flavour. The four xHCI images' import sets match their starting images. |
| Surface and state | Each release image takes 350 core names, each qemu image 445. All are allowed. State inventory has 5665 accesses and 1192 distinct fields, 0 outside the part. The amd64 surface was read from native objects built with the image's preprocessor definitions. |
| IRQL, text, arrival hashes, lists and fragments | 1149 functions in 34 files, 0 IRQL or lock gaps. Text, lists and fragments pass. All 300 arrival manifest rows match. |
| Windows host suites | 122 of 123 legs pass. test_csvc has 102 checks on x86 and 105 on amd64 with 0 failures. test_platxhci has one failure in the staging NT source assertion. Running it against the starting sources reproduced the same failure. |
| Settings | The check reports the same 20 findings before and after the move, 17 from the installer and three from boot conversion. |

Guest readings belong to the final split regression run.

## Step 1 follow-up

The worker provisioning comment now assigns publication of the off
switch to the caller. The Windows arrival comparison covers 153 files,
567494 tokens, 1740 permitted regions and 143 line rules with 0
differences. All four WDM images build and match the queue merge's
import sets. The settings check repeats the same 20 findings.

## Step 2

The Windows half translates the presentation chain into ordered
client facts and handles slot claims in Commit. The controller
extension reserves one completion batch for the serialized work pass,
with the existing taken and idle-taken capacities. Publish sends
request completions to the existing workers after unlock. It also
reports a START without a pending power request synchronously at
the same point as before. HcdSuspDelay uses the previous relative
non-alertable delay independent of the controller's cancellation word.

| Check | Reading |
|---|---|
| Arrival | 153 files, 560249 tokens, 1712 permitted regions in 76 files, 143 line rules and 0 differences. The core map has 24 sources, 670 ranges and 2219 edits. The Windows comparator counts 360 moved ranges. |
| WDM build | x86 release and qemu and amd64 release and qemu all linked. The respective warning line counts are 272, 274, 0 and 12. |
| Imports | 13 binaries checked in each flavour. The four xHCI images' import sets match the step 1 follow-up images, with 76, 77, 66 and 67 distinct imports, respectively. |
| Surface and state | 292 core names taken in each release image and 392 in each qemu image, all allowed. The amd64 surface was read from native objects with the image's preprocessor definitions. State scan has 5206 accesses and 1116 distinct fields, with 0 outside the part. |
| IRQL, lists, fragments and text | 1095 functions in 34 files and 0 IRQL or lock gaps. Windows lists, 87 fragments and text pass. |
| Windows host suites | 122 of 123 legs pass. test_csvc has 92 checks on x86 and 95 on amd64 with 0 failures. The one test_platxhci failure matches the merged queue baseline's staging NT source assertion. |
| Settings | The same 20 installer and boot conversion findings reported at the step 1 follow-up. |

No guest readings for this pair. Step 3 audits receipt lifetime and
the Windows settlement paths.

## Step 3 and step 2 follow-up

Read maps the four Windows speed classes explicitly and returns an
empty client set for an unknown class. SettleStale, SettleLatched,
UnlinkLocked and UnlinkFinish continue to own Windows requests. The
adapter suite runs their bodies, Read, Commit, Publish and the done
worker on scheduled kernel fakes. It checks a composite parent's
exclusion, the wake watermark and cancellation, a stale sequence,
a report without a pending request, and one-shot publication. It
stops between claim and publication, removes a PDO while completion
is pending, lets a spare worker complete a second request while the
first is blocked, and checks stale and latched settlement unpowered.
The door wrapper and the mode-4 lifecycle call sites are unchanged.

| Check | Reading |
|---|---|
| Arrival | 153 files, 560255 tokens, 1712 permitted regions in 76 files and 143 line rules, with 0 differences. The arrival self-test has 0 failures. All 300 arrival manifest hashes match. |
| WDM images | All four images linked. Warning line counts for x86 release and qemu and amd64 release and qemu were 272, 274, 0 and 12. |
| Imports | 13 binaries passed per flavour. The four xHCI import sets match step 2 at 76, 77, 66 and 67 distinct imports, respectively. |
| Surface and state | Each release image takes 292 core names and each qemu image takes 392, all listed. State has 5206 accesses and 1116 distinct fields, with 0 outside the part. |
| Host suites | 124 of 125 legs pass. The new bridge has 407 checks and 0 failures on each architecture. The mode-4 suites test_msg4 and test_m4gate have 330 and 266 checks with 0 failures. The one test_platxhci failure matches the step 2 baseline's staging NT source assertion. |
| Altered copies under MSVC 6.0 | All three Windows variants failed as expected. Completing wake inline failed 2 checks, stopping without waiting for the unpublished receipt 4, and mapping unknown speed to Low 2. |
| IRQL, text, lists and fragments | 1095 functions in 34 files with 0 IRQL or lock gaps. The text check covers 1750 files. Windows lists and all 87 fragments pass. |
| Settings | The same 20 installer and boot conversion findings as step 2. |

Guest readings belong to the final split regression set.
