# X28 XDomain pair launch plan

Print the Windows command lines and state-changing QMP requests for two local
WHPX guests. The near side is XP SP3 x86 on the Alpine Ridge switch
route. The far side boots the Alpine kernel and initramfs with its ISO
attached. Both sides use port 1 of a USB4 XDomain cable over loopback.
The near disk uses snapshot mode and QEMU starts that guest paused.

```powershell
python -B tests/guests/xdpair/run_xd.py X28.3v1 --dry-run --bios E:/vm/pc-bios --near-disk E:/vm/xp.qcow2 --near-package E:/vm/xp-package --alpine-iso E:/vm/alpine.iso --alpine-kernel E:/vm/vmlinuz-lts --alpine-initrd E:/vm/initramfs-lts --out E:/vm/read-X28.3v1
```

Use `--qemu` to select the executable with the M-B and M-C controls.
`--port` selects four consecutive loopback ports, starting with the
cable listener, then far QMP, far COM1 and near QMP. `--out` is the
base path for the logs shown in the commands. The planner prints
the command lines and state-changing requests. Live runs also read back
QOM properties and counters. Dry runs leave sockets and output paths alone.

All cases use `usb4-host,id=u4` and `usb4-xdomain,id=xd0` on both
sides. The firmware options below apply to the near Alpine Ridge host.
The QMP arm is a `qom-set` of `x-reply-faults` on near
`/machine/peripheral/u4`. Replug is a far `qom-set` of `plugged` on
`/machine/peripheral/xd0`, first false, then true.

| Leg | Case | `x-xd-fw-link` | `x-xd-fw-hold` | Arm point and rule |
|---|---|---|---|---|
| X28.3v1 | rediscover-v1 | on | off | After clean login, before replug. `pdf=icm-event code=6 nth=1 act=drop` |
| X28.3v2, X28.5 | rediscover-v2 | on | off | After clean login, before replug. `pdf=icm-event code=6 nth=1 repeat=on act=drop` |
| X28.4 | uuid-cached | off | off | After caching the peer on a clean connection, before replug. `pdf=icm-event code=6 nth=1 repeat=on act=drop` |
| X28.4 | uuid-cold | off | off | Arm before near `cont`. Start unplugged and plug after XP readiness. `pdf=icm-event code=6 nth=1 repeat=on act=drop` |
| X28.6 | teardown | on | on | Firmware hold at creation. Replug after clean login and ping. |
| X28.1 | drops | on | off | Before near `cont`. `pdf=xdomain-resp dw=3:0x9e588f79 nth=1 act=poke=1:2;pdf=xdomain-resp dw=3:0x9e588f79 nth=2 act=poke=3:0;pdf=xdomain-resp dw=3:0x9e588f79 nth=3 repeat=on act=trunc=16` |
| X28.2 | login-id | on | off | Fresh start, before near `cont`. `pdf=xdomain-resp dw=15:1 nth=1 act=poke=16:0x7abcdef1` |

G4 plan section 2 describes the X28.3v1 drop as nth=2 across the boot.
The QMP rule is installed after clean login, so its fresh match count
uses nth=1 to drop the first reannouncement. X28.1 targets route and
UUID dwords on the first two matching USB4NET PDF 7 packets and truncates
later matches to 16 bytes. After XP readiness the runner brings up the
Alpine netdev so its Login retries supply the stimulus. The ring can decode the aligned length and pass the
intact route to the XDomain client. The changed route is reported by ICM
as having no peer, and the unknown protocol UUID is ignored. Scoring
requires at least 20 truncations that reach the peer's malformed counter.

X28.2 uses 0x7ABCDEF1 because a fresh near guest's Login retry IDs
start low and would take more than two billion requests to reach it.
The evaluator reads the actual poke operand and the near guest's port 1
USB4NET Login Request IDs in the current sequence up to the fault fire.
An in-range operand such as 0x9 in a sequence spanning 0x01 through
0x21, or missing Login Request IDs, yields NOT READ (RIG). The driver
diagnostic carries the low 24 bits of the poked ID (0xBCDEF1 for this arm).

