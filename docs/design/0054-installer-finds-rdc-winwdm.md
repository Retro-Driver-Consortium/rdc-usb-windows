# 0054 - The installer looks for rdc-winwdm on Windows 95 and NT 3.1 to 4.0

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. Its questions (section 7) are roadmap questions 1137 and 1138, each decided under the maintainers' standing instruction by its recommended option, not by the maintainers' own choice.

**Roadmap:** task 25.7, its first step: "on these systems the installer looks for rdc-winwdm (its installed kernel image and the WDM version it reports); where it is missing it says so, names where to get it and installs no driver; nothing of rdc-winwdm is bundled, copied in or tracked" (question 497, the task's text). Task 19.2 asks the same check first ("On Windows 95 and NT 3.1 to 4.0 it first looks for rdc-winwdm and installs no driver where it is missing"); its install on these systems is not part of this record. Windows 98 first edition is left as it is: its own NTKERN loads this project's drivers and the installer does not require rdc-winwdm there (question 494, its later answer; task 25.8).

**What it was written from.**

- This repository at `ebdacba9` (`wt/next27`, `dev` `dfe3f7ad` merged in): `AGENTS.md`; `docs/roadmap.md` (tasks 11.15, 19.2, 25.7, 25.8; questions 491, 493, 494, 497); `src/installer/rdcu_inst_eng.c` (`inst_eng_begin`, the system gate, and `file_state`), `rdcu_inst_core.c` (`inst_os_kind`), `rdcu_inst_x98.c` and `rdcu_inst_x98w.c` (the guard's reads and messages, the form followed here); design record 0053, section 8 (task 25.7 named as the packages' and the installer's).
- rdc-winwdm at `a88f866` (`dev`), read only: `docs/using/wdmhost-keys.md` (a draft for its maintainers, its task 4.5), "The host's own service" and "Whether the host is installed"; `docs/using/vmm-libraries.md` (a draft), the value `StaticVxD` of `Services\VxD\WDMKIT`; `README.md`, the table of its setup programs (`NT3\SETUP.EXE`, `DESKTOP\SETUP.EXE`); design record 0006 (the WDM levels its hosts report). Its branch `wt/wwmsvc` at `3eebd30`, design record 0028 (its kernel images built with MSVC 6.0): it renames no service, key or image; `WDMHOST.SYS` and `WINWDM.386` keep their names.

## 1. What changes, and what stays

- **Changes.** On Windows 95 (4.00, every release) and Windows NT 3.1 to 4.0 the installer, which until now said "This is not Windows 98 SE or ME." or "This package does not support this Windows (...)" and stopped, looks for rdc-winwdm before anything else and says what it found: missing, with where to get it; or found. It stops either way with exit code 1 (refused) and nothing changed (section 4).
- **Stays.** Every other system's path, Windows 98 first edition's refusal included; the exit codes; nothing of rdc-winwdm bundled, copied in, installed, started or tracked: the check reads the registry and asks whether one file is there, and writes nothing.

## 2. Where rdc-winwdm is looked for

| System | Key, under `HKEY_LOCAL_MACHINE` | Installed when | From |
|---|---|---|---|
| NT 3.1, 3.5, 3.51, 4.0 | `System\CurrentControlSet\Services\WDMHOST` | the key is there; its `Start` is a REG_DWORD of 0 to 3 (4 is disabled; `HOSTCTL install` writes 3, its boot forms 1 and 2); the file its `ImagePath` names is there | rdc-winwdm's `docs/using/wdmhost-keys.md`: "finds it by the key `Services\WDMHOST` with a `Start` other than 4 and the file its `ImagePath` names" |
| 95 | `System\CurrentControlSet\Services\VxD\WDMKIT` | the key is there; its `StaticVxD` is a REG_SZ naming a full path; that file is there | rdc-winwdm's `docs/using/vmm-libraries.md`: WINWDM's installer writes `StaticVxD` "as the folder it installed to followed by `WINWDM.386`" |

`ImagePath` is read as NT's loader takes it: `\SystemRoot\...` (the Windows folder, `GetWindowsDirectory`), `\??\X:\...`, `\DosDevices\X:\...`, or a path with no leading backslash, taken from the Windows folder; no value at all is the loader's default for a kernel driver, `System32\drivers\WDMHOST.SYS`. The loader expands no environment string, so neither does the check: a leading `%SystemRoot%` is taken as a folder of that name, where the file is not found. Any other form, a Win32 path (`C:\...`) or another object name (`\Device\...`) among them, is not followed (`WWDM_BAD_PATH`): the message says Setup could not check it, not that the loader refuses it, which was not read. Every path: printable ASCII, no wild card, no empty part, no part ending in a period or a space, shorter than 300 bytes. The last rule keeps the file asked for the one the loader would open: the check asks through the Win32 calls (`GetFileAttributesA`), which drop a trailing period or space from a name, where the native name the loader opens keeps it. A value either type of string may be on NT (REG_SZ or REG_EXPAND_SZ); on Windows 95 a REG_SZ alone.

**The WDM version it reports** (question 1137). Not read. rdc-winwdm's document says it "does not have to be read: it is 1.10 on every NT release, by the maintainers' decision", and the host writes no value that says it; on Windows 95 `WINWDM.386` answers 1.0 by rdc-winwdm's decision (its record 0006, section 1). Asking a running host would need it started (on NT it is on demand by default), which a check before any change does not do. Should a later rdc-winwdm write its level, it is added here.

**Not looked at.** A `WINWDM.386` loaded through a `device=` line of `SYSTEM.INI` and not through the registry key: rdc-winwdm's installer writes the key (its document above), and the libraries `WINWDM.386` loads are found by the same key. A copy of `WDMHOST.SYS` under another service name.

## 3. The code

- `src/installer/rdcu_inst_wwdm.c` and `.h` (new; pure C, no Windows header): `inst_wwdm_kind` (which systems need rdc-winwdm), `inst_wwdm_key`, `inst_wwdm_file_path` (the rules of section 2 for the path), `inst_wwdm_judge` (the verdict from what was read, the file's state asked of a function it is given), `inst_wwdm_text` and `inst_wwdm_log_line` (section 5).
- `src/installer/rdcu_inst_wwdmw.c` and `rdcu_inst_wwdmw.h` (new): the reads, as the guard's are made (`rdcu_inst_x98w.c`): each present, absent (`ERROR_FILE_NOT_FOUND`, `ERROR_PATH_NOT_FOUND`) or not read (anything else, a value longer than its buffer, a folder where the file is named). `RegOpenKeyExA`, `RegQueryValueExA`, `RegCloseKey`, `GetWindowsDirectoryA`, `GetFileAttributesA`, all called by the installer already.
- `src/installer/rdcu_inst_eng.c`, `inst_eng_begin`: on Windows 95, before "This is not Windows 98 SE or ME.", and on NT below 5.0, before the refusal of an unsupported Windows, `wwdm_gate` logs the line, shows the message and returns `INST_EXIT_REFUSED`. A change to an arrived file: permitted regions of `scripts/arrival-installer/permitted-differences.json` name this record.
- `scripts/build-installer.ps1`: the two files linked into each program, as `rdcu_inst_left.c` and `rdcu_inst_leftw.c` are.

## 4. The verdicts

| Verdict | When | Named in the message |
|---|---|---|
| `WWDM_FOUND` | every read present and the file there | the file |
| `WWDM_NO_KEY` | no key | the key |
| `WWDM_DISABLED` | NT: no `Start`, not a REG_DWORD, or above 3 | the service, `WDMHOST` |
| `WWDM_NO_PATH` | Windows 95: no `StaticVxD` | the key |
| `WWDM_BAD_PATH` | a path in a form section 2 does not follow | the value (`key\ImagePath`, `key\StaticVxD`) |
| `WWDM_NO_FILE` | the file is not there | the file |
| `WWDM_NOT_READ` | a read neither present nor absent: the key, `Start`, the path value or the file | what could not be read |

Found or not, nothing is installed (question 1138): the install on these systems is task 19.2's, not written. A read that fails stops the run with what could not be read named, as the xHCI98 guard does.

## 5. The messages

The maintainers approved the inventoried wording (roadmap question 30). The messages are entered in `scripts/arrival-installer/drafts.json`:

- Missing: "This Windows needs rdc-winwdm, installed first, and it was not found: <why>. Install rdc-winwdm first (from the releases of github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE in its <folder> folder), restart Windows, then run this Setup again. Nothing has been changed." <why> is "<key> is not in the registry", "its service WDMHOST is disabled", "<key> names no file" or "<file> is not there"; <folder> is `NT3` on NT 3.1 to 3.51 and `DESKTOP` on Windows 95 and NT 4.0, the folders of rdc-winwdm's release whose `SETUP.EXE` serves them (its `README.md`). The release is copied folders, not a disk, so the message names the archive's folder and no drive. Amendment (maintainers: "Stop, name rdc-winwdm (Recommended)"; roadmap, 0.1.4.0): the message names rdc-winwdm as what to install first and where it is found (the releases of the Retro-Driver-Consortium rdc-winwdm repository), with no version and no archive name; the wording is a draft until the maintainers approve it.
- Not read: "Setup could not check whether rdc-winwdm is installed: <name> could not be read. Nothing has been changed."
- A path not followed: "Setup could not check whether rdc-winwdm is installed: <value> names its file in a form Setup does not read. Nothing has been changed."
- Found: "rdc-winwdm is installed (found: <file>), but this package does not install its drivers on this Windows yet. Nothing has been changed." Its last sentence changes with task 19.2.
- The log: "winwdm: <verdict> (<system>; <name>); stopped before any change".

## 6. How it is tested

- **Host.** `tests/host/test_wwdm.c`, a suite of `tests/run-host-tests.ps1`: the systems that need rdc-winwdm and those that do not (95, 98, ME, NT 3.1 to 10); the keys; every `ImagePath` form of section 2 and those not followed (a Win32 path, an object name, an empty, `.` or `..` part, a part ending in a period or a space, a folder, a wild card, a slash, a control byte, a byte above 0x7E, a drive that is no letter, no system root, a result one byte too long); `StaticVxD`'s forms; each verdict on NT and on Windows 95 with the name the message gives and whether the file was asked; four messages and three log lines checked whole, the other messages by their parts, a message cut to its buffer and one of 0 bytes. Altered copies of `rdcu_inst_wwdm.c`, each to fail the suite, are recorded in the test record.
- **Build.** `scripts/build-installer.ps1`, with the import check of each program.
- **Guests** (not read yet; `GUESTJOBS.txt` of the branch): Setup on Windows 95 (retail and OSR2) and NT 3.51 and 4.0 with no rdc-winwdm, saying it is missing; again after rdc-winwdm's own setup, saying it is found; NT 4.0 with `WDMHOST`'s `Start` set to 4. Whether the program loads at all on NT 3.1 and Windows 95 (task 11.15) is not established by this record and is read by the same jobs.

## 7. Questions

- **Q1 (1137). How rdc-winwdm is found.** (a) By the keys and files rdc-winwdm's own documents give an installer (section 2), the WDM level not read, as its document says it need not be. (b) As (a), with the level asked of the host (`HOSTCTL` or its control device on NT, `\\.\WDMKIT` on Windows 95), which needs the host running. (c) By a search for `WDMHOST.SYS` and `WINWDM.386` on the disk. Recommended: (a): it is what rdc-winwdm documents for this, needs nothing started and writes nothing; (b) starts a driver before the user agreed to any change, for a value fixed by rdc-winwdm's decisions; (c) finds copies nothing loads.
- **Q2 (1138). What the installer does where rdc-winwdm is found, before task 19.2.** (a) Says so and stops with nothing changed (exit 1), its message saying the drivers for this Windows are not installed by this package yet. (b) Goes on as on an unsupported system, saying nothing of rdc-winwdm. Recommended: (a): the user learns the check passed; (b) hides what was found.

## 8. Order of work

1. This record, the code and the host suite (built on the build host). 2. The guest jobs of section 6 through the shared guest queue. 3. Task 19.2 replaces the found case's stop with the install. Task 25.7 is ticked once the installer and the USB Tree run on these systems and are read.

## 9. Amendment: Windows 95 needs rdc-winwdm 1.7 or later

Decided (maintainers), for 0.2.4.0: on Windows 95 Setup requires rdc-winwdm 1.7 or later; Windows NT 3.1 to 4.0 keep 1.5 or later, as a statement of the documents that Setup does not check, as before.

- **Why.** With rdc-winwdm 1.6 and earlier a start of OSR2 can stop at the desktop background while a USB serial adapter is plugged in; the cause is in rdc-winwdm and is changed in 1.7 ([issue 0115](../issues/0115-w95-osr2-start-stops-serial-adapter-plugged.md)).
- **The check.** After section 2's check finds the host, `w95_begin` reads `DisplayVersion` of rdc-winwdm's uninstall key (`inst_wwdm_version_95`; its Setup writes the value on every install and update, record 0280) and compares it part by part as numbers, so 1.10 is above 1.7. An earlier version, no version and a value in another form are refused with exit code 1 before the package is read, before a question and before any change. The console, the window, the script and the unattended form all pass here, and so does `/list`, as where rdc-winwdm is missing.
- **What goes on with an earlier version.** An uninstall. A repair of an earlier release is that release's own Setup, which this rule does not touch: this Setup has no repair of its own, and running it is an install or an update. The installed release is left as it was and goes on working.
- **The serial rule.** Record 0280's separate 1.6 rule for USB serial ports, with its line in the plan, can no longer be met by an install or update and is taken out.
- **The messages.** Missing, on Windows 95: "This Windows needs rdc-winwdm 1.7 or later, installed first, and it was not found: <why>. ...", the rest as in section 5. Too old: "This Windows needs rdc-winwdm 1.7 or later, and version 1.6 is installed. Install the newer rdc-winwdm first (from the releases of github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE at the top of the unzipped folder), restart Windows, then run this Setup again. Nothing has been changed." Not read: "This Windows needs rdc-winwdm 1.7 or later, and the version installed could not be read. ...", the rest the same. The maintainers approved them.
- **Where the Setup is.** Section 5's `NT3` and `DESKTOP` folders are not in rdc-winwdm's releases from 1.5 on: a `SETUP.EXE` at the top starts the right one on every system. The missing message names that one now, on Windows NT too.
- **The log.** "winwdm: version <version>", or "winwdm: version not read ("<text>")" with the value's text as it stands, before the refusal.
- **Tests.** `test_wwdm.c`: the comparison and the three messages whole. `test_ext_eng.c`: `w95_begin` with 1.5, 1.6, no version and another form refused, in the console, the window and `/list`; 1.7, 1.9 and 1.10 going on; none installed; an uninstall going on with 1.5, 1.6, no version and no rdc-winwdm; the NT gate with 1.5.
