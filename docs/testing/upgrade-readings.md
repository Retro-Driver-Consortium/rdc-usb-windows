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
rollback, interruptions and bounded-failure cases in task 11.34, and a
Windows 98 SE upgrade with a UAS disk attached (planned as a leg of the
upgrade suite, roadmap task 13.17), remain unread here. These emulator readings are each single; no
hardware reading is claimed.

## Windows XP SP3 and the Windows Logo prompts

The shipped RDC 0.1.1.0 Setup on QEMU, started as
`RDCUWIZ.EXE /unattended /upgrade` with XP signing policy set to Warn,
stopped at Windows' Software Installation dialog. This was read with
the storage attached and with it detached during Setup. The later
emulator readings needed five Continue Anyway answers per Setup run.
The rig's signing companion records and answers the identified
prompts. Setup's unattended switch leaves Windows' signing policy
and consent in force. See design record 0145 for the companion's
checks.

## RC2 release-gate readings

RC5 and RC7 each contain single emulator readings of the RC2 candidate.
The Windows source commit is
`4714364f0f288877b78ac69558c8e24afdd5df3b`, the core source commit is
`161014672a53d7e5a1060688947615bf8a2f2db3`, and the function-driver
source commit is `77914edfee8af17e9bb91f8502647b145bd1f4f6`.
The RC5 rig used `de87bd374bafd2323b2f329b9ea8e97c6209c180`.
The judging commit for the RC5 and RC7 replay was Windows 0.1.2.0
`bf36e40a785b57e65d22c97ac387d1c24bbabd9d`, also the RC7 rig commit.
The replay matched the archived gate verdicts. Both rig commits contain
installer evaluator Git blob `3cb7fc80d07c056108e478c8f2b63d8d980c4ebe`.

The gate returns INCOMPLETE when it records no failed check but cannot
establish a pass. These readings were blocked before a guest boot,
stopped by a rig error, or left a required check unread. Five legs
failed and 17 were incomplete. No leg passed. The gate is not met.

| Package | Candidate ZIP SHA-256 |
| --- | --- |
| Unsigned | `221dcb4a44d2b74906d8dd449831bc2fecc2372fc9f557f47a493efa9134fcd7` |
| Test-signed x64 | `a224a15e387b7f2b14523a2214487391e43dc1fda61792e394804301c5814b1c` |

In the archived per-leg directories `rc/<round>/<lane>/evidence/<leg>/`,
the wrapper receipt `result.json` records `candidate_sha256`. The
standalone receipt `x98-result.json` records the staged file digests
under `hashes.package` and `hashes.xHCI98`. The file sets below identify
staged files. The archive has no digests for the binaries loaded by
the guest. The four Windows 10 x64 entries stopped at preflight and
have only the wrapper receipt.

### Leg results

RC5 includes every leg selected for RC7. RC7 did not run `x98-7x64-late`,
`x98-7x64-present`, `x98-98se-late`, or `x98-98se-x98gone-late`.

