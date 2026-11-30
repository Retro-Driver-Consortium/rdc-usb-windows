# Windows xHCI and EHCI core pins

For Windows release 0.1.1.0, `src/wdm/core.commit` and
`src/wdm/ehci/core.commit` both name rdc-usb-core
`b8bbfc854c0ca4846b89f2031653e28890db01fa`,
whose tree matches the C6 candidate. Both started at
`622b111018dabfe81b90ab7063fbe5a3281bed01`. The core's design record
0090 and `docs/testing/xhci-empty-completion-requests.md` cover the
adapter change and its host fixtures.

## xHCI completion service

On single-CPU Windows 98 SE in QEMU, USB Tree's first forwarded EP0
descriptor read completed and signalled its event. Subsequent DPCs
repeatedly ran empty completion passes at DISPATCH_LEVEL, starving the
worker that was still in the submit path. The trace counted 241,791 ISR
DPCs after the submit. The skip-node control suppressed forwarded
descriptor reads and completed.

On the old adapter, a slot completion request from an empty drain can
kick another DPC while the preempted submitter still holds Submitting.
The core bounds completion kicks on empty drains during a submit and on
requests for a pass when admission is blocked. Real pending completions,
locally ended transfers and kept notices retain service. The last
work pass out requests service for the work it leaves owing. On a
serialized host the gate owner or drain already in progress services
the completions it covers. A work-context request made after that drain
can still kick. The marked interval includes staging, so that gate also
services completed copy-outs and local cancellations published during
staging. Staging requests its own budget retries. When a kept notice
blocks admission, each cancellation
path leaves an owed completion pass, and a request to cancel all
transfers still wakes hardware work.

## Core host readings

These are single MSVC 6.0 x86 host readings from the successive core
candidates. The listed suites built without warnings.

| Core | Suites | Regression readings |
|---|---|---|
| `7f5e9f0f` (C) | Adapter 1,717 checks, BOT 513, zero failures | The old pin completed the first transfer once and failed the empty-requeue bound. The next empty drain on the fixed adapter let the submitter resume. |
| `5de701d8` (C2) | Adapter 1,744 checks, BOT 513, zero failures | The `7f5e9f0f` adapter failed the bound on requeueing after a refused pass. The fixed adapter kicked once at last work-pass exit and delivered the kept notice and queued completion once. Removing the local Ended check failed its wake assertion. |
| `d0e5c0da` (C3) | Adapter 1,796 checks, BOT 513, pipes 541, device adapter passed | The C2 adapter failed six assertions across serialized empty drain, held gate and the two cancellation paths. Removing the TellBusy guard failed three additional assertions covering debt, kicks and completion in the same entry. |
| `35041358` (C4) | Adapter 1,811 checks, BOT 513, pipes 541, device adapter passed | The C3 adapter kicked redundantly while servicing a serialized completion batch. Earlier cores failed the deferred gate-owner or submit-during-notice assertions. C4 serviced the completion in the existing hold and produced one callback. |
| `685c3924` (C5) | Adapter 1,828 checks, BOT 513, pipes 541, device adapter passed | The added work-context case failed its no-kick assertion on C3 while preserving completion exactly once and the kick after the drain. C5 adds the case and a source comment to C4. All 144 non-debug COFF sections and their resolved relocations matched the C4 release adapter object. |
| `a71b4f31` (C6) | Adapter 1,857 checks, BOT 513, pipes 541, device adapter and staging copy passed | The C5 adapter kicked once for a staging copy-out and once for a work-context cancel in separate cases. C6 delivers both callbacks in the same gate without extra kicks. On both adapters the over-budget case requested one retry in the first entry and completed on the next. |

Core text, roadmap lists, list/status lint, live arrival hashes and
`git diff --check` passed for C2 through C6. The final Windows text,
roadmap lists, live arrival manifests, first-arrival evidence and
`git diff --check` also passed.

## EHCI source and image comparison

The same Windows tree was built against each pin. The staged EHCI core
inputs have an empty `git diff --stat` between the two pins for
`src/include`, `src/common`, `src/uhci`, `src/ohci`, `src/ehci`,
and these six paths under `src/xhci`:

- `xhci_func.c`, `xhci_func.h`, `xhci_hub.h`
- `xhci_xport.c`, `xhci_xport.h`, `xhci_types.h`

The staged core inputs also have an empty diff from `622b1110` to
`a71b4f31` for the same paths. The C6 build covers xHCI. The EHCI
image comparisons below are from the earlier two-pin build.

Both unsigned builds used `scripts/build-ehci.ps1 -Flavour release`
and the Windows 2000 DDK free x86 environment. Each produced a
236,701-byte `rdcuehci.sys` with zero compiler or linker warnings and
74 imports within its allowlist. The standard builds linked several
seconds apart. The six differing bytes are in the COFF timestamp,
three debug-directory timestamps, the NB10 CodeView timestamp and the
derived PE checksum.

