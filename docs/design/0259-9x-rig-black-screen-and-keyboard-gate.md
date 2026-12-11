# 0259. Detect stalled black screens and recognise the 98 SE poller desktop

Status: agreed for the directed guest rig correction.

The shared watcher starts with black-screen checking disabled. The E0
leg and the matrix repeat start arm it for 9x after the E0 BOOT line.
The E0 POWEROFF marker takes priority over the screen check. The check
stays suspended after a restart request until the next start.

After 300 seconds of continuous all-black captures, send a QMP relative
pointer move of +1 and then -1 on the horizontal axis, wait two seconds
and capture again. This gives a screen saver or monitor blanking a
chance to clear without sending a key. A visible frame, failed capture
or failed probe clears the interval.
The watcher logs each clear at the deadline. The leg deadline still ends a
reading that stays black. If the confirmation frame is still all black,
keep it and return a guest fault. The confirmation frame is used only for the black-screen check.

Keep the exact desktop and Run window gates. For USB-console Win+R
only, also accept the two captured 98 SE poller desktop states from the
control reading. Keep the original clock exclusion and recognise the
captured arrow at a different position by its black and white pixels.
The rest of each frame must match its reference, including the poller
button, tray and the label under any transparent part of the cursor.

Replay the ME black capture with a monotonic fake clock, interruptions,
both wake probe outcomes and a requested restart. A fresh watcher
ignores black captures. Exercise power-off at the deadline in both E0
and the matrix repeat start. Replay the four distinct
withheld desktop captures, verify Win+R is sent through the USB console,
and reject changes outside the cursor and clock, including altered
cursor pixels and unexpected windows. Exercise both 98 SE exception
heads at the four positions found in record 0258 and one row beyond
each bound.

## Base image settings

Read `w98se-nonusb.qcow2` and `winme-stock-base.qcow2` with
`qemu-img convert -f qcow2 -O raw <base> <scratch-copy>`. Use
`7z x -so <scratch-copy> WINDOWS/<file>` to read the INI files, answer
file and CREG hives. These are offline settings from the base copies.

| Setting | Windows 98 SE | Windows Me |
|---|---|---|
| `SYSTEM.INI` [boot] `SCRNSAVE.EXE` | Absent | Absent |
| `CONTROL.INI` [screen saver] | Section absent | Section absent |
| `USER.DAT` `.DEFAULT\Control Panel\Desktop` `ScreenSaveTimeOut` | `840` seconds | `840` seconds |
| Same key, `ScreenSaveActive` | Absent | Absent |
| Same key, `ScreenSaveLowPowerActive` and `ScreenSavePowerOffActive` | Both absent | Both `0` |
| `USER.DAT` `.DEFAULT\Control Panel\PowerCfg` `CurrentPowerPolicy` | `3` (Always On) | `0` (Home/Office Desk) |
| Selected `PowerPolicies\<id>\Policies` video timeout, AC / DC | `900` / `120` seconds | `900` / `180` seconds |

The video timeouts are the little-endian DWORDs at offsets 56 and 60 of
the selected user policy's 80-byte `Policies` value, the
`VideoTimeoutAc` and `VideoTimeoutDc` fields of `USER_POWER_POLICY` in
`powrprof.h`. The matching machine policies in `SYSTEM.DAT` are under
`Software\Microsoft\Windows\CurrentVersion\Controls Folder\PowerCfg`.
The 98 SE `WINDOWS\MSBATCH.INF` and the four available msi0e2 stage
`MSI.REG` files have no screen-saver or monitor-power settings. No
install answer file was found in the Me base.

Both bases have a configured monitor timeout. The offline readings
cannot establish whether a monitor timeout caused the retained black
frame. The wake probe checks the guest's response at the deadline.

## Retained captures

The ME control's final PNG and scratch PPM have identical 640 by 480
RGB pixels. The four 98 SE PNGs come from the two rejected attempts
per check. Each pair is byte-identical. The retained PNG hashes are:

