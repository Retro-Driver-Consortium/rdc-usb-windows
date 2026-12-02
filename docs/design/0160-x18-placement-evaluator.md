# 0160 - X18 placement evaluator

Status: Agreed for the directed RA1 host checks.

X18.1 uses the 98 SE plug phase. The captured tunnel-port aperture must
fit the largest-first layout and exclude PCI bus order before the rig
can judge the run. A pass requires numbering outcome 1, window outcome
1, one matching window record per bridge, and endpoint BARs contained in
their decoded windows. Duplicate records or records for unexpected bridges fail once the
bridge readback is complete. NO_ROOM with a recorded location fails.
The model keeps the stock NVMe on device 0. Use x-x98-sib=4M,1M
so PCI bus order is 1,4,1 MiB. The plan list 1M,4M gives 1,1,4 MiB,
which fits the same 8 MiB child span even in bus order.

X18.4 uses the same plug phase and requires the same numbering,
window and endpoint evidence for both bridge BAR locations. With a
16 KiB BAR and a 4 MiB-aligned child window, the recorded need is
12 MiB. The BAR subtotal rounds
to 4 MiB and the child window consumes 8 MiB. NO_ROOM or a bridge
BAR overlapping a window fails. An active upstream BAR leaves the
reading open for the downstream BAR variant.

The [guest fixtures](0161-x18-guest-fixtures.md) supply the rig inputs.
Driver and guest code stay as they are. The selftests replay synthetic ring
records and emulator state on the host, including incomplete evidence.
