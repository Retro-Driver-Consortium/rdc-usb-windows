# Windows 0.1.2.0 xHCI and EHCI core pins

The Windows 0.1.2.0 working pins `src/wdm/core.commit` and
`src/wdm/ehci/core.commit` both name rdc-usb-core
`b67d9ff9910302b4e921f590fb46cbee66e1b5b2`.

The step from `e552f1a9` adds the optional boot-clock seed in
rdc-usb-core design record 0101. Windows CM supplies `TBT_HOST.BootMs`
in `CmThrAccessors` on x86 and amd64 (Windows design record
[0208](../design/0208-cm-xdomain-boot-clock.md)). The clock uses
the low tick word and tick period with 32-bit arithmetic. The
millisecond value wraps at 2^32 ms and the low tick word has its
own wrap. `rdcuhost.h` is unchanged and host contract 0.38 is
retained. The 40 inputs staged by `scripts/build-ehci.ps1` are
unchanged between the pins.

The CM already uses both clock operations. Its x86 allowlist names
`KeTickCount` data for the `KeQueryTickCount` macro and the
`KeQueryTimeIncrement` function. The NT 3.51 and NT 4.0 kernel
export readings in `docs/gap-analysis/usbnt-exports.csv` show both.
The `systems-winwdm.list` check also covers the older hosted
targets in `docs/gap-analysis/winwdm-names.csv`. On Windows 95,
WINWDM.386 supplies both names. On NT 3.1, WDMHOST.SYS supplies
the tick data and the kernel supplies the tick period. NT 3.5
exports both from the kernel.
`docs/gap-analysis/wdm9x.csv` shows the data from VTD and the
period from NTKERN on 98 FE, 98 SE and ME.
`docs/gap-analysis/calls.csv` records the Windows 2000 and XP
x86 exports. On amd64, `KeQueryTickCount` is inline and
`rdcucm.sys-amd64.allow` lists `KeQueryTimeIncrement` with the
NT 5.2 amd64 export evidence. The new callback uses the same imports.

A read of `src/wdm/cm/rdcu_cm_hp.c` confirms that
`RdcuSvcAtomicXchg` takes the same leaf spin lock on x86 and amd64,
exchanges a 32-bit word and returns its old value. Its ceiling is
DISPATCH_LEVEL. Both the CM-thread XDomain allocator and the x86
hot-plug caller fit that ceiling. The implementation needs no change.
A future caller above DISPATCH_LEVEL would require a different
implementation to meet the general host contract.

The step from `16101467` to `e552f1a9` keeps the local XDomain properties generation
increasing per local domain UUID across peer re-initialization
(rdc-usb-core design record 0101). In `src/usb4/tbt_xdp.c` a small
static table retains the generation within the driver image's lifetime.
Driver builds guard the table with `RdcuSvcAtomicXchg`. The Windows CM
uses the existing spin-lock implementation on both x86 and amd64.
Host contract 0.38 is retained. All 40 staged EHCI core inputs are
unchanged.

The step from `d474d10c` to `16101467` adds the xHCI command-age ladder and bounded
waiter abort window before controller reset (rdc-usb-core design record
0099). It also continues SuperSpeed hub link recovery toward SS.Disabled
after a failed warm reset and falls back to USB 2.0 when a root port
exhausts its warm reset budget (rdc-usb-core design record 0100). Host
contract 0.38 is retained. All 40 staged EHCI core inputs are unchanged.

The step from `ed16e65f` to `d474d10c` adds the xHCI Invalid Stream Type drain
(rdc-usb-core design record 0098). The core drains the stream endpoint
for both unattributed events and events matched to a live TD. Host
contract 0.38 is retained. All 40 staged EHCI core inputs are unchanged.

The step from `a11ef73e` to `ed16e65f` moved both pins to host contract 0.38
(rdc-usb-core design record 0095). The core reports `RDCU_E_IO` when
Stop Endpoint fails during the xHCI work-form cancel, and ABORT_PIPE
completes with the internal error. Of the 40 staged EHCI core inputs,
only `src/include/rdcuhost.h` changed.

