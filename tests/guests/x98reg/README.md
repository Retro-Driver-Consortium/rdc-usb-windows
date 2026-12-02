# xHCI98 regression triggers

OS and USB stack procedures for issues 3, 4, 5, 6, 7, 9 and 20 are in
the sibling [x98os rig](../x98os/README.md), with controller coverage,
binding evidence and explicit fixture gaps. This rig's selftest also
runs that sibling's synthetic checks.

Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

This rig runs this project's qemu-flavour package through the exit matrix,
importing run_matrix and legs rather than copying them. It registers five
additional legs. Each value is set in the driver key before the cold start
that runs its leg, using the matrix's L-<name>.REG and LRESET.REG protocol.
The normal matrix machine is retained except for the SuperSpeed start and
the boot-attached keyboard described below. No driver behaviour is changed.
Every result is an emulator reading. No leg has run yet. The self-test uses
made-up texts and records, and is not an emulator reading.

The NT QEMU install uses the shared matrix's RDCUDEV update route for
rdcuxhci.inf, rather than RDCUINST, which accepts RELEASE images only.
Supply --rdcudev with a folder containing x86/RDCUDEV.EXE and, for x64
profiles, amd64/RDCUDEV.EXE. The package still needs PACKAGE.TXT and the
matching nt-x86 or nt-x64 driver folder. The leg settings REG files are
applied as before. This rig has no 98 SE/ME legs.

## Evidence limits

Core source references below are repository-relative to rdc-usb-core at
4fc6603c7d50fcde0921a8ac7bb1efeae37e69b4, the commit in
src/wdm/core.commit. Both available checkouts had a newer HEAD; the cited
core contents were read from the pinned commit. Windows references are
relative to this tree.

The qemu flavour defines XHCI_DBG_LIVE and XHCI_DBG_E9
(src/wdm/sources:215). XHCI_DBG_VALUE calls XhciDbgValue
(core src/xhci/xhci_dbg.h:144); it emits label= followed by eight uppercase
hex digits (core src/xhci/xhci_dbg.c:182). HcdDbgEmit sends the finished
line to the port sink (src/wdm/rdcu_hcd_log.c:843); WRITE_PORT_UCHAR at
src/wdm/rdcu_hcd_log.c:783 writes port 0xE9. Counter traces use this channel.

XhciLogNote and XhciLogNoteLocked only append to the ring
(core src/xhci/xhci_cmd.c:188,197). They do not mirror their labels to
0xE9, even in the qemu flavour. Recording and emission are separate
(core src/xhci/xhci_log.c:42). The matrix's Tree reports can hold those
notes, but this judge reads the leg start's debugcon and matrix checks.
It therefore does not require a ring-only note which can never occur in
that debugcon. PASS here means the stated observable checks passed under
the requested settings; it does not prove the unobservable internal branch.

## Legs

All five apply to the matrix's 2000-to-10 profiles, including its x64
profiles. The four storage legs are kind dev; x30aud is kind audio.

| Leg | Issue and trigger | Required evidence | Forbidden evidence |
|---|---|---|---|
| x11e460 | Issue 11, Sunrise Point SSIC table: RdcUsbQemuPsiE460=1; p2=4,p3=4 on this start only; matrix stick on connector 3 uses its SuperSpeed half | Device enumerated at root port 3, nonzero SuperSpeed decode count, matrix stick write/compare/read and host readback | Enumeration failure for root port 3 |
| x12busy | Issue 12, boot BUSY retry: RdcUsbQemuStartHold=3000; keyboard attached at power-on on connector 1 so enumeration can meet the hold | The keyboard enumerated at root port 1, the stick at root port 3, and matrix stick checks/readback | Enumeration no-slot failure on any port |
| x12dead | Issue 12, dead line: RdcUsbInterruptMode=0, RdcUsbQemuDeadLine=1 | Stick enumerated at root port 3 and matrix stick checks/readback. An auto line start passes with a valid checksummed successful M86 record, a line grant and line delivery. A successful auto message start with a message grant is N/A when no start with a line grant or line delivery is present. | None |
| x31ring | Issue 31, pre-1.0 small ring: RdcUsbQemuHciVersion=0x96, RdcUsbXhciEventRingTrbs=1024, arg big | Stick enumerated at root port 3, matrix stick checks/readback and 32 MiB unplug/replug compare | None |
| x30aud | Issue 30, Windows 2000 usbaudio SELECT_INTERFACE with header length 0: matrix usb-audio and tone | Matrix tone analysis says heard; malformed counter observed as zero; on 2000, SELECT_INTERFACE short-header-served trace with length 0 | Any observed nonzero malformed-URB counter |

