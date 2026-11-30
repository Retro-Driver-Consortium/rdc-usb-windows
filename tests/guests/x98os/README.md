# OS, USB stack and controller model issue legs

Design records 0078 and 0084. The sibling of x98reg reuses matrix overlays, package
media, COM1 poller, wizard answers and functional probes. Every run starts
from a fresh overlay. No queue is submitted by this rig. Missing inputs
and missing replies mean NOT READ, never PASS.

## OS-side jobs and bindings

| Guest | Procedures | Controller sets |
|---|---|---|
| 98se | x05idle, x06fs (except ehci), x09reen | xhci, ehci, uhci, ohci |
| me | x09reen | xhci, ehci, uhci, ohci |
| 2000 SP4 | x06fs | xhci, ehci, uhci, ohci |
| xp SP3 | x04xp, x05idle | xhci, ehci, uhci, ohci |
| 7 SP1 x86 | x05idle, x07ena | xhci, uhci, ohci; extra ehci control |
| 2000 SP4 | x20hcd | mixed |

xhci is qemu-xhci on rdcuxhci. On 98 SE and ME, ehci is standalone
usb-ehci (8086:24CD), without companions, and every HID device requests
usb_version=2 so it runs at High Speed; usb-storage is already High Speed.
These jobs require rdcuehci.sys on that function. 98 SE uses
w98se-nonusb.qcow2, ME a stock EHCI-free base, and the installer /ehci
switch, preserving record 0061's companion policy.

On 98 SE/ME EHCI, x06fs is skipped: NOT READ by design, never PASS.
Full/Low-Speed devices at root and behind a Full-Speed hub need a
companion, served by Windows' own driver and read by the uhci job.
The plan omits x06fs there and saved checks report the skip explicitly.

Other EHCI jobs retain ICH9 EHCI with all three UHCI companions at one
multifunction slot (masterbus/firstport route all six connectors).
Every RDC EHCI job expects rdcuehci.sys; companions keep the system's
UHCI driver. Storage class support must be
installed independently on 98 SE; a complete NUSB/SweetLow stack is not
an EHCI-free base. See docs/testing/ehci-base-images.md and the existing
rig98 and rdcu-9x rigs.

On 2000 SP4 and XP SP3 the installer /noehci keeps its normal policy, then
RDCUDEV havedisk explicitly installs the package's nt-x86/rdcuehci.inf,
exactly as the ehci rig does. Supply --rdcudev with RDCUDEV.EXE. The next
cold start reads the binding, not merely the install exit. The package's
RDC EHCI image comes from the release build; no EHCI debug-log check is
claimed. The mixed job also expects RDC EHCI, system companions and OHCI.

The RDC EHCI INF's Vista-and-later models section is deliberately empty.
7-ehci-control is therefore an extra Windows usbehci control, never an RDC
EHCI reading. UHCI/OHCI sets on 98 SE through 7 read Windows' own
uhcd/openhci (98 SE, ME, 2000) or usbuhci/usbohci (XP, 7). Standalone UHCI
is PIIX3 and OHCI is pci-ohci. Record 0052 binds the embedded RDC cores on
NT 3.1 to 4.0 and Windows 95 instead; their controls are described below.

OS-side jobs select pkg/qemu: qemu-flavour xHCI, release-flavour EHCI,
the copied installer and Tree. The scratch package manifest hashes every
payload file. The model jobs select pkg/release: release-flavour xHCI and
EHCI, with the same tools. Neither is a published release package.

## OS procedures and evidence

Sources: xHCI98 3.6.0.0, snapshot, docs/issues/03 through 20.

| Leg | Stimulus | Judged guest evidence |
|---|---|---|
| x04xp (issue 4) | first stick/composite attachment, then replug | started parent/interface nodes, same instance IDs, storage compares/host hash and separate tone captures before/after |
| x05idle (issue 5) | five quiet minutes, then storage hotplug | empty USB branches, host-timed guest markers, started stick and storage compares/host hash |
| x06fs (issue 6) | FS keyboard at root; FS keyboard/mouse below FS hub; then nested FS hub | guest subtree snapshots, three USB keyboard tokens, mouse probes and completed procedure |
| x07ena (issue 7) | four CPUs; audio, storage and keyboard attached through controller disable/enable | actual operation exits, stopped Code 22, same started identities, storage, keyboard and separate before/after tones |
| x09reen (issue 9) | mouse attached through disable/enable | stopped Code 22, operation exits, same started identities, before/after mouse movement and no duplicates |
| x20hcd (issue 20) | EHCI disabled, xHCI restarted, EHCI enabled | every selected controller started, disabled snapshots, Tree opened and named all six controllers before/after |

