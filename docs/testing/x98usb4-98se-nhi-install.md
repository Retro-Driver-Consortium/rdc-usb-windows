# Windows 98 SE USB4 host: the NHI install and the X18 readings

Testing record 0220. This record gives the cause of Device Manager
Problem 0x1C (28, drivers not installed) on the emulated USB4 host
(NHI 1B21:2425) of the Windows 98 SE q35 base, the rig fix, and the
first X18 guest readings on Windows 98 SE. It replaces the "not read by
design" line of the X18 section in [record 0162](x98sim-g4.md).

## Cause

The product INF and the driver were not at fault. The failure was in how
the guest rig stages a device that the base already holds.

- The `98se-q35-base` image had been used on q35 with the USB4 devices
  present, so its registry already held an `Enum\PCI` entry for the NHI
  (`VEN_1B21&DEV_2425&SUBSYS_24211B21&REV_01`) without a driver. Every
  other emulated ASMedia function and the stock q35 xHCI stood at
  Problem 0x1C in the same way.
- Windows 98 SE does not open the Found New Hardware wizard again for a
  device it already holds, so the rig's phase b (the wizard start) sat on
  an idle desktop until its 25 minute limit, and phase c read the NHI at
  Problem 0x1C with `DN_STARTED` clear. The earlier probe saw exactly
  this and could not say why. Readings that show it: phase b screen at
  the time-out is an idle desktop (`b-wizard-timeout.png`), the devnode
  dump in `serial-c.log` lists the NHI at Problem 1c, Status 08000620.