| EHCI input | Standard build SHA-256 | Same-second link, normal build output SHA-256 |
|---|---|---|
| `622b1110` | `ddc0a6eae6e720257a091872503e41419377bb4a30d91d3c6eef78745466104b` | `c62533b05d2ec51b3f9ca898f2914bf96f3a3ace828d5ef99a48f923c2e7a151` |
| `685c3924` | `1d638c6191d4aeccbe4402cb72e4fb767376a012456bdfb8ab593c684610accf` | `c62533b05d2ec51b3f9ca898f2914bf96f3a3ace828d5ef99a48f923c2e7a151` |

Both separately compiled object sets were linked at the same path
within one second using the original DDK linker arguments. The raw
outputs matched byte for byte (both SHA-256
`6af762ce3f4574b2f09d757b09d61b4973465d059122e2aea36ca1a150f3565d`).
They still matched after the build's normal PDB-name step, and both
passed the import check.

The `98-me/rdcuehci.sys` and `nt-x86/rdcuehci.sys` members of
`rdc-usb-windows-0.1.0.0.zip` matched each other and the two copies
in the tracked release inventory. Each was 236,701 bytes, SHA-256
`e45548ceee31a7b7d90df8600a9159cb5204cac8d14c0b7e3d80b31ed86543df`.
A full-file comparison with the standard new-pin 0.1.1.0 build
accounted for every difference: four bytes in the version resource
(two fixed version fields and two strings), the COFF, debug-directory
and NB10 timestamps, the derived PE checksum, and one reserved byte
in the IMAGE_DEBUG_MISC record at file offset `0x357aa` (`00` in
0.1.0.0 and `09` in the rebuild). All executable code and runtime data
matched.

## USB Tree emulator readings

Each completed leg below is a single QEMU reading. The traced legs ran
`RDCUTR32.EXE /report` with a SuperSpeed disk on a root port. The
other report legs used the File Save Report action, and quick-save
legs used the quick-save hotkey handler. The plain 98 SE legs had a
root-port keyboard. The hub legs used the paired SuperSpeed and USB
2.0 hub model with a keyboard and SuperSpeed disk. A report pass
required a nonempty file. Quick-save passes produced a nonempty
report and a seven-entry manifest. Passing legs recorded poweroff.

| Candidate | Machine | Leg | Result |
|---|---|---|---|
| C-b24d90fa | box3 | 98 SE traced full report | Pass, exit 0, 48,833 bytes |
| C-b24d90fa | box3 | 98 SE traced skip-node control | Pass, exit 0, 39,809 bytes |
| C-b24d90fa | local | 98 SE plain report | Fail, action returned 0 with an empty report and the guest clock advanced |
| C-b24d90fa | local | 98 SE plain quick save | Pass, 47,440 report bytes |
| C-b24d90fa | local | 98 SE hub report | Fail, action returned 0 with an empty report and the guest clock advanced |
| C-b24d90fa | local | 98 SE hub quick save | Pass, 73,111 report bytes |
| C-b24d90fa | local | XP hub report | Pass, exit 0, 68,706 bytes |
| C-b24d90fa | local | XP hub quick save | Pass, 68,255 report bytes |
| C2-c1c6ffdd | box3 | 98 SE traced full report | Pass, exit 0, 48,736 bytes |
| C2-c1c6ffdd | box3 | 98 SE traced skip-node control | Pass, exit 0, 39,805 bytes |
| C2-c1c6ffdd | local | 98 SE plain report | Cancelled in queue |
| C2-c1c6ffdd | local | 98 SE plain quick save | Cancelled in queue |
| C2-c1c6ffdd | local | 98 SE hub report | Cancelled in queue |
| C2-c1c6ffdd | local | 98 SE hub quick save | Cancelled in queue |
| C2-c1c6ffdd | local | XP hub report | Pending |
| C2-c1c6ffdd | local | XP hub quick save | Pending |
| C2-c1c6ffdd | box3 | 98 SE plain report, retargeted | Fail, action returned 0 with an empty report and the guest clock advanced |
| C2-c1c6ffdd | box3 | 98 SE plain quick save, retargeted | Pass, 47,442 report bytes |
| C2-c1c6ffdd | box3 | 98 SE hub report, retargeted | Fail at shutdown. Report completed, exit 0, 70,688 bytes and an advancing clock |
| C2-c1c6ffdd | box3 | 98 SE hub quick save, retargeted | Pass, 69,243 report bytes |
| C3-67255a3b | box3 | 98 SE hub report | Pass, exit 0, 69,252 bytes, four clock samples and poweroff |
| C3-67255a3b | box3 | 98 SE hub quick save | Pass, 69,342 report bytes |
| C3-67255a3b | local | XP hub report | Pending |
| C4-cfcfd696 | box3 | 98 SE hub report | Pending |
| C4-cfcfd696 | box3 | 98 SE hub quick save | Pending |
| C4-cfcfd696 | local | XP hub report | Pending |

The C4 guest image uses core `35041358` and SHA-256
`d020687bdd13c3ac3e2ed3dbc6a9c849478ab7ce4efbef3ecd4d339ed11bfaf1`.
The C5 object comparison above ties that image to core `685c3924`.
C6 has its own x86 xHCI candidate for the 98 SE and XP hub report
legs. Guest readings for C6 are pending.
