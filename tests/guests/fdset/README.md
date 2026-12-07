# Task 11.30 function-driver guest readings

Run one reading on a fresh overlay with the packaged x86 installer. The
rig uses the E0 poller and screenshots, and the settle-flap rig's 98 SE
controller wizard. Each leg runs the console installer unattended with
the USB 3.0 option (/usb) and captures its pre-change plan and install
log. The console plan uses the same function-driver decision text as the
wizard Summary. The rig checks the effective default through the plan and
the USB choice line in the log. On 98 SE it also opens the graphical
wizard, selects xHCI if needed, reads the UAS and storage checkboxes on
Components and the Summary text, then cancels before the console install.

After switching the guest off, the rig boots it again and reads the live
device tree and the driver registry values for the fixture nodes. Bounded
polls wait for the expected binding or unbound state and save the last
tree. The XP native leg also polls for its native binding before install.
On 98 SE the controller wizard can restart Windows during binding. The
rig continues on the same overlay and records the xHCI root hub before
attaching the fixture disks. If the fixture wizards request a restart,
the rig continues polling with those disks attached, allowing up to two
restarts within the fixture check's time limit. On the final 98 SE boot,
if the guest reaches a successful post poll, END and POWEROFF and then
stalls during shutdown, the host saves the final screen and asks QEMU to
quit after the normal shutdown wait. The rig records that ending as
host-ended and requires QEMU exit 0 and all the usual evidence checks.
The setup boot retries
once on a fresh overlay after a shutdown timeout. The stock 98 SE leg also
checks the installer's clean NUSB storage decision (tasks 11.21 and
11.25). It requires the stock base hash from
../../../docs/testing/ehci-base-images.md and stops before the console
install if the wizard does not report clean storage.

| Leg | Fixture and expected result |
|---|---|
| 98se-uas | Stock 98 SE, no NUSB. Default UAS stages and binds rdcuas.sys and the disk's rdcuasio.pdr. The default storage choice binds the separate BOT disk through rdcumsc.sys and rdcumsio.pdr. |
| 98se-nusb-kept | NUSB 3.3. BOT starts on the inbox UHCI before Setup, then the same disk and serial move to RDC xHCI after restart. Require the NUSB kept line, hidden storage choices, unchanged log decision, live USBSTOR disk, and no RDC BOT files, INFs or binding. Require the same RDC xHCI and UAS evidence as 98se-uas. Record the parent service and InfPath and the disk InfPath and PortDriver in the before and after state reports and in the final native poll scan (native-poll-state.txt). |
| xp-uas, 7-uas | Default UAS stages and binds rdcuas to QEMU usb-uas. |
| xp-basic-own | Use /nouas to isolate the Basic operation. QEMU usb-ufi on a native UHCI controller. FDOWN.INF adds the generic CBI model to the overlay using XP's stock usbstor.inf sections and USBSTOR service. Verify that binding before and after and check the served Basic default with /list. Explicitly select the row for the install, and require that the RDC INF is copied into CLASS without being published in Windows INF. |
| xp-basic-none | Use /nouas to isolate the Basic operation. QEMU usb-ufi with the same generic CBI model on RDC xHCI and the stock XP INF inventory. Require the passing-reading gate in the plan, an RDC INF copy in CLASS, no published INF, and a live unbound fixture. The unbound check accepts XP code 1 or 28 with neither a driver key nor a service. |
| xp-nouas, 7-nouas | /nouas leaves the package's rdcuas INF and image out of the run. QEMU usb-uas has no BOT interface. Require the live node to be unbound. XP can report code 1 after the offline wizard is dismissed, with neither a driver key nor a service. |
| 10-no-uas | Windows 10 x86 excludes rdcuas despite /usb. The live UAS-only device has the inbox UASPStor service and INF or is unbound with code 28. Record whether UASPStor started separately from the RDC exclusion. Setup takes the controller with /usb. |

The XP and Windows 7 bases' usbstor.inf contains UFI CBI install sections
for vendor/product models and no generic Class_08/SubClass_04 CBI model.
The XP copy-only leg's overlay-only alias supplies that match for QEMU's
generic fixture. The native binding accepts an OEM INF name if its file
matches FDOWN.INF. On wt/wi1130 the rdcuflpn row has no passing reading for
XP. The installer copies the INF and skips staging. The diagnostic
reports the future stage-and-bind checks separately. They do not affect
the reading-gate verdict or qualify the package for staging on XP.