| Round | Leg | Verdict | Package | Staged file set | Failed checks | Incomplete reading and attribution |
| --- | --- | --- | --- | --- | --- | --- |
| RC5 | `x98-10x64-late` | INCOMPLETE | Test-signed x64 | Unavailable | - | StoreJet emulator unavailable at preflight (Rig) |
| RC5 | `x98-10x64-present` | INCOMPLETE | Test-signed x64 | Unavailable | - | StoreJet emulator unavailable at preflight (Rig) |
| RC5 | `x98-2000-late` | INCOMPLETE | Unsigned | NT x86 | - | initial PnP signing helper reported exit 999 (Rig) |
| RC5 | `x98-2000-present` | INCOMPLETE | Unsigned | NT x86 | - | initial PnP signing helper reported exit 999 (Rig) |
| RC5 | `x98-7x64-late` | FAIL | Test-signed x64 | NT x64 | x98-leftovers, rebound, uas-bound, letters-rw, uninstall, standalone-exit | - |
| RC5 | `x98-7x64-present` | FAIL | Test-signed x64 | NT x64 | x98-leftovers, uas-bound, uninstall, standalone-exit | - |
| RC5 | `x98-98se-late` | FAIL | Unsigned | 9x | rebound, uas-bound, letters-rw | - |
| RC5 | `x98-98se-present` | INCOMPLETE | Unsigned | 9x | - | initial PnP shutdown did not complete (Rig) |
| RC5 | `x98-98se-x98gone-late` | INCOMPLETE | Unsigned | 9x | - | Tree safe-removal menu remained unread (Rig) |
| RC5 | `x98-me-late` | INCOMPLETE | Unsigned | 9x | - | prime shutdown did not complete (Known ME shutdown-stall family) |
| RC5 | `x98-me-present` | INCOMPLETE | Unsigned | 9x | - | BOT control shutdown did not complete (Rig) |
| RC5 | `x98-xp-late` | INCOMPLETE | Unsigned | NT x86 | - | initial PnP recorded one heartbeat at done, short of the required two (Rig) |
| RC5 | `x98-xp-present` | INCOMPLETE | Unsigned | NT x86 | - | initial PnP recorded one heartbeat at done, short of the required two (Rig) |
| RC7 | `x98-10x64-late` | INCOMPLETE | Test-signed x64 | Unavailable | - | StoreJet emulator unavailable at preflight (Rig) |
| RC7 | `x98-10x64-present` | INCOMPLETE | Test-signed x64 | Unavailable | - | StoreJet emulator unavailable at preflight (Rig) |
| RC7 | `x98-2000-late` | INCOMPLETE | Unsigned | NT x86 | - | initial PnP signing helper reported exit 999 (Rig) |
| RC7 | `x98-2000-present` | INCOMPLETE | Unsigned | NT x86 | - | initial PnP signing helper reported exit 999 (Rig) |
| RC7 | `x98-98se-present` | INCOMPLETE | Unsigned | 9x | - | post-uninstall recipe timed out before begin (Rig) |
| RC7 | `x98-me-late` | INCOMPLETE | Unsigned | 9x | - | source shutdown did not complete (Known ME shutdown-stall family) |
| RC7 | `x98-me-present` | INCOMPLETE | Unsigned | 9x | - | post-uninstall recipe timed out before begin (Rig) |
| RC7 | `x98-xp-late` | FAIL | Unsigned | NT x86 | rebound, uas-bound, letters-rw, standalone-exit | - |
| RC7 | `x98-xp-present` | FAIL | Unsigned | NT x86 | rebound, uas-bound, uninstall, standalone-exit | - |

### Staged files

The same `rdcuxhci.sys` and `rdcuas.sys` binaries were staged for 9x and
NT x86. Those sets share the unsigned package's `SHA256.TXT`. All three
sets staged the same `SETUP.EXE` binary.

