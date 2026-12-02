# 0161 - X18 guest fixtures

The directed G4 X18 readings use the existing 98 SE q35 TCG install
and capture path. The launcher supplies the ASM4242 host, its PCIe
tunnel and firmware padding. The runner appends the selected ASM2464
topology to the printed enclosure spec and starts the selected G4
executable.

Placement reads the tunnel port's memory aperture before insertion and
the enclosure state after insertion. Re-open keeps the enclosure object
and pulls its cable. The runner records the state before the pull, arms
the selected model controls and records the state after the re-plug.
The PCI config trace for re-open starts just before cable insertion and
ends at the size observed when the trace is captured. The
[placement evaluator](0160-x18-placement-evaluator.md) judges the plug
phase. On re-open, a completed devnode export without the NVMe fails the
hide case after one or more tries. ACTIVE needs a read of a DSP BAR.
The trigger variants require the ACCESS location to match the DSP.

Host tests exercise the launcher DryRun output and QMP sequence using
fixtures. Guest readings are queued separately.
