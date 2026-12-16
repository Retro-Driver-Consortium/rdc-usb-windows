# Windows 95 OSR2 on rdc-winwdm 1.2: external hubs, SuperSpeed and a USB network adapter

The networking reading below used the retired rdc-winwdm NDIS host. The route is no longer carried with rdc-winwdm 1.4. The hub and storage readings still apply to the versions they name.

Readings of tasks 18.4-R (hubs, SuperSpeed) and 17.2-R (a USB network adapter carrying traffic) on Windows 95 OSR2 under rdc-winwdm 1.2, in QEMU under TCG, each single. The hub readings use a local QEMU build with a USB 2.0 hub model (usb-hub with tt=) and a SuperSpeed hub model (the rel1w build; stock QEMU has neither, and a run on it stops at "Property 'usb-hub.tt' not found", which is the rig's fault and no reading). Base: the Windows 95 OSR2 disk, SHA-256 `61DA28E6123DAFEDB79430A635AFA5FD291C366306F51C5E0552BEB2AEA74D50`. Rig: rdc-usb-function-drivers `tests/guests/winwdm` (hub topology) and `tests/guests/wkndis` (network), copies kept with the readings.

## Answer

- **USB 2.0 hub on `rdcuehci.sys`: read, passed.** A high-speed hub on the EHCI root port, a disk under it: the hub and the disk enumerated at 480 Mb/s with the right parentage, the guest found the disk, wrote a file and read it back equal, and the host's read of the image agreed. Job `win14-95net-topo-ehci-95osr2`, exit 0.
- **A USB network adapter carrying traffic on `rdcuxhci.sys`: read, passed.** Job `win14-95net-net-95osr2-xhci-rr`, exit 0, 15 of 15 checks: WKNDIS.SYS loaded by WINWDM.386, the miniport started, the adapter node installed from WKNDIS95.INF, TCP/IP bound, pings of 32, 982 and 1,472 bytes every reply, 100 pings of 8,000 bytes at 99 or better, the same node and address before the restart, after it and after an unplug and plug, and 100 pings of 8,000 bytes after the replug at 99 of 100 with the first lost. The loss of one early reply in a burst of 8,000-byte pings is what earlier Windows 95 OSR2 readings of this rig showed (with and without USB in the path, `--accept-osr2-pre-loss` allows one); the first run of the leg without that allowance lost 3 early replies of 100 and failed that one check, the rest passing (job `win14-95-net-95osr2-xhci-r2`).
- **External hubs and a disk on `rdcuxhci.sys`: not carried, inherited limit of rdc-winwdm 1.2 not proven to be ours.** The controller, its root hub, both external hubs (480 and 5,000 Mb/s) and the SuperSpeed hub's child enumerated with the right speeds, but a disk under the xHCI root hub never became a drive: after the disk's driver (`rdcumsc.sys`) started its function and WINWDM listed the hosted `RDCUMS\GENDISK` child, WINWDM created no devnode for it, for 20 minutes. This is not about hubs: it happens with one disk alone on a root port. The same disk on `qemu-xhci` through the stick-only case (`msc-stick`, no hubs) passes on the same QEMU build. The SuperSpeed UAS drive was not read (its leg needs a diagnostic `rdcumsc.sys`; not carried in this build).

## What was read

| Id | What | Result |
|---|---|---|
| `win14-95net-topo-ehci-95osr2` | hub on EHCI, disk under it | passed, exit 0 |
| `win14-95net-net-95osr2-xhci-rr` | USB network adapter on xHCI | passed, exit 0, 15 of 15 |
| `win14-95net-topo-xhci-95osr2` | xHCI: two hubs and three disks | enumeration and speeds passed; all three disks no drive; exit 2 |
| `win14-95net-topo-xhci-hs/-ss/-root-95osr2` | each branch alone | same stall, exit 2 |
| `win14-95net-topo-xhci-root-pb-95osr2`, `-pb-pb-` | the `GENDISK` child's keys prebound | same stall, exit 2 |
| `win14-95net-q-msc-stick-rel1w-95osr2` | stick alone, no hubs, rel1w QEMU | passed, exit 0 |
| `win14-95net-q-topology-xhci-root-stock-r2` | root disk alone on stock QEMU | same stall, exit 2 |
| `win14-95net-topo-xhci-root-mn-r2-95osr2` | root disk with the stick case's node values | same stall, exit 2 |
| `win14-95net-topo-xhci-root-p1-95osr2` | root disk on root port 1 | same stall, exit 2 |

The earlier jobs of the lane that failed before a guest ran (`win14-95-cls-95osr2-topology-ehci`, `-ehci-r2`: `rdcuehci.sys` not in the package; `-xhci-r2`, `-ehci-r3`, `-xhci-r3`: stock QEMU lacks the hub models; `win14-95-net-95osr2-xhci`: `WKNDIS.SYS` not in the package; `win14-95net-q-topology-xhci-root-stock`: the connection to the guest machine reset) are rig faults and no readings.

## The stall

Evidence (the guest's WINWDM PnP log, `run-debugcon.log`, and the final screen of each run) is kept under the lane's scratch. In each stalled run the log has, for the disk: `Create_DevNode`, `Register_Enumerator`, `rdcumsc.sys` mapped with 0 missing imports and `DriverEntry` returned 0, `AddDevice` 0, `START_DEVICE` 0, capabilities, S0, a `BusRelations` of 1 device and the child `RDCUMS\GENDISK\...` with its hardware id, and then nothing more; the passing stick-only run continues with `Create_DevNode` for the same kind of child, its `Register_Device_Driver`, and the drive. The guest sits at its desktop with the test's DOS box open.

A read-only Codex diagnosis of WINWDM's and the core's code (kept with the lane's scratch) puts the first missing step in WINWDM's hand-over to Windows 95's configuration manager: WINWDM serves its PnP work one request at a time, and after the `BusRelations` that listed the child, the next native step (publishing the child, then its install and start) did not run or did not return. The driver side completed every step it owns. Which side owns the defect is not shown: the release builds log neither the configuration manager's calls nor the driver's waits. The runs rule out the QEMU build, the node's registry values, the other devices and the `GENDISK` child's keys. What still differs between the stalled runs and the passing stick-only run is the topology rig's flow (its QEMU command line takes the disk with `-drive if=none` and a CD marker drive where the stick case takes `-blockdev` and no CD, and its guest script is different); an `-drive` and CD variant of the passing case, and WINWDM's `WK_CM_TRACE` build, are what would separate those.

**Recorded as an inherited limit of rdc-winwdm 1.2** (the maintainers' rule for rdc-winwdm behaviour), with the ownership not shown; it is for rdc-winwdm's v1.3 to take or to show ours.

xHCI98: its design records (13, section 10, and 02) have it run hubs inside its own bus driver from 2.0.0.0, and it has no Windows 95 path under WINWDM; no handling of a hosted child devnode was found there to carry over (a read of those records, not a trace).

## Packages and hashes

Release flavour (`pkgr`), the one the hub readings use: `WINWDM.386` `6fab3ddf82a68b520bd73a1de91d02ba9d19fb51a581c3eddcf5b68bc39d0044`; `rdcuehci.sys` `bfe86a675beecec42a4d08c38a8cf58c8f48637aa0ce980001e8f49a0db96a94`; `rdcuxhci.sys` `d5333f5912134ff47300f00a2a6e263915bb78acc51e8d967c226f570c03ee8c`; `rdcumsc.sys` `64a06e1dae7111eb09ffb5930174d1cca6dd6af34beb5cf5b38c365c580078a8`; `rdcumsio.pdr` `ede75259853cb764adddd856e2812083f8dd06eb1b7d8dbecacf877b1aa11721`; `rdcuehcw.inf` `6bce86e665f53f878743866c5b8e15f925c4a4332d79dcd13a9ad85f4b7fe003`; `rdcuxhcw.inf` `8325e59a5c23e43feac69b4a567f99c1fed231bd31a93259f5a876c94a909492`.

The network leg (qemu flavour): `WINWDM.386` as above; `WKNDIS.SYS` `1978b5694b2826c0e6aa674be348622487a70bd2eb5ae665313f42555b55ef97`; `WKNDIS95.SYS` `0f290afd3ddc4601918c8cf27ffefc3c432d85d77841c24a8f041b205933c8f4`; `WKNDIS95.INF` `70d97d131473a7a350da7fb73b6bda59ddf55029204cfe8ff3e7f0b7a1410ab9`; `rdcutnet.sys` `78766c39358c966e0d6a65420be0d8582a13dd794b25ae62591fdcc58774afa2`; `rdcuxhci.sys` `7f8be2ab1d4faa2cee63dccca78cd089c28b5047240e2bf94a06e595429da603`.

## Not read and not passing

- Not read: a SuperSpeed UAS drive (task 18.4-R's last part).
- Read, not passing: a SuperSpeed stick, a disk behind a hub, and a disk behind the SuperSpeed hub on `rdcuxhci.sys`: none became a drive (the stall above).
- The network adapter on Windows NT 3.1, 3.5 and 3.51, and on `rdcuehci.sys`, UHCI or OHCI.
