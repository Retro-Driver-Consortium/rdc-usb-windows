# 0274 - Release-flavour F6 install readings

Status: Agreed. The maintainers directed the release-flavour install legs (Windows 2000 SP4 and SP3, XP SP3 and XP x64 SP2 onto an internal disk; 2000 SP4 and XP SP3 onto a USB disk).

The requested emulator readings install Windows 2000 from the release F6
image on a blank IDE disk with the F6 rig's USB stick attached, or on the
USB disk itself. The IDE route selects the highlighted unpartitioned row
under the IDE controller and starts the installed system from that disk
with the floppy out and the CD left in its drive (graphical Setup of
Windows 2000 SP3 asks for files from it again after its restart). The existing qemu-flavour USB trace legs keep
their trace checks; like the release legs they now keep the CD attached
in stages 2 to 4, and XP graphical Setup reads its prompts on screen
(section "XP SP3 graphical Setup input"). `tests/guests/f6install/README.md`
lists the media and keyboard of each route and stage.

The offline reading covers the F6 choice and USB keyboard route, the
Setup restart and first desktop, STOP detection and an orderly shutdown.
It reads the run's own system disk after QEMU exits. The SetupAPI evidence
must associate the RDC xHCI driver with the controller and show a completed
install. The driver's hash must match the floppy. On x86, USBD and both HID
helpers must be present. On x64, record their presence as observations.
Keep the evidence and discard temporary disks.
Before creating the run folder, require an explicit F6 choice on the x86
offline routes and locate 7-Zip on PATH or at its default installation
path. The x64 IDE route keeps its default choice. Trace-only runs need
neither an explicit choice nor 7-Zip.
For the USB route the desktop boot from the target disk, with the CD still
attached but not booted, also proves the boot path.

Host tests cover partition-list selection, SetupAPI success and failure,
and the issue 0044 STOP code. Parse and check the queue wrapper locally.
The six named install legs are run separately through the guest queue.

## XP x64 IDE release reading

The F6 install rig takes the XP x64 SP2 IDE route through graphical
Setup and the next start to the desktop. The USB-disk route is outside
this reading for the reason in record 0058, section 6 (question 1253). The release x64 floppy uses
RDCUXHCI and carries no CD files. The rig adds the same WINNT.SIF as on
32-bit XP to the run's copy, with no product key. Text-mode answers
still use USB. In graphical Setup, QEMU's PS/2 keyboard answers the
unsigned-driver prompts (issue 0038) and enters the product key from
the matching media row. The receipt records the PS/2 inputs by purpose
and the number of unsigned-driver answers sent.

The offline reading checks WINDOWS\setupapi.log and the installed
system32\drivers\rdcuxhci.sys against the floppy. It records whether
usbd.sys, hidclass.sys and hidparse.sys are present. The host self-tests
exercise route validation, prompt recognition, keyboard accounting and
the offline verdict. A guest reading is needed to confirm the complete
Setup and desktop sequence.

## XP SP3 graphical Setup input

The XP SP3 rig classifies graphical Setup
prompts using the in-memory OCR used by XP x64. XP SP3 answers the
unsigned-driver dialog with Alt+C and dismisses product-key messages with
Enter, starting with the USB keyboard. The default RDCUXW2K floppy
supplies the HID helpers described in issue 0038.

On the product-key page, the first attempt types the key and presses
Enter. Later attempts clear the fields first. If the page stays the
same apart from its caret after each of the first two USB attempts,
use QEMU PS/2 for the third attempt and record the reason. An unchanged
unsigned-driver dialog after a USB answer may also be answered by PS/2.
If the same product-key message stays open after two USB Enter answers,
use PS/2 Enter and record the fallback. A restart with a recognised
blocking prompt in the last screen sample is NOT READ.
Record each prompt answer's keyboard and count the PS/2 answers in the
offline receipt as evidence. Keep the XP x64 and Windows 2000 paths.
Stop saving graphical Setup frames before the first key attempt and keep
OCR text and key input out of the receipt and logs.

Host self-tests cover classification, keyboard selection, unchanged-page
and changed-page retries, repeated product-key messages, and resets
with a prompt open. Offline preparation tests cover choice validation
and 7-Zip lookup before the run folder is created. Tests also cover the
offline verdict. Confirming the input
path through a full installation requires a guest reading.

## Evidence at a reset and at device completion

On XP SP3 and XP x64, an OCR error leaves the screen unread for the
graphical Setup verdict. Keep a recognised blocking prompt until OCR
identifies another prompt or a later Setup stage on a frame changed beyond
a caret blink. The Windows 2000 screen judge and the keyboard routes keep
their existing rules.

Use each SetupAPI completion as an evidence boundary, including when
more than one device installs under a header. A controller completion
uses its own preceding selection or service, and conflicting selections
or device identities leave its binding unproven. Keep the latest
successful binding per controller instance. An install failure applies
to that device operation. A successful rebind supersedes the earlier
binding even when another device fails under the same header. A successful
NULL-driver install supersedes an earlier binding even if Setup selected
the RDC INF in the same operation.

Host fixtures cover an OCR error on the only frame before a reset, an
empty OCR result after a prompt on an unchanged frame before a reset,
a changed frame with only the Setup header after a prompt, and interleaved
selections, completions and failures including a NULL-driver install after
an RDC INF selection. Re-read the four saved internal-disk SetupAPI logs
to check their evidence counts.

Resolve F6 option IDs from the floppy on both architectures. If supplied,
the package folder's TXTSETUP.OEM must match the floppy byte for byte.
Keep the on-screen confirmation. Host fixtures exercise the floppy
without the package folder and reject stale and byte-different copies
before creating a run folder.
