# 0170. Capture guest shell templates behind desktop gates

Status: requested for the Vista and Windows 8.1 guest rigs.
Template adoption requires a maintainer reading of the emulator evidence.

Vista x86 and Windows 8.1 x64 rendered their signed-in desktops early
in earlier runs. Keep their full-resolution and sampled references.
A sampled reference must repeat with the same covered native pixels
at least eight seconds apart. Recheck a fresh match before sending
shell input.

Use the matrix IDE and standard VGA configuration and a private
overlay. Select the accelerator via placement record 0156.

Vista x64 uses the existing Advanced Boot Options watcher and can
start settling as soon as a clean desktop matches. Keep its archived
full-resolution reference and add sampled references for the early
colored desktop and the later clear black desktop. Both observed tray
patches are passive waits. The sampled fingerprint covers the space
above the tray so another overlay also leaves the gate closed. A
rejected frame resets settling. Before sending shell input, retain a
full-resolution desktop as an unverified candidate for maintainer
comparison. The candidate and menu baseline must agree on the desktop
crop. Adoption compares the verification desktop to the candidate with
the same protected regions as the capture close check.

Replay the Vista x64 minute samples for both clean states, both tray
patches, and the intervening dark screen with its moving logo. Replay
the archived boot menu pairs and verify that the watcher presses Return
only on the selected normal-boot row. Check that settling can start
right after boot and that a timeout retains full-resolution evidence.

Vista x86 cap4 timed out before opening Start. Its native 800 by 600
frame shows a black signed-in desktop and the Windows Defender status
balloon. Recognize this desktop by its native pixels outside the
pointer, tray and balloon, with either the recorded balloon bitmap
or clear black wallpaper in the balloon rectangle. The evidence
bounds the balloon above the taskbar to x 303 through 656 and y 493
through 569, with the tail continuing into the tray. Do not click or
dismiss the notification. The published crop keeps its layout and
masks possible balloon pixels at x 303 and beyond. A fresh opening
must still match the remaining Start controls.

Cap2 reached Start and left it open with an empty search field after
Escape. If a fresh frame still matches the captured controls, send
the Windows key once to close Start. After each close, compare the
recorded Start footprint (x 0 through 410, y 64 through 569) and the
taskbar left of the tray (x 0 through 579, y 566 through 599) to the
pre-open desktop. Allow the recorded balloon to appear or clear within
its bounds. Require the protected controls crop and taskbar pixels to
return before reopening. The desktop outside these checked areas may
change. Replay both native Vista x86 failures and verify that a
foreground change over Start or the taskbar blocks the reopen.

The cap3 Vista x64 failure retains a signed-in desktop with a busy
pointer and no visible Start menu. The last native frame and the
baseline agree throughout the existing crop. Keep the crop coordinates
until an opened native menu shows a reason to change them. Use Ctrl+Esc
to open Start on Vista x64, as the rig library does for Start navigation.
Allow time for a stable crop under TCG and retry the shortcut once only
if a fresh frame still matches the desktop gate. Require a qualifying
crop before typing. Replay the native desktop and busy-pointer frames
to check the input guard.

In cap5 Vista x64, one Escape cleared the query and left Start open.
The verified Windows-key toggle then closed it. The 1024 by 768 close
frame matched the baseline above the taskbar. Changed taskbar pixels
were confined to the Start orb and the right-hand notification area.
Use the same region comparison as Vista x86 after both closes and
before any retry of the verification open. Protect the native Start
footprint (x 0 through 410, y 232 through 733) and the taskbar left
of x 780, excluding the changing orb pixels at x 10 through 49 on
taskbar rows 734 through 767. Keep the initial desktop match and the
candidate desktop crop check before the first open. Replay the cap5
baseline, open and close frames to check that an open Start or a change
in the protected taskbar still blocks the gate. Check that the same
region check permits adoption only after an independent matching open
and the other successful capture evidence.

On failure preserve native-resolution minute and recent PNGs, the last
sample, the last visible sample after blanking, and the exact frames
used at the capture decisions. Replay a failed opening and check that
the receipt hashes the native evidence. Check all previously accepted
reference desktops and retain passive handling of other tray overlays.

Record the base hashes, guarded desktop and repeated menu readings,
shutdown outcome and hashes of the candidate crops. Adoption checks a
successful capture manifest, the artifact hashes and the expected
template layouts before publishing into the directory used by the
screen matcher. Keep each missing entry until its capture is confirmed.
Profile input gates and their required templates remain in effect.

From the repository root, repeat for each confirmed evidence directory.

```text
python tests/guests/rigcore/adopt_shell_templates.py --adopt <run-dir>
```

Commit the adopted PNGs in `tests/guests/screen-templates/` and the
fingerprints in `tests/guests/rigcore/templates/INDEX.txt`. The full
desktop and the verification crop remain in the run evidence.

Replay the retained Vista frame in host checks. Exercise adoption with
synthetic evidence, including failed and corrupted inputs. The three
emulator readings must each show a clean desktop, a fresh matching menu
opening, clean shutdown and an unchanged backing image.