The EHCI FS topology is a system-companion reading, not EHCI scheduling
FS traffic. Enable/disable cycles the companions too. UHCI's two root
ports require x07ena's three devices below a FS hub. Successful attachment
alone cannot pass. Registry exports identify Service or NTMPDriver;
E0CM supplies present-tree depth, status, problem and instance IDs.
Storage is compared in the guest and again by host hash after shutdown.
Keyboard tokens pass through USB alone; mouse probes require the active
USB pointer and changed pixels. Each tone has its own capture interval.

These outcomes cannot identify kernel PDO addresses, prove XP's internal
EP0 restoration path or prove selective suspend occurred during idle.
One enable cycle cannot exclude an intermittent race.

## Controller model legs

Use rdc-models2 through the wrapper's X98I_MODELBIN (local/box defaults
are in the wrapper). Runtime libraries must be on PATH and pc-bios beside
the executable. These legs require --flavour release and pkg/release;
there are no RdcUsbQemu* driver overrides. Missing binary or base returns
NOT READ before boot. Command lines, cap/slot traces, QMP evidence, model
stderr and per-leg Tree reports are retained. x12pirqoff changes only the
copied package INF's documented RdcUsbIntelIrqRoute setting to 0; it uses
a fresh overlay and records the effective medium's package hashes.

| Leg / guests | Model switches and fixture | Judged | Cannot establish |
|---|---|---|---|
| x11psi / XP SP3, 98 SE | qemu-xhci p2=4,p3=4, x-usb3-psi=0x04E00121+0x09C00122+0x13800123, x-psi-check=off, x-port-speed=1:4; usb-storage at connector 1 | started guest stick, guest/host storage comparisons, observed 5000 Mb/s link and controller Slot Context speed ID 4 | exact physical E460 port counts, firmware, or the guest's own displayed rate |
| x12pirq / XP SP3 | q35, ICH9-LPC x-d20ir=on,x-d20ir-reset=0x3210,x-pci-device-id=0x9cc3,x-pci-ids-at-reset=off; xHCI at 14.0, msi=off,msix=off, x-pci-vendor-id=0x8086,x-pci-device-id=0x9cb1,x-pci-subsystem-vendor-id=0x1028,x-pci-subsystem-id=0x062d,x-pci-revision=3 | QMP qom-get x-d20ir-writes > 0, started stick/mouse, storage compares and mouse probe | physical E7250 firmware, SSIC, or all PCI routing variants |
| x12pirqoff / XP SP3 | identical model, routing setting 0 | zero D20IR writes, automatic dead-line-to-polling transition in release snapshot, same functional checks | polling on a real chipset |
| x13vl805 / XP SP3, 98 SE | x-usb2-psi=0x01E00023,x-psi-check=off,x-pci-vendor-id=0x1106,x-pci-device-id=0x3483; usb-hub,tt=single; FS keyboard and mouse with usb_version=1,x-low-speed=on below it | both started children below hub, USB keyboard token, mouse probe, observed 12/1.5 Mb/s links and downstream Slot Context IDs 1/2 | VL805 internal TT firmware and babble quirks |
| x14uac / 7 SP1 x86 | qemu-xhci; usb-uac,uac=1,hs=off,feedback=on,capture=off,debug=1; sixty-second WAV on inbox usbaudio | trace reads HCCPARAMS1 CFC=0, running usbaudio, started USB branch, playback exit, at least 59 seconds and 59 seconds' frames plus feedback reads, no malformed packets | audible quality, DAC output or an exact count of kernel BAD_START_FRAME refusals |

Issue 11 uses test_replay_e460's counted PSI DWORDs verbatim. Issue 13
uses test_replay_vl805's HS-only USB2 table. A stock Full-Speed root hub
would itself report an unlisted root speed and miss the intended child
path; rdc-models2's tt=single gives a High-Speed upstream link and real
FS/LS children. hcd-xhci.c's HCCPARAMS expression has CFC bit 11 clear;
the trace must independently confirm it during x14uac. usb-uac's frames
counter counts accepted PCM frames, its fb counter feedback packets;
this is consumption by the emulated sink, not a sound-card recording.