| Fixture | Control capture | SHA-256 |
|---|---|---|
| ctrl-me2-last.png | Final ME capture | 9347fe86f6b448518e30d671057b4ece3e7f2cf3906488168f63736a4c990bc0 |
| desktop-98se-poller-tray.png | b2-w050 | 8dec50c4ca14631539c8174bd552ac95894b5672666c23cfeae2d40015eb6c29 |
| desktop-98se-poller-rescan.png | b2-w077 | f29740e8d3c4832c24592e0eb1a2dd4da893460419377dc7c8edc60f71faea79 |
| desktop-98se-poller-focused.png | b4-w008 | 8f5970a369b96cb8cd7ade9d0d5eaec024d670bda5f1e363b58ffaa5c00af793 |
| desktop-98se-poller-im4.png | b5-w009 | 7ef6b0f368e808b770c492aa0c3b91ea55939feef1f2808aec2757f07d2377bb |


## Setup desktop recovery

Keep the settled wait before the first XP and XP x64 command. A plain XP
desktop matches the existing fingerprint in the keyboard and realdev
setup captures. Add setup fingerprints for the clear XP desktop with
its shifted tray, the clear XP x64 desktop and the two captured Found
New Hardware failure balloons. Check the balloon text and position
when a balloon persists past the wait.

At 98 SE setup readiness and setup Run, omit the small box around the
nusb33e.exe icon and its label on the win98-clean desktop. Compare the
remaining pixels with the captured desktop, keeping the usual clock
exclusion and the 40-second readiness interval.

On Windows 2000, confirm the active System Settings Change prompt twice
and answer No with Alt+N. Open Run over the active QEMU VVFAT (D:)
Explorer window once its frame, title, address and surrounding desktop
match. Its file pane varies by payload. Check the Run dialog before
sending any command text.

Replay the retained captures and verify the order of the setup keys,
including a changed restart prompt, the still-open prompt and a Run
dialog that never opens. Refuse changed balloon pixels, wizards and
changes outside the 98 SE icon box. The ordinary desktop and USB-console
gates use their existing fingerprints.

The captures are in `tests/guests/rigcore/corpus/`.

| Fixture | SHA-256 |
|---|---|
| rig6-2000-explorer.png | 5b3ec61551e50010cafe10305bbbd80c4ddad2cd90af5cf7beb22731988942d7 |
| rig6-2000-restart.png | d396316be3a4e5f8ccbabe16edc21379b68da4ebf40b5f6b030e683b456038b2 |
| rig6-2000-wizard.png | b8d5209c3707e5613d833d13817e3dc44f1e34643b56feb294ece089b7245569 |
| rig6-98se-icon.png | 27c13d0e6259959ea36bd64a7aadc33f67325941435875ed15ea58a23c0cb878 |
| rig6-98se-wizard.png | d234ea930125e2e370b4d997d94103cf087b8b12ea8d1254a484bd288e7530ad |
| rig6-xp-balloon.png | fb9bda2369d91d015d02899f6a1aaea83feb4d93fb734766d3ef282a0aa95860 |
| rig6-xp-clear.png | 5b616c7f47fb6ee3065e9aa6a5c1e5572912beec9ad027fcdef3f979cc770865 |
| rig6-xp-kbd.png | bfafb8cbe92fe2936ae47102bb3f3456525387f39116bc9ddb75998d498a79ec |
| rig6-xp-setup-clear.png | fc5101cb51283333344f6ef8be58e903f5e469092da89c447d1052354e095525 |
| rig6-xp-wizard.png | 788ecaeba59083a0670907555f0927813c233dd776e45b4cf85b74278bc14106 |
| rig6-xp64-balloon.png | c696bae133c0cfa986c07008dcceff3984eba072b20530d93596fccf07ee8f79 |
| rig6-xp64-clear.png | fab3539b2e13584eab02875b301f8faef2c499456a7f55d7148adcd5b1998777 |