The step from `f6254a6e` to `a11ef73e` added the host test build changes
for warning gates, asInvoker manifests, per-image resource conversion
and CVTRES warnings (`wt/core-testwarn`, `wt/postsplit-asinv-core`, `wt/hosttest-p3`
and `wt/hosttest-cvtres`), the Bulk-Only storage standby keep from
core design record 0094 (`wt/sleepkeep-core`), and the single-processor
wait and detach fixes (`wt/auditfix-core`). The core's `src/include`
is unchanged between the two pins.
The xHCI pin moved to `a11ef73e` first, with the standby keep
changes ([design record 0128](../design/0128-standby-storage-default.md)).
The EHCI pin followed it with all 40 staged inputs unchanged.

The step from `21da4f3d` to `f6254a6e` was comment-only.
The core was at `6a543176` before the enumeration detach fix.
Its tree matches the preceding branch pin. The
[0.1.1.0 pin record](core-pins-685c3924.md) keeps the release pin and
the earlier completion and USB Tree readings.

## Shutdown wait host readings

With the cancel word set on core `12f78c3d`, both the serialized
gate and the at-once pass cases retried three times without calling
the delay seam. Core `25d17402` called the seam once per retry,
for 1 ms each time. Both cases completed the kept end once.
The single MSVC 6.0 x86 reading passed 1,870 adapter checks, 513 BOT
checks and 541 pipe checks. The device adapter, staging copy and
controller suites passed. All six built without warnings. Windows
design record 0125 covers the associated Windows changes. Guest
readings for these changes are pending.

Core `2af64144` adds host coverage for timer shutdown and EP0
quiet under cancellation. Each case failed its delay assertion on
`12f78c3d` and made three 1 ms calls on `2af64144`. An uncancelled
timer tick made one contract sleep and no fallback call on either
revision. All 159 MSVC 6.0 x86 core suites passed. Three suites
repeated baseline build warnings.

Windows host fixtures compared the release ISR's claim and queue
decisions with the core adapter and ran the DPC body on scripted
queue admissions. With the DPC body from `dcc3fa2c`, the kick-only
drain peeked. Both door IRQL call-site checks also failed on
`dcc3fa2c`. The EHCI case ran the actual CoreEnter body against the
real gate and four scripted kernel waits. All three unsatisfied waits
on `dcc3fa2c` retried without a delay. The body added after it
delayed 1 ms after each and skipped the delay after the successful wait.

## Enumeration detach and EHCI gate host readings

At core `9e2ee5e3`, `test_xhci_enumctl` passed 256 checks. With
the previous core source, it failed three checks because detach
returned after one cancelled wait, with no yield or signal. The
core's `docs/testing/xhci-enum-detach.md` records both readings.
A scratch fixture previously exercised the detach-only precedence
exception and the join's second signal. The core now recognizes
completion under the controller lock. The in-tree test_wsvc runs
the Windows wait decision, and the core test covers a join after
a racing reset. The precedence exception failed one of 512 checks
on both x86 and amd64. The revision passed all 512 on both.
At core `80097b9d`, test_xhci_enumctl, which includes the cancellation
and reset-race cases, passed 271 checks on MSVC 6.0 x86. It passed the
same 271 checks at `21da4f3d` and `f6254a6e`, with zero build
warnings on both. The suite failed five of 283 checks on the starting
source. The fake returns cancellation even after the detach
notification is set.

With the old EHCI CoreEnter body, `test_ehci` failed seven of 4352
checks. The periodic worker continued past 100 unsatisfied waits,
and the required entry kept using the event. The case just below
the bound took ownership on both bodies. The new body passed 4344
checks on MSVC 6.0 x86 and WDK 7.1 amd64. The other passing suites
were `test_hcddrain` (46), `test_platctl` (20), `test_mwkey` (46)
and `test_wsvc` (496 per architecture). Driver builds and guest
readings for these changes are pending.

## Deferred drain and wait host readings

