# 0068 - xHCI98 upgrade rolls back with a UAS disk

**State:** Installer fix prepared. Guest reruns pending.

A Windows 7 SP1 x64 emulator run of Setup 0.1.1.0 upgrading xHCI98
3.6.0.0 left the UAS parent on xhciuas. SETUP.LOG lines 104-105 called
it "Skip (other driver)". Lines 157-159 staged rdcuas.inf. After the
controller move, line 179 showed the old XHCIUAS disk child enumerate
again, and line 189 showed the parent still started on xhciuas.
F1SETUP.LOG lines 252 and 277 show the running service check fail and
the journal roll back. Both the original binding and the old disk
child are visible in A1REG.TXT. The run was x98upg-d1-7x64-present-1.

Setup now journals and moves the xhciuas parents explicitly. Keep
reading the disk binding after restart and the restored binding on
failure. See [design record 0146](../design/0146-xhci98-uas-upgrade.md).


A later pair of Windows 98 SE emulator legs (tf4 c-uas-disk and
c-uas-device) found a separate failure. Their installer binaries match
the build from e502c265a, whose embedded installer version is 0.1.1.0.
Both logs show SetupX moving USB\VID_174C&PID_5106\X98UAS01 from xhciuas
to rdcuas. The controller then needed a restart and its USB subtree
disappeared from the live scan. The post-run registry still names
rdcuas.sys for the parent.

The first failed step was preparing the late-arrival UAS OEM INF.
SetupX had copied the private rdcuas.inf with an absolute media path
into INF\OTHER. The late-arrival step refused those bytes and never
asked the helper to rebuild the index. Setup now recognizes the exact
media-qualified copy and replaces it through the existing journal.

Undo rebound the controller at BUS_00&DEV_03&FUNC_00 to xhci98 with
YEOKHE~1.INF. The offline hive still contained the saved settings and
the restored USB\0002 values, with DriverDate and DriverDesc enumerated
in the opposite order. The settings comparison failed before the
binding's registry flush and stopped undo before it reached the UAS
parent.

In inst_upg_copy_sort, unsigned count, i and k drove an insertion sort
over four parallel arrays of 4-byte elements on x86. The outer pass
started at i = 1. The inner loop started at k = i and shifted entries
from k - 1 to k while k > 0 and name_cmp(nm[k - 1], nl[k - 1], an, anl)
was positive, decrementing k after each shift. The first condition
guards the subtraction and the predecessor reads.

MSVC 6 /O2 used the scaled predecessor offset 4 * (k - 1) for the
entry test. It translated k > 0 into an unsigned comparison of that
offset with -4 (cmp ebx, -4 followed by jbe to skip the loop).
The right operand is 0xFFFFFFFC as unsigned. Every valid predecessor
offset is below it, including 0 on the first pass, so the loop was
skipped and the list stayed in enumeration order. The workaround
changes count, i and k from unsigned to int. The host suite builds
with MSVC 6 /O2 and checks both the serialized order and key readback.

Both Windows 98 SE emulator reruns (c-uas-disk and c-uas-device)
remain pending.
