# The installer's check for rdc-winwdm: host suite, altered copies and build

What was run for design record 0054 (roadmap task 25.7, its first step; questions 1137 and 1138), and what was observed. Host-only so far: nothing here was read in a guest.

## What was run

| What | Where | Result |
|---|---|---|
| `tests/host/test_wwdm.c` with `src/installer/rdcu_inst_wwdm.c`, GCC, `-std=c89 -Wall -Wextra -pedantic`, address and undefined behaviour sanitizers | the build host, under WSL | 116 checks, 0 failures; no warning from the module or the suite |
| `tests/run-host-tests.ps1 -Rebuild` with MSVC 6.0, rdc-usb-core at `src/wdm/core.commit` (`16f81a9`) | the second build host, branch at `f4eac726` | exit 0; `test_wwdm: 116 checks, 0 failures`; every suite reports 0 failures |
| `scripts/build-installer.ps1` | the second build host, branch at `f4eac726` | exit 0: `RDCUINST.EXE` 675,840 bytes, `RDCUSCR.EXE` 659,456, `RDCUWIZ.EXE` 749,568, `SETUP.EXE` 49,152, `RDCUIN64.EXE` 1,014,272, `RDCUSC64.EXE` 984,064, `RDCUWZ64.EXE` 1,108,480, `RDCUDI.EXE` 17,422 |
| `scripts/check-imports.ps1` over `out\` | the same | exit 0: "12 binaries within their lists"; no list changed (the reads use calls the programs import already) |
| `scripts/arrival-installer/arrival.py check` | the build host | 1315 permitted regions, 0 differences; guard table 0 differences |
| `scripts/check-text.ps1`, `scripts/check-lists.ps1`, `scripts/check-arrival-sha.ps1` | the build host | each OK |

## What the suite holds

The systems that need rdc-winwdm: Windows 95 (4.00) and NT 3.1, 3.5, 3.51 and 4.0; not 98, ME, 2000 or 10, nor a 4.03 or a Win32s 3.1. The keys. `ImagePath` as `HOSTCTL install` writes it (`\SystemRoot\System32\drivers\WDMHOST.SYS`), in lower case, from the system root with no leading backslash, `\??\D:\...`, `\DosDevices\d:\...`, no value (the loader's default), a REG_SZ, `%SystemRoot%` left as it is; not followed: a Win32 path, an object name, a root with no file, a `..` part, a trailing period, a trailing space, a folder ending in a period, an empty part, a folder, a wild card, a slash, a control byte, a byte above 0x7E, a drive that is no letter, an empty value, a REG_DWORD, no system root, one ending in a backslash, a null one, a result one byte too long (and one that just fits); a leading period kept. `StaticVxD`: as WINWDM's installer writes it, another folder; refused: no drive, no root, a root with no drive, a REG_EXPAND_SZ, a `..` part, a drive alone. Each verdict on NT (Start 0 to 3 found; 4, 5, a REG_SZ, none disabled; Start, the key, `ImagePath` and the file not read; no key; no `ImagePath` with the default file there; a Win32 `ImagePath`; one with a trailing period while the name without it is there, not followed and no file asked; no file) and on Windows 95 (found with no `Start` looked at, no `StaticVxD`, `StaticVxD` not read, a name with no drive, no file, no key), each with the name its message gives and whether the file was asked; a system that needs nothing. Four messages and three log lines checked whole, the other messages by their parts; a message cut to a buffer of 16 bytes; a buffer of 0 bytes not written.

## Altered copies

Fifteen altered copies of `rdcu_inst_wwdm.c`, each built with the unchanged suite (GCC, WSL), each failing it: Start 4 taken (3 failures); 98 first edition asked for it (2); NT 3.x not asked (3); the `\SystemRoot\` prefix read in one case only (18); a part ending in a period taken (6); a part ending in a space taken (1); no default path (4); a file not read taken as absent (1); one folder named for every system (1); Windows 95 taking a REG_EXPAND_SZ (1); the join one byte over (1); a colon taken, so a Win32 path passes (4); `Start`'s type not looked at (1); a wild card taken (1); the key not read taken as missing (1). Fifteen of fifteen caught. Two earlier candidates were equivalent to the code and replaced: a file not read taken as found (the unread file is answered before that line) and a Win32 path's own test (the colon already refused it, so that test was taken out of the code).

## Not read

No guest: the jobs are in the branch's `GUESTJOBS.txt`: Setup on Windows 95 (retail, OSR2) and NT 3.51 and 4.0 with no rdc-winwdm (missing, with the folder named), after rdc-winwdm's own setup (found), and NT 4.0 with `WDMHOST`'s `Start` 4 (disabled). Whether Setup's programs load at all on NT 3.1 and Windows 95 (task 11.15) is not established here; the same jobs read it.
