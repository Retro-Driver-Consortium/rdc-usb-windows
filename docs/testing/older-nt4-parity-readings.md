# NT 4.0 parity readings under rdc-winwdm: debugger capture, polling settings, the hidusbf filter and a spooler job

Task 19.1-R, the cases of design record 0077, section 3 that need no vendor image,
on Windows NT 4.0 only (the maintainers' gate for 0.1.4.0 names NT 4.0 and
Windows 95 OSR2 for this task). Single emulator readings on QEMU `qemu-xhci`
(the `rel1w` build) under rdc-winwdm 1.2 as released, TCG, each a run of a rig
in `tests/guests/installer` that judges text the guest wrote; nothing is read by
eye. Windows 95 OSR2 and the other three NT systems are not read here.

## What was read

- The 0.1.4.0 candidate's package (the `rc14` cut `b48209dd`, run 5): `RDCUINST.EXE`
  `63971097ae2b7ee4749ebde91d681ad6e18fb40192f1bb57ad42d95326930732`, `nt3-4\rdcuxhci.sys`
  `d2f78f0eaf7549a5aa2e664dbcc49f7d8889b1e2f53b3728dcfd958d0613b27f`, `rdcuhdu.sys`
  `7902d105213a28814ae61f92ca2554cfe7fb48e25fbe248786beeac5e994dc4f`, `rdcuprn.sys`
  `710c5daf4a6efd29111004963f2a457a75c7abeda8ab5cb6d0cd846bf921c27f`, `rdcuprmn.dll`
  `6215a024acd3d20ee7dc28537b28fe946de3f34e4c9eaf6d34542c7a55dc8b61`.
- rdc-winwdm 1.2's `SETUP.EXE` `1e85cd4434afb39e4bbc515ab0a3bacdd86b4d31434c2876a6866c8b65d1c324`.
- The NT 4.0 base disk `nt40-base.img`
  `433b8135de12e9e717a23c75768c57a5adb09ab1049972fc24070d7cd7196010`, on a qcow2 overlay.
- Each run is two starts of one overlay: start 1 installs the package, sets values and
  starts the host; start 2 reads after the restart and uninstalls.
- The raw captures (debug console of both starts, the guest's files, screens, the
  queue's job logs) are kept beside the job ids below.

## Hosted debugger capture (job `nt4par-dbg-r12`)

`inst_ntset.py` with `RdcUsbLogDebugView=1` (rig `inst_ntset.py`, case `dbg`). The
debug console is QEMU's `isa-debugcon` (port 0xE9), which is where WDMHOST.SYS's
`DbgPrint` goes. Start 1 (the value not yet set): the capture holds the host's own lines
and none of the controller's log. Start 2 (after `RDCUINST /set RdcUsbLogDebugView=1`
and the restart the installer asks for): the controller's log is in the capture, 88 note
lines of the form `name=hex8` (`hc.version=`, `hc.maxslots=`, `map.ports=`, the
enumeration notes and the like), beside the host's lines such as
`host: rdcuxhci DriverEntry -> 0`. The 14 checks of the debugger judge pass. This is the guest capture that
record 0077, section 2.6 left as "a reading" for NT 4.0: the sink is WDMHOST.SYS's
`DbgPrint`, as the record says, and no DebugView program is involved.

## The polling setting (jobs `nt4par-poll2-r12`, `nt4par-poll3-r12`, `nt4par-poll4-r12`)

