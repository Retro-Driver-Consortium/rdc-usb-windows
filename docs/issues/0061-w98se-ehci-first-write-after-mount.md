# 0061 - Windows 98 SE, USB 2.0 (EHCI): first write to a USB stick right after it mounts can fail

**State:** Open. The cause is under investigation and a fix is planned for the next release. The issue also affects 0.1.0.0.

## Seen

On Windows 98 SE with EHCI, the first copy to a USB stick right after it mounts can appear to succeed before Windows reports "Disk Write Error" and warns that data or files may be lost. The written file can be corrupt. This occurred in about one in seven emulator runs.

In the Windows 98 SE EHCI full stress leg with hubs, a screen capture showed "Unable to write to disk in drive F:" and "Data or files may be lost" during a 3 MB copy to the newly mounted stick behind a hub. The guest clock kept running, but the compare did not finish. A read-back from the stick image showed that the written file differed from the source. On xHCI, one first write returned "Permission denied" to the program, with no data loss.

## Cause

The suspected cause is a race between mount and first write in the Windows 98 SE and Me storage drivers, `rdcumsc` and `rdcumsio`.

## Workaround

Wait a few seconds after plugging in a USB stick before writing to it. Check important copies against the original.