## Windows 2000 setup media message

After the existing settled wait, match the active "D:\ is not accessible.
This folder has been moved or removed." message and the surrounding
800 by 600 desktop, omitting the usual clock area. Send Enter for OK,
wait three seconds, and capture again. Allow three dismissals per setup
boot. If the message persists, withhold Run and skip the usual Escape
between command attempts while this message is still visible.

Require the existing desktop or Explorer match before opening Run,
then the existing Run dialog match before typing. Try D: and then E:
as before. Replay the retained dialog, changed pixels, and the retry
limit. The ordinary desktop and USB-console gates are unchanged.

The box 3 capture is `tests/guests/rigcore/corpus/rig7-2000-d-not-accessible.png`
(SHA-256 `07652bf13b7f0ba6aaed8d2cd6a2efc16554c3596d5d537747c706a53b884de5`).


## XP USB tray desktops

For the Run gate, compare the XP and XP x64 desktops with the captured
USB tray icon pixel for pixel, omitting the clock text. Restore the
wallpaper behind the captured pointer from XP b2-w042 and from the
XP x64 wallpaper patch at (640,399) in the wifi-amd64door xp64-watch.png
capture. Permit one copy of the captured arrow and its shadow over
the wallpaper. Check the tray, taskbar, and desktop icons exactly.

Replay the four XP captures and the ordinary XP x64 frame. XP x64
b2-w008 duplicates b2-w007. Reject the error dialogs from b2-w037 and
b2-w047, which b2-w038 and b2-w048 duplicate, and reject balloons,
wizards, Run, and changes to the pointer or the desktop.

| Fixture | SHA-256 |
|---|---|
| rig8-xp-b2-w010.png | 75ecf69a175ddb89b37ed61af53dfae66643d15d07e51220eff7acea76e55bfd |
| rig8-xp-b2-w042.png | e03b5e522a63d6a03ae507b35f367312341a0381d6a31418919d31faf57d15a0 |
| rig8-xp-b2-w068.png | bbd08fe54dd9f47a4d75f1575396d45d1e4b357c366813bafe460afdd22185da |
| rig8-xp-b3-w017.png | 260b70fb1e40520f70459b940bf604aa000eb151098c3e1869f4eeff0b3108e5 |
| rig8-xp64-b2-w007.png | 80b5eaf5556b713d1165f184de1e5df45bef51e9a10fdc3bd12938b0b5672217 |
| rig8-xp64-b2-w037.png | 3f707e39953f0c16cc3d435c10f59da66ccf57f72f17883436bf9ce2c97c1609 |
| rig8-xp64-b2-w047.png | 5097a7277f009c1b99c1a71af0b39c48e5f71cf933a2b6b75da0fa23ad9f7a6e |
| rig8-xp64-wallpaper.png | d7132f62bac5f30aabd0390b50b3290a9a1f86f8ccebc1aaa1fb08ca563755f4 |


## Ordinary desktop differences

For 98 SE, Windows 2000, XP and XP x64, compare the captured desktop
outside the system tray, the bounded left-column icon and label boxes,
and one verified arrow. Require the icons and their label strokes to
remain visible inside the icon boxes. Keep the 98 SE nusb33e.exe box and
add a separate reference for the blue Windows 98 wallpaper. Keep the
taskbar left of each tray and the rest of the desktop pixel-exact.

Use these matches for setup and Run, including the 98 SE USB console.
Wait for a 98 SE repaint before setup input and shutdown. Keep the matrix
readiness interval and the existing checks for Run and known setup modals.
Replay the retained rig9 captures and altered frames with a dialog, a
taskbar button and a missing icon.


## Windows 2000 keyboard Run and NT 5.x driver evidence

