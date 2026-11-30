# 0096 - Find the RDC driver disk and answer the 9x restart prompt

Status: Agreed under the maintainers' standing instruction.

The task 4.7-R UAS reading in rdc-usb-function-drivers staged the host
package in C:\RDCUSB. The 98 SE wizard skipped rdcuxhci.sys when the
watcher exhausted its copy paths. During the same boot, the restart
prompt was treated as a copy prompt, leaving the boot at its deadline.

Offer C:\RDCUSB first in run_e0.py's shared 9x copy path list, before the
existing package and Windows paths, including the CAB fallback. In
screens.py let the 9x watcher identify the System Settings Change title
before looking for a white copy field. Share the title fingerprint and
region with rig98. Answer the restart with Enter for the focused Yes in
the install boot and Alt+N once the reading begins. Keep the stable-screen
requirement, the other dialogs' answers and the default classification
for callers that walk the dialogs themselves.

Check the directory order through the existing matrix host test. Extend
the screen host test with a restart box in front of a white field and
verify both phases, including Enter on the install restart when other
questions take Alt+N. The saved 98 SE screen replay has no recorded test
command and is not counted as a test here.
A new guest reading is needed to measure driver start and UAS binding.

## Insert Disk acknowledgment

In the next 98 SE reading, the Insert Disk box sat over the wizard. The
white-field search reached a white line below the box and treated it as
a file-copy prompt. The first path, C:\RDCUSB, was spent on the OK-only
box. Setup had already copied rdcuxhci.sys into that folder.

Recognize the Insert Disk title in the watcher before looking for a copy
field. Press Enter without advancing the copy path. The host check puts
a white line behind the box and then presents the Copying Files dialog
to verify that it receives C:\RDCUSB first, even when other questions
take Alt+N.

## Insert Disk file location on 98 SE

The Windows source prompt for usbd.sys in task 11.27 uses the same
Insert Disk title as the acknowledgement. The first rule used a
420-pixel minimum and two white rows. The frame and field checks below
replace that width rule.
Keep the stable-screen check and the Enter answer for the acknowledgement.

For a NUSB matrix leg with the 98 SE CD attached, give the source
dialog E:\WIN98, as in the first 9x controller reading, without
spending a turn from the ordinary copy directory list. Log the
directory and the saved screen. When the caller supplies no dedicated
media directory, use its normal copy directory list. Keep the
installer's Windows file copy and the other dialog answers. The watcher
continues answering stable prompts until the existing run deadline so
that Setup can ask for another file through a visually identical dialog.
If Setup keeps rejecting the directory, the saved screens and logged
attempts show where the run stalled.

The host screen check presents both windows with the same title and
verifies the acknowledgement, the path and Enter on the source
dialog, and the first path on a subsequent ordinary copy dialog. It
also checks an acknowledgement over a white background field, a source
field with its second white row one pixel short, and a white list box.
Replay of saved prompts from the blocked legs is a separate manual check.
A new guest reading is needed to observe the file copy and subsequent
installer steps.

## 98 SE source prompts and controller cycling

The ks.sys source prompt has a 375-pixel title run. Distinguish it
from the Insert Disk acknowledgment by matching the path combo box
inside the active frame. Require a run of 120 white pixels above and
below the path text with non-white borders outside the field. The lower
white rows end three rows below the lower sample. Keep ordinary driver
copy turns and the Enter answer for the acknowledgment.

For 98 SE matrix readings with a CD supplied, start with E:\WIN98,
where the CD follows the matrix payload on the recorded 98 SE base. Use
the first drive the poller reports holding the WIN98 CABs.
Use the ordinary staging and local CAB directories without a CD and on
ME. The ME OEM CD uses WIN9X (the BASE2.CAB entries in
docs/gap-analysis/user-exports-files.csv). Dedicated ME CD prompt
handling still needs a saved-screen replay or guest reading.

With test audio staged, poll for both audio nodes to start and for
ks.sys to be present before disabling the controller. Allow twelve
10-second waits and record what is pending and the device tree at the
deadline. Proceed through disable, enable, remove and rescan while the
watcher continues to answer source prompts. This allows re-enumeration
to advance setup. After rescan, give a pending install the same settling
interval. Record a fixture failure and the
saved screen if the watcher has tried at least twice to answer Windows
source prompts during that interval and a source prompt is still open
at the deadline. Keep the fixture diagnostic with the check results.
A completed reading with a failed guest check or a stick readback
checksum mismatch exits 2. An incomplete reading exits 1 unless the
active run stopped on the older fixture-only abort. Use exit 3 when the
fixture is the only failure. The aggregate exits 1 if any reading fails
or is incomplete for another reason, or if a requested base is missing.
Record missing files and unstarted nodes separately. Keep the
audio-free control with the test audio package left out. In a paired
verdict, show either reading's fixture diagnostic. A fixture-only
reading or one stopped by the older fixture abort leaves the pair
not decided. Compare the completed reading's other failures as usual.

Run the screen and matrix host checks, covering the synthetic dialogs,
CD present and absent on 98 SE and ME, the audio setup paths, and fixture
diagnostics alongside failed checks and incomplete readings. Check
that a second CD report cannot replace the first and that the paired
verdict shows fixture diagnostics for legacy and completed records. An audio-present
guest reading is still owed to establish when setup settles and whether
the post-enable and post-rescan I/O succeeds. Read the audio-free
control on the same base.
