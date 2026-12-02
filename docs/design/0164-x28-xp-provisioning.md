# 0164 - X28 XP provisioning from the base fixture

Status: Directed rig work for G4 item rb6a.

Copy the staged, unmodified XP SP3 q35 disk once per queue job and boot
that private copy in snapshot mode for each case. Give each case a FAT transfer
medium with the QEMU-flavour CM and networking package, the NT rig's
device tool and the current XP scripts. Type the setup command through
QMP as in the NT CM rig. Install the NHI, switch-port filter and RDC
miniport and configure static IPv4 and inbound echo on that miniport.
The script reports each result on COM1 before the pair can be scored.
Keep the XDomain topology, fault order, capture windows and verdicts
from records 0213 and 0163.

Check the medium, script order, launch plan, private disk handling and
COM1 setup result with host selftests. Guest execution belongs to the
queued emulator runs.
