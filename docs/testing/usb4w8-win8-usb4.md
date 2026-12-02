# Windows 8.1 and 10 x64 Thunderbolt and USB4 emulator readings

Testing record 0217. From Windows 8 on the xHCI box is not used, so the
Thunderbolt / USB4 connection manager (`rdcucm.sys`) and the Thunderbolt
networking miniport (`rdcunet6.sys`) are the whole release reading there.
This record reads them on Windows 8.1 x64 and Windows 10 x64, one emulator
reading per system and per run, with the test-signed release candidate zip.
The rig is `tests/guests/usb4w8` (see its README). Each run is an emulator
reading of a single guest, not a hardware reading.

## Inputs

| Input | SHA-256 |
|---|---|
| Test-signed release zip (RC4, 122 members) | `e7a36e2150d07130797a9feed42dce554d5ea3eee3a3e3de7d1b45a0ca81f6af` |
| `nt-x64/cm/rdcucm.sys` in the zip | `6a786b2709b363678cf2f3553918f035bf68df221921efda8e4d7affea12b41f` |
| `nt-x64/cm/tbnet/rdcunet6.sys` in the zip | `a0a17e8b20a31853aef15d9bc483ed6ea25c4d1323fa9d44038c91f627fcb70f` |
| `RDCUDEV.EXE` (amd64, staged pin of the RC4 supplemental rows) | `64bb5d0e65dc7634f46567b54b69fe8981c1fa39af5157e7c9c8c5e08bec8042` |
| Windows 8.1 x64 base `win81-x64-base.qcow2` | `21286c1aa5a9c38c66253f0ba9cf4d88feaf5563e19f964d206ab00853175bc1` |
| Windows 10 x64 base `win10-x64-base.qcow2` | `6ceaadee93418bb8ddd90b099c45878256403b5c4ae515b087f9c0f971cbe2a5` |
| QEMU 11.1.2 `usb4-emu-patch` 6535690, `qemu-system-x86_64.exe` | `9463e28f32ff198abc7a9dc27a87d697303784795e46439a03a86e13f18633f1` |
| Alpine Linux 3.24.2 x86_64 standard ISO | `20c026e3a788bfb75fc8b50a54bcc12aee85e3c75909740bba6a6f4563d63296` |
| Alpine `vmlinuz-lts` (6.18.52-0-lts) | `9a52d8cfe1c2d03a550405d1024de213376e1cacfc93081beeb8250456ca2c1f` |
| Alpine `initramfs-lts` | `79d936baab4deeb705510f24cff622c78afa21f96a529b80587d5678ae318fa2` |

