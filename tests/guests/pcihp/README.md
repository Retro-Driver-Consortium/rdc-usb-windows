# PCI hotplug on Windows 7 SP1 x86

This rig exercises the Windows Plug and Play path for rdcuxhci.sys on an
emulated PCI Express hotplug slot. It carries forward the add, start,
keyboard, eject and re-add sequence from rdc-usb-core's retired
`pcihp-xhci` harness (design record 0059, step 3). Windows and QEMU's
q35 hotplug machinery handle the slot. The old harness hosted the core's
PCI hotplug contract directly.

Use the matrix's Windows 7 SP1 x86 IDE image with administrator autologon
and US Dvorak (or pass `--layout qwerty`). The q35 guest uses a PIIX IDE
controller for that image. QEMU supplies an ACPI hotplug root port with a
reserved memory window so an xHCI BAR can be allocated when the slot
starts empty. The base is read through a fresh qcow2 overlay.

1. Cold plug the controller and install the supplied x86 INF on the
   overlay with elevated pnputil, then shut down. The screen watcher
   handles the Windows 7 publisher prompt if it appears.
2. Boot Windows with the same root port empty. Compare the installed
   driver bytes with the package after Windows applies any pending
   rename. The guest probe must see no matching controller, RDC root
   hub or loaded rdcuxhci.sys image.
3. Use QMP `device_add` for xHCI. Check the PCI function in QEMU, then the
   running driver image and the started, problem-free RDC controller and
   root hub devnodes in Windows. Add a keyboard on that controller and
   send a fresh token through QEMU's USB-bound display input. The guest
   must return it on COM1.
4. Use QMP `device_del` on the PCI controller with the keyboard attached.
   Wait for completed QEMU ejection, then require Windows to report both
   devnodes gone and the kernel module absent. Repeat steps 3 and 4 in
   the same slot, then shut down Windows.

QEMU's slot ejection is a guest-coordinated removal. It observes the
departure of the live controller and its child, and does not assert a
specific PnP IRP sequence. The guest probe counts present PCI and root
hub devnodes using SetupAPI and checks the loaded kernel module list
using PSAPI.

## Run

Build the x86 guest probe with WDK 7.1. Pass the top of the package
containing `nt-x86/rdcuxhci.inf`, `rdcuxhci.sys` and `rdcuhlpr.sys`.

    tests\guests\pcihp\build-pciprobe.cmd <WDK71> <probe output>
    python -B tests/guests/pcihp/run_pcihp.py --base <image> --package <package> --probe <probe output>/PCIPROBE.EXE --work <new run folder> --qemu <qemu-system-x86_64.exe>

The rig uses one QMP port, from `--port` or `GUESTQ_PORTBASE` (default
48970). QEMU runs headless, with `qemu-img` beside it. Each run keeps the
command lines, COM1 logs, host log, screenshots and `result.json`.
The rig checks for a settled screen after `--boot-wait` seconds (default
240), with a per-boot limit of `--boot-max` seconds (default 900). It
retries each install or read command until COM1 acknowledges it or the
200-second command wait expires. Exit 0 requires both cycles and guest
shutdown. The default wait limits total about 74 minutes. Allow about
five more minutes for keyboard input, startup, QMP and polling overhead.
Use a 90-minute queue budget to leave margin.
`--preflight` checks the inputs, base format, QMP port and QEMU's relevant
device options without starting a guest.

    python -B -I tests/guests/pcihp/selftest.py