Run the host selftests with
`python -B -m unittest discover -s tests/guests/xdpair -p "test_*.py" -v`.

## Live pair

Select `--live` in place of `--dry-run` to boot both guests on local
WHPX. Each case starts a fresh XP snapshot and Alpine session. X28.4
starts a separate pair for each of its cache cases. The output case
directories must be new. The queue wrapper accepts `-DryRun` to print
both commands and QMP requests with the queue's paths and port block.

Use an English XP SP3 x86 q35 IDE base with an administrator desktop that
logs on automatically and accepts Win+R. Supply a flat `--near-package`
directory with the QEMU-flavour RDC CM, helper and networking drivers,
and their INFs. Supply the current NT guest rig's x86 `RDCUDEV.EXE`
in that directory or via `--near-tool`. The Net class install needs the
helper with wide SetupAPI queue callback support. The CM INF enables the
Thunderbolt networking child and full CM logging. The runner stages
the package and current setup scripts on a FAT disk for each case. XP
installs the drivers, sets 10.99.0.2/24 and allows inbound IPv4 echo on
the RDC Thunderbolt adapter. The runner waits for the COM1 setup result
and checks CM and networking readiness before scoring the pair.
Use `--layout dvorak` when the XP fixture uses Dvorak.

Supply the stock Alpine x86_64 standard ISO and its matching
`boot/vmlinuz-lts` and `boot/initramfs-lts` through the named options.
The far guest logs in as root on COM1, loads `thunderbolt_net` and
configures 10.99.0.1/24 on thunderbolt0 for the traffic checks. The QEMU
binary must support the M-B and M-C properties. For the local queue,
stage this tree under `E:/rdc-usb-scratch/x98simg4/rig/tree-x28`, the
extracted Alpine boot files under the rig's `assets/alpine` directory,
the package under `assets/xp-x28-package`, and the unmodified q35 base
as `xp-sp3-x28.qcow2` alongside
`alpine-standard-3.24.2-x86_64.iso` under
`E:/rdc-usb-vm/x98simg4/bases`. The wrapper copies the base to
`x28/<job-id>/xp-base.qcow2` in the VM directory and boots that private
copy in snapshot mode. The staged XP base uses Dvorak.

The case folder contains `near-serial.log`, `debugcon.log`, `near-trace.log`,
`far-trace.log`, `dmesg.log` and `evidence.json` when collection completes.
The XP setup watcher writes `near-setup.log` when it logs desktop or input
activity. Collection errors can produce `near-screen.png` and its
`near-screen.ppm` capture if XP is still running.
Reconnect cases also save the baseline debug console and near trace.
The baseline object in evidence.json records the driver start count
(driver_starts), the guest millisecond timestamp of each cm.start
(driver_start_ms), and the ordered near property reply generations with
their destination UUIDs (near_generations). A missing timestamp is null.
The verdict detail prints the same observations, with generations in
hex. A backward generation for the same peer yields NOT READ (baseline)
before arming the replug phase. The evaluator receives XP controller
stop counters separately from the scored phase.
Armed cases also save the model's match and fire counters in `fault_state`
before XP stops.
Rediscovery scoring starts at the guest's `cm.xdp.disconnected` record.
Exact rediscovery spacing uses the driver's `cm.ms` records. X28.1 needs at
least twenty truncations in the scored trace. Run the same evaluator
offline with `python -B tests/guests/xdpair/xd_eval.py <evidence.json>`.
The runner exits 0 for PASS, 2 for FAIL and 3 for NOT READ (RIG) or
NOT READ (baseline). A combined run returns FAIL if any case fails.
Every queue run places case directories under `x28/<job-id>/<leg>/`.
