# 0108 - QEMU package installation in the guest rigs

Status: Agreed under the maintainers' blanket decision, independent
agreement obtained before implementation.

The maintainer requires RDCUINST to keep accepting RELEASE images only.
The exit matrix and its x98reg subclass currently call RDCUINST /yes for
QEMU images too, preventing every injection and x98reg leg from starting.
This is a rig installation problem, independent of controller logic.
No driver, installer, default or release content changes.

For --flavour qemu, the shared matrix preparation writes a QEMU marker
onto the medium. On NT it requires --rdcudev and stages the matching
x86 or amd64 program. The guest uses RDCUDEV update with the package's
nt-x86 or nt-x64 rdcuxhci.inf and QEMU's PCI hardware ID, including on
8.1 and 10 where Windows' own USBXHCI must be replaced. The later rebind
uses the same helper. The exit and the install log keep the existing COM1 records; the
console-output record (install-out) is folded into the log on this route.
Release and external control readings keep their installation paths.
The settings REG files, reset files and leg arming remain unchanged.

On 98 SE and ME, RDCUDEV update is not a supported route: that program
is for NT, while those systems use the 16-bit SETUPX device installer.
DefaultInstall in rdcuxhci.inf copies files but does not bind a controller.
The matrix has no injection legs on those systems. QEMU preparation there
therefore stops with an explicit unsupported-route error rather than
claiming a successful install from file staging. A future Have Disk
wizard route needs its own guest evidence. This limitation is reported.

Host validation covers medium preparation for release, NT x86 and amd64,
missing tools and unsupported 9x, shared x98reg preparation, unchanged
leg settings, both install and rebind dispatches, and the existing matrix
and x98reg suites. Temporary altered copies restore the RDCUINST route
and must fail the dispatch checks. No guest job is submitted.
