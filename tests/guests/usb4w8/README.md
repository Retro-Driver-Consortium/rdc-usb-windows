# tests/guests/usb4w8

The Windows 8.1 x64 and Windows 10 x64 Thunderbolt and USB4 reading (testing
record 0217). From Windows 8 on this project's xHCI driver is not used, so the
connection manager `rdcucm.sys` and the Thunderbolt networking miniport are
the whole release reading there. Each run is one emulator reading and is
recorded as one (`AGENTS.md`, "How work is done").

| File | What it does |
|---|---|
| `run_usb4w8.py` | One run per system. It checks the test-signed release zip against its pinned SHA-256, unpacks it, and starts the Alpine Linux far end (a second QEMU) and the Windows guest on a q35 machine with the Alpine Ridge host of `usb4-emu` (`usb4-host` behind the tunnel port, as `tests/guests/xdpair/near_leg.py` builds it) and one XDomain cable on port 1. It reuses `installer/inst_run.py`'s `Install` class and `rdcu-nt/run_rdcu.py`'s q35 machine, poller and boots, replaces the machine's devices and the judge, and runs the far end's cable and ping steps in a thread once the guest says `R WANT xd-up` |
| `guest/UWLEG.CMD` | The guest's steps, copied onto the medium as `RLEG.CMD`: phase 1 install, phase 2 the state after a cold start, the image hashes, the adapter address, the snapshot rounds while the host cycles the cable, the uninstall; phase 3 what is left and the System log's bugcheck evidence |
| `uw_eval.py` | The checks and the verdict, pure; each row is True, False or None (not read) |
| `test_uw_eval.py` | Host self-test: a made-up passing run, then each required piece removed or a contrary value put in; the run plan |
| `probe_q35.py` | The first probe: does a base installed on the i440FX machine boot on q35 with the disk on ICH9 AHCI and the NHI present. It takes screen dumps and ends; it installs nothing |

## What a run reads

| Leg | Rows |
|---|---|
| (a) fresh install | `/yes /thunderbolt /tbnet` from the package, no `/xhci` (the xHCI box left unticked); after a cold start `rdcucm` running, the NHI (`PCI\VEN_8086&DEV_15BF`) at problem 0, started, service `rdcucm`; no `rdcuxhci` service; the SHA-256 of the installed `rdcucm.sys` and `rdcunet6.sys` equal to the package's; no device with a new problem code |
| (b) enumeration | the guest's Thunderbolt adapter found and given 10.99.0.2/24, the near ICM's XDomain connected event and the driver's USB4NET Login Request in the model trace (the driver's own `cm.net.up` record is kept beside it), a thunderbolt-net interface on the far end, a ping both ways |
| (c) unplug and replug | the far end's cable pulled and put back twice; the guest's ping series goes up, down, up, down, up with `rdcucm` running at every snapshot; the far end pings the guest after each replug; no BugCheck 1001 event and no dump in the System log; with `--verify` Driver Verifier (`/standard`) on `rdcucm.sys` and `rdcunet6.sys` for the run |
| (d) uninstall | exit 0 or 3; services gone, no `rdcucm` or `rdcunet` file in `drivers`, no driver store package, no install folder, the NHI no longer on `rdcucm`, no new problem code against the first tree |

## Run

```
python -B tests/guests/usb4w8/run_usb4w8.py --guest 10 --base <base.qcow2> --qemu <qemu-system-x86_64.exe> --bios <pc-bios> --package-zip <zip> --package-sha <sha256> --bin <folder with amd64\RDCUDEV.EXE> --alpine-iso <iso> --alpine-kernel <vmlinuz-lts> --alpine-initrd <initramfs-lts> --work <new folder> --port <first of 20 free ports> [--verify]
```

`--guest` is `81` or `10`. The ports used are the first 20 from `--port`: the
guest's QMP, its VNC on the next, the cable listener at +10, the far end's QMP
at +11 and its serial at +12. Run the host self-tests with
`python -B -m unittest discover -s tests/guests/usb4w8 -p "test_*.py" -v`. The
exit status is 0 for PASS, 2 for a failed or unread row, 1 when the run did not
end and 3 when an input was missing or wrong.

## Limits

- The USB4-tunnelled USB device (the model's `usb4-device` enclosure) is not part of this run: it uses port 1, which carries the XDomain cable, and the Alpine Ridge host model has no second cable here.
- The release driver's debug-console records appear only if the package's `rdcucm.sys` writes them; where it writes none, `b-xdomain-login` is not read and the far end's ping and the guest's ping carry the enumeration.
- The 8.1 and 10 bases were installed on the i440FX machine; this reading moves each to q35 with the disk on AHCI, which both start on (the probe, `probe_q35.py`).
- The ping series is not matched to the host's cable timestamps: the judge needs two interior down runs in a gap-free snapshot sequence, the host's two cable cycles recorded, and the far end's ping after each replug. The cable stays out for 5 s (`--unplug-hold`). Held for 25 s the far Alpine kernel runtime-suspends its NHI (`suspending switch`, `Refused to change power state from D0 to D3hot` in the far kernel log) and the model cannot wake it for the replug, so the link never returns on either system; this is the far end and the model, not the driver. Setting the far PCI devices' `power/control` to `on` did not stop it (one device stays `auto`).
- Not judged: the safe-removal mark service, Kernel-Power 41 (recorded in the events logs), the tunnel-port bridge filter's removal, a change from one non-zero problem code to another (the shared `tb_eval.new_problems` compares only new non-zero codes), and the guest's own view of the Login (the guest driver's debug-console records are off in the release build: `RdcUsbCmLogDebugView` is 0).
- The phase markers in `C:\RDCU` are written before a phase's work, so a restart in the middle of a phase skips it; the run then fails its rows rather than repeating the phase.
