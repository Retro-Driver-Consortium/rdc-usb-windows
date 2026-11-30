# BOOT feature readings (design 0002, section 9.8)

Run one leg per guestq job. Use `boot-leg.ps1` with the leg name, or run
`python run_boot.py --help` for the underlying entry point. Use a clean,
English base with an administrator logon and Windows on C:. The base,
the extracted download and OS media are inputs. All guest writes use a fresh
overlay, a private removable stick, or a private floppy.

| Leg | What is read |
|---|---|
| convert-2000, convert-xp, convert-2003 | First boot the IDE overlay with a PIIX UHCI controller and PS/2 input. Use a scratch stick for preparation. Attach the USB keyboard and scratch stick after the preparation batch signals readiness. Require Windows to install USBSTOR and the four required files and to mount the tagged stick. Remove the preparation devices. On IDE, capture /list and use its operation paths to read the installed files and registry independently before and immediately after /convert. Compare both snapshots with the plan and require restart exit 3. Restart from the same disk behind xHCI as the only disk. From the first desktop write a run-specific token on the system volume and shut down. From the second USB desktop read the persisted token and shut down. Return the disk to IDE, run /restore, read the same paths again and compare the original states and reverse operation list. |
| convert-xp64, convert-2003x64 | Use the same sequence, including USB preparation, with a package containing the x64 worker and an amd64 state reader. Run the pre-conversion /list and /restore directly with the native worker. Apply /convert and run the post-restore /list through the WOW64 launcher. |
| folder-xp | Use INSTALL.BAT /console /boot:disk on XP with an empty folder on a removable UHCI stick. Read /list and check the folder stays empty. Read the copy and verify the exact directory entries and each file with FC /B. Repeat against the now nonempty destination, require refusal, and recheck the contents. |
| floppy-xp | Use the console installer to list and then explicitly write the ready XP Setup image to a private writable A: image. Read the geometry and installer readback, then compare the full 1,474,560 bytes to the packaged image by SHA-256 after QEMU exits. |
| ntsetup-nt4-ehci | Boot the NT 4.0 CD and supply the EHCI provider disk. Check that Setup finds the sole USB disk and that USB keyboard input opens the partition prompt and takes Setup to its text-mode completion screen. |
| ntsetup-nt4-xhci | Repeat on xHCI with a package containing RDCUNT4X.IMG. |
| ntsetup-nt35-ehci | Use the NT 3.5 boot floppies and matching CD with the EHCI provider disk. |
| ntsetup-nt351-ehci | Use the NT 3.51 boot floppies and matching CD with the EHCI provider disk. |
| f6-xp | Boot the XP CD with the local full X86 floppy and a blank hard disk. Read the live QEMU device tree to verify the storage device and its backing drive under the xHCI bus. Read and select RDCUXW2K from the floppy's TXTSETUP.OEM. Require Setup to name it for loading, show the only hard disk, copy files and reach its text-mode restart. The existing F6 installer rig drives the text-mode screens through its USB keyboard. |

The preparation probe waits up to ten minutes for the installed files,
service and tagged volume. Pass the matching Windows CD with -Cd when
available. The rig attaches it during preparation and keeps it attached
for the x64 conversion start. Wait for the Explorer taskbar and prove
keyboard input and COM1 with a serial echo before launching each batch.
Windows 2000 logon and the default Restart button in the msgina failure
dialog use the PS/2 keyboard.
For the Windows 2000 conversion leg, use the Windows 2000 SP4
`win2k-clean.qcow2` base and matching SP4 CD. The recorded SP4 start
reached the desktop without needing the classic logon
dialog detector, which was calibrated on the former SP3 base.

The rig minimizes startup windows and checks that Run is active before
sending text and before Enter. On Windows 2000 it selects No when device
installation requests a restart, then checks Run focus again. The Server
2003 x64 conversion requires `-PrepOverlay` and the exact base from
which that seed was generated. The seed suppresses Post-Setup Security
Updates in the offline SOFTWARE hive as recorded in design 0002. The
rig copies the seed and sets the copy's backing path before first boot.
If the page appears after logon, the rig attempts the focused Finish
control. This fallback still needs a successful guest reading.

On each installed conversion profile, PREP disables the screen saver
for the pre-logon desktop and the logged-on test account. While waiting
for the taskbar, the rig sends Shift when it sees the logo on black.
The prep batch signals readiness while PS/2 still carries the input.
The rig attaches the USB keyboard, then the scratch stick, and checks
the live UHCI tree. The probe closes the stick's Explorer windows
while polling for the tagged volume, USBSTOR service and four driver
files. The probe reports the mount on COM1.
Successful preparation requests a graceful restart.

The x64 profiles use TCG by default, keep the matching CD on the
conversion start and allow up to 40 minutes for a desktop, subject to
the overall leg budget. Server 2003 x64 also closes Manage Your Server
before attaching the stick and appends /SOS and /BOOTLOG to Boot.ini
during prep. Its convert start ends early if a 1024x768 screen stays
unchanged for ten minutes before the desktop. Use a WHPX-capable queue
host for WHPX jobs.

IDE restore runs with xHCI detached. If it reports incomplete recovery,
one fresh IDE start resumes the recorded undo. Verify the original
states, then start again on IDE with xHCI to list the conversion. Use a
new queue ID for each run so earlier evidence and overlays stay separate.
The 175-minute conversion budget reserves its final 65 minutes for IDE
restore, a possible resume and the post-restore list. Use a queue budget
of 190 minutes. The restore outcome records `restore_resume_needed` in
`result.json` as null if the restore exit is missing or malformed.