`inst_ntset.py` extended beyond value 1: `RDCUINST /set RdcUsbFastPollFsLs=N /yes` for N
in 2, 3 and 4 (with a `usb-mouse` beside the keyboard and `RdcUsbLogDebugView=1`).
Judged: the install's exit 0; the set's exit 3 (written, a restart is owed); the value
`N` as a DWORD in `Services\RdcUsb` after the set (every section of the key is read and the value is assigned once); `/set /show` listing `Machine-wide: N`;
the value still there after the restart; and, after the restart, a restart of the controller
(`HOSTCTL restart 0`, which stops it and starts it) whose stop flush puts the counter block
on the debug console. The block must lie inside the restart's own record in the capture: node 0's
`query stop`, then its `stop`, then `rdcuxhci start device`, each answered 0, in that order, with no other
node 0 state line before the query stop but at least one successful `rdcuxhci start device -> 0` (a failed or qualified
start as the only start fails the record) and no other line after the start but a shutdown (a
`stop failed`, a `function rdcuxhci start device`, a shutdown between, or a second stop all fail the record), and one
counter block in the whole capture (no other `fastpoll.mode`, `.opened` or `.fallbacks` line), between the
first two; the tool's own status line `restart 0: status 00000000` and the exit code of the tree read after the
restart are judged too, and the instances of the HID rows after the restart must be the ones of the tree
before it. From that block the HCD's mode reads `fastpoll.mode=N` (the value the HCD took at its start, `XhciPipeFastMode`),
`fastpoll.opened=0` and `fastpoll.fallbacks=0`. Also judged: both HID nodes started again on `rdcuhdu`
(two rows, nodes compared as numbers and instances distinct, in the tree before the restart as well as after it, the instances those of the tree before the
restart; a snapshot run without a fast mode judges the restart and its tree the same way); the Tree's snapshot (`RDCUTR32 /snapshot`) written and
read back: the tool's own list of saved files, the directory rows with sizes equal to the sizes of the
guest's copies, `FPSNAP.T0` holding the driver's snapshot (header with a nonzero schema, flavour, registry
values with `RdcUsbLogDebugView read`, decoded state, a port table with one row for each of the header's ports,
numbered 1 to N once each under the port table's heading, PORTSC bits agreeing with the PP, CCS and PED columns, as many ports connected as
devices attached and as the tool counts, a slot table of unique slots 1 to the number of devices on distinct
connected ports under the slot table's heading, the sections of root ports and controller counters, the coherence footer with the
header's tear detector and the driver's whole closing paragraph) and `FPSNAP.D0` the device report (tool and
file lines, the device result, the installed-files records of `rdcuxhci.sys` and `usbd.sys` with size, version and a nonzero
SHA-256 equal to the package's, the driver version equal to the one `FPSNAP.T0` names, the count of USB devices listed, `dump taken`,
end line); and the uninstall's log line deleting the value with no assignment of it left in any section of the key. A missing debug capture fails the run. All pass for N = 2, 3 and 4.

`fastpoll.opened` read 0 in all three, from the one flush that also holds the mode (final rig, jobs `nt4par-poll2-r12`, `-poll3-r12` and `-poll4-r12`,
all pass): the QEMU mouse and keyboard are made Full-Speed (`usb_version=1`; QEMU's HID devices
are High-Speed by default, and modes 2 and 3 offer fast polling only to a Low- or Full-Speed endpoint)
with `bInterval` 10 (xHCI interval 6), and modes 2 and 3 offer fast polling only to an
endpoint whose interval is 7 or 8, mode 4 only to a descriptor that carries a code
(`xhci_pipe.c`, `XhciPipeFastPoll`). That is the expected value for these devices, not a
fault; it shows only that the setting reaches the HCD and that no pipe was speeded up that
should not have been. Nothing here measures a report rate.

## Hosted filter attachment with hidusbf (jobs `nt4par-filt-r12`, `nt4par-fpf2-r13`,
`nt4par-fpf3-r13` and `nt4par-fpf4-r13`)

The test medium is SweetLow's hidusbf archive (provenance in design record 0077,
section 2.5; the archive is test media, never tracked). `inst_ntfilt.py` registers
the unchanged NT x86 image through `HOSTCTL install hidusbf <image> /inf
hidusbf-hosted.inf`, the INF being this repository's test fixture
(`tests/guests/installer/fixtures/hidusbf-hosted.inf`), written after `rdcucmf.inx`'s
form: a service that is not the device's function driver and a `.HW` section that names
`hidusbf` in `LowerFilters` for `USB\VID_0627&PID_0001`, the ID of the QEMU keyboard and
mouse. NoPatch image `a3cba51dc28b10f7be1a232be0d6cec6d734b6753ab7054169a04ce22335f7d8`.
Job `nt4par-filt-r12`: install exit 0; the image in `System32\drivers`; the hosted key's
`HardwareIds` exactly the INF's one ID (the export's REG_MULTI_SZ parsed, well formed, one assignment, one string,
not a substring search of the export) and its `LowerFilters` exactly `hidusbf`; the host loading the image and `hidusbf DriverEntry -> 0`; the
host's lines `node N lower filter hidusbf AddDevice -> 0` for both devices; and the
tree showing `started rdcuhdu lower:hidusbf` on both HID nodes. The attachment path
that record 0077 had read once by hand is now a rig reading, on the 0.1.4.0 package.