## Running

Supply the approved release package (containing tools/rdcuinst and the
family folders). The NUSB leg uses wt/wi1130-nusbline and the Me legs use
wt/wi1130-combo. Other approved branches are wt/wi1130-stage, wt/wi1130-fix
and wt/wi1130-stage2. The package must carry the function decision lines.
The JSON manifest records `branch`, the full build
`commit`, and `files` mapping each package-relative path (forward slashes)
to its lowercase SHA-256. Pass the approved manifest's lowercase SHA-256
from the staging configuration. The runner verifies that manifest and
then compares the complete package file list and hashes to it.
See [design record 0105](../../../docs/design/0105-fdset-package-manifest.md).
Supply E0CM.EXE built by
../build-e0cm.cmd. Both 98 SE legs need --cdrom, and the two Basic legs need
a QEMU build with the usb-ufi model. Supply FDWIZ.EXE via --fdwiz on
98 SE, built by build-fdwiz.cmd with the same inputs as build-e0cm.cmd.
Other legs use standard QEMU usb-uas. For 98se-nusb-kept use
win98-clean.qcow2 and win98se-4.10.2222.iso. The runner checks both
hashes from the earlier G1-base-sha256.txt staging record. FDWIZ reads the
Components storage text and control visibility, checks for the storage
choice on the function page and signals through COMMAND.COM's COM1
redirection while holding each page open. The host must capture Components
and Summary in order during the live preview.

The NUSB leg boots the inbox UHCI with the BOT disk before introducing
xHCI. The 98 SE hardware wizard searches the guest's installed INFs, with
the 98 SE CD available for Windows files. The rig requires a started
USBSTOR parent and its disk before ending this boot. It checks the binding
again on the install boot before opening the installer wizard. A native
boot that sends its successful poll and then stalls during shutdown uses
the same recorded host ending as the final boot.

Run each reading through the guest queue with its own port block and work
folder. The runner command takes these inputs:

```
python -B tests/guests/fdset/run_fdset.py --leg LEG --base IMAGE --package PACKAGE --package-manifest MANIFEST --package-manifest-sha256 SHA256 --e0cm E0CM.EXE --work FOLDER --port PORT --qemu QEMU
python -B tests/guests/fdset/selftest.py --package PACKAGE
```

Run the host self-tests with the staged package to verify the installer
decision strings. The polling tests use Windows Script Host (cscript).
From the repository root, run the snapshot helper's host checks for cut
reporting and PnP quiet with MSVC 6.0 and a scratch output folder.

```
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/check-fdsnap.ps1 -Msvc6 MSVC6_FOLDER -Out SCRATCH
```

Add `--check` to verify inputs without starting a guest. Find the fresh
overlay, serial transcripts, screenshots, extracted logs,
QEMU stderr, summary.txt and result.json under FOLDER/GUEST. The NT
SetupAPI excerpts group matching log sections and registry IDs by live
devnode. The queue transcript includes the checks, selected device and
installer evidence, accelerator and QEMU exit status. Exit 0 means every
required check passed, 1 means the run was incomplete, and 2 means a
check failed.

## Lifecycle and amd64 UAS package-file readings

`run_lifecycle.py` uses the same E0 poller and fresh overlays. The
read-only `FDSNAP.EXE` helper records SHA-256 of the guest's installed
files and hashes the ownership records. It also reports the UAS
Selection fields.
It also reads the RDC registry, the applicable DevicePath, and the
stock USB file, INF and service inventory. Access errors fail the
snapshot. Use `build-fdsnap.cmd` with the same MSVC 6.0 and WDK 7.1
inputs as `../rdcu-nt/build-rdcudev.cmd`. The amd64 legs use the native
snapshot helper and the native RDCUDEV tree. The package manifests pin
all files. Use the approved manifest hashes from staging. For example,
an XP update invocation is:

```
python -B tests/guests/fdset/run_lifecycle.py --leg xp-update --base winxp-base.qcow2 --package RELEASE --package-manifest RELEASE.json --package-manifest-sha256 RELEASE_SHA256 --new-package UPDATE --new-manifest UPDATE.json --new-manifest-sha256 UPDATE_SHA256 --e0cm E0CM.EXE --snap FDSNAP.EXE --work RUN_FOLDER --port PORT --qemu QEMU
```

