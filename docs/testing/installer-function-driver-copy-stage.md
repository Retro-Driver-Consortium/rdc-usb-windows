# Installer function-driver copy and stage

Design record [0002, section 9.12](../design/0002-installer-and-tree-adaptation.md#912-copy-all-applicable-function-drivers-and-stage-the-selected-drivers).

## Media and method

The Windows 0.1.2.0 change is in merge
`2bb9d495207abadfe3558b7180b7ee4a3d53c89f`. The 98-up QEMU archive
`rdcu-copyall-98-up-qemu.zip` was built with the equivalent installer
source at `d274381b06d625f7a354d4cc406047b78d8556e6`. Its Welcome page
reports 0.1.1.0, matching that source revision's version header. The same
archive includes the x86 NT payload used by the XP preview.

| File | SHA-256 |
|---|---|
| Archive | `1cf65c18acb1f47d001c41ad6b3264b4a491559d50bd34ab892afa7e33149838` |
| `SETUP.EXE` | `83128dbea4642c2cde8cd1f3d5c5f06da4c5b2e4ea2f5a92bfd681cc23829625` |
| `RDCUWIZ.EXE` | `55f48b107aa1c8cfd99a4c0f152b947cc187124333a3cb73096eafa9d9d2f596` |

Preflight matched both archive inventories and all 117 member digests.
The rig verified the package again for each run. The queue used fresh QEMU
overlays of hash-checked Windows 98 SE, ME and XP SP2 bases. The 9x
installer destination was `C:\USBTEST`. The probe checked each offer's
state before Install. File checks compared the path, size and SHA-256
of every applicable raw copy, including the UAC1 README on 98 SE, and
matched each journal hash. Windows ME uses its own printer support with
the RDC printer INF extension. The full RDC printer triplet applies to
98 SE.

## Readings

| Leg | Job | Verdict | Evidence |
|---|---|---|---|
| L1, Windows 98 SE, empty selection | `copyall-0120-l1-r6` | PASS | 28 raw files and journal entries matched. No function files were staged. DevicePath matched the controller-only baseline. The r5 install showed the same result. |
| L1b, Windows ME, empty selection | `copyall-0120-l1b-r4` | PASS | 24 raw files and journal entries matched on replay. No function files were staged. DevicePath matched the controller-only baseline. |
| L2, Windows 98 SE, MIDI only | `copyall-0120-l2-r6` | PASS, staged-INF fallback | 28 raw files and journal entries matched. Only the MIDI INF and SYS were staged. Their shared source path and DevicePath matched. |
| L2b, Windows ME, MIDI only | `copyall-0120-l2b-r5` | PASS, staged-INF fallback | 24 raw files and journal entries matched. Only the MIDI INF and SYS were staged. Their shared source path and DevicePath matched. |
| MIDI discovery and binding, Windows 98 SE | `copyall-0120-l2-r6` | NOT RUN | The controller wizard blocked the poller on the verification boot. The r5 redirection handshake had no guest USB requests or MIDI device. |
| MIDI discovery and binding, Windows ME | `copyall-0120-l2b-r6` | NOT RUN | The r5 controller wizard blocked the poller after install. The r6 base boot stopped at a Windows exception before Setup. |
| S1, Windows 98 SE | `copyall-0120-l1-r6` | PASS | Live captures of Basic, Class and Manufacturer. |
| S1, Windows ME | `copyall-0120-l1b-r4` | PASS | Live captures of Basic, Class and Manufacturer. |
| S1, Windows XP SP2 | `copyall-0120-s1xp-r3` | PASS | Single emulator preview with three live page captures and no changes to the install tree or DevicePath. |
| Uninstall, Windows 98 SE | `copyall-0120-l1-r6` | NOT RUN | The post-install controller wizard blocked the poller before the registered uninstaller could launch. The foreign-file baseline was recorded. |
| NUSB checkbox, Windows 98 SE | `copyall-0120-l1-r6` | NOT RUN | No verified NUSB fixture. The stock checkbox was read. |

The selected-family install receipts show `C:\WINDOWS\INF;C:\USBTEST\USBDRV\98-ME;C:\USBTEST`
on both systems. The staged `rdcumidi.inf` was 5381 bytes, SHA-256
`96aef1aab492d9877943ec49ee0698aba1bebdf9ef775f73d161d15227f4f8b2`,
with `SourceDisksNames` pointing to the shared folder. `rdcumidi.sys`
was 48928 bytes, SHA-256
`633e8ee7848b3fef50dae45e28994127a06866a5b3e5d40d771ea9927bd3f44b`.
The raw MIDI INF separately matched the package.

The wizard captures on all three systems show the Basic, Class and
Manufacturer pages. Each heading says that Setup copies all drivers for
that Windows to the install folder and stages only those ticked. On the
stock 98 SE Components page the storage checkbox was initially ticked
with the message that no USB storage driver was found. The rig cleared
it before advancing. ME had no Components storage checkbox. The XP
preview ended at Summary through Cancel. Its three page captures show
UAS and the offered Class rows ticked, and Other manufacturer drivers
clear.

## Empty-selection DevicePath

With all function-driver offers clear, the 98 SE and ME receipts both
show the controller-only DevicePath baseline `C:\WINDOWS\INF;C:\USBTEST`.
The Setup logs show the controller installation adding `C:\USBTEST`
to the initial `C:\WINDOWS\INF` value and composing a 25-character path.
The raw copies and Have Disk journal matched, and no function files were
staged.

The original proof was stricter than the design and required
`C:\USBTEST\USBDRV\98-ME` even with no selections. Sections 9.11 and
9.12 tie the shared folder to selected offers. The
[shared-slot code](../../src/installer/rdcu_inst_eng.c#L15083) returns
without adding the folder if its stage journal contains no INF there.
That guard comes from `8ea51be7b5` and is present in the pre-copyall
merge parent `de87bd374`. xHCI98 also appends the root package path
and staged function folders separately (`xhciinst/inst_eng.c:13881-13882`
and `xhciinst/inst_eng.c:36297`). L1 and L1b pass against the
corrected expectation.

## Rig diagnosis

The 9x E0 poller's MS-DOS session owns COM1. Before the change, the
native wizard probe's second open failed with error 5 at Components.
The poller serial logs still received the batch's boot and completion
markers. The probe now uses the framed ISA E9 channel for its live page
markers. The r4 98 SE jobs exposed a separate rig error when the probe
also tried to clear the Basic group control as if it were an individual
offer. The next build checked the individual rows and the final selected
count. Early ME replay expected the 98 SE printer triplet, and early
98 SE replay omitted the packaged UAC1 README. The file and journal
checks now account for those package rules and retain the same
DevicePath and staging criteria.

The first ME MIDI verification boot reached a controller restart
prompt before the poller. The next rig handled recognized restart
prompts. ME r5 instead stopped at the controller's Add New Hardware
Wizard after its disk check, and the 98 SE r6 MIDI and uninstall boots
stopped at the controller wizard too. ME r6 added a native wizard
handler replayed against that screen. Its stock Windows boot reported
exception 0E : 016F : BFF62170 before poller setup. The queue exit was 4.
The staged-INF fallback uses the completed 98 SE r6 and ME r5 install
receipts. The ME install receipts were collected before the shutdown
timed out.

The 98 SE r5 uninstall trace recorded the rig's use of the install-only
`/to` switch and Setup's refusal. The r6 retry used a recipe that reads
the registered Add/Remove Programs entry. The post-install controller
wizard prevented that recipe from running. No uninstall or restoration
result is claimed.