| Staged file set | File in the recorded inventory | SHA-256 |
| --- | --- | --- |
| 9x | RC2 `SHA256.TXT` | `f57c99e1f46bea55bb6d353c551ce1eb8b01b4d486285b19f541bcfa228bf942` |
| 9x | RC2 `SETUP.EXE` | `e9aab4a667c510f414b4c6dac9c347ee372821c593487f3b317f74eaa05dd2ef` |
| 9x | RC2 `98-me/rdcuxhci.sys` | `e48576afb0af59a5943c9b831cab0488c3204256ca1395733408eea68e28473e` |
| 9x | RC2 `USBDRV/uas/98-me/rdcuas.sys` | `7de3f822f7757f73aa6cded53aaa47e6501d7e6082033b947c7b4d12502bd71f` |
| 9x | xHCI98 `98-me/xhci98.sys` | `0e53a938f7777c81d7145c6666f0ac2b554f7ec96ae3b657fc96fe088a642b8f` |
| 9x | xHCI98 `98-me/xhciuas.sys` | `ee54ef7a69f49e55be966f46ead12a7dafccdb1ab596565dabd3fa9a9d9af165` |
| 9x | RC2 `USBDRV/uas/98-me/rdcuasio.pdr` | `5e6c01b3815f3c64ed3d0253994d70992cd0b8a2287ad91eedc54ca1c605d3c7` |
| NT x86 | RC2 `SHA256.TXT` | `f57c99e1f46bea55bb6d353c551ce1eb8b01b4d486285b19f541bcfa228bf942` |
| NT x86 | RC2 `SETUP.EXE` | `e9aab4a667c510f414b4c6dac9c347ee372821c593487f3b317f74eaa05dd2ef` |
| NT x86 | RC2 `nt-x86/rdcuxhci.sys` | `e48576afb0af59a5943c9b831cab0488c3204256ca1395733408eea68e28473e` |
| NT x86 | RC2 `USBDRV/uas/nt-x86/rdcuas.sys` | `7de3f822f7757f73aa6cded53aaa47e6501d7e6082033b947c7b4d12502bd71f` |
| NT x86 | xHCI98 `nt-x86/xhci98.sys` | `0e53a938f7777c81d7145c6666f0ac2b554f7ec96ae3b657fc96fe088a642b8f` |
| NT x86 | xHCI98 `nt-x86/xhciuas.sys` | `ee54ef7a69f49e55be966f46ead12a7dafccdb1ab596565dabd3fa9a9d9af165` |
| NT x64 | RC2 `SHA256.TXT` | `85f6bf79146207717a9bcddf6da22a2161d36454dc97e6ccefd455936354d07d` |
| NT x64 | RC2 `SETUP.EXE` | `e9aab4a667c510f414b4c6dac9c347ee372821c593487f3b317f74eaa05dd2ef` |
| NT x64 | RC2 `nt-x64/rdcuxhci.sys` | `702264bd67fd80716c2e2ed0650890952f4369c6763bc8aaf26e4a26c047ca3f` |
| NT x64 | RC2 `USBDRV/uas/nt-x64/rdcuas.sys` | `a8b2f6764089846ddfd5279014514f01f797fa14d77a2f06aa75404c87372d98` |
| NT x64 | xHCI98 `nt-x64/xhci98.sys` | `df1bc165a3633180324fcc925dc671635151e5d29ba3e4672ca786d626d2c9a8` |
| NT x64 | xHCI98 `nt-x64/xhciuas.sys` | `fc28ca1cbf3ffc1640611d765b12039938df23018da45bdffd83be778d84256e` |

### D1. Windows 7 x64 finish retries block uninstall

Both RC5 Windows 7 x64 legs preserved a nonempty
`HKLM\Software\xhci98` record.
The finish journal exhausted three attempts in state `checked`.
Uninstall returned 4 with "No changes were made." The cause hypothesis
is that counting a deliberately preserved record as unfinished cleanup
strands the journal. The retained value or subkey and its ownership
are unknown.

### D2. Windows 98 SE late-arriving UAS device remains driverless

In RC5 `x98-98se-late` the StoreJet enumerated at SuperSpeed. Its
retained instance had no binding or INF path and no UAS drive letter.
BOT I/O worked. The RC5 `x98-98se-x98gone-late` control removed xHCI98
before RDC Setup. With the same candidate, that control passed
`uas-bound` and `letters-rw` and remained INCOMPLETE because the Tree
safe-removal menu check was unread. The cause hypothesis is that Setup
clears the absent legacy UAS node's binding and later discovery leaves
that retained node driverless even though the replacement INF is staged.