Extend the 800 by 600 tray allowance to the left edge of the USB tray.
Confirm the Windows 2000 restart prompt twice and use PS/2 Alt+N before
checking the desktop again. Share the three-dismissal limit across Run
attempts on each boot. The keyboard check clears the prompt before using
the USB console, which still requires a fresh desktop match for Win+R.
Replay both tray captures, the restart prompt and changed pixels. Keep
the XP x64 Wrong Volume dialog refused.

Record the NT 5.x SetupAPI logs, OEM INF and CatRoot2 file names, and
machine driver-signing policy at phase 2 end and phase 3 start. Check
the batch commands and their placement offline. Keep the NT 6 and
later log captures and the verdict rules.

## NT 5.x x64 certificate and 98 SE source prompt

In matrix phase 0 on NT 5.x, import the staged test certificate into the
machine Root and TrustedPublisher stores before phase 1. Use native
system32 certutil when present. When it is absent, silently import
E0DATA\CERT.REG with the native Windows-directory regedit and check the
Blob bytes in both stores against the staged file. The XP x64 profile uses the script logon
bootstrap so that cmd, regedit and the readback run in the native view.
Guard the NT 5.x path against a WOW64 command shell. On x86, run phase 0
when the selected package carries a certificate. Keep the bcdedit and
cold-start path on later x64 systems.

Stage the REGEDIT4 file from the same public certificate selected by
MLEG.CMD, either PKG\rdcutest.cer or X98\nt-x64\xhci98-test.cer.
The machine SystemCertificates key names the certificate by uppercase
SHA-1. The Blob follows the property stream emitted by Windows CryptoAPI
CertSerializeCertificateStoreElement. The SHA-1 hash (property 3) and the
encoded certificate (property 0x20) each have a little-endian DWORD
property ID, a DWORD 1, a DWORD data length, and the data. Accept a PEM certificate with a UTF-8 BOM or surrounding whitespace.
The offline test parses both stores' blobs back to the certificate and
checks the property layout against Windows CryptoAPI on a Windows host.
Run MCERT.VBS in parse mode against the generated file on the host to
check both extracted key paths and Blob bytes without a registry import. Report the
two store results on COM1 and keep the output in CERT.TXT.

Find the active 98 SE usbd.sys source prompt by its window pixels at
any position, excluding the editable path text. Confirm the prompt,
then offer, one at a time, the package medium folder when set and each
folder of the watcher's copy list (Windows' own driver and cab folders),
typing each path into the Copy files from box. Enter alone only retries the
proposed path, which has no Windows 98 CD. After the last folder press Skip
File once and log USBD-SKIP, noting that class drivers needing the system
usbd.sys may fail; Cancel stays untouched. The prompt's second form (after OK
on a path with no file) is a template of its own. After the prompt was
answered, 40 consecutive looks with no recognised screen raise
USBD-PROMPT-STUCK so the run fails at once. The watcher keeps what it did
(typed paths, skipped) in usbd_copy_events. Recheck the active dialog before each typing key.
Replay the simple Insert Disk prompt, both source
captures, a moved and an altered prompt, and the DOS cursor frame.
Keep the DOS cursor frame outside the keyboard gates. Check the phase 0
batch branch offline.


## Source prompt evidence

The E0 result keeps the observed usbd.sys prompt state and its ordered
events across starts. A completed path submission is distinct from an
accepted path. The retry screen invalidates a pending submission. A
subsequent recognised wizard, copy, restart or 98 SE desktop screen
confirms that Setup moved past the prompt. Skip File is recorded after
its key is sent. An interrupted edit leaves no typed-path event and the
same path can be retried. A recognised desktop clears the unmatched-look
counter. Before phase 1 calls the installer, the E0 and matrix batch legs
check SYSTEM and SYSTEM32\DRIVERS under WINDIR for USBD.SYS and report yes
if either contains it. The result reads that COM1 line across starts and
uses unknown when the line is absent.

Replay a run with no prompt, a prompt before any input, a rejected path,
a confirmed transition, a skip and an edit interrupted by another frame.
Check that the result keeps observations from earlier starts and reads
the pre-install yes and no lines. Check resume with records that lack
prompt fields.


