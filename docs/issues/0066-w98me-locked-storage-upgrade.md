# 0066 - A locked Bulk-Only storage driver stops a Windows 98 SE or ME upgrade

**State:** Fixed in 0.1.2.0. The failure was observed in a single Windows
98 SE emulator run. The same journal reader shipped in 0.1.1.0.

## Seen

On Windows 98 SE in a QEMU guest with a USB Bulk-Only disk, a fixture
held rdcumsc.sys open without write sharing during an upgrade. Setup
logged "rdcumsc: journal undo: RegQueryValueExA OldHash; registry status
234" and exited with code 2. WININIT.INI had no storage rename and
rdcumsc.IN$ was absent. The existing driver and device binding remained.

## Cause and fix

Undo supplied 64 bytes to read a 64-digit SHA-256 string stored with
its terminating NUL. The registry returned ERROR_MORE_DATA. Setup now
supplies all 65 bytes, which lets undo complete and the storage fallback
queue the replacement for the next Windows start. See
[design record 0130](../design/0130-installer-registry-strings.md).

xHCI98: same registry buffer gap in 3.6.0.0. Its set journal uses
reg_text3, which passes cap - 1 to RegQueryValueExA
(xhciinst/inst_eng.c:35246 and :1714). It queues a resident Windows 98
SE driver image through WININIT.INI [rename] with a separate .IN$ copy
(xhciinst/inst_eng.c:15120, :15150 and :15326).