With the filter present and a fast mode set, `inst_ntfilt.py` (cases `fpf2`, `fpf3`, `fpf4`)
also sets `RdcUsbFastPollFsLs` to 2, 3 or 4 and `RdcUsbLogDebugView` 1 before the host
starts, and restarts the controller to flush the HCD's counters to the debug console.
`fpf2` uses the NoPatch image
with `bInterval` 16 seeded in the hosted driver key (a Full-Speed interval of 16 ms is xHCI
interval 7, the kind mode 2 offers a faster one); `fpf3` uses the author's 2khz-4khz image
(`3273a052e5a54f0270168cee156b7b27b22b59e122b94922a801dd7cdb8bf6b5`) with `bInterval` 16 seeded
(interval 7, which mode 3 offers interval 0); `fpf4` the 4khz-8khz image
(`377d2bbc879759260a66d937d3c80e2c2b4bad08d6ed36a0cf93873b7b38a9ce`) with the code 128 seeded (mode 4's
keying byte, interval 0). Both HID devices are Full-Speed (`usb_version=1`). In all three the filter
attached to both HID nodes, the host returned 0 from its `AddDevice`, both nodes started again after the
controller's restart, the HCD's mode was the value set (`fastpoll.mode` 2, 3 and 4), and the HCD opened
both interrupt pipes in the fast mode: `fastpoll.opened=00000002` and `fastpoll.open` notes
`02030701`/`01030701` (mode 2: spec interval 7, programmed 1), `02030700`/`01030700` (mode 3: 7, programmed
0) and `02030A00`/`01030A00` (mode 4: the code 128 read as interval 0 beside the Full-Speed reading 10),
no `fastpoll.fallbacks`. The rig judges, from the one block that holds `fastpoll.mode`, `.opened` and
`.fallbacks` and lies inside the restart's own record (node 0's `query stop`, `stop` and
`rdcuxhci start device`, in order, each answered 0, nothing else of node 0 between them, a successful start before the query stop): the mode is the value set,
the count is 2 and the fallbacks 0; and from the notes of the same boot before that restart: the two HID
children of the controller's root hub (distinct nodes, instances and ports), the filter's `AddDevice`
answered 0 on exactly those two nodes, the slots the controller enumerated for those ports, exactly two
notes on exactly those two slots, each after its own node's `AddDevice` (the slot of a note read from the
assignment in force at that note, the two opens resolving to the two distinct HID nodes), both endpoint 03, with the spec and
programmed intervals the mode gives (07 and 01, 07 and 00, 0A and 00); the hosted key's `bInterval` equal to the run's documented seed (16 for modes 2 and 3, 128 for mode 4);
and after the restart (the tree read with exit 0, saved by the rig as `TREE5X.TXT`) the tree shows the same two instances as before it, on two distinct node numbers before and after, started again on `rdcuhdu` with the filter. The seeded interval does reach the HCD
through the filter.

The first set of these jobs (`-r8`) read a hosted-key export with a second entry, `USB\VID_0627&PID_0001)`,
which matches the ID as it stood in a comment line of the fixture INF; a substring search for the ID could not
see it. The comment was reworded (the ID is no longer written in it) and the `HardwareIds` of the final runs
is the one ID alone. Whether the INF reader of `HOSTCTL` takes an ID out of a comment line is not read here.

An earlier set of runs read `fastpoll.opened` 0 in all three. For modes 2 and 3 the cause, found from the
controller's own `enum.port.speed` note (raw speed ID 3, High-Speed), was that QEMU's HID devices are
High-Speed by default and those modes offer fast polling only to Low- and Full-Speed endpoints
(`XhciPipeFastPoll`); that was a rig fault, not a driver one, and `usb_version=1` on both devices cleared
it (job `nt4par-fpf3-r4` read the High-Speed ID; `-r5` onward the Full-Speed one). The speed does not
explain mode 4: the pinned core accepts an eligible descriptor code at any speed (record 0077,
section 2.5), so its zero-open readings (`-r4` and `-r5`) came from the seeded `bInterval` 2 carrying no
code. With that seed the interval was 4, one that modes 2 and 3 do not speed up either; so `-r5` mode 3
still read 0 for the interval and mode 4 for the missing code, until the seeds above were set (`-r6`). xHCI98: its readings of full-speed HID devices also take `usb_version=1`
(its Phase 5 and Phase 10 notes), the same fix.
A measured report rate, and the filter's effect on it, remain unread; the filter as
the author's Setup installs it is not read (record 0077, section 2.5).

