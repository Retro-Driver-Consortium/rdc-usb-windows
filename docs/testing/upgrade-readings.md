# The upgrade from xHCI98: readings

The initial readings for roadmap task 11.34 (design record 0002, section 6.9, items 1 and 2), on the build of task 11.31 (design record 0056): xHCI98 3.6.0.0 installed by its own console install, the script installer run with `/upgrade /yes`, the restart, and the starts after it. The same run without the switch was read too. The rig is `tests/guests/installer/inst_run.py --upgrade` and `upg_9x.py`, with checks in `upg_eval.py` (`tests/guests/installer/README.md`, "The upgrade"; questions 1222 to 1231). The later section, "Read since: the build with the finish", records the new task 11.32-build readings. Every reading here is an emulator reading, in QEMU, and each is single.

## The first-stage build: what was run

**The package.** `tests/guests/installer/make_pkg.py` of this branch, with `--signed`, was run over an out folder made of two parts. The first part is the whole build of the development head `d3b417e3`, which task 11.31's branch starts from: the drivers, the class INFs, the Tree, the Win16 helper and the signed `nt-x64` folder. The second part is the installer's programs, built by `scripts/build-installer.ps1` from this branch for x86 and amd64 (exit 0), whose `src/installer` is task 11.31's at `e491b61b`. Task 11.31 changes no source of the drivers, the class INFs or the Tree: its files are under `src/installer`, `scripts`, `tests` and `docs` (`git diff --stat d3b417e3 e491b61b`). By SHA-256:

| File | SHA-256 |
|---|---|
| `tools/rdcuinst/RDCUSCR.EXE` | `515fa9d9d3845f158790f5d1806393e02ecb42d657cbd110a5a6f808b1c034c3` |
| `tools/rdcuinst/RDCUFIN.EXE` | `eff405b418b86262fd08c61874e2cc206289ef88ace0d71df41c03c788a0cf0c` |
| `tools/rdcuinst/RDCUSC64.EXE` | `a5cb34eb347f8af6641b02eb04c348aa0b5558bcd5364ed24e68c6ba09c6345c` |
| `tools/rdcuinst/RDCUFN64.EXE` | `c16557b1fb6ac63dda321bb665162c18530f341bd36d123ba5ea0ff7c07e439b` |
| `nt-x86/rdcuxhci.sys`, `98-me/rdcuxhci.sys` | `2ca5aa13fcce9d32238ab674fe0ab30f94b7fa43fa108a3a08c7a3a8f440e962` |
| `nt-x64/rdcuxhci.sys` | `bbb839d771399a079ae123d2c3c2c7d10b4b649bdfb4359ec4edfa6687086158` |

