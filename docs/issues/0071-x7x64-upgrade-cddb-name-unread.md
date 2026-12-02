# 0071 - Windows 7 x64 xHCI98 upgrade leaves CDDB unread

**State:** Installer fix prepared. Guest replay pending.

Taken under the overnight rule.

In the RC5 Windows 7 x64 emulator legs x98-7x64-present and
x98-7x64-late, upgrading xHCI98 3.6.0.0 left the finish journal in
state "checked" with all three attempts spent. Both F1SETUP.LOG files
report the CriticalDeviceDatabase unread. F5SETUP.LOG reports zero
device entries, zero settings and one other item left. REMOVE.LOG
reports that the journal's attempts are spent and uninstall exits 4.

The CDDB root-read, enumeration and scan-limit paths shared the same
log line. The earlier filter sweep could open the same key and enumerate
with a 256-byte buffer. In the finish walk, a name of 64 or more bytes
could make RegEnumKeyExA return ERROR_MORE_DATA and abandon the scan.
That is the likely cause. The saved logs contain neither the Win32
error nor the failing index, so a key-open failure or the scan limit
cannot be ruled out. The planner's unread count blocks completion
through PlanUnread. The deliberately preserved Software\xhci98 record
root contributes only to Kept.
See [RegEnumKeyExA](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumkeyexa).

Use a 256-byte subkey buffer and carry the entire CDDB path into the
plan and removal. The existing Service and filter checks still decide
ownership. Report a failed open, a failed enumeration index or the
scan limit in the log. Unreadable entries still count as unread.

xHCI98 handles this in xhciinst/inst_eng.c, cddb_service_scrub, with a
256-byte name buffer and an open relative to the CDDB root. It reports
the Win32 error and stops enumerating if RegEnumKeyExA fails.

The installer host fixture covers a 100-character foreign CDDB name
before an owned entry, a full-length owned filter entry through
removal, a failed enumeration, and a deliberately preserved record
root.