D2 reading of the fix (design record 0173, commit `cdf47303c`, candidate
`rdcu-release.zip` SHA-256
`3fde9c37f275c41ae02b36de1cadda442cf4c1dac9af8d8c6aeb029884990c1b`, payload
`6300f6100742b4d789ebebdab2bbe4a2c6925ddc2b222e8a78e86a5f152b6b25`; both
rounds ran this candidate, `result.json` records the hash). Setup now sets
`CONFIGFLAG_REINSTALL` (0x20) on the retained Enum instance, journalled.
Rounds `fixd2-upg` (`x98-98se-late` and the control
`x98-98se-x98gone-late`) and `fixd2-upg2` (`x98-98se-late` again), all on
box 3. In every run `rebound`, `uas-bound` and `letters-rw` passed, with
`no-stale-inf`, `x98-tree-gone`, `setup-exit` and `x98-leftovers`. Before the
late attach the parent `USB\VID_174C&PID_5106\X98UAS01` had no driver
(`F1REG.TXT`); after it, it was bound to `rdcuas.sys` with the IOS child
`RDCUASIO.PDR` (`A0REG.TXT`, `A1REG.TXT`), a UAS command was traced
(`usb_uas_command`, tag 0x1) and the UAS and BOT drives read the same
SHA-256. Caveat: the late-attach step shows no numbered Add New Hardware
wizard pages (only `late-pnp-wizard-end.png`), so what made the bind happen at
hot attach (the flag or a wizard too quick to capture) is not shown. The binding
is verified in these runs; the legs stay INCOMPLETE: in both `x98-98se-late` runs the final uninstall phase
stalled (recipe timeout, begin missing) and the control's `tree-eject` was
unread; the uninstall stall of an attached UAS IOS disk is taken as the
separate uninstall case, not D2 (scoping by the maintainers' lanes). `upg_uas_reinstall` was re-read at the head
that followed: no defect; `inst_jrn_change` copies the entry into its own
journal buffer, so reusing the static entry is safe. xHCI98: same gap; its run-44 reading found the flag
the working retry.

### D3. Windows XP present uninstall stops pending restart

On RC7 `x98-xp-present`, uninstall removed devices and the UAS INF,
scheduled the `rdcuas` service and driver file for removal at restart,
and exited 4. It requested a second uninstall invocation after restart.
`logs/REMOVE.LOG` records the first invocation. The requested second
invocation and final cleanup are unread. The hypothesis is that
pending `rdcuas` removal was the only barrier to finishing uninstall.

### RC7 Windows XP UAS evidence

Both RC7 XP legs completed the finish and passed the leftovers check.
The present leg recorded live UAS traffic and passed the UAS disk
write/read challenge (`letters-rw`). The evaluator's `uas-bound` check
failed on that leg because it did not recognize the `RDCUUAS\DISK`
child visible in `logs/A1TREE.TXT`. The evaluator's separate `rebound` check
failed on both RC7 XP legs because it rejected the native
`STORAGE\REMOVABLEMEDIA` volume.

The late leg's uninstall returned 3 and passed its check. Its retained
UAS instance had the replacement INF. The live tree, UAS trace and
disk readback showed no live UAS device or I/O. One hypothesis is that
the late hotplug left the plain UAS fixture detached. The leg has no
direct attachment-state or USB link reading to confirm this.

### Incomplete boots

The RC7 98 SE and ME present legs reached uninstall exit 3 and their
final boots completed. The next boot timed out before the recipe began. The 98 SE screen showed the hardware
wizard and the ME screen was black with a cursor. The ME late source
recipe finished and requested poweroff, then stopped on a Windows
exception screen before RDC Setup. At all three stops, the emulator had
no process exit code and the monitor recorded neither a shutdown nor a
reset event. The RC5 98 SE present shutdown splash occurred earlier,
at initial PnP, and has no lifecycle event receipt. Both Windows 2000
modes reached the signing helper and returned 999 in both rounds
before xHCI98 installation or RDC Setup.

## Windows 98 SE upgrade: Insert Disk during Progress

Interactive Setup from the xHCI98 3.6.0.0 snapshot (guestq run x98shots-11): during "Upgrading from xHCI98" Windows showed its Insert Disk box and then a copy dialog for `usbd.sys` on the Windows 98 SE CD-ROM, and asked for `usbd.sys` a second time for the next device install in the same Progress step. Answering with the CD's WIN98 folder let Setup reach Finish. The frames are in the curated set `w98-xhci98-upgrade-fixed`, kept outside the repository.

## Windows 98 SE upgrade: no-copy controller install and missing Windows files

These first readings predate the rebase onto the first-edition usbui.dll rule; the post-rebase readings follow them. Guest readings from the xHCI98 3.6.0.0 snapshot on Windows 98 SE with `/unattended /upgrade` (guestq runs x98u4-normal, x98u4-no-usbd, x98u4-no-usbui, x98u4-nocd, branch wt/x98upg2).

- Normal upgrade (usbd.sys and usbui.dll present): the log reads "unattended: usbd.sys and usbui.dll in place", then "installing ... from C:\RDCUSB\rdcuxhci.inf: nocopy, required files are in place" with helper flags `force quiet nocopy`. No Insert Disk box and no copy dialog appeared; the upgrade finished ("upgrade: check passed"), and the controller shows no problem code on rdcuxhci.sys with its root hub on the RDC driver.
- usbd.sys missing (renamed before Setup; the CD is not offered): Setup stops before any change, exit 5: "xHCI98 cannot be upgraded here: what Setup needs to put it back, if the upgrade fails, is missing or could not be read", "Nothing was changed". The log names C:\WINDOWS\System32\Drivers\usbd.sys as the missing rollback material. The prompt never arises, so the CD-unavailable case ends in this refusal.
- usbui.dll missing: not produced in the guest. Windows 98 SE keeps usbui.dll open ("Duplicate file name or file in use" on rename), so that run was a normal upgrade. The no-copy gate for a missing or unreadable usbui.dll is covered by the host cases (test_upg.c, test_ext_eng.c).

xHCI98 3.6.0.0, read from its source: on 9x its first controller install always uses the INF copy directives, so Windows may ask for usbd.sys or usbui.dll; it passes no-copy only for later jobs of the same run after a controller job copied the INF's files or the placement put the driver file in place. Its console steps and readme tell the user to type the CD's WIN98 folder or C:\WINDOWS\OPTIONS\CABS if Windows asks for usbd.sys. It has no upgrade path and no check of the two Windows files before the install.

### After the rebase onto the first-edition usbui.dll rule

Re-read on the rebuilt installer (branch wt/x98upg2 after the rebase; guestq runs x98u5-normal and x98u5-no-usbd, 98 SE, `/unattended /upgrade`). SHA-256 of the staged SETUP.EXE f09b46c884857424aefbaf91f9507c11b49c5f0d5389cb82ebd49fecfed72967, RDCUWIZ.EXE 161d880cfad54764b4eb08ea0b709fdd0ec450b19524997e7fb8c73b1295586c, RDCUINST.EXE ca98ab6c9408dbd969c3c90f83a8a7c74844df5e7379d99a2277646c7a3659bf (full list: x98upg2-exe-sha256-rebased.txt in the evidence folder).

- Normal upgrade: "unattended: usbd.sys and usbui.dll in place", "installing ... from C:\RDCUSB\rdcuxhci.inf: nocopy, required files are in place", `FLAGS force quiet nocopy`, no Insert Disk box, "upgrade: check passed". The device dump reads `3 | status=19886ACE | problem=0 | PCI\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\BUS_00&DEV_03&FUNC_00 | xHCI98 USB 3 Controller (Red Hat QEMU xHCI)` and, below it, `USB\RDCUXHCI_ROOT_HUB\0PCI&VEN_1B36&DEV_000D...` "USB 3 Root Hub (RDC)" with problem=0.
- usbd.sys missing: unchanged: exit 5, "xHCI98 cannot be upgraded here ... Nothing was changed."
- Windows 98 first edition was not read: no first-edition xHCI98 upgrade leg exists in the rig. The first-edition usbui.dll rule is covered by the host cases only.
