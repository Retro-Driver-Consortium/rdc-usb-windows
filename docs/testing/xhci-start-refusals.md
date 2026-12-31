# xHCI start and D0 refusal host tests

`test_xhci_start` compiles the driver's start and resume paths against
synthetic Windows operations. It covers an unconnectable line in modes
0, 1 and 2 on VMM, NT 4-class, 2000/XP and Vista+. It checks the final
poll delivery handed to the core, the forced line's connect step, and
the fallback log after the core resets the initial ring.
It checks the VMM refusal before mapping either high BAR address and the
x86 NT failed-map log.

The same suite captures the core's start packet and counts host Command
writes. It checks grant eligibility and exclusion for message delivery,
both upstream bridge Command bits, nested bridges and a multifunction
slot, root-bus and unknown locations, and a bridge that blocks and then
allows resume. It also reads both record versions with the Tree decoder.

The standalone runner uses the same tests. Pass `--baseline` to read
the driver paths and Tree decoder from an unchanged Git revision.
Omit it to read the working tree.

```text
python -B tests/host/run-xhci-start.py --zig <zig.exe> --core <core> --work <scratch> --baseline 5c0634691
python -B tests/host/run-xhci-start.py --zig <zig.exe> --core <core> --work <scratch>
```

The baseline exited 1 with these failures among its checks.

```text
FAIL automatic line failure polls
FAIL raw high BAR refused before map
FAIL translated high BAR refused before map
FAIL host never writes Command at start
FAIL upstream bridge Command refusal before map
FAIL D0 checks bridge before touching controller
FAIL Tree identifies bridge and Command
74 checks, 31 failures
```

The working tree exited 0 with `74 checks, 0 failures`. The standard
MSVC 6.0 runner also passed `test_xhci_start` (74 checks) and
`test_trlgx` (535 checks).

The host model observes the delivery passed to the core. Actual Windows
interrupt connection, the poll timer and a firmware-changing sleep
transition need a guest or hardware reading.

## Follow-up start checks

The xHCI suite now runs both release and QEMU paths. A synthetic
before-enable callback marks HCRST complete. The ordinary host write
must clear only Interrupt Disable after that point. In the QEMU path,
the armed write must clear just BME before the contract and retain the
original and read-back Command values.

For the before run, copy the unchanged pre-follow-up
`src/wdm/rdcu_hcd_ctl.c` to `$s/follow-before-ctl.c`. This source
contains the line fallback, high BAR refusal and host BME grant from
the earlier change. The following commands use that source once and
then use the current source for each flavour.

```powershell
$s = '<scratch folder>'
$core = '<rdc-usb-core checkout>'
$zig = '<zig.exe>'
python -B tests/host/run-xhci-start.py --zig $zig --core $core --work "$s/follow-xhci-before" --ctl-source "$s/follow-before-ctl.c" --qemu
python -B tests/host/run-xhci-start.py --zig $zig --core $core --work "$s/follow-xhci-qemu" --qemu
python -B tests/host/run-xhci-start.py --zig $zig --core $core --work "$s/follow-xhci-release"
```

The before run exited 1. Both current runs exited 0.

```text
FAIL line start clears INTx Disable after HCRST
FAIL original Command logged on granting hosts
FAIL QEMU hook clears only BME before contract
FAIL QEMU hook records its before and read-back Command
88 checks, 10 failures
88 checks, 0 failures
86 checks, 0 failures
```

`python -I -B tests/guests/rig98/test_rig98_eval.py` and
`python -I -B tests/guests/rig98/test_rig98_failstart.py` were run with
the new fixtures against the unchanged rig and again with the new
readings. The before runs both exited 1: `check_bme_cleared` was absent
and `fail_rows` rejected `core_fail`. The current runs exited 0 with
`142 checks, 0 failed` and `Ran 13 tests ... OK`. Altered copies reject
a missing or inconsistent debugcon note, zero ports, the wrong
failed-start step, status or detail, a different devnode code, and
a wrong Tree detail. These runs use host fixtures. The guest readings
remain to be made.

## Bridge repair

Design record 0271, section 4.1. The PCI model now serves both the HAL
reads and modelled port helpers, and records each port access, whether
interrupts were off, the dword really selected at each data access and
every write to Status. The suite covers the repair of one bridge and of
several, the controller fenced before the first bridge write, a bridge
that refuses the bit, one lost, replaced, renumbered or without its
memory bit between the walks or at the write, a refused configuration
address at each step, mechanism 1 absent, a route of 17 bridges, a
blocked bridge before an unknown hop, two processors and an unknown
count on NT, both D0 callers, a contained resume, and no port access on
2000 and later. The inline assembly itself is not run: the runner
compares the five helpers with their expected text. The comparison with
the driver before the repair uses `--baseline 87e276a49`; the fixture no
longer fits the older baselines above.

Run with MSVC 6.0 (`--msvc`): 234 release checks and
242 QEMU checks, 0 failures; 92 failures in each on the baseline.

## The mapping held to its address

Design record 0271, section 3.1. `test_map` compiles `rdcumap.h` and
`rdcucm.sys`'s lines around it against a kernel that keeps only some
address bits: below 4 GB, at 4 GB, across it, the last window the kernel
holds, the first above it, a first byte right and a last one wrong, the
reverse, a range past the end of 64 bits, a mapping Windows refuses, and
VMM. `test_xhci_start` and `test_trlgx` run the xHCI and EHCI start
paths on such a kernel.

MSVC 6.0, and WDK 7.1 for the x64 leg: `test_map` 79 checks,
`test_map-amd64` 79, `test_xhci_start` 454, `test_xhci_start_qemu` 462,
`test_trlgx` 1293, 0 failures. With the check taken out of the helper:
34, 34, 9 (`test_xhci_start`) and 7 (`test_trlgx`) failures. Nine more
altered copies (one byte asked alone, the window not given back, its
pointer kept, no wrap test, the question asked below 4 GB or under VMM,
the first byte's half alone deciding, another status) each fail
`test_map` on both.

No guest has a controller above 4 GB on a kernel that cannot reach it.
