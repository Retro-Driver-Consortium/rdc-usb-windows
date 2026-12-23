# USB Tree settings registry readings

The 18 Tree host suites and two NT installation suites exited 0.
The Settings row suite made 15,340 checks. The fake-registry suite
was rebuilt again after the shared-name routing and Windows 98
scope changes and made 20,932 checks. Both finished with no failures.

The fake registry keys entries by hive and path. The fixtures distinguish
the same path in HKCU and HKLM, and check typed output for a four-byte
binary value and a string longer than the report's query buffer. Both
saved report routes preserve Settings rows past 64 KiB.

The NT fixtures parse host tree records and controller inventory before
enumerating the devices. They cover an empty host list, a numeric display
instance whose key is unresolved, a numeric display instance resolved
from its live inventory entry, and a reported PCI location key. They
check the ordinary EHCI machine fallback after an empty walk, refusal
with unresolved or present controllers, and the machine-wide logging
write. Scoped and unscoped command names shared with xHCI refuse
ordinary writes when they address an unresolved EHCI controller. Simulated AddReg replay restores the seeded controller value,
and the reports show it alongside the machine fallback, the effective
reading, and the unavailable hosted child route.

The Windows 95 fixtures enumerate gateway records and seed expected
Enum and class key paths independently. They cover the game pad's
hardware override, a change of destination after preflight, the hosted
UAC3 installation default, HID touch hold, both HID polling candidates,
and refusal to edit a poll value. The printer change leaves no restart
or replug pending. The Windows 98 and NT UAS fixtures cover range
endpoints, rounding, VID/PID changes after preflight, conflicting values for a shared
usbstor key, and deleting the override. The NT installer INF fixture
checks the poll seed and the per-device touch hold seeds.

The legacy NT adapter fixtures place a readable RDC adapter beside a
second adapter with denied ProductName, ServiceName or Parameters access.
They also simulate an enumeration error. Each bulk request was refused
with zero writes, and the stale-list check refused only the adapter edit.
The boot wait write succeeded during the enumeration failure. A confirmed
missing Parameters key allowed the readable adapter's write. The range
label matched the editor limit on NT 3.1, 3.50, 3.51 and 4.0. The Settings
row suite made 15,527 checks and the fake-registry suite made 21,672
checks, both with exit 0.

These are host readings. The live host key query for hosted children,
restart persistence of ordinary legacy NT EHCI controller values and
the HID stand-in's registration status are still open. Guest Settings,
the real elevation prompt and live device effects await readings.

Design record 0286, host readings: `test_trset` made 15,574 checks and
`test_trset_registry` 21,666, both with exit 0. On NT 3.1, 3.5, 3.51
and 4.0 the CM machine-wide interrupt input was offered and parsed
without a hosted host interface, `RdcUsbCmAsm4242Reads` and
`RdcUsbIntelPortSwitchReady` were not offered with or without a hosted
host interface and controller, and the 2000 and 98 rules were unchanged.
The machine-wide logging writes of `/setlevel` have no host suite; the
NT 4.0 settings leg of the old-systems Tree rig is to read them.