- The rig's copy step also failed on this base for a second reason: the
  command `copy D:\CM\RDCUCM.INF %windir%\INF\` (destination ending in a
  backslash) answered "Invalid directory" in the 98 SE command
  interpreter, so the INF was not in `C:\WINDOWS\INF` and the install
  could not find it either. The phase a copy reported errorlevel 1 and the
  runner stopped (three readings).

The INF (`src/wdm/cm/rdcucm.inf`) has the model line for 1B21:2425 in the
undecorated `[CmModels]` section that 98 SE reads, `Cm.Dev` with
`*NTKERN` and `NTMPDriver=rdcucm.sys`, and one `CopyFiles` of
`rdcucm.sys` to `System32\Drivers`. With the devnode forgotten and the
INF in place the wizard installed it from the medium and the NHI started
(below), so no INF, import or staging change to the product was needed.

### Comparison with xHCI98 (read-only)

xHCI98 3.6.0.0's `xhcicm.inf` has the same sections and model lines as
`rdcucm.inf` (same `[Manufacturer]` with the `NTx86.6.0` decoration, same
`Cm.Dev` section, `*NTKERN`/`NTMPDriver`, `DestinationDirs` 10 with
`System32\Drivers`). xHCI98's design record 27 section 5 records the
same 98 SE behaviour with a cancelled wizard and a device left at
Problem 28 (`docs/contributing/design/27-win9x-device-install.md` lines
625-653): a device whose wizard was cancelled is not offered again in
that boot, a device whose wizard is finished is left at Problem 28 with
class Unknown, and xHCI98's helper then installs it with `DiGetINFClass`
and `DiCreateDeviceInfo`; its installer asks for wizards to be finished,
not cancelled, and removes stale bus entries with `JOB removestale`. This
rig does the same thing as `removestale` for one entry: it removes the
stale `Enum\PCI` key from the registry before the next boot.

## Fix (rig only)

In `tests/guests/cmrig`:

- `guest/CMLEG9.BAT` `:copy`: the INF is copied to
  `%windir%\INF\RDCUCM.INF` (a named destination file) after any stale
  copy is deleted. A new `:nhidel` step, run as `copy nhidel` by the X18
  legs only, writes `C:\RDCUCM\NHIDEL.REG` and imports it with
  `regedit /s`. The file deletes
  `HKLM\Enum\PCI\VEN_1B21&DEV_2425&SUBSYS_24211B21&REV_01`. It carries
  one NHI id, so the other legs that share `:copy` do not run it. The
  step's own marker lines are `CM NHIDEL BEGIN` and `CM NHIDEL END`. It
  does not check that the key is gone: the later checks do (the wizard
  runs, `x18_verify_cm` compares the installed image with the medium and
  needs the NHI started).
- `run_cm.py`: the X18 legs start phase a without the USB4 devices
  (`-Usb4 none`, so no wizard can be cancelled for the NHI in phase a)
  and ask for the enclosure spec only in phases b and c. The copy
  stage is `copy nhidel` for X18, and a screenshot `a-copy` is kept.

Host suites (`test_x18_runner.py`, `test_g3.py`, `test_cm_eval.py`) pass.
The change was reviewed read-only by Codex; its findings (the NHI key
delete must not be in the shared copy step, and a failed `regedit` shows
only through the later checks) are what produced the separate `nhidel`
step and the note above.

## Readings

Emulator readings on box 2 (queue ids `x98usb4-p13` for the first full
leg and `x98usb4-x18-*` for the legs; all X18 cases through
`tests/guests/cmrig/run_cm.py`), `98se-q35-base.qcow2` with a private
overlay per job, usb4-emu ASM4242 model, TCG. Each of these reached the
installed image check ("X18 candidate CM image matches and the NHI
devnode is started") before the plug.

| Case | Verdict | Check output |
|---|---|---|
| X18.1 alignment | FAIL | initial-numbering PASS; logged-bridge-windows, upstream-window, ep-bar, ep2-bar, ep3-bar FAIL |
| X18.4 budget | FAIL | rounded-need PASS (12 MiB), initial-numbering PASS; bridge-bar, logged-bridge-windows, upstream-window, ep-bar, ep2-bar FAIL |
| X18.4 budget-dsp | FAIL | same as budget |
| X18.5a overlap | NOT READ | no retained-topology transaction on the tunnel port |
| X18.5b hide | NOT READ | same |
| X18.6a active | NOT READ | same |
| X18.6b norestore | PASS | expected ACCESS with UndoFailed and DSP MEM clear |
| X18.7 idswap | NOT READ | expected ACCESS with UndoFailed and no DSP Command write after idswap |

X18.2 stays host-only under plan C3a (maintainers).

Codex's read-only diagnosis of the saved traces (`pci-config.trace`,
`debugcon-c.log`, `serial-c.log`) classes them as follows. The cause of
each failing placement row is a product behaviour on Windows 98 SE, not a
rig or judge error:

- Placement (alignment, budget, budget-dsp): the connection manager
  programs the bridge windows (`cm.brnum.9x.outcome` 1; the upstream
  port window `FB70FB00` is written and read back at 03:00.0), then a
  later guest sequence clears the command register and rewrites the
  window base and limit separately, ending with the upstream window
  disabled (`0x0000FFF0`). The endpoint BARs are sized and restored and
  never receive an address. The 9x no-IRQ walk log ends with the
  upstream port marked as a bridge, `Get_Child` answering
  NO_SUCH_DEVNODE, and the helper excluding the bridge. The saved hide
  run's replug export shows the enclosure bridge 1B21:2463 at Problem
  0x1D (29). The exact caller (PCI.VXD re-programming after the CM's
  re-enumerate request) is not proven: the trace has no guest
  instruction addresses.
- X18.5a overlap, X18.5b hide: the retained-chain result is outcome 2
  with the model's overlap/hide fixture state, but the judge has no
  record it reads as a verdict. Rig, judge and driver readings are
  mixed here and are left NOT READ.
- X18.6a active: the fixture seeded no active BAR (BAR0/BAR1 4/0 before
  and after the replay), a rig-side NOT READ.
- X18.7 idswap: the model swaps identity after the first DSP Command
  write it counts, not during a decode pause; a rig-side NOT READ.

Open for the maintainers: the placement FAIL is a first reading of the 98
SE path and has not been re-read with a more complete trace. A guest
program-counter trace of the first disabling write at 03:00.0 would settle
which 98 SE component disables the upstream window.

## Identities of the inputs

| Item | SHA-256 |
|---|---|
| `98se-q35-base.qcow2` | `ab1d4d65d562ae6d326f3af209861b22c3ad9184021113f5366e23f29abe5c8a` |
| `win98se-4.10.2222.iso` | `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584` |
| `qemu-system-x86_64.exe` (usb4-emu-patch `6535690`, rebuilt) | `9463e28f32ff198abc7a9dc27a87d697303784795e46439a03a86e13f18633f1` |
| `rdcucm.sys` (QEMU flavour from the G3b inputs, DriverVer 0.1.1.0) | `fbf172fcfa1e02fbd9f767be6053f8e552b83d02f2acab3456807abf9e2aa4ce` |
| `rdcucm.inf` (same inputs, before the rig's DebugView edit) | `e9f623b8ca4cdecb09babe814ce092e8d32258ad019a6d37f11dc758459932fb` |
| `rdcuhlpr.sys` (same inputs) | `b371d9799240664e01af390be45c56fb1b8333fac87f1e0323a7e579e002881b` |
| `launch-q35.ps1` (the cxG2 launcher with the staged paths) | `16413b997df68168b2b0acd438bd3cb839a05ab8c0d44aadd3a93a0d81c5ebc2` |
| `cm_eval.py` | `2ad37dafac3ee6168a7370d9e2011d4a130bf6526b0fb75666c0560919191535` |

The seven `x98usb4-x18-*` readings and `x98usb4-p13` ran from rig files with the same
`:copy` and NHI-forget logic as the committed files, in an earlier form: the forget
step ran as its own Run line and the copy step carried debug `dir` and `set` lines.
`x98usb4-final2-alignment` reran X18.1 alignment with the committed files and
read the same result (NHI installed and started, initial-numbering PASS,
logged-bridge-windows, upstream-window, ep-bar, ep2-bar and ep3-bar FAIL). Committed
`run_cm.py` `c684036086009d15034f457267013499c2747cea266028e5823b93a4debaa1c1`,
committed `CMLEG9.BAT` `6f420f8afdca95a0c0546bbbba4c0ebe2c1c81446898eb37231e46894f3c6d2c`.

Limits: the driver read is the 0.1.1.0-stamped QEMU-flavour build from
the G3b inputs, not a build of the 0.1.2.0 head; one reading per case.
