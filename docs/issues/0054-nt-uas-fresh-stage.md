# 0054 - NT Setup stops before staging UAS on a fresh install

**State:** Fixed in the installer with host coverage. Guest verification
is tracked by task 11.30-R.

On fresh Windows XP and Windows 7 QEMU guests with xHCI and the UAS
fixture selected, Setup staged the xHCI INF, logged an attempt for
rdcuas.inf, then exited 2. The installer logs in wi1130-xp-uas (lines
137-139) and wi1130-7-uas (lines 146-148) show error 0x00000000 and no
trace from the actual UAS SetupAPI call. The recorded package was built
from 7c3a2474e4153518973ef530c2a8ac1716f85a6c. RDCUINST.EXE SHA-256 was
46216293a184f7d79729d49633847c12f76051b85c5d1b77efe993408a5410eb.
Both XP Basic legs also
stopped at UAS. In the XP /nouas leg, Setup proceeded to the Basic copy.

The guest logs omit the registry return code. The installer source and
a host reproduction show that a missing hash-scoped Staged subkey was
treated as unreadable, before Setup could write the pending record that
creates it. The shared NT OEM stage now handles key and value absence
according to [design record 0104](../design/0104-nt-oem-first-stage.md).