The SS stick uses the unchanged matrix dev_args and plug methods on bus
connector 3. QEMU automatically selects its fastest supported speed.
With p3=4, the USB 3 root ports are 1 to 4 and the USB 2 halves 5 to 8
(tests/guests/ss/run_ss.py:41 and tests/guests/ss/README.md:11).
usb-storage has no usb_version property
(tests/guests/ehci/run_ehci.py:100). No unsupported property is set.

Setting semantics and unavailable witnesses:

- x11e460: only value 1 enables the table override
  (src/wdm/rdcu_hcd_ctl.c:949; HcdSvcQemuPsiE460 at :1046;
  core src/xhci/xhci_caps.c:1366, XhciQemuPsiE460 and the override).
  enum.port.speed is a ring note (core src/xhci/xhci_enumctl.c:3600),
  using XhciPortSpeedSource (core src/xhci/xhci_caps.c:717) and
  XhciEnumNoteSpeed (core src/xhci/xhci_enum.c:873). It cannot prove ID 4
  took the default-ID path through debugcon. The fallback checks successful
  SuperSpeed enumeration and I/O with the injected table.
- x12busy: the hold is milliseconds, capped at 3000; absent or zero holds
  nothing (src/wdm/rdcu_hcd_inj.c:105-115,1378-1392). It withholds drains
  for the start's No Op and releases when BUSY is met (:191-197).
  enum.cmd.busy.end (core src/xhci/xhci_enumctl.c:246) is ring-only;
  no direct BUSY-retry witness reaches debugcon. This leg checks the
  absence of a no-slot failure and continued I/O under the hold.
  The matrix normally plugs its first keyboard too late, so this subclass
  adds it at power-on and marks it already plugged after start.
- x12dead: value 1 latches dead-line injection immediately; larger values
  are bounded to 100001 and enable a delayed latch
  (src/wdm/rdcu_hcd_ctl.c:2981-2989;
  core src/xhci/xhci_poller.c:549-556). Auto mode permits moving from line
  to polling (core src/xhci/xhci_poller.c:794-813). intr.moved at :693
  and intr.moved.masked at :707 are ring-only. M86 is the start decision,
  not a later polling-move record: its validation establishes an initial
  line start, and continued stick I/O is the available fallback. A later
  move to polling is not directly established by this judge.
- x31ring: nonzero versions below 0xFFFF are accepted and applied before
  ring choice (src/wdm/rdcu_hcd_ctl.c:528-537). Versions below 0x100 hold
  the small ring (core src/xhci/xhci_caps.c:1026). evt.ring.held
  (src/wdm/rdcu_hcd_ctl.c:590), evt.ring.hciversion (:584) and evt.ring
  (:593) are ring-only. There is no debugcon held-ring/start-size line;
  continued enumeration and the big-file check are the fallback, without
  claiming to measure the allocated ring size.
- x30aud: short headers are counted and served
  (src/wdm/rdcu_hcd_urb.c:1355-1375). The direct trace at :1371 reaches
  debugcon; urb.header.short at :1374 does not. Function 1 and length 0
  encode 00010000. Malformed refusals increment UrbsMalformed (for
  example :1344), which the counter channel reports. Its observed nonzero
  value fails the whole audio start, even if another request caused it.
  Counter traces have a per-site output budget; silence alone cannot prove
  no refusal, so the zero sample is also required.

## Pattern sources

Regex matching is case-sensitive, within the selected start only. In this
table NZ means exactly eight uppercase hex digits other than 00000000;
HEX4 means four uppercase hex digits. Numeric matches end at a word
boundary. The literal regexes are in x98_check.py. Required means at least
one match; forbidden means no match anywhere in that start's text.

