# 0234. Restart after changes to the x86 boot helper

Requested regression correction.

On Vista x86, removing the controller devnode and rescanning in the
same boot reuses [Xhci.Dev6.NTx86]. Its Reboot directive leaves the
controller at problem code 1 without a root hub even when rdcuhlpr is
already loaded. The directive was inherited from xHCI98 design record
18, section 5, decision 4, to account for the first installation of the
boot-start helper. Remove the directive. Keep the service boot-start
and keep the x86 controller and connection manager's service and copy
entries.

RDC Setup reads the helper's service configuration, running state,
image and queued replacement. A missing or misconfigured helper is
repaired through the applicable controller or connection manager INF.
After a helper-dependent device install, Setup gives an explicit restart
step if the helper is confirmed stopped, including when its image and
configuration were already present. If an install fails after provisioning
the helper, Setup also records the pending load. A replacement of the
existing image, in place or queued, also requests a restart. An unchanged
compatible helper already running adds no restart. Setup distinguishes
running, stopped and unread status. A known-present image can support a
pending load even if its hash is unreadable. Setup infers replacement
from two valid, different hashes or records it directly when stale-image
repair moves or queues the verified copy. Separate volatile values in the SYSTEM hive carry a pending
load and an image replacement through another run in the same boot,
including one with no changes. Setup also reads queued replacements
directly. A new or recovered pending load requires a confirmed stopped
helper, valid boot configuration and either a present image or a queued
replacement verified against the package. A helper load alone defers
device readback only for a present, unstarted device with no problem
code, Code 1, or (for an xHCI controller) Code 28. Ordinary and takeover
readback require the expected service and a driver entry at the package
version. Upgrade readback requires the expected service and staged
InfPath before recording a move as pending for the helper.
Setup reports separately when the service is marked for deletion and
continues to honor Windows' restart flags and the upgrade's restart.

For an ordinary 32-bit NT install that successfully applies an INF
section installing the helper, the final restart decision uses the
run's restart flags. The general finish policy remains in effect for
other installs and uninstalls. The existing result checks still require
a started controller and its root hub outside the applicable restart
exceptions.

After the first Have Disk install of the RDC USB 3 driver on 32-bit Vista
or later, restart Windows to load the boot helper, even if Device Manager
does not ask. The INF gives no restart prompt for this route. A
DI_NEEDREBOOT hook is outside this change.

Host checks exercise first provision, repair, distinct device installs,
unread status and hashes, queued and in-place replacements, a same-boot
rerun and a post-boot run with the helper loaded. Caller checks exercise
binding mismatches, a valid helper delay, a Windows-reported restart, the
journal result for upgrade Code 52 and a Vista reinstall with the helper
running. The host checks also cover the x86 model mappings and boot
helper copy and service entries in both INFs, and the absence of a
Reboot directive in the controller sections. The Vista x86 guest check
removes the controller devnode and rescans with the helper loaded, then
checks for the controller, root hub and attached USB devices in the
same boot.

## Follow-ups

- Consider checking the staged INF for already-started upgrade devices.
  That readback currently checks the service and device status.
