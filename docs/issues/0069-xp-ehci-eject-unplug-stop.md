# 0069 - Windows XP EHCI stops after eject and unplug

**State:** Release blocker for 0.1.2.0. Observed twice in Windows XP
emulator runs with a USB stick on EHCI. Candidate guest readings are owed.

RDCUTR32 /eject returned after PnP removed the stick's stack. Unplugging
the stick then produced STOP 0xA (0xC, 2, 0,
nt!IopInsertRemoveDevice+0x33). The second REMOVE reached a PDO that the
worker had already deleted. The dump evidence and deletion rule are in
[design record 0147](../design/0147-ehci-pdo-deleted-once.md).
