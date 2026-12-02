# 0131. xHCI98 upgrade source and boot evidence

Scope: roadmap-release-2 task 13.17, the guest test rig.

Keep the original bases and the two installer packages read-only.
The Windows 7 base selects Advanced Boot Options through element
0x16000040 in the boot manager's default loader object. Clear its
boolean on the private seed. Test-signing and certificate installation
still run at the first guest start.

On XP SP3, prepare the overlay on a start without the xHCI controller.
Request unattended detection with SuppressNewHWUI under the
DeviceInstall policy and SuppressUI under the PlugPlay parameters.
Once this cleared the Found New Hardware wizard, the source installer
stopped on the XP Software Installation signature warning. Leave the
configured system policy in force. A companion may click Continue
Anyway for the pinned install while that process is active. Match the
foreground dialog by class and exact title, both button captions, and
the Windows Logo text. Require the dialog's process to be the source
installer. Click each matched instance once, at most six times in
one source run. Record the consent prompt and console process exit.
Record hashes of the staged console and companion. Do not send
keystrokes or click other dialogs.

When XP prompts while xHCI98 updates a device, log the dialog title,
foreground class, owner and controls. Before clicking, require the
exact title "Hardware Installation", class #32770, the launched
installer's PID, "Continue Anyway" and "STOP Installation" buttons,
the Windows Logo rejection text, the heading "The software you are
installing for this hardware:", and one of the exact device lines
below.

- xHCI98 USB 3 Controller (Red Hat QEMU xHCI)
- xHCI98 USB 3 Root Hub
- xHCI98 USB Hub
- xHCI98 USB Attached SCSI Storage

The xHCI98 INFs cover the controller, root hub, QEMU usb-hub on
port 1 and UAS disk. A Windows XP run stopped installing the hub
after four clicks. Its source-after.png shows the named hub warning.
The Windows background PnP process logged a signing block for the
UAS device. If the source installer presents that warning during its
own update, it is eligible under the same exact match. Keep Windows
PnP prompts and other dialogs visible. Allow up to two INF and four
hardware warnings under the shared six-click limit. Log signing
dialogs even after the limit is spent.

On Windows 2000 SP4, try SuppressUI alone in the same control start.
The Windows 2000 guest reading must establish whether it is effective.
If a prompt still prevents the Windows 2000 source installer from
running, save the stopped screen and console log. Keep prompts that
block installation visible in the evidence, including child-device
and signature dialogs. No key input or driver preinstallation is used.

Run the package's console executable with the arguments INSTALL.BAT
passes to it. Record the real exit, copy its log and save the source
screen and legacy NT PnP log. Stop before RDC Setup if the source
installer refuses to proceed. A separate start after the source
installation reads the old stack as before.

On 98 SE and ME, use a startup control without an xHCI controller.
The cold-topology diagnostic presents both disks at power-on and
reached boot-disk handoff, then stayed at VGA mode 13 with an empty
COM1 log at the five-minute reading. Keep the cold diagnostic's
firmware output, screenshot and two stopped-CPU readings.

Use the existing matrix's emulator accommodation for the next trial.
On 98 SE and ME start the controller empty. Attach all devices
scheduled for that boot over QMP when the firmware log prints
"Booting from 0000:7c00". If the marker is absent, stop at the boot
deadline and save evidence. Record the attach in the boot evidence.
The device-at-power-on case remains open on these two systems. The
present legs check enumeration during startup after handoff. The
late legs keep both disks absent throughout Setup and attach them
after the last finish. Keep the 98 SE installation CD.

The 98 SE handoff-only trial reached the Add New Hardware Wizard
for the controller before the startup probe. The ME handoff-only
trial stopped before the probe at the same ring-0 address in two
samples, with SMM clear. On the ME source boot, require the current
recipe's begin marker as well as the firmware handoff before adding
devices via QMP. This separates controller-only startup from device
startup. Record the attach before the source command. If begin never
arrives, keep the controller-only evidence at the deadline. Other
boots keep the firmware-handoff attachment rule.

After the 9x probe finishes a recipe, use the existing guest rigs'
shell32 SHExitWindowsEx 5 shutdown path. Wait for QEMU to exit cleanly.
The control starts reached the desktop and the probe's done marker.
ExitWindowsEx reported no error and QEMU stayed running. The next
controller-free starts completed through the shell32 shutdown path.

Superseded for the 9x helper boot. The shared w32hb helper and the
upgrade rig's x98hb relay call ExitWindowsEx themselves. Wait for QEMU
to exit and retain the helper's shutdown receipt.

Use the shared shakedown helper for E0 and the 98 FE Thunderbolt medium.
Check and record the binary hash at staging. Build the upgrade relay
from its own source. Apply the FIX3 receipt clock and stall ledger to
each upgrade boot. Keep recovered episodes and fail those boots even
when their recipes complete. Require at least two heartbeat samples
at recipe completion. Read the hardware wizard and copy prompt text
inside the confirmed window and limit repeated answers to one page.
Exercise both helper transports, a recovered stall, short heartbeat
evidence, the staging hash checks and stored wizard screenshots on the
host.

On Windows 10, read the native stack with the same two drives before
either installer runs. Capture the live tree, marker reads and UAS
trace. The baseline's native stack already showed problem code 10
without a disk child or SCSI commands. The control tests the same
failure on an untouched installation. Keep the native UAS binding and
traffic requirements. Normalize the finish log prefix before checking
the upgrade's removal claims.

An explicit post-restart rollback with old services or INF entries
in the final inventory fails the leftovers check. The Windows 7
reading reports "upgrade: put back: the check after the restart
failed" and has no successful removal summary. Exercise that
report with and without a final inventory and with remaining
xHCI98 services and INF files. When the removal summary is absent,
the rollback requires corroborating final inventory for this check.

Run host tests for the changed recipe, boot arguments, BCD edit and
finish log. Use the queue for guest readings by OS.

## Windows 98 SE finish inventory

The single x98upg-d2-98se-present-6 emulator reading with RDC Setup
0.1.1.0 reports the installer programs copied to C:\XHCI98
(SOURCE.TXT:84-86). F1SETUP.LOG:971-987 shows the finish plan accepted
that folder and listed the Tree and package files. Lines 999-1000
show the retained folder and InstallDir. The shipped RDCUFIN.EXE's
optimized known-name loop stopped after the Tree probe. Record 0146
F5 gives the code diagnosis and host fixture. For the next reading,
capture the directory contents and InstallDir before and after
finish, and retain the finish plan and subsequent RDC uninstall log.