**xHCI98.** The release folder `releases/3.6.0.0` of the xHCI98 repository at commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5` (xHCI98 3.6.0.0). `INSTALL.BAT` is `2883f6a500377cb20829df64edc8a772830741b6d1ea6c7e06eb07698e98d207` and `98-me/xhci98.sys` is `0e53a938f7777c81d7145c6666f0ac2b554f7ec96ae3b657fc96fe088a642b8f`, the files reading E0 installed (`e0-xhci98-3.6.0.0-baseline.md`). Each reading's `result.json` lists every file of it with its SHA-256.

**The guests.** Each is an overlay of an installed image from xHCI98's `vm` folder, which is only read:

- 98 SE: `win98-clean.qcow2`, with NUSB 3.3 and no xHCI98, and the 98 SE CD as drive E.
- XP SP3: `winxp-base.qcow2`.
- 7 SP1 x64: `win7-x64-base.qcow2`.

Each machine is the profile's (`run_rdcu.py`, `run_e0.py`) with one `qemu-xhci`, a USB keyboard and a High-Speed stick.

## Results

The package is the one above, built from this branch at `4caa982f` (the installer programs of task 11.31's `e491b61b`) over the drivers of `d3b417e3` and the core at `16f81a94`. Each reading is one run, each an emulator reading. The rig is the branch's at the time of the reading; the first runs of it ended on faults of the rig itself (the number of starts allowed after stage 1, the order of a registry query on XP, a line of the unchanged-reading comparison), corrected before the readings below, and are not counted.

| System | Run | Verdict | What it shows |
|---|---|---|---|
| XP SP3 | xHCI98 installed by `INSTALL.BAT` (exit 3), `RDCUSCR.EXE /upgrade /yes` (exit 3), the setup boot and then seven starts (b1 to b7); 1701 s | PASS, all checks | see below |
| 7 SP1 x64 | the same with `RDCUSC64.EXE`; 1762 s | PASS, all checks | see below |
| 98 SE | xHCI98 installed by `INSTALL.BAT` (exit 3), `RDCUSCR.EXE /upgrade /yes` (exit 3), the setup boot and four starts (b1 to b4); 2007 s | stage 1 PASS (13 checks); the finish not read: FAIL as the rig judges it | see "The 98 SE reading" |
| XP SP3 without the switch | not judged | not judged | the last run ended with exit 2: its exit-5 and unchanged-state checks passed, the two checks of the controller binding were not read; not rerun |

What both passing readings show, in order:

1. Before the upgrade: the controller is bound to xHCI98's service, and the keyboard and the stick work (a token typed on the USB keyboard arrives; a random file written to the stick reads back, and the host's read of the stick image has the same SHA-256).
2. After the script installer's run: exit 3 (restart Windows). Read after the run, before the restart (`guest/UPLEG.CMD`, `after-run`): the journal's head is `committed;0;;`, the boot marker and the trigger are present, the controller is bound to this project's driver, the `xhcimsi` key is absent, the Tree's value at login is gone, and xHCI98's uninstall entry is gone. xHCI98's helper service, `xhcihlpr`, is at start 4 on XP; on 7 x64 its key is absent.
3. After the finish's first start: the marker is gone, the journal's head is `checked;0;c`, the controller and the root hub are started, xHCI98's driver is not running, the finish is logged, and the keyboard and the stick work again with the same read-back.
4. After the finish's fifth start: the outcome is saved as "stopped after 3 attempts; state checked; left: the removals of task 11.32 are not in this build", the trigger is gone, and the keyboard and the stick still work.

The last state is the expected one for this branch: the removals of xHCI98's remains are task 11.32's, not in this build. The journal's head read at each finishing start, the same in both readings: `checked;0;c` at the first; `checked;1;c`, `checked;2;c` and `checked;3;c` at the second to the fourth, one attempt charged at each; `checked;3;cs` at the fifth, where the outcome is saved and the trigger is gone. The end state against xHCI98's own uninstall is therefore not read here.

## The 98 SE reading

One run, an emulator reading, single. The setup boot and four starts (b1 to b4) ended in 2007 s, the run's own end line was seen, and the rig's verdict is FAIL on one check only: `finish-read`, not read.

What it shows, from the kept `result.json`:

1. Before the upgrade: xHCI98's `INSTALL.BAT` exited 3, the controller is bound to xHCI98's service, and the keyboard (a token typed arrives) and the stick (a random file written reads back, and the host's read of the stick image has the same SHA-256) work.
2. After `RDCUSCR.EXE /upgrade /yes` (exit 3, restart Windows): the journal is `committed`, the boot marker and the trigger are present, the controller is bound to this project's driver, the Tree's value at login is gone and xHCI98's uninstall entry is gone. All 13 checks up to here passed.
3. Not read: the finish. The 98 SE guest script does not read a start of the finish after the stage-1 reading; its next boot goes straight to the reference run (`RDCUSCR.EXE /yes`, exit 1: "another Setup run is in progress; nothing is changed"), so the checks of the finish's starts, the saved outcome and the keyboard and the stick after it have no reading on 98 SE. That refusal is recorded as seen and is not judged here.

That build's 98 SE reading reaches stage 1 only. The later reading below reads the finish on a newer build.

## Not read in the first-stage readings

- The end state against xHCI98's own uninstall and a fresh install on the same image (section 6.9, item 1's comparison). That build lacks task 11.32's removals: the legs `98se-end`, `xp-end` and `7x64-end` are written as blocked, and the rig's `--upgrade-how ref` is written but not run.
- The window, its unattended mode and the console as front ends of the upgrade; ME, 2000, XP x64, Vista, 7 x86, 8.1 and 10; items 3 to 10 of section 6.9.

## Read since: the build with the finish

These are three new emulator readings in QEMU, each single, from
`E:/rdc-usb-scratch/wininst/rd-upg/RESULTS.txt` and the per-job evidence in
`rd-upg/results/<id>/` under that scratch folder (`result.json`, `host.log`,
`logs/`, serial output and screens). They read Windows development commit
`49dc7d7de3bec30f0246fba3ae7737f8a00ab3cd`, including the finish fixes,
judged as design record 0056's task 11.32 build: expectation `1132` passed
explicitly, rather than the first-stage-only expectation `1131`.

The installer was built with `scripts/build-installer.ps1 -Ddk98
E:/rdc-usb-wt/camfmt/tools/win98ddk-extracted` (all architectures), and the
WDM driver with `scripts/build-wdm.ps1 -Arch x86 -Flavour release`, using
`RDCU_CORE_ROOT=E:/rdc-usb-wt/wi-core`. The source tree was
`E:/rdc-usb-wt/wi-tmp` at the commit above. The package was made by
`python tests/guests/installer/make_pkg.py --out out --class <class-clone>
--to stage/pkg`, with the class clone at `6dd749aa` (the pin in
`rd-ehci/build/fd-pin`), and the UAC1 test files from this worktree's
`out/class/uac1`. No `--cm` was used: these are plain upgrade legs.
The rig's `tests/guests` came from the same development commit by
`git archive`; `stage/upg-leg.ps1` ran the legs. The xHCI98 3.6.0.0
folder and tools came from the earlier upgrade rig. Package SHA-256 values
reported by the build and retained in each result's file inventory:

| File | SHA-256 |
|---|---|
| `RDCUINST.EXE` | `5bff82c3d77fc0dac5bab53b28812c89585638dd828ce8d34d25a48ce35b4f26` |
| `RDCUWIZ.EXE` | `41bfcd56b056bda088cfe9c48c9b76013a81c5d9897480ecd3030cbb975c157c` |
| `RDCUSCR.EXE` | `dd480b24b04bfac83f2a8af17fac87ad7ce456c062bf18a72c6bdfa5414cefcb` |
| `RDCUFIN.EXE` | `f2d5192bd04fdb6fbcf2f6601801e91b49e36435014dfb8f59f3ba4ff49553c0` |
| `SETUP.EXE` | `51902438836fab17ad119794bda9accfe8712ad010e299f687d667472ae252ff` |
| `rdcuxhci.sys` | `476c4bd7153c175479f280472398134f1d49f62251b6d66f962c24085714ddcb` |
| `rdcuhlpr.sys` | `c2c46d2f7b5b877cf7b08ee48e67016a82b9d309a6bcb40e4d016717daed5529` |

The guests are the 98 SE `win98-clean.qcow2` base with NUSB 3.3, and the
XP SP3 `winxp-base.qcow2` base, with QEMU's xHCI controller, USB keyboard
and stick. Each leg installs xHCI98 by `INSTALL.BAT` first.

| Job id | Run | Verdict | Duration |
|---|---|---|---|
| `wininst-upg-98se` | `upg_9x.py --how switch --expect 1132` | PASS, 28/28 checks | job 1416 s; guest result 1415 s |
| `wininst-upg-xp` | `inst_run.py --upgrade --upgrade-expect 1132` | PASS, 31/31 checks | job 1037 s; guest result 1036 s |
| `wininst-upg-xp-noswitch` | `inst_run.py --upgrade --upgrade-how noswitch --upgrade-expect 1132` | PASS, 12/12 checks | 896 s |

Both switch legs read the following:

1. Before the upgrade the controller is on xHCI98, the USB keyboard types,
   and the stick writes and reads a random file whose SHA-256 matches the
   host's read of the stick image.
2. `RDCUSCR.EXE /upgrade /yes` exits 3 after stage 1. The journal is
   committed, the boot marker and trigger are present (RunServices on
   98 SE), the controller is bound to `rdcuxhci`, and xHCI98's Tree value
   and uninstall entry are gone. XP reads `xhcihlpr` Start at 4 and the
   `xhcimsi` service key as absent, both kept from starting.
3. At the next start the finish checks readiness, removes xHCI98's remains,
   ends the journal and removes the marker and trigger. `finlog-1.txt`
   records the check passing, the removals ending and the journal closing.
   The 98 SE log includes removal of `Xhci*` settings under
   `System/CurrentControlSet/Services/Class/USB/0002`; XP includes removal
   of the `XHCI98_ROOT_HUB` device entry and the `Xhci*` settings. XP reads
   xHCI98 not running. The logs also name what is kept: the XP legacy
   helper node is left as loading nothing; these verdicts do not mean every
   xHCI98-named item disappeared.
4. The controller and this project's root hub are started with no problem
   code. The keyboard types and the stick writes, reads and matches the
   host's SHA-256 after the finish and again at the last start.

The noswitch leg reads `RDCUSCR.EXE /yes` exiting 5 without a journal;
the controller stays bound to xHCI98, and the snapshot, Enum and upgrade
state readings are unchanged. All twelve checks pass: nothing changed.

For task 11.33, the XP upgrade's `logs/log-run.txt` reads the changed-settings
list: machine-wide `XhciResumeKeepBot = 0`, with RDC name
`RdcUsbResumeKeepBot`, under the heading saying settings are not carried.
The 98 SE log says no setting differs from its INF's default. These are
script runs with `/yes`; neither the window page nor the console's
interactive question was read.

An earlier XP reading was re-judged offline with `1132`: 31 checks, PASS,
using the retained evidence in
`upgres/final.final.final-launch.win-xp-upgrade`. That is a new judgement
of retained evidence, not an additional guest reading.

The new readings cover stage 1, the successful finish and the XP refusal
without the switch. They do not compare the end state with xHCI98's own
uninstall followed by a fresh install on the same image. The other systems,
front ends, older releases, damaged installs, Thunderbolt and USB4 cases,
rollback, interruptions and bounded-failure cases in task 11.34 remain
unread here. These emulator readings are each single; no hardware reading
is claimed.
