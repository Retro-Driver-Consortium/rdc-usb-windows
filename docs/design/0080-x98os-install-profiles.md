# 0080 - x98os installation profiles

Status: The original installation profiles were agreed under the
maintainers' blanket decision through independent review before
implementation. The cold continuation has its own agreement status below.

The x98os setup start on 98 SE and ME installs the xHCI controller through
its initial Add New Hardware wizard, using rig98's DRIVER_STEPS and the
package folder on the medium. The matrix gains a setup-wizard hook whose
default keeps its existing Enter behaviour. Only x98os xHCI controller and
model jobs override it; copy prompts retain the existing watcher with
D:\PKG\98-ME added before the not-yet-staged install folder. An accepted
wizard restart ends the setup VM. The host starts QEMU cold on the same
overlay and continues watching for dialogs. It waits for a stable desktop
before typing the poller setup command. Setup completes after a fresh
COM1 acknowledgement and a clean exit. The next start is cold. The
controller is installed before the poller and RDCUINST run, as in rig98.
The medium is the primary slave (D:) on these profiles. No devices are
attached until the later reading starts. Screens remain evidence, not a
claim that a key sequence completed installation.

The judge accepts RDCUINST exit 0 or 3, or exit 4 only on these 9x xHCI
jobs with the selected controller's rdcuxhci binding proven by the existing
per-leg registry and devnode checks. Missing or wrong binding cannot pass.
No production driver or installer behaviour changes.

XP x12pirq jobs use the q35 base's documented legacy piix3 IDE controller,
host-supplied 1024/255/63 boot geometry, disabled 64-bit PCI hole and disabled
ACPI bridge hotplug. The medium uses that controller's secondary channel;
an optional CD uses its primary slave. Other q35 systems retain their
existing SATA mapping. The captured XP setup screen is STOP 0xA5 (2), so
no claim about successful autologon or IRQ allocation follows from it.
The base declares autologon, US-Dvorak and an ACPI Multiprocessor HAL;
IRQ greater than 15 still requires the guest reading's evidence.

Validation: isolated rig selftests cover both wizard sequences, hook
selection for all 9x xHCI jobs, argument generation for XP and other q35
systems, and exit 4 with positive, missing and wrong binding evidence.
Temporary altered rig copies remove each correction and must fail the
corresponding selftest. These are rig tests, not controller driver tests
or guest readings. No guest jobs are submitted.

## Cold continuation after a 9x wizard restart

Status: Agreed under the maintainers' blanket decision through
independent review of the implemented change.

In unrecorded QEMU setup runs, Windows 98 SE still displayed its startup
logo at the deadline with either package after the watcher answered the
wizard's restart question with Enter. The ME capture also showed its
startup logo. COM1 was empty because the desktop check had yet to let
E0SETUP run. An earlier unrecorded 98 SE run with the default wizard
answers logged no wizard restart, reached the desktop and acknowledged
E0SETUP on COM1.

The 98 SE base notes in `tests/guests/bases/README.md` document a hang
at this logo after an in-process QEMU reset. The rig98 install starts
already continue from such wizard restarts by starting QEMU cold.

Use the same cold continuation for the shared 9x matrix setup. QEMU
exits at the guest's reset. After the watcher attempts the affirmative
answer to a stable restart dialog, a clean exit before setup completes
starts a new QEMU process on the same disk overlay and media. Use a new
watcher and separate boot logs. Allow two continuations within the
existing desktop deadline. Unexpected and nonzero exits are setup
failures. Keep the stable desktop check, the COM1 acknowledgement from
the current boot after starting E0SETUP, and the final transition to
the measured cold boot.

Host tests exercise the restart handoff, a QMP close during the restart
answer, unexpected and nonzero exits, repeated restarts, the deadline
at a restart, which restart answers authorize continuation, and poller
setup after a cold boot. A subsequent emulator reading is needed to
observe the cold continuation on these images.
