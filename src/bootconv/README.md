# Installed-system USB boot converter

Design record 0002, section 9.8, defines the source, conversion and restore
contracts. `rdcuboot.c` handles the front ends, plan display and consent.
`rdcubio.c` reads the running system and the extracted BOOT package, and
backs and applies the operations in `rdcubcp.c`.

Build the launcher, x86 and amd64 workers and the Windows 98 SE/ME setup
with `scripts/build-bootconv.ps1`. Use the matching front end with `/list`
to inspect the route. Restore uses the journal and numbered backups in
`%windir%\RDCUBAK` without requiring the extracted BOOT package. When a
new conversion archives a closed record, it prints the previous recovery
directory's new location under `%windir%\RDCBnnnn`. Conversion warns if
the alternate start path cannot be verified. Restore requires a proved
alternate boot path before it withdraws boot drivers.

The 98 SE and ME front end can inspect the disk ancestry and static-load
state. It cannot produce a conversion plan on these systems until it can
verify controller and companion ownership, the Windows Own build, the
storage bridge and the controller handoff.

The converter worker owns the shared Setup run event for the whole
observation and transaction. Installer integration (task 11.38) needs
a handoff at the launch boundary: finish Setup's guarded work, release
the event, then start the worker and wait for its result without doing
ordinary installation work. The child acquires the same event and
observes afresh. A third process that acquires it first causes the child
to refuse. The launcher does not hold the event around the worker.