The standalone xHCI adapter stalled for the requested 1 or 10 ms
after a cancelled sleep. Both checks failed on the previous off
implementation. The adapter also completed three successive
isochronous fill refusals once each, requesting one kick per
submission. The final adapter suite passed 1903 checks and the
Bulk-Only adapter suite passed 513. The combined timer suite
passed 353 checks, including its previously failing zero-delay
initial arm, replacement and DPC exit cases. These are single
MSVC 6.0 x86 readings without compiler warnings.

The Windows host cases reproduced the early re-arm peek with a
kick and with a timer owning the deferred gate. The updated
drain case passed 121 checks on MSVC 6.0 x86. The xHCI waits and
the EHCI transfer event wait passed 509 and 4365 checks
respectively on each of MSVC 6.0 x86 and WDK 7.1 amd64.

## Current Windows gate and worker readings

The repeated-held-episode case failed one of 4968 checks on each
architecture on the previous gate body and passed with a single log
per hold. The former required gate path failed nine of 4805378
checks on each architecture. It acquired after the limit, polled
after its last event wait, and changed methods before the request
bound in the new case. The worker's shorter bound and the counter
reset passed. Stop and removal entries that require lifetime
updates under ownership still use the legacy rundown wait, as
design record 0125 describes.

The xHCI event slice and sleep made an extra delay after an ordinary
timeout in the old body (two failures in 518 checks per architecture).
The updated test_wsvc passed 515 checks each on MSVC 6.0 x86 and
WDK 7.1 amd64. The updated test_hcddrain passed 139 checks on
MSVC 6.0 x86. The kick owner's own pass and the repeat pass each
judged once. A timer owner judged only after the interrupt's repeat
pass, and a timer without a handoff made no judge. Each run left
the gate idle.

The old EHCI door service failed four of 7205594 checks per
architecture on a simulated TT hold, spending the five-second
deadline in its first pass and returning a failure instead of
data. On the new service the read stayed outstanding across
passes until the simulated Clear TT Buffer completed. Refusal,
inline completion, deadline and cancel races, cleanup and removal,
stop, unproven unlink and slot generation reuse were exercised in
test_ehci. A receiver closed before a queued read exposed another
failure on both architectures (one of 7205920 checks). The
corrected service refused the read without submitting it, and
passed 7205933 checks per architecture. The host builds had
zero warnings.

## EHCI release and gate limit host readings

The caller cases exercised host release with a pending forwarded
read, both PnP cancellations, Dx and S1 through S5 pass-down, and
D0 and S0 completion with either lower status. The previous bodies
failed 15 of 50406651 checks per architecture. Five failures covered
read retirement, outer completion and door counts. Two covered PnP
cancellation status and eight covered power disposition and state.

The worker, hub query, BusRelations query and queued USB job cases
also reached the production gate limit and checked that its owner
was undisturbed. The worker skipped the pass. Each IRP completed
once, and the door, USB job and power rundown counts were returned.
The revised test_ehci passed 50406656 checks on each of MSVC 6.0
x86 and WDK 7.1 amd64 with zero build warnings.

## EHCI staged source comparison

The earlier move from core `9e2ee5e3` to `6a543176` changed only
the standalone-delay comment in `src/include/rdcuxhc.h` across the
40 staged EHCI core inputs. The C tokens were identical. The move
from `6a543176` to `552bea64` left all 40 staged inputs identical.
The move from `552bea64` to `80097b9d` changed only the worker join
comment in `src/include/rdcuhost.h`. The moves from `80097b9d` to
`21da4f3d` and from `21da4f3d` to `f6254a6e` also changed only
that comment. In each of those moves the other 39 staged inputs
match byte for byte. The comparison uses the five core folders and
six named xHCI files selected by `build-ehci.ps1` and includes the
filename prefix the stage adds to each C file.