## A printer spooler job (job `nt4par-prn-r14`)

`inst_ntprn.py`: the simulated USB printer of rdc-usb-function-drivers' printer rig
(class 07/01/02, `tests/guests/printer/model.py` with its `acmemu.py` taken from the
retained history, served over `usb-redir`) on the xHCI controller; the package install
brings `rdcuprn.sys` and `rdcuprmn.dll` (`USBDRV\printer\nt3-4`); the base disk has
no printer driver, so the four files of NT 4.0's own "Generic / Text Only" driver
(`RASDD.DLL` `47472febcce1ff4ffdb69bd73a19d8c0edce94983098b595bc41b6d25b0144dc`,
`RASDDUI.DLL` `37bfad3514a0a16fb7600d57c13b2ef42268c4d805c2faf8d073b609e5ba023e`,
`RASDDUI.HLP` `abf17d9ab56af6e7359ef6ee2865bfb566db496003d8cb755b2f57c1f6388c85`,
`TXTONLY.DLL` `aadcebc4b8766f1f919be25644c9181a7f344bfc66108f3c93ebddf77c106854`,
extracted from the cabinets of the NT 4.0 media image
`4b397a3d60cab870d0b27c4fe2fe1f2942343cda5494733dfd268ae0d3695f42`; test media, never tracked)
are copied to the spooler's driver directory. The guest tool `PRNJOB.EXE`
(`prnjob.c`, MSVC 6.0, `03b196998bc89755a6d96380d001dfc13f0c7977f4f7e5b6e02199bb0c3566b1`;
its job carries a per-run nonce in the first 22 bytes, `RDCU-` and 16 hex digits and `-`, given on its command line by the rig)
then: adds the port `\\.\USBPRN1` to the local port list in the registry
(`HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Ports`), the spooler is restarted and lists the port;
`AddPrinterDriver` for the text-only driver; `AddPrinter` on `\\.\USBPRN1` with the
`winprint` processor and the `RAW` data type; and one `RAW` job of 1000 bytes
(`StartDocPrinter`, `WritePrinter`, `EndDocPrinter`), waiting until the spooler has no job
left. Passing: every `PRNJOB` step ok (`EndPagePrinter` and every `EnumJobs` call are counted too; a
failed call is never read as an empty queue), the spooler's job list empty and `GetPrinter` reporting
no job, the spooler's stop and start both said successful (the `net stop` and `net start` outputs), each step's
file holding exactly the lines the tool prints for the step, in its order, and one closing summary (a repeated or
extra line fails it); the list step naming at least one port (`\\.\USBPRN1` among them) and one driver (the text-only
one among them), each count line equal to the lines before it; the job's `EnumJobs` record lines standing only between
the end of the document and the empty-queue line; the job naming the text-only driver, and `GetPrinter` reading back the
port `\\.\USBPRN1` and the queue's own driver (the line `PRN printer status 00000000 jobs 0 port ... driver ...` prints the
`pDriverName` of the queue, not the name the tool asked for),
the tool's printed nonce equal to the run's (`PRNNONCE.TXT`), and the model's trace, kept in the run
folder as `printer-trace.jsonl` (every row valid JSON), holding `bulk_out` events whose lengths sum to 1000 and whose
SHA-256s match the matching slices of the job's bytes, nonce included, in order (one event of 1000 bytes in the
reading; a trace of another run has another nonce and cannot match). The port name needs no
spooler DLL (record 0058, question 1290) and the job went through the system's local print
monitor to `rdcuprn.sys` on the hosted stack. Not read: printed output (the model
echoes bulk data and is no printer language engine), the NT spooler's retry behaviour on a
timeout (record 0058, question 1296), an unplug or reconnect during a job, and the release
installer's install, update and uninstall of the printer files.

## Judges and inputs of the final runs