Each source prompt gets its own sequence of paths. Reset that sequence
when a recognised follow-on screen confirms an accepted path or a
skipped prompt has closed. Keep the recorded status and events across
prompts and starts. After Skip File on the path-error form, a return to
the initial form also confirms that the skipped prompt closed. Repeated
looks at the same prompt form cannot establish a new prompt. Treat the
confirmed desktop as idle in the setup watcher and when checking whether
to Escape a wizard. Replay a second prompt after acceptance and directly
after Skip File, and repeat finalisation without adding the same events
again.

If the NT 5.x control medium lacks its selected certificate, record
failed store results and the missing path before phase 1. An unsigned
native x86 package still skips phase 0. Log the START status for the
regedit invocation and use MCERT.VBS readback for the store results.
Check the phase 0 branches and both 9x batch files' CRLF endings offline.


## Copying Files source dialogs

The active Copying Files title, Copy files from label and combo-box edge
identify a source prompt at any screen position. The layout match leaves
the message body and editable path outside the match. The existing wide
usbd.sys templates take priority. When the Copying Files layout matches,
check the first message line for the narrow usbd.sys forms and route
them through the same source and verdict handling. This lets the
source path and later instruction lines change without losing the
usbd.sys evidence. Read the error prefix below that line to record a
rejection and distinguish a return to the initial form after Skip File.
The copy corpus
has two error wordings, "Setup could not find a file on the specified
path" and "Setup had trouble copying a file." Both start with the same
regular-weight "Setup" glyphs in the instruction region. Match that
prefix on the narrow usbd.sys form, after verifying its layout and file
identity. Keep the existing wide retry match for the bold form.

In the 98 SE xHCI98 decisions corpus, the x4s b2-w007 capture names
xhci98.sys and b2-w009 names usbd.sys. The b2-w010 path-error capture
keeps the b2-w009 first-line fingerprint. Its crop is
`tests/guests/rigcore/corpus/98se-narrow-usbd-retry.png` with SHA-256
`5b110c6df30ecbb86d6c69a71e27387b3b15c3a23a511126de1fec00ce6a558b`.
Recompute the 60 recorded first-line hashes at the origins returned by
the layout matcher. The corpus has 40 Copying Files, 16 New Hardware
Found, three Insert Disk source and one wide usbd.sys fingerprint.

The New Hardware Found package prompt and generic legacy copy prompts
start with the copy list. The recognised Copying Files layout and
Insert Disk source dialogs try the setup medium first, then the copy
list. Offer each distinct folder once per prompt. The modal watcher
rechecks the dialog before each typing key. After the folders are
exhausted, send Skip File once only for a fingerprinted file on the
Windows setup media allowlist. The smoke r2 b2-w056 Copying Files
fingerprint identifies ks.sys, which is already on the allowlist.
The Windows 98 SE and Windows Me setup
cabinets both list hidclass.sys, isapnp.vxd, ks.sys, kstvtune.ax,
kswdmcap.ax, ksxbar.ax, pcimp.pci, swmidi.sys, uhcd.sys, usbd.sys,
usbhub.sys, usbui.dll and vfwwdm.drv. The NUSB storage filenames
usbstor.sys and usbntmap.sys are excluded even though the Me media
contain those names. For other files, stop with
COPY-PROMPT-SKIP-REFUSED and name the file or report 'file unknown'.
Record every skip as COPY-SKIP with its filename and capture, and keep
the ordered lines in the E0 result's copy_skips list for watchers
registered through track_usbd. Keep USBD-SKIP,
USBD-PROMPT-STUCK and usbd_copy_events for existing consumers.

Count ordinary copy prompts seen by the install watcher toward the
40-look COPY-PROMPT-STUCK limit. The wizard Escape check can observe
a copy prompt and its follow-on screens without spending a copy look.
A non-copy frame clears the sequence, even when the frame is
unrecognised. A different file or editable dialog form starts its own
sequence. A plain Insert
Disk notice between retries spends no copy looks and preserves the
folder sequence. The next prompt can start with the first folder again
even if it names the same file. Keep the usbd.sys verdict tied to its
recognised source and follow-on screens.

