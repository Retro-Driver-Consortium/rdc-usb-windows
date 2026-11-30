# 0078 - OS and USB stack regression guest legs

Status: Agreed under the maintainers' blanket decision, independent
agreement obtained before implementation.

The x98os sibling of x98reg uses the exit matrix's overlays, base profiles,
installation and COM1 poller. It changes no driver or production behaviour.
One job installs once, then reads the applicable issue procedures in one
system/controller boot sequence. Jobs have a fixed host deadline and keep
all evidence. No guest jobs are submitted by this change.

The sets are qemu-xhci; ICH9 EHCI with its three UHCI companions; standalone
PIIX3 UHCI; PCI OHCI; and, on 2000, all of xHCI, the EHCI set and OHCI.
Record 0052 leaves UHCI/OHCI with Windows on 98 SE and later. EHCI uses
rdcuehci on EHCI-free 98 SE/ME bases and by explicit Have Disk installation
on 2000 SP4 and XP SP3. The separately named 7 EHCI job is a system-stack
control. xHCI uses rdcuxhci. Binding evidence accompanies each reading.

Issue procedures are first composite installation (3), first storage and
composite attachment and replug (4), an empty bus for five minutes before
storage hotplug (5), Full-Speed keyboard at root and behind a Full-Speed
hub with a Full-Speed mouse, then below a second Full-Speed hub (6), controller disable/enable with composite,
storage and HID attached (7), mouse attached during disable/enable with
unchanged instance IDs (9), and mixed controllers with EHCI disabled,
xHCI restarted, EHCI enabled and every controller found by USB Tree (20).
Issue 7 retains four virtual CPUs. UHCI's two root ports require the three
devices behind a Full-Speed hub; that topology difference is explicit.

QMP supplies the stimulus only. The judge requires guest begin/end markers,
complete E0CM snapshots, zero problem codes and DN_STARTED, controller
binding evidence, operation exits and an observed disabled state. It checks
identity across enable/replug, actual storage compares and host readback,
USB keyboard tokens, mouse evidence and an audible tone where used.
Missing responses or incomplete evidence are NOT READ; observed failures
are FAIL. Neither is success. No completion marker, host attachment or
controller trace alone can pass a leg.

Stock QEMU usb-audio stays unplugged on 98 SE (issues 0019/0032). Without a
safe composite fixture and its class driver, issue 3 is a reported GAP,
never a substitute pass from a single-interface keyboard. Stock USB HID
models do not offer a Low-Speed child: the Full-Speed hub/Full-Speed child
reading of issue 6 is supported, a Low-Speed variant is not claimed.

Validation uses isolated Python selftests with synthetic guest records,
missing and failed evidence, duplicate instance IDs, Code 2/31, missing
controllers and incorrect binding; command and script generation are
checked for every planned combination. These are rig checks, not guest
readings or controller driver host tests. Guest readings remain owed.

## Controller model and binding follow-on

The model legs use release-flavour driver binaries and rdc-models2's
controller properties, never the driver's QEMU-flavour overrides. Issue
11 supplies the incomplete E460 PSI table and a SuperSpeed stick; issue
12 supplies the wrong ICH9 D20IR and the E7250 PCI identities, with repair
on and off in separate overlays; issue 13 supplies the VL805 HS-only
USB2 table, a High-Speed single-TT hub, Full-Speed keyboard and Low-Speed mouse;
issue 14 supplies CFC=0 and asynchronous UAC1 playback for sixty seconds.
These causes are xHCI capability, routing and scheduling mechanisms, so
no EHCI/UHCI/OHCI reproduction of those mechanisms is claimed.

Each judge also requires started guest nodes, actual storage/HID/audio
work, the model's speed or counters, and a complete per-leg report. Missing
inputs are NOT READ before boot. Model counters are not guest outcomes.
Release reports expose the polling transition without needing debugcon.
PSI tables, slot speed traces, command lines and model stderr are retained.

EHCI jobs on 98 SE and ME use EHCI-free bases and /ehci; 2000 SP4 and XP
SP3 use the established EHCI rig's explicit RDCUDEV havedisk installation.
A different binding fails. Windows 7 is an explicitly named Windows-stack
control: the RDC INF deliberately has an empty Vista-and-later section.
Old-system controller jobs use rdc-winwdm and the older-systems INF for
rdcuehci. Enumeration, host restart and HCD naming are distinguished from
HID class functionality and operating-system disable/enable; absent class
support or operations remain NOT READ, never synthetic passes.

Selftests check the generated properties and guest scripts, accepted
synthetic evidence and rejection of missing, failed or unrelated evidence.
Temporary altered judges check guard sensitivity only; no driver defect
is claimed to have run on a host. No guest job is submitted here.

## Backported UASP client follow-on

The maintainer-requested x50uasp procedure adds one Windows 7 SP1 x64
reading using the existing x64 profile and test-signing sequence. It
changes no driver behaviour. The package's signed x64 HCD is installed
by RDCUDEV's forced update; the external UASP client INF is then forced
on its class-compatible interface and the machine starts cold again.
The backport is a path parameter only and is copied only into run media,
never into this repository or a package. Payload hashes remain run evidence.

The fixture is usb-uas-storejet on SuperSpeed qemu-xhci with one new raw
128 MiB SCSI disk. StoreJet offers Bulk-Only alternate 0 and UAS alternate
1 and handles endpoint-halt clearing. Stock usb-uas is not a substitute.
A started UASPStor interface alone cannot pass: the probe must find its
associated disk, format it and compare four fresh 16 MiB writes and reads,
including dismounted rereads. The unique run disk's serial, size and
controller association constrain diskpart's target. Completed E0CM trees
also require DN_STARTED and zero problem codes for the HCD and UAS node.
Missing prerequisites and silent or incomplete guests remain NOT READ;
Code 10, no disk and failed comparisons are FAIL. Optional x64 Tree
reports retain the V1, stream-open and short-refusal counters when exposed.

This exit concerns xHCI streams and the 0x602 client contract (0011 and
0001). It does not claim stream support on EHCI/UHCI/OHCI; the short-read
policy's broader controller-specific semantics remain separate exits.
Validation consists of synthetic positive, absent and failed evidence,
script/argument checks, and temporary altered judges. Those altered
copies establish evidence-guard sensitivity, not a driver defect's guest
reproduction. No guest is submitted by the rig or its selftests.

## Requested power-off

The E0 and x98os leg loops act on the poller's E0 POWEROFF line
before the periodic dialog watcher sends any more keys. If a QMP
operation fails while QEMU is shutting down, the host gives QEMU up to
30 s to exit and flush its files. The x98os job's remaining deadline
can shorten that wait. Recovery requires exit 0 and a complete E0 POWEROFF
line in the current start's COM1 log. The usual phase and
end markers still determine which leg runs next and whether the reading
is complete. A timeout, nonzero exit or missing marker preserves the
original error and the runner still cleans up QEMU. Guests that need
the host to switch them off retain the existing screen and disk checks.

Host selftests exercise both loops with synthetic COM1 logs and process
exits, including a marker arriving while QEMU exits and a marker left
by an earlier start. The mouse check exercises QMP selection of the
sole USB HID mouse before measuring movement and errors for zero or
multiple matches.