The jobs `nt4par-dbg-r12`, `-poll2-r12`, `-poll3-r12`, `-poll4-r12` and `-filt-r12` passed in the guest with the judges of
branch commit `575d4fd03` as they stood in the staged rig (`tests/guests`, copied whole, nothing replayed with another
revision), with 14, 25, 25, 25 and 47 checks in the queue's `result.json` (the installer leg's own checks and this task's).
The jobs `nt4par-fpf2-r13`, `-fpf3-r13` and `-fpf4-r13` (the filter rig now saves the exit code of the tree read after the
restart) and `nt4par-prn-r14` (`PRNJOB.EXE` now prints the queue's own driver; the first rerun, `-prn-r13`, failed at
once with no QMP greeting because the staged wrapper started the printer model as a client and QEMU connects to it, so
it never read a guest) passed in the guest with the judges of the final branch commit, with 63, 63, 63 and 53 checks.
The judges were hardened after the earlier runs (the restart parser, the snapshot
content, the printer's lists, spooler restart and ordering, the registry sections, the per-open slot map and node
distinctness, the self-test); the retained folders of the other five jobs were judged again with the final judges,
`--replay` on all nine (these five and the new four), and all pass: the judges' own checks number 14, 27, 27, 27, 8, 23, 23,
23 and 12. No guest job was run again for those five: the final judges read only files the runs already hold. Every raw capture is kept: both debug captures, the guest's
files, `result.json`, the job log and, for the printer, the device model's trace (`printer-trace.jsonl`
in the run folder, the same bytes as the model's own file).
The earlier job sets (`-r8`, `-r9`, `-r10`, `-r11`) and the earlier runs `-fpf2-r12`, `-fpf3-r12`, `-fpf4-r12` and
`-prn-r12` ran with earlier judges (or an earlier `PRNJOB.EXE`) and are superseded, not cited above; the `-r11` set was
stopped after three jobs when the judges changed again.

The device result of the snapshot's device report (`FPSNAP.D0`) in the polling jobs is "none found": no PCI xHCI
controller and no devnode driven by `rdcuxhci.sys` or `rdcuas.sys`, with 28 devnodes looked at. The tool reads devnodes
through `cfgmgr32.dll`, which does not see the hosted devnodes (the host is a driver the Tree and the hosted bus hold, not a
PCI function the configuration manager enumerates), so the controller and its hubs are not listed there; the controller's
state is in `FPSNAP.T0` instead. The judge accepts that result, or a listing, only with devnodes looked at and no `not read`
line anywhere in the report, so the tool's own enumeration failure is rejected.

