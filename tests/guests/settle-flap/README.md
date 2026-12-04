# First installer settle and XP floppy journal (11.40-R and 11.41-R)

This rig reads the NT path on Windows XP SP3 and the 9x install path on
Windows 98 SE in QEMU. It covers design record 0002, section 8.16 and
issue 0050, using the console installer unattended.

Each leg starts with a fresh overlay on a read-only base. The E0 poller
and dialog watcher prepare Windows, then stage the release-flavour xHCI
package. For 11.40-R the XP legs omit the optional USB floppy driver in both installs
(`/nodrv:rdcuflpn`) because a stale floppy journal selection stopped
Setup after a successful first settle in the XP control. See
[issue 0051](../../../docs/issues/0051-xp-floppy-journal-selection-rejected.md).
On 98 SE a separate boot completes the controller
wizard using the staged copy in C:\RDCUSB and records the xHCI root hub.
The copy dialog can use E:\WIN98 before the poller reports the CD letter.
If the wizard requests a restart, the rig checks again on the next boot.
A set-up shutdown timeout gets one retry on a new overlay. Setup logs and
screens are kept in `setup-1/` and, on retry, `setup-2/`.

On the measured boot, the rig plugs one QEMU USB keyboard on xh.0 port 1
and polls for its HID node every ten seconds. On 98 SE the dialog watcher
selects the Windows CD for the HID wizard and answers CD-copy prompts.
The guest polls for up to 66 ten-second waits. The 98 SE per-boot budget
is 1500 host seconds to allow for boot, wizards and evidence capture.
After finding the HID node, 98 SE keeps the keyboard connected for
another 30 guest seconds to give the wizard time to finish.
The measured package is then run with /yes /nopause /notray and, on
98 SE, /nostorage.

On legs a and b QMP deletes and re-adds the keyboard with the same ID and
port, one transition every two seconds. On XP the host starts the loop
about eight seconds before the guest starts Setup. On 98 SE, the Win32
E0CM relay launches Setup directly, sends a launch marker, and sends
the run marker after it reads the installer banner in the log. The
host starts the 98 SE loop on the run marker. E0CM waits on the
installer process between log polls.
The guest relays the first settle's terminal line over COM1 as the log
is written. The dialog watcher can finish Windows' hardware wizards
while the host reads COM1. The host stops the loop on the first settle
marker, the installer exit, a relay failure or the boot deadline. On
XP, if Windows still reports a pending install at first settle and Setup
stops, the rig keeps the first attempt and retries once on a cold boot
with a one-second shift in the first unplug.
A failed QMP transition is retried up to three attempts in a
row, with up to 30 seconds for the unplug to free the ID. The evaluator
requires at least 12 complete delete/add cycles between the measured run
and the first-settle marker, with no gap over five seconds in the QMP
transitions and a last transition less than three seconds before the
marker. On 98 SE it requires the first transition within three seconds
after the run marker. The keyboard stays connected throughout leg c.

| Leg | Switch | Pass evidence |
|---|---|---|
| a | Default | Exit 4 and the refusal without the override. The earlier and final settle reasons identify the keyboard. The captured console output and install log name the same device instance. |
| b | `/allowunsteady` | The same unsteady and device evidence, then the logged override and either success (exit 0 or 3) or the explicit plan-out-of-date stop (exit 4). The evaluator reports which. |
| c | Default | First settle logs `[settled after ...]`, no flap or override, and success (exit 0 or 3). |
| d | Default | A reconnect loop at about 0.3 s (one QMP transition every 0.15 s, `--interval`) runs from the run marker to the first-settle marker: at least 10 complete cycles during the run, no gap over a second, then `[settled after ...]`, no unsteady decision and success (exit 0 or 3). It reads design record 0225: the core's guard holds the port, so the tree stands still. The release flavour writes no driver log, so the guard's own notes are read with `rdcu-nt`'s `--flap-read`. |

This rig does not drive the interactive No or Yes question, a pending or
failed check, cancellation, or a deliberately stale plan. A plan change
observed in leg b is reported as such.

## Run one leg