The packaged BOOT/CONVERT/RDCUBOOT.EXE supplies the plan. A native-width
probe opens each planned file, key and value. It emits file
attributes, lengths and SHA-256 hashes, registry key presence, and value
types and raw bytes. Serial transcripts preserve those observations and
command statuses. The wrapper saves result.json, logs, QEMU command lines
and screenshots under `results/<id>`. Failed conversion runs retain the
whole `work/<id>` folder, including the copied medium, prep stick and
`guest/convert/disk.qcow2` for offline reads of ntbtlog.txt and setupapi.log.
Retained runs accumulate until removed. Use `-KeepRun` to retain a
successful run.

Readings still owed:

- 11.35-R: Setup never reads the ready folder or ready floppy created by
  these legs. Listing, loading, copying and USB boots from that media
  remain owed even on XP. The separate full floppy reaches XP text-mode
  restart. Setup on other targets, including NT media with the unlisted
  root RDCUBOOT.CAT, and graphical Setup continuation remain owed.
- 11.36-R: The plan and observed states cover native x86 conversion on
  2000, XP and Server 2003. Conversion refusal outcomes and the remaining
  OS and width combinations remain owed.
- 11.37-R: Interruptions, foreign edits and ownership remain unread on
  every applicable family and controller. Other family/controller paths,
  including WOW64 handoff and direct amd64 invocation, remain owed.
- 11.38-R: The two media writes cover one target (XP x86) and one
  front end (unattended console). Other targets, front ends and both
  installer-page choices, their fit, gate, navigation, retention and
  warnings, media swaps and refusals beyond the nonempty folder remain
  owed. Installed conversion runs the packaged converter directly.

The xHCI legs are deferred in the queue.

## Inputs and host checks

Set RDCU_BOOT_CAPTURE_ROOT to the scratch directory containing the
WCV1e, WCV1g, WCV1i and WCV1j stages and `r10-2003x64` to replay the
saved focus, startup and screen saver PNGs in the host self-tests. The
saved post-Tab No state is simulated. The default tests also check the
classic and Luna Run fields, Enter/capture order, and the Server 2003 x64
seed and bounded startup fallback. From the full source tree, the suite
compiles the native probe with an MSVC 6.0 kit found via
`RDCU_BOOT_NATIVE_KIT`, `RDCU_MSVC6` or `tools/MSVC600`. The fixture
replays the Windows 2000 and XP serial readiness observations and
removes each prerequisite in turn to check the deadline.

Stage the base download made by `scripts/make-packages.ps1 -Flavour qemu
-BootInputs <input directory>` as `pkg` beside the wrapper. Keep its
SHA256.TXT. Use the same package's X86 files to make the local full floppy
with the matching English XP RTM CD I386 files. Pass that Windows CD
image and the full floppy to the F6 leg.

The wrapper's default staging layout is `rig/tests/guests` (the guest
sources from the same worktree), `pkg`, `tool/x86/RDCUDEV.EXE` (the
existing guest tool), the native conversion probe under `tool/x86` or
`tool/amd64`, and `media/xp-rtm-x86.iso` and `media/RDCUX86.IMG` for F6.
Build `RDCUREAD.EXE` from the same source using the appropriate kit.

```
build-probe.cmd "<MSVC 6.0 folder>" "<stage>/tool/x86" x86
build-probe.cmd "<WDK 7.1 folder>" "<stage>/tool/amd64" amd64
```

The amd64 command uses the kit's x86-hosted amd64 compiler and links a
native console executable with subsystem version 5.02. The wrapper selects
the probe by leg and accepts paths by parameter or GR1 environment variables.
Set `-Base` or `-BaseDir` (GR1_BASE or GR1_BASES) for installed legs.

For the older NT Setup legs, pass the extracted base download with
`-Package`, the target Windows CD image with `-Cd`, and the path to
`run_boot.py` with `-Rig` when running from the source tree. For NT 3.5
and 3.51 also pass `-SetupDisks` as an array of the original Windows
boot floppy images in boot order. These legs create a blank USB target
and need no installed base. The package provides the controller-specific
floppy. Where Setup needs the disk class, assemble a local image with
`scripts/make-nt-setup-disk.ps1 -CdI386 <matching Windows CD I386> -Image`,
and pass that image with `-Floppy`. The local image must fit 1.44 MB and
include the original package files plus RDCUDISK.SYS. The xHCI leg
requires its ready image to be present even when reading a local copy.
Python and QEMU default to executables on PATH, and work defaults to
`work` under the stage. GUESTQ_PORTBASE and GUESTQ_ID select the ports
and run directory. Use `-Print` to inspect the command.

The Windows 2000 leg tries Dvorak first, following the EHCI profile.
XP RTM tries QWERTY first, following the installer reading in issue 0033.
XP x64 tries Dvorak first. XP SP2, Server 2003 RTM and Server 2003 x64
try QWERTY first. A session tries the other layout if its input echo
fails to appear. F6 uses the existing rig's 6000-second overall and
900-second stale-screen limits. Allow more than 100 minutes in the queue
to cover staging and shutdown as well.

```
python tests/guests/installer/boot/selftest.py
python -m py_compile tests/guests/installer/boot/boot_eval.py tests/guests/installer/boot/run_boot.py tests/guests/installer/boot/selftest.py
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check-text.ps1
```