For ordinary copy prompts, keep the total path submissions for each
filename, or its first-line fingerprint if the filename is unknown, for
the life of the watcher. Before sending another path, raise
COPY-PROMPT-STUCK when the same file has already used ten submissions
per distinct folder in the prompt sequence plus ten more. Count the
setup medium when it is in that sequence. This covers the matrix's
ten cycles of its folder list, including its repeated media entry.
No screen transition clears
the total. Even a desktop frame can appear between retries. The
individual folder sequence can still start again after a desktop.
Both watchers restart the per-prompt sequence and share these limits.
When the layout has no recorded origin, hash the full active title bar
and first message row relative to the window edges. Use a bounded message
crop if the title is unavailable. Keep later error text and
the editable path outside the identity. A changed error line preserves
both the folder sequence and the submission total. A different first
message row still starts a separate sequence. Unidentified files remain
ineligible for Skip File.

Replay the cropped 98 SE keyboard prompt with E:\WIN98, a changed
message and editable path, and a moved window. Replay the narrow usbd.sys
prompt, a refused skip, a logged skip carried into the result, and
repeated prompts with non-copy frames between them. Replay a retry
after each unrecognised redraw until the submission limit stops it.
Replay several copies of the same file separated by a recognised
desktop. Replay two legacy prompts and an Insert Disk source prompt
that exhausts the medium and fallback folders. Check that the wizard
Escape check neither counts nor reports a copy prompt as unrecognised.
Verify that Insert Disk, the Insert Disk source dialog, the
protection error and a wizard page do not match the Copying Files layout.


## Windows 98 SE smoke r2 keyboard gate

The smoke r2 overlay used win98-clean.qcow2. The setup desktop and
b1-w001 already show nusb33e.exe. The local smoke base and the source
image both match the SHA-256 in
[the 9x xHCI test record](../testing/rdcuxhci-first-reading-9x.md),
which records the desktop file. The smoke launcher and payload do not
place the installer there.

Reuse the pinned NUSB desktop reference and its icon checks. The
remaining differences on b2-w062 are the exact Windows 98 SE hourglass
pixels. Allow that cursor on the NUSB desktop. On b2-w096 the speaker
and removable-device icons shift the left edge of the notification area.
Match the newly occupied strip against the captured tray states. Keep
the original clock and tray allowance and compare the Start, quick-launch
and window-button pixels.

Replay b2-w062, b2-w096 and the previously accepted b2-w070 through the
Win+R gate. Replay the b2-w056 copy prompt, b2-w057 copy progress,
b2-w058 status window and b2-w030 wizard, which covers part of the
NUSB icon area. Replay both error wordings and verify that changing the
error line cannot replenish a legacy copy prompt's folder sequence or
submission budget. Replay a legacy copy prompt with a configured setup
medium outside its folder list to check the folder order.

## Legacy copy prompt follow-up

Require the framed path field before the legacy watcher treats a
Copying Files window as editable. A progress window clears the current
folder sequence and sends no keys. Use the same check in the upgrade
runner, whose path-only limit follows the distinct folders for the
current prompt, including the setup medium when it is offered.

The Windows 98 First Edition captures examined show vendor file prompts.
Replay the WKWLTEST.SYS prompt from ndis98fe-fe51-b3-6 b-w002 and
verify that it can try a folder and that Skip File is refused. The
evidence examined contains no First Edition Windows CD file prompt.

Replay the r2 progress frame before and after the ks.sys source dialog.
Check both usbd.sys error wordings using the word Setup alone. Change
the first message row of an unknown prompt and verify it receives a
separate submission budget. Put a small box entirely inside the widened
NUSB tray strip and verify that the console gate rejects it.