| Leg | Rule | Pattern | Source file:line |
|---|---|---|---|
| x11e460 | Required | hcd: device enumerated at location=00000003 | core src/xhci/xhci_enumctl.c:3943 |
| x11e460 | Required | port speed decoded - superspeed=NZ | core src/xhci/xhci_cntrace.c:99 |
| x11e460 | Forbidden | hcd: enumeration failed, port/cause=0003HEX4 | core src/xhci/xhci_enumctl.c:4168,4177 |
| x12busy | Required | hcd: device enumerated at location=00000003 | core src/xhci/xhci_enumctl.c:3943 |
| x12busy | Required | hcd: device enumerated at location=00000001 | core src/xhci/xhci_enumctl.c:3943 |
| x12busy | Forbidden | hcd: enumeration failed, port/cause=HEX40002 | core src/xhci/xhci_enumctl.c:4168,4177; core src/xhci/xhci_enum.h:77 (NO_SLOT=2) |
| x12dead | Required | hcd: device enumerated at location=00000003 | core src/xhci/xhci_enumctl.c:3943 |
| x12dead | Parsed requirement | M86 S with valid checksum, mode 0 and status 00000000. Grant 1 and delivery 1 qualify for PASS. Grant 2 and delivery 3 (MSI), 4 (MSI-X) or 5 (message) qualify for N/A if no start with a line grant or line delivery is present. | src/wdm/rdcu_hcd_msi86.c:248-263; tests/guests/matrix/legs.py:246-267 |
| x31ring | Required | hcd: device enumerated at location=00000003 | core src/xhci/xhci_enumctl.c:3943 |
| x30aud | Required | URBs refused - malformed=00000000 | core src/xhci/xhci_cntrace.c:63 |
| x30aud | Required on 2000 | hcd: URB header short, served, function/length=00010000 | src/wdm/rdcu_hcd_urb.c:1371-1372 |
| x30aud | Forbidden | URBs refused - malformed=NZ | core src/xhci/xhci_cntrace.c:63 |

The common label=value format is core src/xhci/xhci_dbg.c:182-190.
The M86 line is formatted and sent through XHCI_DBG_TEXT by
src/wdm/rdcu_hcd_msi86.c:144-160. The matrix's existing start_records
parser supplies the checksum and field interpretation; it is imported.

## Running

Use Python 3 and the same QEMU and prepared bases as tests/guests/matrix.
Supply an installed base for the selected profile; it is overlaid as the
matrix does. The package must be this project's qemu flavour, in the
layout made by tests/guests/installer/make_pkg.py, including its installer
and tools. A release-flavour package cannot supply the required traces.
--flavour qemu is mandatory, an assertion about the supplied package;
the rig does not build it or independently certify its flavour.
For x64 use the signed package, certificate and --rdcudev folder the
matrix documents. Supply E0CM.EXE as for the matrix. All paths below are
placeholders for caller-supplied inputs. Use a fresh work/profile folder.

```
python tests/guests/x98reg/run_x98reg.py one --guest 2000 --base <image> --package <qemu-package> --e0cm <exe> --work <work> --port <N> --flavour qemu
python tests/guests/x98reg/run_x98reg.py one --guest xp --base <image> --package <qemu-package> --e0cm <exe> --work <work> --port <N> --flavour qemu --legs x11e460,x31ring
python tests/guests/x98reg/run_x98reg.py check --dir <work>/<profile>
python -I tests/guests/x98reg/selftest.py
```

one defaults to all five legs with phases 2 to 4 skipped, using the matrix
install phase and unchanged MLEG.CMD leg helpers. --legs all means these
five, not every matrix leg. The other matrix leg input options are accepted;
--cdrom, --layout and --qemu have their matrix meanings. one finishes the
matrix record and runs check; a failed run or check returns nonzero.
The rig does not offer the xHCI98 control driver: the triggers target this
project's package only.

check reads result.json, each leg_boots entry's debugcon-<start>.log and,
for audio, audio-<start>.wav using legs.analyse_wav (at least two seconds
of tone by the matrix's analysis). Storage requires the guest checks
<leg>-stick-write and <leg>-stick-read from MLEG.CMD:695-731 and host
L<nn>.BIN SHA-256 equal to rand_sha256, as recorded by Matrix.finish
(tests/guests/matrix/run_matrix.py:664-689). x31ring also requires
<leg>-big from MLEG.CMD:485-518. Missing checks fail. An earlier failure
is retained if a later duplicate check says PASS. No per-start log is
substituted with another start's text.

check.txt and check.json contain PASS, N/A with the observed message
delivery and reason, FAIL with the missing/forbidden pattern or matrix
evidence, or NOT RUN for an absent start. The command exits 0 when at
least one leg is judged and all judged legs are PASS or N/A. An x12dead
message start still requires stick enumeration, both stick checks and
host readback. Unselected legs remain NOT RUN. A selected leg that
never began fails the command. No actual guest result is supplied in
this folder. The self-test checks all required-pattern omissions and
forbidden-pattern appearances for each leg, the 2000-only audio rule,
missing matrix evidence, registration, reset values, argument changes
and source-file encoding. It starts no guest and suppresses
imported-module bytecode writes.
