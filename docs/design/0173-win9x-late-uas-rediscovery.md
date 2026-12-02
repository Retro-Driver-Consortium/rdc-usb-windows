# 0173. Rediscover an unplugged UAS parent after the xHCI98 upgrade

Status: Agreed. Option 2 taken under the overnight rule. Follows [design record 0146](0146-xhci98-uas-upgrade.md).

On Windows 98 SE, an unplugged StoreJet kept its Enum instance across
the upgrade. Setup cleared its Driver link and accepted that result.
When the disk arrived, the live node had its old description and its
protocol-62 compatible ID. The staged RDC INF matched that ID. The
node stayed driverless. A fresh instance of the same disk prompted
for a driver and acquired an IOS child and a drive letter.

xHCI98: same gap for a retained driverless 9x instance. Its read-only
run record 44, lines 287-303, shows that zero flags and a rewritten
Enum key did not cause another search on 98 SE and ME.
CONFIGFLAG_REINSTALL caused a boot install attempt for the PCI
node using the enumerator's IDs. The UAS compatible ID here comes from enumeration.
The Windows 98 DDK's inc/win98/REGSTR.H, lines 959 and 985-986,
defines the flags.

For each absent 98 SE or ME UAS parent selected for the upgrade,
keep the existing binding and driver-key records. After clearing its
Driver link, journal its ConfigFlags as a registry value and set
REINSTALL while clearing FAILEDINSTALL. Preserve every other bit
and the original registry type when present. Rollback restores the
exact earlier value or its absence, then restores the old binding.
If the disk is present during undo, the ordinary SetupX reinstall
can update the flags as part of restoring the old driver.
The present-device and NT paths continue using their existing install
operations. Ordinary stale binding cleanup uses a separate journal and is
outside this upgrade transaction.

Exercise the flag change and its rollback in the installer host
suite, including a value that was absent. In a 98 SE emulator,
upgrade with the StoreJet unplugged, attach the same serial after
Setup, and capture the wizard, parent and IOS child bindings, and a
UAS command and challenge read/write. Check rollback with the parent
unplugged and repeat the late-arrival check on ME.