For the move from `f6254a6e` to `a11ef73e`, `git diff --name-only`
reported no changed paths among the staged core inputs. All 40
staged core inputs match byte for byte.
At that pin, the Windows host suites passed against core `a11ef73e`
(159 suites, MSVC 6.0 x86 and WDK 7.1 amd64, zero build warnings).
Three cases that need a function-driver checkout were skipped.
The text, lists, lint and arrival manifest checks passed.
The settings check fails on one finding that the branch it starts
from already has: `stale_usb_save` in
`src/installer/rdcu_inst_eng.c` line 21215 passes `r -> Id` to
`reg_text3`, and the check reads no `STALE_USB_9X` table. That
check stops the build, so the full 98-up build at this pin has not
been made. Driver builds and guest readings for that pin were pending.

## Host checks at core ed16e65f

The checks used Windows base `4fb2b78b8` with both pins updated and
the supplied function-driver checkout at `0d0e3351`. Guest readings
and the full Windows build are pending.

| Check | Result |
|---|---|
| `tests/run-host-tests.ps1 -Rebuild` | Exit 0. All 160 suite runs passed on MSVC 6.0 x86 and WDK 7.1 amd64 with zero build warnings. 0 host cases skipped. |
| `test_msbv_abort` | 50 checks, 0 failures. |
| Core host warning audit, `scripts/test-usb.ps1 -Rebuild` | Exit 0. 318 passing suite runs, 159 each on MSVC 6.0 and Open Watcom 2, with zero build warnings. |
| `scripts/build-msbv-own.ps1` | Exit 0, zero build warnings. Ownership scan: no BIOS sector reads. `RDCUMSBV.VXD` 612769 bytes, SHA-256 `10a59e1d16f70d0a2c47c50bd0ed9108e401058a2dcbc09bbcbb9096f075c6e9`. Locked image 585728 bytes (585063 virtual bytes). |
| `scripts/check-text.ps1 -Root <tree>` | OK: text check: 2022 files, ASCII with CRLF endings. |
| `scripts/check-lists.ps1 -Root <tree> -Check` | OK: 176 ticked tasks, every summary sentence agrees. 234 task numbers across both roadmaps, each once, none missing. |
| `scripts/check-lists.ps1 -Root <tree> -Lint -Strict` | OK: lists lint: 0 findings. |
| `scripts/check-suites.py` | OK: 31 self-test cases, 129 suite files and 137 rows. The runner confirmed every row's source in its stage. |
| `scripts/check-arrival-sha.ps1` | OK: 14 manifests, 300 rows, each SHA-256 its file's. |
| `Get-PinnedCheckout` in `scripts/common.psm1` | Both pin files resolve to the supplied checkout at `ed16e65fe6eb7b6ef5609963492d3d0a73ea6a1a`. |
| `scripts/check-settings.ps1` | Exit 1, the pre-existing finding at `src/installer/rdcu_inst_eng.c` line 21215 in `stale_usb_save`: `reg_text3` receives `r -> Id` and the check reads no `STALE_USB_9X` table. |

## Host checks at core d474d10c

The checks used Windows base `81318f8df` with both pins updated and
the supplied function-driver checkout at `0d0e3351`. Guest readings
and the full Windows build are pending.

| Check | Result |
|---|---|
| `tests/run-host-tests.ps1 -Rebuild` | Exit 0. All 160 suite runs passed on MSVC 6.0 x86 and WDK 7.1 amd64 with zero build warnings. 0 host cases skipped. |
| `test_msbv_abort` | 50 checks, 0 failures. |
| Core host warning audit, `scripts/test-usb.ps1 -Rebuild` | Exit 0. 318 passing suite runs, 159 each on MSVC 6.0 and Open Watcom 2, with zero build warnings. |
| `scripts/build-msbv-own.ps1` | Exit 0, zero build warnings. Ownership scan found no BIOS sector reads. `RDCUMSBV.VXD` 612793 bytes, SHA-256 `8265b18915a07e55d5a2cb6dfe8a45c4c7c5ab20a2571500052329846baee429`. Locked image 585728 bytes (585085 virtual bytes). |
| `scripts/check-text.ps1 -Root <tree>` | OK. 2053 files, ASCII with CRLF endings. |
| `scripts/check-lists.ps1 -Root <tree> -Check` | OK. 176 ticked tasks, every summary sentence agrees. 236 task numbers across both roadmaps, each once, none missing. |
| `scripts/check-lists.ps1 -Root <tree> -Lint -Strict` | OK. 0 findings. |
| `scripts/check-suites.py` | OK. 31 self-test cases, 129 suite files and 137 rows. The runner confirmed every row has its source in the stage. |
| `scripts/check-arrival-sha.ps1` | OK. 14 manifests, 300 rows, each SHA-256 its file's. |
| `Get-PinnedCheckout` in `scripts/common.psm1` | Both pin files resolve to the supplied checkout at `d474d10cdf0ffddeae3b1b4139e3e1224bda6d38`. |
| `scripts/check-settings.ps1` | Exit 1, the pre-existing finding at `src/installer/rdcu_inst_eng.c` line 21215 in `stale_usb_save`. `reg_text3` receives `r -> Id` and the check reads no `STALE_USB_9X` table. |