Stage a release-flavour installer proof package from
`tests/guests/installer/make_pkg.py` containing the 11.40 installer,
and `E0CM.EXE` from `tests/guests/build-e0cm.cmd`. Use `winxp-base.qcow2`
for XP and `win98-clean.qcow2` with `win98se-4.10.2222.iso` for 98 SE.
The launcher accepts the queue's assigned QMP port and uses the next port
for VNC. Use one work folder per job.

```text
python -B run_settle.py --guest xp --leg a --base IMAGE --package PKG --work WORK --e0cm E0CM.EXE --qemu QEMU --port PORT
python -B run_settle.py --guest 98se --leg b --base IMAGE --cdrom ISO --package PKG --work WORK --e0cm E0CM.EXE --qemu QEMU --port PORT
python -B settle_eval.py WORK/98se
python -B selftest.py
```

`settle-leg.ps1` runs one of these legs with the stage paths from parameters,
environment or the adjacent `paths.psd1`. The queue supplies `GUESTQ_PORTBASE`
and `GUESTQ_ID`. Relative to this launcher, stage `pkg`, `E0CM.EXE` and
the `tests` tree. An existing stage with the rig under `guests` also works.
`-Print -Port PORT` shows the invocation without starting QEMU.
Set `SETTLE_TEST_E0CM` to the built `E0CM.EXE` when running the self-tests
on Windows to exercise the native relay with a simulated installer.

The guest sends the console text, the specified installer log, and the
process exit over COM1. `WORK/GUEST` contains the raw serial logs, dialog
screens, the extracted `logs/install-screen.txt` and `logs/install-log.txt`,
`result.json` with the QMP transition times, cycle and failure counts,
and the guest exit. A retried pending run keeps its result and extracted
captures under `first-measured/`, alongside the original serial and screen
files in the work folder. The root `result.json` and `check.json` record
either retry with the first attempt's folder and exit code or shutdown
error. `check.json` holds the verdict and evidence printed to the queue log.
A measured watcher exception is saved in `result.json`.
For 98 SE, `launched` and `run_at` show whether the native relay started
the installer and saw its log banner, respectively.

## XP floppy journal (11.41-R)

Use the earlier release-flavour xHCI installer proof package identified
as the settle lane's r1/pkg. Its PACKAGE.TXT has SHA-256
`5fc09e005512709f61f0cce56676849baff51eb5e6101d2e03a59210dbf8e2e9`
and lists the prime RDCUINST.EXE SHA-256 as
`0a32e8c0c613b75926fa33df719bba3dbef255768cde8c740b04958aa4906bc5`.
Use the installer with the 11.41 fix for the measured package and keep
the controller and CLASS payload the same in both packages. Put
`guest/WFJREAD.CMD` at the root of a FAT12 floppy image.

```text
python -B run_settle.py --guest xp --leg a --base IMAGE --package PKG --prime-package PRIME_PKG --floppy FLOPPY.IMG --work WORK --e0cm E0CM.EXE --qemu QEMU --port PORT
```

For the launcher, stage the earlier package as `prime-pkg` and the floppy
as `WFJREAD.IMG` beside `settle-leg.ps1`. Pass `xp a -Journal`,
`xp b -Journal` or `xp c -Journal`. The launcher rejects missing journal
inputs and accepts `-Journal` only for XP.

Run each of legs a, b and c with a separate work folder. Both boots
select `rdcuflpn` with `/drv:rdcuflpn`. The rig mounts the floppy read-only
and captures `logs/prime-journal.txt` and `logs/install-journal.txt`.
The prime capture must show a copy-only Selection for rdcuflpn.inf with
InstallDir and Intent absent. Leg a must preserve that journal. Legs b
and c must log recovery and show a fresh Selection for the same INF with
InstallDir set to C:\RDCUSB and Intent absent. The job requires both the
settle verdict in `check.json` and the journal verdict in
`journal-check.json`. Both b and c must complete the measured install.
The settle evaluator alone accepts a plan-out-of-date stop on leg b.
The journal verdict fails that stop.

Before recovery in legs b and c, the measured log is expected to show
`rdcuflpn: journal plan: invalid record Selection; registry status 0`
and `rdcuflpn: journal reuse: invalid record Selection; registry status 0`.
These reads precede restoration of InstallDir. The later recovery line
and the fresh Selection establish that the install recovered the journal.
