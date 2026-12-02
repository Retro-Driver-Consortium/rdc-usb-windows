# 0190 - x98sim Windows 98 SE test image

Status: Directed rig correction.

The six Windows 98 SE x98sim legs use the matrix installer on a pinned
matching release package. Keep the QEMU xHCI image outside the package.
The next cold boot waits for Setup's WININIT renames and verifies the
release image and its live controller binding. Queue the QEMU image
through WININIT on the guest overlay and power off. Before arming and
on each leg boot, compare the installed driver with the QEMU image and
check the live PCI controller and its RDC root hub. Save the serial
evidence and the PCI inventory with the reading.

The 98 SE judge requires the release and swap evidence on an earlier
boot, and the QEMU image and binding checks on the leg boot. Missing
fixture evidence gives RIG. The fault sequences, required E9 evidence
and NT install path retain their existing behavior.

Offline checks cover staging without changing either input, cold boot
handoffs and RIG for missing or failed image or binding checks.