## Host checks at core 16101467

The compiled host runs and the standalone build used Windows base
`954b6a465` with both pins updated and the supplied function-driver
checkout at `77914edf`. The standalone MSBV build resolved the Windows
function-driver pin `ed39bc44` from that checkout.

The stress and upgrade self-tests passed again at Windows base
`43c594be2` (118 and 67 tests). The release-file fixtures passed all
25 checks and the text check passed again at Windows base `f30b48a23`.
The later rebases retain the compiled host and standalone build inputs.

The Windows XP and Windows 7 x64 emulator readings for record 0099
used the package built from core `42dfe0158a8f326bd67bb96dba2f651b871fa1a4`,
as recorded in the package SHA-256 inventory (`build/PKG-SHA256.txt`).
Guest readings and the full Windows build for core `16101467` are pending.

The core warning audit used `86fcd8ce`, whose sources, tests and scripts
match the pinned merge.

| Check | Result |
|---|---|
| `tests/run-host-tests.ps1 -Rebuild` | Exit 0. All 160 suite runs passed on MSVC 6.0 x86 and WDK 7.1 amd64 with zero build warnings. 0 host cases skipped. |
| `test_msbv_abort` | 50 checks, 0 failures. |
| Core host warning audit, `scripts/test-usb.ps1 -Rebuild` | Exit 0. 318 passing suite runs, 159 each on MSVC 6.0 and Open Watcom 2, with zero build warnings. |
| `scripts/build-msbv-own.ps1` | Exit 0, zero build warnings. Ownership scan found no BIOS sector reads. `RDCUMSBV.VXD` 616889 bytes, SHA-256 `271b3b4fbf54651985e4ec2943f8d1b452020aa829f13dee9e51e5e62da1a142`. Locked image 589824 bytes (588670 virtual bytes). |
| `scripts/check-text.ps1 -Root <tree>` | OK. 2228 files, ASCII with CRLF endings. |
| `scripts/check-lists.ps1 -Root <tree> -Check` | OK. 176 ticked tasks, every summary sentence agrees. 236 task numbers across both roadmaps, each once, none missing. |
| `scripts/check-lists.ps1 -Root <tree> -Lint -Strict` | OK. 0 findings. |
| `scripts/check-suites.py` | OK. 31 self-test cases, 128 suite files and 136 rows. The runner confirmed every row has its source in the stage. |
| `scripts/check-arrival-sha.ps1` | OK. 14 manifests, 308 rows, each SHA-256 its file's. |
| `Get-PinnedCheckout` in `scripts/common.psm1` | Both pin files resolve to the supplied checkout at `161014672a53d7e5a1060688947615bf8a2f2db3`. |
| `scripts/check-settings.ps1` | OK. 198 settings, each written by its installation file or listed as written by the driver itself, and documented. |

## Host checks at core e552f1a9

The Windows builds and host suites used Windows base `fcb770dd2` with
both pins updated and the CM host change below. The host suites used
the supplied function-driver checkout at `f2c83ce3`. The class pin
lookup resolved `77914edf` from that checkout.