Supply the x86 FDSNAP for 98 SE, Me, 2000 and x86 XP. Add `--cdrom` on 98 SE.
For x64, supply the native FDSNAP and add `--dev RDCUDEV.EXE`. Only
update legs take the three `--new-*` arguments. Add `--check` to verify
inputs without opening a guest. Use a fresh RUN_FOLDER for each run.
The staging bundle's `fdset-r6.ps1` wrapper supplies these inputs
and adds the queue run ID to the work path. Use a new ID for each rerun.

| Leg | Guest sequence and required evidence |
|---|---|
| xp-update, 98se-update | Install, reboot and read the original image and owned Selection. Run the second build, reboot and require its exact image hash, Selection and live UAS binding. Rerun the second build and require unchanged state, no UAS reinstall and no restart request. XP may report reuse of the same published OEM INF, checked against the snapshot. The same DriverVer exercises replacement of an owned unversioned image. Refusal of a foreign image is outside this scenario. On 98 SE also require the pre-change resident-image decision and the live IOS UAS child. |
| 98se-untick | Read the CLASS and published UAS INF hashes with both disks attached. Restart with the UAS disk unplugged, untick UAS and read the matching published INF and paired PNF after Setup and after restart. Require the xHCI controller and Bulk-Only disk to stay started. |
| xp-untick | Explicitly select the Basic floppy row on the seed run and use /nouas /nodrv:rdcuflpn on the second run. Require the Basic copy and its journal Selection before withdrawal and their absence afterward. UAS must go or leave a logged in-use or unread OEM decision with retained ownership and payload, as allowed by record 0002. |
| xp-uninstall, 98se-uninstall | Seed and boot-check UAS, plus the XP Basic copy or the 98 SE Realtek row. Uninstall unattended with the fixture disks detached. Require the pre-confirmation removal decision and compare the post-restart inventory with the stock inventory, including the OEM INFs, CLASS and the Realtek subfolder, services, ownership and DevicePath. Empty `HKLM\SOFTWARE\RdcUsb` and `HKLM\SOFTWARE\RdcUsb\Class` containers may remain. The snapshot retains them in the evidence. Read the live controller and preserve Windows' USB files, INFs and services. Setup may supply the pinned Windows `usbd.sys` on first binding. Check its hash and retention through withdrawal. |
| xp-recover, me-recover, 2000-recover | Start from stock and dismiss the initial hardware wizard. When Setup starts the UAS CLASS copy, the helper suspends its main thread and verifies Intent with no Selection. The NT helper sends the framed log and Summary prefix over COM1. The Me batch sends it as described below. After the marker, QMP quits without a guest shutdown. Reboot the same overlay and require the durable Intent, a recovery log entry before planning, completion of the row and a live binding. A missed cut or lost Intent fails the reading. |
| me-update | Require the release image and owned Selection after install, the pinned replacement image and Selection after the update, and a clean identical repeat. Require the live UAS IOS child on each read boot. |
| me-untick | Use /nouas and require the removal plan followed by the removal result. After restart require the UAS image, INF, IOS bridge and ownership to be gone, with xHCI and the native BOT stick still started. The NT Basic floppy INF is inapplicable to Me. |
| me-uninstall | Seed UAS and the Realtek CLASS subtree. After unattended removal and restart require the stock inventory, apart from empty RDC registry containers, and an unbound xHCI controller. Require the native BOT stick to remain started. |
| 2000-update | Use the x86 NT update sequence and require the pinned UAS replacement hash, updated ownership, live UAS binding and a clean same-build repeat. |
| 2000-untick | Use the XP choice switches and require the Basic copy and Selection to disappear. Require started xHCI and either an unbound UAS fixture with the owned package gone or the original owned and bound UAS package with matching OEM retention evidence. |
| 2000-uninstall | Use the NT uninstall sequence and require an unbound controller and removal of the files, services, CLASS staging and ownership records. Windows 2000 lacks SetupUninstallOEMInf. The exact installed UAS OEM INF may remain when the uninstall log names that INF and records why it stayed. The retained INF is reported in the verdict. Compare the native USB inventory, allowing the pinned Windows 2000 SP4 usbd.sys to appear on first xHCI binding. |
| 764-cat-present, xp64-cat-present | Require the signed package's UAS selection, owned image, published INF and live UAS binding. Windows 7 enables test signing and installs the public test certificate into Root and TrustedPublisher on the overlay before restart. XP x64 has no BCD test-signing step and uses the XP driver signing policy from the E0 setup. |
| 764-cat-missing, 764-cat-empty, xp64-cat-missing, xp64-cat-empty | With the same prerequisites, require the exact rdcuas.cat refusal in the output and log before confirmation, exit 1, and identical scoped snapshots before, immediately after and after restart. |

