# Notes: the silent install's list, a key others write too

A record of facts, not a design: who writes `HKLM\System\CurrentControlSet\Services\USB\SilentClasses` on Windows 98 SE and ME, what this project's installer, USB Tree and scripts write there and remove from it, and what xHCI98 did. Every row is read from source files and INFs; nothing here is a reading of a system.

**What it was read from.**

- This repository: `src/installer/rdcusil.reg` (SHA-256 `4DB099B600F0E45C82AF8F9A9E56745C6245093FCCDE574220FD610B12B523E3`, 214 bytes), `src/installer/rdcu_inst_silent.c` (`inst_silent_merge`) and `rdcu_inst_silent.h`, `src/installer/rdcu_inst_eng.c` (`silent_list_merge`, its caller at the `RdcUsbSilentInstall` answer, `mw_values_remove`, and every `RegDeleteKeyA` of the file), `src/tree/rdcutree.c` (the Settings window's merge), `src/installer/rdcuson.bat`, `rdcusoff.bat` and `rdcusil.vbs`, `src/wdm/rdcu_hcd_ctl.c` (`hcdReadSilent`, `hcdTakeSilent`, `hcdReadDword`) and `src/wdm/rdcu_silent.h`.
- Windows' own INFs, as xHCI98's `tools` folder holds them extracted (git-ignored there, never tracked here): Windows 98 SE's `USB.INF` (SHA-256 `3D9DAD93CD26FD4C2D87A6B95C5D5B2231DEB113A6A7AD21326F9BA8FD3622F0`), lines 458-460 of `[USB.AddReg]`; Windows ME's `USB.INF` (SHA-256 `C7FA381948615A04A0DF56930F732B51934FEFCF465575853CBC641FC9C39CDA`), lines 325-327 of `[USB.AddReg]`.
- NUSB 3.6's `USB.INF` (SHA-256 `F67BA17B96E557CA206523303335BB66A6F255E08A7997B16930D455EE197839`), lines 473-475 of `[USB.AddReg]`.
- SweetLow's `SilentClasses.reg` from `usb20_win9x.zip` (SHA-256 `4DB099B600F0E45C82AF8F9A9E56745C6245093FCCDE574220FD610B12B523E3`, 214 bytes).
- xHCI98 3.6.0.0 snapshot: `src/silent.reg` (SHA-256 `BDD1B0B82132D0071DEBC5C83C50A76B0A5E01A263B0AF8519F9FE246753B928`), `xhciinst/inst_silent.c` (SHA-256 `ED6C2697D6E19A47B8B5B799B476E183D6E6EA64ED896CD6272742EF4480452C`), `src/silent.vbs` (SHA-256 `8309AD2443292A7AA6CE5F1631A87CFD3E2EAF21CEE199D1A927E8C6C4BB1BDB`), its design records `13-superspeed-hcd.md` (SHA-256 `66140487B752C813AE7327516F0A6AD230D53B8710FAC3DB48D3A025DE32E232`; section 6.11) and `26-windowed-installer.md` (SHA-256 `8E894D9832CFBE8B03DC0B9133DD0E8D385E2716192E93697026A97FF1F5EAAB`; sections 6.5.8, 6.5.12 and 9.3).
- WINUSB 1.4-pre: no file of it names `SilentClasses` (a case-insensitive search of every file of the snapshot), so it neither writes nor reads the list.

## 1. Who writes which value

| Value | Bytes | Windows 98 SE and ME `USB.INF` | NUSB 3.6 `USB.INF` | SweetLow's `.reg` | This project's `rdcusil.reg` |
|---|---|---|---|---|---|
| `"0"` | `80,09,00,00` | written | written | written | written |
| `"1"` | `43,03,01,01` | written | written | written | written |
| `"2"` | `43,03,01,02` | written | written | written | written |
| `"3"` | `c3,08,06,50` | | | written | written |
| `"4"` | `83,03,01,01` | | | written | written |
| `"5"` | `83,03,01,02` | | | written | written |

Every writer that shares a name writes the same four bytes under it. The three INFs write with `AddReg` lines of flag `1` (`REG_BINARY`) alone: no `FLG_ADDREG_NOCLOBBER`, so they replace `"0"` to `"2"` each time `[USB.AddReg]` runs, and they carry no `DelReg` line for the key, so they leave `"3"` to `"5"` and every other value. This project's `rdcusil.reg` and SweetLow's file have the same SHA-256.

No INF of this project writes the key: no INF under `src` names it.

## 2. What this project writes, and when

- **The installer** (`rdcu_inst_eng.c`, `silent_list_merge`): only when `RdcUsbSilentInstall` is answered `1`, never on NT. It reads `tools\silent\RDCUSIL.REG` and hands it to `inst_silent_merge`.
- **The USB Tree's Settings window** (`rdcutree.c`): the same merge, from the copy of `rdcusil.reg` its resource embeds, when `RdcUsbSilentInstall` is set to `1`.
- **`inst_silent_merge`** (`rdcu_inst_silent.c`): creates the key when it is absent; for each value of the file's `SilentClasses` section, a value already of that name, of type `REG_BINARY` and with the same bytes is left and counted; otherwise the value is written under the file's name and read back. It never deletes a value and never enumerates the key.
- **`rdcuson.bat`**: `regedit /s rdcusil.reg`, which writes the six values under their names whatever was there, then `rdcusil.vbs 1`.

So against Windows' and NUSB's values: on a machine where `[USB.AddReg]` has run, `"0"` to `"2"` already hold this list's bytes and the merge writes nothing over them; an INF run later rewrites the same bytes there and leaves `"3"` to `"5"`. In either order the key ends with the same six values.

What the merge does overwrite: a value named `"0"` to `"5"` that holds other bytes or another type, whoever wrote it. None of the writers read here does that; a value set by hand, or by software not read here, under one of those names would be replaced, and its class would no longer be in the list. A value under any other name is never touched. The names are kept because they are Windows' (design record 0001, section 6.1: "the silent install's list `Services\USB\SilentClasses` with its value names"), and because a duplicate under a new name would take a slot of the driver's table (`XHCI_SILENT_MAX`, 32, `rdcu_silent.h`) while the driver reads every value, its name ignored (`hcdTakeSilent`, the query's `Name` NULL).

`tests/host/test_silreg.c` holds `rdcusil.reg` to these names and bytes: the k-th value is named `"k"` and holds the k-th entry, the first three being Windows' and NUSB's.

## 3. What this project removes

Nothing of the list. The uninstall's machine-wide step (`mw_values_remove`) deletes values by name under `Services\RdcUsb` (`INST_MW_KEY`), and that key only when empty; no `RegDeleteKeyA` in `rdcu_inst_eng.c` names `Services\USB` or a key under it. `rdcusoff.bat` writes the switch `0` and leaves the list (its own text says so). The merge is not journalled and no rollback undoes it; a failed merge leaves what it wrote ("the list may be partly merged"). The rule is design record 0002's (section 6.4's table lists `Services\USB\SilentClasses`, with Windows' `usbd.sys` and `usbui.dll`, as never touched) and roadmap task 11.18's.

So after an uninstall `"3"` to `"5"` stay where this project's merge added them, as do `"0"` to `"2"`, which are Windows' own.

## 4. What xHCI98 did

- The list, the merge and the scripts are xHCI98's: `src/silent.reg` and `xhciinst/inst_silent.c` differ from `rdcusil.reg` and `rdcu_inst_silent.c` only in line endings and, in the C file, the two `#include` names (compared line by line, line endings set aside). xHCI98's record 13, section 6.11.8, chose SweetLow's names so that "merging one over the other leaves six values, not twelve".
- xHCI98's uninstall leaves the key, its six values and every value it did not add (record 26, section 9.3 step 6: "the key itself, its `SilentClasses` subkey ... are left").
- xHCI98 3.2.0.0 and later also added three Bulk-Only entries for its storage row on 98 SE (record 26, section 6.5.12): each only when no value already held its bytes, under a name of its own (`XHCI98S1`, ...) never over a value of that name, recorded before it was written, and deleted by the uninstall only while it still held the recorded bytes. That row is not carried here (design record 0002, change set 5).

## 5. Beside the list: where `rdcusil.vbs` writes the switch

`rdcusil.vbs` line 51 sets `MACHINE_KEY` to `HKLM\System\CurrentControlSet\Services\USB\` and reads and writes `RdcUsbSilentInstall` there (lines 513, 565 and 605), as xHCI98's `silent.vbs` does for `XhciSilentInstall`. The driver reads its machine-wide values from `Services\RdcUsb` (`HCD_MACHINE_KEY`, `rdcu_hcd_ctl.c` 267, used by `hcdReadDword`) and the installer writes them there (`INST_MW_KEY`); neither reads `Services\USB` for this value. Inferred from the code, not read on a guest: `rdcuson.bat`'s `rdcusil.vbs 1` writes a value the driver never reads, so the controller's own value (the INF's `0`) stays in force and the silent install stays off; and `rdcusoff.bat` cannot turn off a `1` the installer or the Tree wrote under `Services\RdcUsb`. The string is as xHCI98's `silent.vbs` line 51 has it, and the installer's arrival check passes on the file (0 differences). Not changed here.