The CM build stages the core's `src/usb4/tbt_xdp.c` and links it into
`rdcucm.sys` from `src/wdm/cm/sources`. The same x86 build serves
98 SE, ME and NT. The same amd64 build serves XP x64 and Windows 7
x64. Both architectures build in release and qemu flavours. In
`src/wdm/cm/rdcu_cm_hp.c`, both now use the existing spin-lock
implementation of `RdcuSvcAtomicXchg`. DriverEntry calls `CmHpInit`
to initialize that lock before the connection manager starts.
The x86 object pairs show a matching reference and definition of
`RdcuSvcAtomicXchg`. Both amd64 link logs include the two objects and
both linked PDBs contain the generation allocator and exchange symbols.
All four driver images link successfully and use the existing spin-lock
imports.

Guest readings for `e552f1a9` are pending.

| Check | Result |
|---|---|
| `scripts/build-wdm.ps1` | Exit 0 in release and qemu. x86 and amd64 builds, including all four `rdcucm.sys` images, linked with zero compiler or linker warnings. The kit counted 46 path cleanup notices per flavour in its warning totals. |
| `scripts/build-ehci.ps1` | Exit 0 in release and qemu. Both x86 images built with zero compiler or linker warnings. |
| `tests/run-host-tests.ps1 -Rebuild` | Exit 0. All 163 compiled suite runs passed with zero build warnings and 0 host cases skipped. The gate, stress and upgrade self-tests passed 32, 123 and 72 cases respectively. |
| `scripts/check-text.ps1 -Root <tree>` | OK. 2302 files, ASCII with CRLF endings. |
| `scripts/check-lists.ps1 -Root <tree> -Check` | OK. 176 ticked tasks and 236 task numbers across both roadmaps, each once. |
| `scripts/check-lists.ps1 -Root <tree> -Lint -Strict` | OK. 0 findings. |
| `Get-PinnedCheckout` in `scripts/common.psm1` | Both core pins resolve to the supplied checkout at `e552f1a9bfd5b3dcfd390f914b88d168c0dd8559`. |
| `scripts/check-imports.ps1` | Exit 0. All 11 driver images per flavour passed their import lists, including both CM architectures. |
| `scripts/check-paths.ps1` | Exit 0. All 11 driver images per flavour passed. |
| `scripts/check-suites.py` | OK. 31 self-test cases, 129 suite files and 137 rows. The runner found every row's source in the stage. |
| `scripts/check-arrival-sha.ps1` | OK. 14 manifests and 312 rows, each SHA-256 its file's. |
| `scripts/check-settings.ps1` | OK. 198 settings, each written by its installation file or listed as written by the driver itself, and documented. |

## Windows verification at core b67d9ff9

The build used Windows base `10aea1c15` with the BootMs change and
both core pins updated. Host fixtures used the supplied
function-driver checkout at `f2c83ce3`.

| Check | Result |
|---|---|
| `scripts/build-wdm.ps1` | Exit 0 in release and qemu on x86 and amd64. All 20 driver images, including four CM images, built with zero compiler, resource compiler or linker warnings. The kit setup printed eight amd64 cross-compiler notices. |
| `scripts/check-imports.ps1` | All 20 driver images passed. Each x86 CM imports `KeTickCount` and `KeQueryTimeIncrement`. Each amd64 CM imports `KeQueryTimeIncrement` and reads ticks inline. |
| `scripts/check-paths.ps1` | All 20 driver images passed. |
| `tests/run-host-tests.ps1 -Rebuild` | Exit 0. All 163 compiled suite runs passed (136 x86 and 27 amd64) with zero build warnings and zero skipped host cases. `test_cm_query` passed 347 checks, including boot time across a simulated NHI restart. The gate, stress and upgrade self-tests passed 34, 131 and 73 cases respectively. |
| `scripts/check-suites.py` | All 31 self-tests passed. The suite inventory held 129 suite files and 137 rows with all staged sources present. |
| `scripts/check-arrival-sha.ps1` | Exit 1. Three installer source hashes and the `test_dijob.c` hash were already stale at the Windows base. All four files changed by the BootMs work passed their hash check. |

The X28.3v2 guest repeat remains pending.
