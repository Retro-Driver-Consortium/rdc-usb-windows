# 0281 - Upgrade names and serial ownership

**State.** Agreed.

An RDC-bound xHCI controller with a known product and no RDC name record
can still have its xHCI98 name after an upgrade through 0.1.9.0.
Ordinary Setup uses the xHCI98 Names value if readable. If the value or
key is absent, it requires the exact xHCI98 name for that controller's
table entry. An unreadable or different value leaves the name alone.
The direct xHCI98 upgrade keeps its existing pattern fallback. Its
controller names are reconciled by the journal after the post-restart
check has ruled out rollback and before xHCI98's Names records are
removed (record 0002, section 6.15). Either migration saves the former
FriendlyName and the replacement in Setup's per-instance name record
before editing the devnode. If the driver is later restored or removed
while the replacement still belongs to Setup, the former name is put
back. The same rule applies when the replacement was to clear the
name. A name the user supplies is kept, including the exact former
xHCI98 name. The record retains that migration has run for this
instance, including after a user edit or a restore. USB4 NHIs continue
to follow their existing naming rules. If the upgrade's rename fails and
xHCI98's record was not of the exact form, the xHCI98 name is kept.

With serial unselected, Have Disk omits blocked serial files without
reporting steps remaining. The native 9x uninstall sweep identifies a
published serial INF by the path-adjusted bytes of its staged copy.
The flat-copy journal records the hash of the staged bytes, including
the SourceDisksNames rewrite, when the source INF matches a pinned
release. The staged file must still match the published copy and any
hash recorded in the flat-copy journal. The 0.1.9.0 Have Disk journal
(RDCUHD.LST) can prove ownership of the installed image when the paths
and hashes match and the staged INF matches a current or previous pinned
release. Published copies with shipped bytes are kept because the
stand-alone kit can ship the same bytes. Hosted Windows 95 scans for
serial devices only when its receipt includes the hosted serial INF or
the port VxD. A scan failure defers removal and keeps the receipt for
retry. By-name removal keeps rdcuser.sys and rdcuserw.inf while the
serial port VxD is present.

Host fixtures cover the reported ASMedia and Intel names, another name,
an unreadable xHCI98 value, an NHI, restoration, and two further runs
after the user restores the exact xHCI98 name. They also cover a
foreign VxD with serial unticked, published serial INFs with matching,
shipped or differently projected bytes, a changed staged copy, a 0.1.9.0
Have Disk journal as the sole receipt, and by-name removal with and
without the serial port VxD.
