# 0136. Connection manager kept-child work items

**Status: Agreed** under the maintainers' blanket decision.

This record amends the kept-child warning exceptions in
[0121](0121-cm-net-warnings.md). The WDK 7.1 amd64 free build does not
define `DEPRECATE_DDK_FUNCTIONS`. Its checked build does, and without the
exceptions it emits C4995 at `ExInitializeWorkItem` and C4996 at
`ExQueueWorkItem`. See WDK 7.1 `bin/setenv.bat`, `bin/makefile.new`,
`inc/api/ntdef.h`, `inc/ddk/ntddk.h` and `inc/ddk/wdm.h`.

Use `IoAllocateWorkItem`, `IoQueueWorkItem` and `IoFreeWorkItem` in the
amd64 kept-child path. These are XP x64 exports as recorded in
`scripts/imports/rdcuxhci.sys-amd64.allow`. The WDK headers declare
`IoInitializeWorkItem` and `IoSizeofWorkItem` from Vista, and Windows 98 SE
has no `IoAllocateWorkItem`, `IoQueueWorkItem` or `IoFreeWorkItem` export
(`docs/gap-analysis/wdm9x.csv`). Keep the x86 embedded item and its calls.

Prepare the amd64 work item during creation, before attaching or publishing
the child. If allocation fails, delete the unattached device and return
`STATUS_INSUFFICIENT_RESOURCES` through the existing child-creation failure
path. If stack attachment fails, free the unqueued item before deleting the
device. Attachment and destruction allocate nothing. The Windows 8.1 gate,
admission and reference rules and the image pin from record 0121 still
apply. The last release destroys inline at PASSIVE_LEVEL or queues once.
The inline route frees the never-queued item; the queued route frees it
inside its callback, after the system has dequeued it, before
`IoDeleteDevice`. The system retains a device reference through the
callback. The callback makes no accesses to the child after
deletion. See Microsoft's [System Worker
Threads](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/system-worker-threads).

After the pragma-free probe, update the driver and the amd64 import list.
Build with `scripts/build-wdm.ps1 -Target Cm` for x86 and amd64, release
and qemu. Read the build logs, run the import check and the related host
suites, and compare the x86 filter instructions and relocations. Record
the evidence in [the CM build record](../testing/cm-arrival-build.md).

Not shown. The changed code is in the amd64 kept-child path. On NT,
`DriverEntry` checks `IoIsWdmVersionAvailable(6, 0)` before reading
`SharedUserData`. `CmPortsKeptOs` enables the route only when
`NtMajorVersion == 6` and `NtMinorVersion == 3`. Windows 8.1 and Windows
Server 2012 R2 share NT 6.3. The inline and queued destruction and the
`IoAllocateWorkItem` failure path are checked in source only. No guest leg
covers the amd64 NT 6.3 path. A reading would need a connection manager
rig leg on NT 6.3 x64 with Driver Verifier on `rdcucm.sys`, plugging and
pulling the enclosure several times in one boot (the image stays loaded
because `DriverEntry` clears `DriverUnload`), with `cm.kept.final` logged
once per child and no bugcheck. A log note when the item is queued would
distinguish the two destruction paths. Real resource exhaustion can
reach the allocation failure path. Fault injection through Driver
Verifier's low-resources simulation provides a controlled test. The `cm.kept.zero` branch skips destruction
and so frees neither the device nor, now, its work item; the work item
is the one allocation this change adds to what that branch already leaves.