Issue 12 requires a separately installed ACPI q35 base with a routed
interrupt above 15. Never substitute the normal pc-installed XP base.
The q35 base must support the rig's AHCI disk ports; the package medium
is on SATA port 1 and optional CD on port 2. The LPC identity changes after firmware POST (the model's default), keeping
firmware initialization on the stock ICH9 identity. The model LPC identity is necessary for the release quirk's chipset gate.
The QOM path is discovered by type, not a hardcoded anonymous device index.
7 x64 x12pirq/on-off is supported by --guest 764 with a suitable q35 base
and a complete signed x64 release package; no such base was verified and
no x64 job is queued. PCI identity does not emulate every vendor register.

These four causes are xHCI-specific: PSI lookup, Intel xHCI D20IR,
xHCI downstream speed decoding, and xHCI CFC/Frame ID scheduling. No claim
that those mechanisms exist on EHCI/UHCI/OHCI is made. The OS procedures
above and old-system controls cover the separate stack causes.

## Older-system RDC controls and remaining exits

oldlegs.py uses winwdm-usbd/run_oldinf.py and its HOSTCTL /inf (NT 4.0)
or WINWDM.386/wizard (95 OSR2) route. Supply a scratch-only hosted package
with rdcuehcw.inf, rdcuehci.sys, WDMHOST.SYS, HOSTCTL.EXE and WINWDM.386.
For 95 OSR2 include the INF's Windows 95 copy sources, including rdcupg.dll.
The host dependency is never copied to tracked text or a published package.
For uhci, ich9 and ohci each job makes three independent overlays: FS
keyboard at root, true LS mouse at root, and FS keyboard/LS mouse behind
a FS hub. ICH9's first connector belongs to its UHCI companion. Each
control retains the existing INF rig's controller/root/child enumeration
and host start/restart evidence. NT 4.0 mixed starts PIIX UHCI, OHCI and
the four-function ICH9 set on the same image, as a multiple-controller
start control. All these controllers expect rdcuehci, not a system driver.

These are explicitly incomplete issue exits: this adapter installs no
HID class package or keyboard/mouse probe, does not open HCD links through
Tree on NT 4.0, and HOSTCTL restart/eject is not operating-system disable/
enable. It always writes an overall NOT READ and returns 4, even when
its enumeration controls pass. NT 4.0 has no Device Manager cycle; the
Windows 95 Device Manager x09reen variant is not implemented. Keep these
limits with the resulting evidence; do not close the functional issues
from their underlying INF checks. Windows 95 additionally needs a DOS
boot floppy and X98I_W95_KEYS for the base's actual wizard dialogs.

## Other prerequisites and limits

x03comp / 98 SE remains NOT READ: the available HID devices are single
interface. usb-net has CDC/RNDIS interfaces but no compatible 98 SE class
package is staged; usb-ccid is single-interface and has no staged 98 SE class driver. usb-uac is
multi-interface audio and is not a safe replacement for the forbidden
98 SE stock usb-audio fixture (issues 0019/0032). No safe composite/class
pair was established. check.json keeps this gap apart from runnable legs.

Supply E0CM.EXE and the RDC Tree tool (required by mixed and model jobs),
RDCUDEV.EXE for explicit NT EHCI installation, and 98 SE CABs or --cdrom.
Bases must autologon and match run_e0's hardware profile and service pack.
First-attachment claims require no prior fixture instances. Model x12
uses q35 instead, with its own base. The normal 7 x86 issue-7 run uses four
CPUs. No guest response, failed collection or wrong binding can pass.

```
python -I tests/guests/x98os/run_x98os.py one --guest xp --controller x11psi --base IMAGE --package RELEASE_PACKAGE --e0cm E0CM.EXE --tree RDCUTR32.EXE --qemu MODEL_BINARY --work WORK --port PORT --flavour release
python -I tests/guests/x98os/run_x98os.py check --dir WORK/xp
python -I tests/guests/x98os/selftest.py
python -I tests/guests/x98reg/selftest.py
```

The host deadline includes setup; normal jobs reserve another twenty
minutes for a bounded USB keyboard probe, shutdown and host readback.
Selftests use synthetic guest/model records and launch no guest.

## Backported UASPStor on Windows 7 x64

x50uasp is a single Windows 7 SP1 x64 leg, selected by --guest 764
--controller x50uasp. It uses the existing x64 base profile, elevated
poller and boot-menu handling. Four cold starts enable test signing,
install the package's nt-x64/rdcuxhci.inf by RDCUDEV update, force the
external uaspstor.inf by update on USB\Class_08&SubClass_06&Prot_62,
then read the result. The binding helper requires the class-compatible ID,
then passes the selected node's actual hardware ID to the update API.
Both update operations allow the documented
restart-needed exit 3; post-start binding and functionality decide success.

Use the signed x64 package directory directly (--package); its root must
contain rdcutest.cer and nt-x64 must contain the signed SYS, INF and CAT.
This leg does not require the installer matrix's PACKAGE.TXT layout.
--rdcudev names the directory containing the AMD64 RDCUDEV.EXE built by
rdcu-nt/build-rdcudev.cmd. --uasp-pack is required and names only the
external backport's x64 directory, including its INF, SYS, CAT and any
other dependencies. No external files belong in this tree or a package.
The rig copies that directory only to the fresh run medium's UASP folder
and records its payload hashes in uasp-payload.txt. Missing pack, base,
model binary, package inputs or device tool returns NOT READ (exit 4).
No queue is submitted. The portable wrapper supplies local/box defaults.

The model must provide usb-uas-storejet (Bulk-Only alt 0, UAS alt 1 and
CLEAR_FEATURE(ENDPOINT_HALT)); stock usb-uas is not interchangeable.
qemu-xhci has four SuperSpeed ports. Each start attaches the same newly
created 128 MiB raw disk, serial UASPTEST01; StoreJet itself creates its
scsi-hd child. The disk is independent of the OS and package media.
The probe follows the UASP SCSI-controller association to that disk and
checks its serial, size and nonzero disk index before diskpart cleans it.
It requires a started UASPStor devnode, installed UASPStor version
6.2.9200 and a started rdcuxhci controller,
formats that disk as NTFS at an unused U:, then copies and compares four
fresh 16 MiB files. Every round also dismounts and rereads the volume.
Code 10, no disk and comparison failures are FAIL with probe evidence;
no completed guest reply is NOT READ (exit 4). E0CM snapshots independently
require DN_STARTED and problem 0 after the binding's cold start.

--tree optionally names RDCUTR64.EXE. Its report is retained and, when the
selected HCD exposes at least 320 counter words, the judge records
UsbdxV1Answered, UsbdxStreamOpens and XferShortRefused. That report lists
nonzero counters only; an omitted word is recorded as zero only with a
readable complete counter block. Refusals or no V1 answers then fail.
Without a readable report, counters stay unknown; no zero is invented.

Source: xHCI98's record 13 sections 6.13.11-6.13.12 and run-50 section
50.25, at the repository and commit identified above. This is an xHCI
static-stream/client-contract reading, not a stream test for EHCI, UHCI
or OHCI. The general short-packet policy also concerns EHCI; UHCI/OHCI
have different documented semantics. This leg does not claim those exits,
error recovery under injected faults, or a physical bridge reading.
The Python selftests use synthetic records only, never boot a guest and
are not driver host regression tests.

```
python -I tests/guests/x98os/run_x98os.py one --guest 764 --controller x50uasp --base IMAGE --package SIGNED_X64_PACKAGE --uasp-pack EXTERNAL_X64_FOLDER --rdcudev AMD64_TOOL_FOLDER --e0cm E0CM.EXE --tree RDCUTR64.EXE --qemu MODEL_BINARY --work WORK --port PORT --flavour qemu
```

## Installation profiles

Record 0080: 98 SE and ME xHCI jobs, including controller models, walk the
initial Add New Hardware wizard using rig98's sequence and the medium's
D:\PKG\98-ME folder before setting up the poller. Copy prompts retain the
package and Windows source folders. An accepted wizard restart ends the
setup VM. The host starts QEMU cold on the same overlay and resumes setup.
It waits for a stable desktop before starting E0SETUP and requires a fresh
COM1 acknowledgement. RDCUINST still runs. Exit 4 is accepted only on
these jobs when the later per-leg records prove rdcuxhci binding and
healthy started devnodes. Exit 0 or 3 also requires binding. A wizard walk
alone cannot pass a reading.
These profiles expect the run medium at D:, as the existing rig98 does.

XP x12pirq and x12pirqoff require a q35 base with autologon, an ACPI HAL
and the legacy piix3 IDE driver installed. The profile supplies the
base's documented 1024/255/63 geometry, disables the 64-bit PCI hole and
ACPI bridge hotplug, and places both disks on that IDE controller. The
US-Dvorak layout remains the default; --layout can override it. IRQ allocation remains to be read from guest evidence; the model judge
requires the routing counter and device functionality.

On XP x12pirq and x12pirqoff, a first RDCUINST exit 4 requests a Windows
restart and one retry on the same overlay. The rig allows up to 420 seconds
for QEMU to exit cleanly, limited by the run deadline. The Found New
Hardware watcher can finish pending pages during the retry boot. The
first attempt retains `logs/install.txt` and `logs/install-out.txt`.
The retry retains `logs/install-retry.txt` and `logs/install-retry-out.txt`. Both exits are
in the serial evidence and result record. Exit 0 or 3 enables the cold
measurement boot and its binding and functional checks. A second exit 4
fails the leg. A restart request without a retry exit leaves the leg unread.
Both outcomes list both attempts' log paths.