The six catalog legs read the amd64 UAS package-file requirement for a
nonempty `rdcuas.cat` and a usable catalog declaration. The external
driver trust and INF membership cases in task 11.30-R still need their
own readings with EXTDRV, including the changed RTL8157 INF and the
confirmed test-signing exception on Windows 7 x64.

Portable bases for the lifecycle legs are `winxp-base.qcow2`,
`w98se-nonusb.qcow2` with `win98se-4.10.2222.iso`,
`win7-x64-base.qcow2` (xHCI98's t28pre Windows 7 SP1 base), and
`winxp64-base.qcow2` (xHCI98's t27 XP x64 SP2 base). Stage the matching
known SHA-256 of each base. Guest reading round 10 adds
`winme-stock-base.qcow2` and `win2k-clean.qcow2`, pinned in the guest
staging records for round 8, and uses the release and update packages
from guest reading round 7. Windows Me boots with
a native UHCI BOT stick and verifies that Windows supplies its own
storage files before the first UAS attach. The stick stays on UHCI
for the whole leg. A separate bind boot starts the xHCI root hub
before any UAS disk is attached. The Windows 2000 phases use E0OFF.VBS
for shutdown. Use the staging bundle's `fdset-r10.ps1 -Print` for the
round 10 host preflight.

The earlier round 10 Windows 2000 recovery reading recorded a failure
when Setup could not remove the interrupted UAS OEM INF on a system
without SetupUninstallOEMInf. The recovery leg records that result as a
failure whenever it occurs. In guest reading round 10c Setup removed the OEM INF,
completed recovery and restored the binding.

The Me cut batch starts FDSNAP asynchronously. It sends COM1 checkpoints
when START returns, FDSNAP enters, Setup resumes, FDSNAP attempts
to suspend Setup and FDSNAP verifies the cut. FDSNAP opens `C:\E0\FDCUT.TXT` as Setup's shareable stdout
and writes detailed diagnostics to `C:\E0\FDCUT.ERR`. After verifying
the cut, it stages the framed log, Summary and marker in
`C:\E0\FDCUT.PRT` and leaves Setup suspended. The batch sends that
report on COM1 once FDSNAP publishes the success flag. If FDSNAP
publishes failure, the batch sends cut-error and any available installer
log before powering off. If no result arrives within 240 seconds, the
batch sends cut-error with the timeout and powers off. The Me reading
must include nonempty FDCUT.TXT and FDCUT.LOG from the suspended
installer. The rig retries once on a fresh overlay after a silent host
cut timeout or the earlier helper's COM1 entry error (5 or 32).

On Windows 2000 and XP the helper sends the report on COM1 and waits
with Setup suspended after sending the marker. If the report fails,
the helper writes to stderr and returns nonzero with Setup suspended.
The NT batch redirects stderr to FDCUT.ERR, sends cut-error and any
available installer log, and powers off. Both paths record a readable
zero-byte input as `empty <path>` in cut-error. A failed read records
its path and Win32 code, including sharing violation 32. Stage
`FDSNAP.EXE` from the same rig revision as the guest batch generator.

The update package pairs the approved release with a fresh x86
`rdcuas.sys` built by the pinned function drivers' `build-uasfe.ps1`
with the same kits and core pin. Replace that image in the two x86
families of a separate copy of the release. Keep the INFs and all other
payload bytes the same. This changes the PE build's content hash without
adding a version resource. For x64, use `scripts/sign-test.ps1` and a
throwaway test key on a separate release copy. Keep the public certificate
in `nt-x64`. Copy the signed result twice and remove or truncate only
`nt-x64/rdcuas.cat` in the negative variants (the UAS set is in the family
folders from 0.1.5.0). The readouts identify
the pinned installer and both UAS image hashes.

Keep the complete serial transcripts, unmatched or missing evidence,
QEMU exits, snapshots and verdict in the run directory. The host tests
exercise each leg's evidence and check input validation and boot
sequencing. Run them against the staged installer builds with:

```
python -B tests/guests/fdset/selftest.py --package RELEASE --package-x64 SIGNED
```

Only a completed emulator run supplies a guest reading.
