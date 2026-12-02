# 0130. Installer registry strings and interrupted retirement

Status: implementation under the maintainers' follow-up decision.

Setup gives registry string queries the entire buffer. A value that
fits with its terminator is accepted. An omitted terminator can be
supplied if room remains. A full unterminated value is unreadable.
The function-driver journal still rejects embedded NUL bytes and keeps
its existing record format, value types and registry error reporting.
This lets undo read a 64-character OldHash and restore the old selection
when the live Bulk-Only storage driver is locked on Windows 98 SE or
ME. Setup can then queue the image in WININIT.INI.

An incomplete NT scan defers retirement of INF-only receipts and keeps
the old CLASS folder during a move. For an interrupted Realtek
retirement, the deferral is a recoverable retry. Setup retains its
journal and reports steps left. A complete scan can retire it, and
an actual retirement error still blocks recovery.

Host fixtures round-trip a journaled hash, exercise the registry byte
boundary and pass a locked storage upgrade through undo into WININIT.
They also check incomplete Realtek recovery during a folder move and
retry with a complete scan. The 98-up installer build checks integration.

xHCI98: same registry buffer gap in 3.6.0.0. Its set journal uses
reg_text3, which passes cap - 1 to RegQueryValueExA
(xhciinst/inst_eng.c:35246 and :1714). It queues a resident Windows 98
SE driver image through WININIT.INI [rename] with a separate .IN$ copy
(xhciinst/inst_eng.c:15120, :15150 and :15326).
