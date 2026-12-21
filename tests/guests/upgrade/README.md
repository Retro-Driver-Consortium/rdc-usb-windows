# Guest upgrade release gate

Plan, submit and run select the required xHCI98 3.6.0.0 bridge legs by
default. With `--previous <previous.zip>`, they also select and require
`98se-upg`, `98se-uas`, `xp-upg` and `7x64-uas`. Without a previous ZIP,
the gate grades the bridge legs alone and rejects an explicit native
selection. Use `--legs` with `--previous` to select the optional native
`10x64-restage` leg.
See [the release gate leg list](../../../docs/build-and-test.md#the-release-gates).

The previous release's SHA256.TXT supplies the driver paths. The plan
prints the expected files and previous binding route for each selected
native leg and records the route in plan.json and in each leg's run result
(`none` for legs with no previous binds). The legs establish live
device bindings, run the candidate's normal Setup over the previous
release, and read the same devices
after a cold restart. See roadmap task 13.17 and issues
[0060](../../../docs/issues/0060-upgrade-keeps-old-drivers-bound.md) and
[0064](../../../docs/issues/0064-w98se-uas-driver-staging.md).

| Leg | Placement | Devices and checks |
| --- | --- | --- |
| 98se-upg | remote-tcg, TCG, one processor | xHCI, mounted Bulk-Only disk and IOS bridge, serial, MIDI and XUSB gamepad |
| 98se-uas | remote-tcg, TCG, one processor | xHCI, attached UAS disk, rdcuas, rdcuasio INF and PDR, same drive letter and persistent file |
| xp-upg | Local WHPX | xHCI, in-box Bulk-Only, UAS, MIDI, CDC INF-only refresh, GIP gamepad and FTDI serial |
| 7x64-uas | Local WHPX | xHCI, UAS I/O, test mode and the candidate function-driver certificate in Root and TrustedPublisher |
| 10x64-restage | Local WHPX | Automatic xHCI replacement, in-box UASPStor retained, UAS I/O and no installed rdcuas |

Both packages use the same guest install folder. The candidate runs
without manual binding or an explicit /restage switch. Windows 10
requires a changed controller image to prove replacement. The 98se-upg
leg uses previous Setup to offer its listed serial, MIDI and gamepad
drivers. For the unpublished 0.1.1.0 control, Setup can exit 2 when it
selects function drivers. With that control the leg installs the
controller and Bulk-Only components, then attempts the previous binds
through guest SetupAPI. It also uses probe binds when the previous
controller INF has a missing or unparsable DriverVer. The 98se-uas leg
uses the separate storage /uas option. The XP leg
selects the published MIDI, CDC and GIP gamepad INFs for the previous bindings after
Setup copies those rows. It manually binds QEMU's FTDI adapter
(`USB\VID_0403&PID_6001`, xHCI port 8) to the previous `rdcuser2.inf`.
The baseline reads the adapter's bound INF and driver, even when the
previous release has no working child COM port. Candidate Setup selects
`/drv:rdcuser`. From 0.2.0.0 the archive must carry `rdcuserc.inf`. The
final read requires the candidate bridge INF on the same adapter, no
parent PortName, and a started `RDCUSER\PORT\...` child using the
candidate Ports INF and the `rdcuser` service. The probe reads the child's
PortName and opens that COM port. Windows XP opens the Found New Hardware
wizard and the Logo prompt for each port of the unsigned set, also after
Setup has exited. The probe's `install-idle 45 300` holds the candidate
shutdown and the final read until no install dialog has been open for 45
seconds, at most 300. A wizard answer is only a note, and the leg fails
when the child, its driver or its COM port is missing. XP uninstall may keep an OEM INF that
a device still uses, as with MIDI and gamepad. The host watches for
recognized XP hardware and signing dialogs during guest preparation
and Setup.

Windows 98 SE starts with an empty xHCI controller. The host records
SeaBIOS debug output and attaches the USB fixtures after the firmware
hands off to the system disk. The host retains the screen and, when the
probe sends no serial output, a register sample on a stopped boot.
Windows 10 uses the StoreJet UAS model (174c:5106) with in-box UASPStor.

To make a previous input without the Pico model for 98se-upg, run
`python -B tests/guests/upgrade/make_newmodel_previous.py PREVIOUS.zip NEWMODEL-PREVIOUS.zip`
and stage the resulting archive as the previous input. The script removes
the Pico model from the previous serial INF and updates its SHA256.TXT
entry. The rig enables the check when the staged candidate's
USBDRV/serial/98-me/rdcuser9.inf lists USB\VID_2E8A&PID_000A and the
previous archive does not list it in that INF. An empty newmodel.flag
in the leg's inputs directory overrides this detection. The rig retains
an explicit flag and attaches the Pico fixture only on the final boot.
The required new-model-binds check uses the device snapshot taken after
the wizard wait and the Enum and Ports registry exports. It requires a
started Pico serial function whose InfPath resolves to the rdcuser INF
under C:\WINDOWS\INF\OTHER. The prebuilt probe saves that file by its
long name as SERINF.INF and collects DIR listings of INF and INF\OTHER
to resolve short aliases. SERINF.INF must match the candidate archive
bytes.

The xHCI98 legs come from [x98/legs.json](x98/legs.json) when present.
Supply `--legs` to choose a subset. The Windows 10 legs use UASPStor
and require the same migration and Tree evidence as the other legs.
The gate places the Windows 98 SE, ME and 2000 bridge legs on
`remote-tcg` by default. Use `--place x98-xp-present=box2` to move
a selected WHPX-capable bridge leg to box2 under WHPX. Use
`--place x98-98se-present=box2` to run that leg on box2 under TCG.
The shared gate falls back to box2 for TCG-only legs when the site omits
`remote-tcg` and supplies box2.
The installer upgrade evaluator reads their raw logs. A tree without the include reports a required INCOMPLETE
x98 leg. An unselected required leg is INCOMPLETE. The xHCI98
bridge builds the standalone layout described in [x98/README.md](x98/README.md)
in a temporary directory under the target's site run_root. It calls
x98leg.ps1 with the leg and the candidate tag, collects results and logs
into runs/<id>, removes the temporary stage, and writes the gate's
result.json. Rejudging uses the candidate ZIP from the gate input or
local gate stage. The judge reads the helper records, UAS bindings,
Tree menu logs and retained screenshots. With no failed check, an unread
Tree menu check leaves the gate incomplete. Failed or unread xHCI98
source installation, binding or required uninstall evidence leaves
dependent checks unread.

For gated runs, the wrapper checks GUESTQ_MACHINE against the queue
key in RDCU_X98_SITE, selects the accelerator by placement, reads Python,
QEMU, bases and ISOs from that site file,
and uses RDCU_X98_WORK for temporary files. It keeps results/<id> and
logs/<id>.log in the standalone layout for the bridge to collect.
To rejudge a standalone result, place the contents of results/<id> in
the evidence directory under the gate leg ID (`x98-<leg>`). For a
standalone queue ID of `x98upg-rc-<leg>-a`, use its `<leg>` argument to
select that directory. Supply the matching candidate ZIP to `judge`,
or keep the original gate input metadata and ZIP at their recorded paths.

## Run

From the repository root, plan or rejudge without running a guest.

```
python -B -I tests/guests/upgrade/gate.py plan --candidate CANDIDATE.zip --out OUT
python -B -I tests/guests/upgrade/gate.py plan --candidate CANDIDATE.zip --out NATIVE-OUT --previous PREVIOUS.zip
python -B -I tests/guests/upgrade/gate.py judge --out OUT --evidence EVIDENCE
python -B -I tests/guests/upgrade/test_upgrade.py
```

Use gate.ps1 with the same options. For queued runs use the shared gate's
submit or run mode and site configuration. A native leg renders its
invocation with leg.ps1 <leg> -Print. An xHCI98 leg renders its bridge
invocation with x98_bridge.ps1 <leg> candidate -Print. Each archive must carry the
release SHA256.TXT inventory. It may contain an enclosing package
directory. Native legs use RELEASE drivers because normal Setup
rejects QEMU-marked controller images. Plan warns about that input, and
a native run reports it as an unread upgrade premise. Use a candidate
with a newer release version and changed installed payloads.
Both x64 archives need their own matching test-signed
driver packages and public Windows signing certificate. The Windows 7
candidate needs its shipped public function-driver certificate. The
guest establishes test signing on a private overlay, restarts, and
adds each archive's Windows signing certificate before that archive's
Setup. Setup installs the function-driver certificate itself.

Build the startup probe with Visual C++ 6.0 and WDK 7.1.

```
tests\guests\upgrade\build_probe.cmd <MSVC-6.0> <WDK-7.1> <bin>
```

The resulting upg86.exe serves Windows 98 SE and XP. upg64.exe serves
Windows 7 and 10. The probe starts from the login startup seed. Use the
xHCI98 rig's seed.py overlay command with the native probe executable
as --probe, the base from suite.json, the matching --guest (98se, xp,
764 or 1064), and --out <seed-dir>/startup.qcow2. Keep startup.json
beside it. The seed inherits a clean, autologon base and adds the probe
startup only. For XP use the base profile with the unsigned-driver
prompt policy prepared. The x64 seed uses the test administrator's
elevation setting. The runner checks the seed, base and probe receipt
hashes, copies the seed, and rebases the copy to the site base. Site
configuration supplies these artifacts. Keep the probe and seed from the same build.
The first recipe line is a protocol check. A stale startup probe
stops before invoking Setup even when its seed receipt still matches.

| Site key | Value |
| --- | --- |
| python, qemu, bases | Python executable, QEMU system executable and directory of named read-only bases |
| qemu_storejet | Local QEMU executable with usb-uas-storejet and its adjacent pc-bios directory, for 10x64-restage |
| isos.98se | Required Windows 98 SE ISO path, relative to bases or absolute |
| isos.me, isos.98fe | The same for the me-upg and 98fe-upg legs. The first edition's image needs a WIN98 folder with the installation files |
| tools.upgrade-probe-x86, tools.upgrade-probe-amd64 | Built probe paths |
| tools.upgrade-seed-98se, tools.upgrade-seed-xp, tools.upgrade-seed-764, tools.upgrade-seed-1064 | Seed directories with startup.qcow2 and startup.json |
| run_root | Temporary work root for the xHCI98 bridge, outside the stage's runs directory |
| x98.source | Extracted xHCI98 distribution with INSTALL.BAT |
| x98.tools | Directory laid out as the standalone tool folder, with probe86.exe, probe64.exe, the architecture folders for RDCUDEV.EXE, and E0CM.EXE for 9x |
| x98.seeds | Directory containing the standalone guest seeds and receipts, named by guest |
| x98.fixtures | Directory with the standalone UAS, BOT and evidence disk templates |

The x98 paths are on the target machine. Relative paths resolve from
the stage directory.

For gate staging, stage_tools accepts the probe and seed paths by the
same names. QEMU must support the accelerator query and the test device
models. The disposable media, overlay and writable fixture volumes are
created per leg. The fixture volumes have distinct MBR signatures to
avoid conflicts with the IDE Setup medium. QEMU and the fixture helpers
stay within the queued process. The runner removes the private working
media once it has retained the evidence.

## Evidence

The run directory has result.json, the input archives, per-start serial
logs, the captured Setup logs, the guest's raw device inventory and
binary copies of the INF and images resolved from each binding, and the
disk challenge and read-back bytes. The host reads the written file
directly from the fixture disk after shutdown. The post-restart guest
also reads the original file and copies the bytes to the evidence disk.
QEMU's UAS command trace confirms transport activity. The result includes the
verified startup hashes and hashes of the captured driver images for
started devices in the before and after snapshots.

For Windows 98 SE the probe logs its ExitWindowsEx request and return.
The host keeps the QMP guest-shutdown receipt or the screen and
register samples for the permitted shutdown flake. The keyboard
probe reports its focused window and the client origin before each
character. The host checks the current screen for its paint pattern
and records each character sent through the USB keyboard.

- previous-installed requires Setup exit 0 or 3, started devices with
  the published INF and image hashes, and a readable pre-upgrade file.
  False or unread previous evidence gives INCOMPLETE because the
  upgrade premise is missing.
- candidate-setup-exit requires exit 0 or 3 in the candidate's serial
  and Setup evidence. A recorded Setup failure fails the leg once
  the previous premise is established. The judge recognizes a QEMU
  flavour refusal when the archived controller marker, the Setup log
  and the serial exit agree.
- old-drivers-replaced compares the same device instances with the
  candidate inventory and DriverVer. On Windows 2000 and XP, the bound
  INF may match the previous package if the packages differ only on
  that INF's DriverVer line. The image still must match the candidate.
  On 98 SE the final WININIT rename
  list must have no remaining replacement for the checked images. The
  CDC check uses the package INF and compares the in-box usbser image
  against the previous reading. XP Bulk-Only keeps the in-box image.
  If all role files match the previous release, the two packages
  cannot prove replacement. For Windows 10 the controller image must
  differ. Plan warns about these cases. A reading that cannot prove
  replacement leaves its replacement checks unread.
- devices-work-after requires the prewritten file's original bytes,
  the host disk read-back, and a random challenge typed through the
  xHCI USB keyboard. The host sends a key only on a fresh guest marker
  from the foreground probe window after the preceding key arrived.
- no-leftover-bindings checks the installed device inventory for old
  xHCI98 services and registry-only instances still on previous binding
  bytes. A legitimately identical file in both manifests is accepted
  wherever the leg verifies a binding rather than a forced replacement.
- uas-driver-replaced, uas-bridge-replaced and drive-letter-returns
  cover the UAS stack where required. On 98 SE the bridge must be bound
  to the candidate INF and PDR in SYSTEM\IOSUBSYS.
- inbox-uas-retained checks the same started UASPStor device and image
  and reads whether the rdcuas service or installed image appeared.
- fd-trusted checks Windows 7 test mode and both trusted certificate stores.

For previous and candidate INF readings on 98 SE, the cached bytes
must equal the shipped INF, the installer's media projection, or the
UAS or IOS bridge INF with its staging CopyFiles line removed. The
media projection uses the recorded Setup install folder or its guest-recorded
short alias, plus the INF's package subfolder. It rewrites field 4
of the undecorated SourceDisksNames rows. DriverVer and SYS and PDR
digests are checked against the package. If the Setup log does not
give a usable install folder, the leg records why media projection was
unavailable. A runner failure contradicted by passing raw
evidence leaves that check unread. A verified false check fails the leg
even when other checks are unread, the runner reports a rig error, or
the shutdown flake evidence is unverified.

Only the 98 SE legs allow FLAKE-0031. The run must reach its recorded
shutdown request, retain a screenshot and three raw register samples,
and show protected-mode ring-0 execution in one area with HLT=0 in
every sample before the host quits QEMU. All required checks must
still read true.

The native guest probe implements the storage and device reads directly.
The CDC USB-redirection model comes from the package-set fixtures.
mididev.py is adapted from rdc-usb-function-drivers'
tests/guests/midi/mididev.py. pad_gip.py and pad_xusb.py come from the
package-set f1 guest fixtures. The installer upgrade rig supplies the
xHCI98 evaluator and startup-seed method, and the shared guest tools
supply QMP, profiles and the FAT reader.

## Follow-ups (98se-upg)

- The previous-release bind of the serial (rdcuser9.inf, Class=Ports) and
  gamepad (rdcupad9.inf, Class=HIDClass) INFs through the probe's SetupDi path
  (DriverPath, DI_ENUMSINGLEINF, DIF_INSTALLDEVICE) answers error 2 on 98 SE
  while the system's own Add New Hardware wizard binds both from the same
  folder (rg37 evidence); SourcePath, the CD source and the source folder are
  ruled out (rg39). The probe path is still used for the unpublished
  0.1.1.0 control. The later previous-release path uses Setup's driver
  offer and needs a guest reading.
- The product's upgrade does not rebind these two drivers: for a verified
  binding it queues the changed rdcuser.sys or rdcupad.sys for replacement at
  the next start (WININIT.INI rename) and leaves the bound INF in place
  (rdcu_inst_eng.c, sys_9x_queue). judge.py (the old-drivers-replaced check,
  about line 173) asks for the candidate's bytes for the bound INF: whether
  that check should accept the previous bound INF with the candidate image is
  an open question for the gate's definition.