The package is the RC4 test-signed candidate (Windows commit
`0c5bfcf0fa4b89ab33fd754d0039d267f4106050`). Its release flavour writes no
driver debug-console records (`RdcUsbCmLogDebugView` is 0), so the login is
read from the model's trace. The rig hashes the zip against its pin before
unpacking it and compares the SHA-256 of the installed `rdcucm.sys` and
`rdcunet6.sys` in the guest with the package's. The final runs used rig commit
`84cd1bbbf`; the judge was last changed at `7a3fb6170` and re-judged every
run offline (`uw_eval.py <result.json>`). Evidence (`result.json`, the guest's
logs, `host.log`, the far end's logs and kernel messages) is in the lane
folder `usb4w8/evidence`.

## Fixture

QEMU q35 with the system disk on ICH9 AHCI, two processors, 4 GB, WHPX, the
Alpine Ridge host of usb4-emu (`usb4-host` behind a tunnel port, as the XP
X28 rig builds it) and one XDomain cable on port 1 to a second QEMU: Alpine
Linux with a `usb4-host` and `thunderbolt_net`, on the same cable. The two
bases were installed on the i440FX machine; a probe showed that both start to
their desktops on q35 with the disk on AHCI. The guests run the test-signing
setup of `tests/guests/rdcu-nt` (`bcdedit /set testsigning on` and the
package's certificate in the Root and TrustedPublisher stores). The runs were
local (this machine, WHPX); box 2 was not used because the lane has no
staging route to it. The USB4-tunnelled USB device of the model is not part
of these runs: its enclosure uses port 1, which carries the XDomain cable.

## Rows

The installer is run as `RDCUSC64.EXE /yes /nopause /notray /thunderbolt /tbnet`
with no `/xhci`, the xHCI box left unticked. The host unplugs and replugs the
far end's cable twice, 5 s out each time, once the guest has given its
Thunderbolt adapter 10.99.0.2/24 and has an inbound echo rule.

| Row | Reading | PASS |
|---|---|---|
| (a) fresh install | `/list` finds the controller; after the install `rdcucm` runs, the NHI (`PCI\VEN_8086&DEV_15BF`) is at problem 0, started, service `rdcucm`; no `rdcuxhci` service; installed image hashes equal the package's; no device with a new problem code | all rows in both systems |
| (b) enumeration | adapter found and addressed; the ICM's `XDomain connected` and the driver's USB4NET Login Request (command 0) in the model trace; a thunderbolt-net interface on the far end; ping both ways | both systems |
| (c) unplug and replug twice | the guest's ping series goes up, down, up, down, up with `rdcucm` running in every snapshot; the far end pings the guest after each replug; no BugCheck 1001 and no dump in the System log; Driver Verifier `/standard` on both drivers | both systems |
| (d) uninstall | exit 3 (restart needed); services, `drivers` files, driver store packages and `C:\RDCUSB` gone; the NHI back to problem 28; no new problem code against the first tree | both systems |

## Results

| Run | System | Cable out | Verifier | Verdict |
|---|---|---|---|---|
| `usb4w8-w10-r1` | 10 x64 | 25 s | no | FAIL: (c) the link did not return; see below |
| `usb4w8-w81-r1` | 8.1 x64 | 25 s | no | cancelled after the same failure at the first replug |
| `usb4w8-w10-r2` | 10 x64 | 5 s | no | PASS, every row |
| `usb4w8-w81-r3` | 8.1 x64 | 5 s | no | PASS, every row |
| `usb4w8-w10-r3` | 10 x64 | 25 s | yes | cable rows FAIL as in r1; Verifier row PASS under the final judge |
| `usb4w8-w10-fin` | 10 x64 | 5 s | yes | PASS, every row (2160 s) |
| `usb4w8-w81-fin` | 8.1 x64 | 5 s | yes | PASS, every row (1301 s) |

In `usb4w8-w10-fin` and `usb4w8-w81-fin` both unplug/replug cycles bring the
guest's ping back and the far end pings the guest after each replug; the
System log shows no BugCheck 1001 and no dump; Driver Verifier (`/standard`,
exit 2 as it asks for a restart, taken by the cold start that follows)
lists `rdcucm.sys` at the start and `rdcunet6.sys` too at the end of the
cable cycles, and neither driver stops the guest. The driver is `0.1.1.0`,
as the package carries it.

## The 25 s hold (not a driver reading)

With the cable out for 25 s the link did not return on either system. The
far kernel's log (`far-dmesg-cycle1.log`) shows `acking hot unplug event`,
then 18 s later `0: suspending switch ... control channel stopped` and
`Refused to change power state from D0 to D3hot`: Alpine's thunderbolt
driver runtime-suspends its NHI, the model cannot wake it, and the model's
hot plug event for the replug is retried more than 1700 times without an
acknowledgement. The near side shows only the firmware's repeated UUID
requests. This is the far end and the model, not `rdcucm.sys`; a 5 s hold
(the XP rig's value) recovers on both systems. Setting the far PCI devices'
`power/control` to `on` did not stop the suspend (one device stays `auto`),
so the rig holds the cable out for 5 s. xHCI98: its issue 28 notes (Windows 11
login and replug) concern the near driver's rediscovery after a lost
announcement, a different failure; no handling of a far-end suspend was
found (read-only look at its docs).

## Review

Two independent reviews (one read-only, one automated check) read the rig: they found judge
rows that could pass on missing sections or a one-sided Verifier listing,
an unguarded second scenario thread, a Logout counted as a Login, a system
not compared with the one requested, and a stale `ERRORLEVEL` in a batch
block. These were fixed and covered by 60 host tests
(`python -B -m unittest discover -s tests/guests/usb4w8 -p "test_*.py"`);
a second read-only pass over the fixes found nothing high. Open items, not
fixed (logged in the rig's README): the ping series is not matched to the
host's cable timestamps; the mark service, Kernel-Power 41 and the
tunnel-port bridge filter's removal are not judged; the phase markers are
written before the phase's work.

## Limits

Single emulator readings, one per system and variant, on the maintainers'
bases; no real Thunderbolt or USB4 hardware. The 8.1 base was made on the
i440FX machine and is run on q35. The NHI is the model's Alpine Ridge; a USB4
router or a tunnelled device was not read here.