The judges are tested against their own evidence: `tests/guests/installer/test_nt_judges_mutation.py` takes the
retained run folder of each judge (the polling run, the debugger run, the three fast-mode filter runs, the plain filter
run and the printer run), checks that the judge passes it as it is, and then fails each of the mutated copies on
the one check the mutation aims at, named by its exact check id (the check's text up to its first parenthesis;
the case fails when that id is not one check of the judge or another check is the only one to fail). The 210 cases are
198 mutations, 10 baselines (a run passing as it is, 2 of them non-fast runs built from
the retained runs) and 2 positive cases (the declared release flavour's own check on empty logs, and the printer
job's one event split into two valid slices in order). The mutations: restart lines removed, doubled, answered 1,
`stop failed`, a shutdown or a failed qualified start line between the stop and the start, a stop before the
query stop, the counter block moved, doubled, a second partial or a second complete block anywhere; the tool's
failed status line, the tree's exit code, other instances, no HID rows or nodes `4` and `04` after the restart;
`/set` with exit 0, `/show` missing, the uninstall's log line missing, the value left in the last export; the
snapshot emptied, padded with its markers, cut, with another size, a port row or a slot row replaced in place by
another row, a port row removed, a zero-byte schema header, a CCS column against its PORTSC, a footer with another
tear detector, a slot count line of 3, a one-word installed-file record, a missing SHA-256, another driver version, a
missing `usbd.sys` record or a dump not taken; debug logs deleted or emptied; `fallbacks`, `opened` or the mode
changed; a slot changed to 7F, both slot assignments moved after the open notes, two ports on one slot; AddDevice
on other nodes, missing or late; an open note on another endpoint or with another spec or programmed interval, in
each of the three fast modes and with the run judged as the wrong mode; `bInterval` 2 against the seed of 16 or
assigned twice; the install's exit code, the directory listing without a row or of another folder, the filter's
`DriverEntry` removed or answered with an error, `LowerFilters` of another name; `HardwareIds` of another
product, with a second or a punctuated ID, without terminators, split inside a byte token, assigned twice or
given a second value in a second section of the key; children of another hub or an ID with another character; one
tree row twice; printer step files with only the summary line, with a line missing, extra, moved or shuffled, with a
driver or a port other than the text-only driver on `\\.\USBPRN1`, without the spooler's stop or start
output, without `rdcuprn` in the host's tree; the trace missing, empty, truncated, with a repeated key or
NaN, with a changed hash, a dropped event, the events of a two-slice job swapped or the nonce of another run.
Added later: the device report's enumeration failure (`not read` lines and no devnode looked at, as the tool writes them
when `CM_Locate_DevNodeA` fails), two fast opens resolving to one HID node (a port reassigned and restored before the stop), the tree
read after the restart with exit 1 or no exit file, two HID nodes `2` and `02` before the restart; the snapshot cut, or
without its port or slot table heading or with another footer; a device report without its device result, with zero or
another driver hash than the package's; no successful start, or a failed qualified start only, before the query stop;
a second `Services\RdcUsb` section with another number, the value still there after the uninstall under another number
or in a second section; a spooler list of no ports or no drivers, a count that is not the lines before it, a driver line out
of order, a job record line before `StartDocPrinter` or after the printer status line, and a queue driver other than the
text-only one or none in the status line.
The same script with `--replay` judges retained folders as they are. Run on the folders of these jobs it passes
the original of each judge and fails all 198 mutations on their own checks.
What the judges do not cover: they read the files the guest tool and the host wrote, and a
hand-edited folder beyond the listed mutations is not defended against (known limits: a snapshot `FPSNAP.T0` with the
root-port section's body removed and its heading and the later footer kept passes; a fabricated error line appended to a
complete post-restart tree while its exit code file still says 0 passes the filter judge; a missing post-uninstall registry
export is not a failure on its own, the `R7RDC.TXT` of the retained runs being absent only on NT 4.0 and the check needing
the uninstall's log line to fail as well, so it takes two failures to pass a run in which the value was left); the snapshot's `FPSNAP.P0`
(a binary) is listed by the tool and the directory but not read; the printer's data is the model's echo,
not printed output; `PRNJOB` reports an `AddPrinter` that finds the printer already there as ok (every run starts
on a fresh copy of the base disk, so none is there), and the judge reads the driver chosen and the port
`GetPrinter` returns from the job's own lines.

Scope of the judges (maintainers' gate-scope rule for rig judges): a judge must reject any evidence a real guest or tool
failure could produce (a missing or short file, a failed or repeated step, a wrong or absent node, slot, driver, hash or
count, a late or misplaced line). Evidence that would need hand-crafted contradictory files in a retained folder is a
stated known limit of the judges, not a defect of them; the mutation self-test holds the cases of the first kind, and
the limits above are the second.

Inputs of every job: base disk `433b8135de12e9e717a23c75768c57a5adb09ab1049972fc24070d7cd7196010`
(NT 4.0), rdc-winwdm 1.2 `SETUP.EXE` `1e85cd4434afb39e4bbc515ab0a3bacdd86b4d31434c2876a6866c8b65d1c324`,
the 0.1.4.0 candidate package (`RDCUINST.EXE` `63971097ae2b7ee4749ebde91d681ad6e18fb40192f1bb57ad42d95326930732`).
The filter jobs' images: NoPatch `a3cba51dc28b10f7be1a232be0d6cec6d734b6753ab7054169a04ce22335f7d8` (`filt`, `fpf2`),
2khz-4khz `3273a052e5a54f0270168cee156b7b27b22b59e122b94922a801dd7cdb8bf6b5` (`fpf3`) and 4khz-8khz
`377d2bbc879759260a66d937d3c80e2c2b4bad08d6ed36a0cf93873b7b38a9ce` (`fpf4`), each hashed by the rig before it
is copied; the fixture INF `0e0c6545d29ed00caec488eec5154db295be6b8ee1781b11069b10c6d8856ca1`.

## xHCI98

xHCI98 is a Windows 98 stack with no NT 3.1 to 4.0 route and no hosted printer driver, so there is nothing of its
own to compare for the capture, the filter attachment or the spooler. For the polling setting it documents the
hidusbf procedure that record 0077, section 2.5 cites (read only); no change follows.

## Left in release 2

- The external-driver installer and client paths (record 0077, section 2.3): they need vendor images
  (maintainers: "Use the 0.1.1.0 installer or the fixtures from record 0083 for the earlier external-driver routes. From
  0.1.2.0 the release download carries no external drivers."). Recorded in `docs/roadmap-release-2.md`, task 19.1-R.
- Report rates of a mouse, measured, on any system; hosted filter attachment on NT 3.1, 3.5 and 3.51; the debug
  capture on Windows 95 and on NT 3.1, 3.5 and 3.51; the spooler job on the other systems.
