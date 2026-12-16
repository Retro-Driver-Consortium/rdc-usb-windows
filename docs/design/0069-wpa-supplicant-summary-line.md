# 0069 - The WPA supplicant's one plan-and-summary line

**Status: Agreed under the maintainers' decision in roadmap question 2029 for the WPA summary line.** rdc-winwdm's roadmap question 485 and design record 0036, section 3.13, record the delegated decision. The maintainers approved the inventoried wording (roadmap question 30).

**Roadmap:** none of this repository's tasks. The line is rdc-winwdm's task 6.9, ticked there; this repository shows one line and changes nothing else.

**What it was written from.**

- rdc-winwdm's design record 0036 (`0036-wpa-supplicant.md`), as it stands on its branch `wt/r2wpa` at `b6500cb`: section 3.2 (the systems the supplicant serves), section 3.13 (its last bullet), and question 485.
- This repository at `2a11a8e1` (its `dev`): `AGENTS.md`; design records 0053 and 0054 (the installer and rdc-winwdm); `src/installer/rdcu_inst_eng.c` (`inst_eng_plan`, `plan_nt`, `plan_9x`, `inst_eng_os_read`, the registry reads `reg_text3` and the service read `svc_state`), `rdcu_inst_nvsd.c` and `.h` (the pure-unit and its summary line, the pattern followed), `rdcuwiz.c` (`summary_fill`), `scripts/build-installer.ps1`, `tests/run-host-tests.ps1`.

## 1. What changes, and what stays

- **Changes.** The installer's plan (the console's, and the window's Welcome page) and the window's Summary page show one line telling the user whether rdc-winwdm's WPA supplicant is installed on this system. The line is read only: it never installs, removes or changes anything.
- **Stays.** Nothing of rdc-winwdm is bundled, copied in, installed, started or tracked (design record 0054). The reads are the registry and the service manager, the same calls the installer already makes; the line writes nothing. Every other system's plan and Summary are unchanged.

## 2. The line

One line, within 79 columns as the installer's screens are:

- Installed: `WPA supplicant (rdc-winwdm): installed`
- Not installed: `WPA supplicant (rdc-winwdm): not installed; offered by rdc-winwdm's setup`

The line says where WPA comes from on these systems: rdc-winwdm's setup, which carries and installs the supplicant. This installer offers nothing of it; the second half says so for every run that does not find it.

## 3. Which marker each system reads

The supplicant is rdc-winwdm's on four system families (its record 0036, section 3.2). Each leaves one marker, and the line reads only that:

| System family | Marker read, under `HKEY_LOCAL_MACHINE` | Installed when |
|---|---|---|
| Windows 95, 98, ME | the `RunServices` value `WINWDM WPA` of `Software\Microsoft\Windows\CurrentVersion\RunServices` | the value is there |
| NT 3.1 to 4.0, 2000 | the service `WKWPASVC` | the service is registered |
| Windows XP and later | none | the line is not shown |

On Windows XP the supplicant is not offered (rdc-winwdm's record 0036, section 3.11, question 385), and on Windows Vista and later Windows carries its own wireless settings; so the line is not shown there. A marker that cannot be read counts as not installed: the line's purpose is the offer, which holds either way, and the engine's log says the read failed.

The installer that shows the line runs on 98 SE, ME, 2000, XP and later (its `inst_os_kind`); of these, 98 SE, ME and 2000 are the families the line serves. On Windows 95 and NT 3.1 to 4.0 the run takes its own route instead (design record 0054, its gate): Windows 95 with rdc-winwdm through `inst_w95_plan_out` (rdcu_inst_w95w.c; design record 0057, section 7), and NT 3.1 to 4.0 through `inst_ntw_run` (rdcu_inst_ntw.c; its section 6). Each prints the same line in its plan, read with the marker the classification below gives that system.

## 4. The code

- `src/installer/rdcu_inst_wpa.c` and `.h` (new; pure C, no Windows header, outside the arrival plan, as `rdcu_inst_nvsd.c` is): `inst_wpa_sys` (which of the two markers a system reads, from `nt`, `major` and `minor`), and `inst_wpa_line` (the line for a marker's answer), plus the names and the two wordings.
- `src/installer/rdcu_inst_eng.c`: `inst_eng_wpa_plan` reads the marker the system names (`reg_value3` for the value, `svc_present` for the service, which opens it for query alone), logs the read where it cannot be read, and returns the line, or NULL where the line is not shown; `plan_nt` and `plan_9x` print it in the plan, as do the Windows 95 route `inst_w95_plan_out` (rdcu_inst_w95w.c) and the NT 3.1 to 4.0 route `inst_ntw_run` (rdcu_inst_ntw.c).
- `src/installer/rdcuwiz.c`: `summary_fill` shows the line under the Components section, as the RDCUNVSD and RDCUPFW lines are shown.
- `scripts/build-installer.ps1`: `rdcu_inst_wpa.c` joined to the installer's common units, as `rdcu_inst_nvsd.c` is.

## 5. How it is tested

- **Host.** `tests/host/test_wpa.c`, a suite of `tests/run-host-tests.ps1`: the classification of every system of section 3 (95, 98 and 98 SE, ME, NT 3.1 to 4.0, 2000, XP, 2003, Vista, 7, 8, 8.1, 10, and a 9x and an NT version no family serves), and the line for each marker answer (present, absent, unreadable) on each family that shows one, held to the two wordings of section 2 and to no more than 79 columns; the names and the keys held to section 3. The suite also holds, for 95 and NT 3.1 to 4.0 alone, that the line is shown there, so what their routes read is checked. Altered copies of `rdcu_inst_wpa.c`, each to fail the suite, are recorded in the test record.
- **Build.** `scripts/build-installer.ps1`, with the import check of each program.
- **The routes.** `plan_nt`, `plan_9x`, `inst_w95_plan_out` and `inst_ntw_run` read the marker through the engine's registry and service calls, which a host suite cannot drive; they are covered by the build (every unit compiles) and by the installer's own run on the systems they serve, with no guest reading owed (the line reads two well-known marks and writes nothing).

## 6. Questions

None new. Question 485 (rdc-winwdm) is decided; its two wordings are entered in `scripts/arrival-installer/drafts.json`.

## 7. Order of work

1. This record. 2. The pure unit and its host suite. 3. The engine's read and the plan's and the Summary's line. 4. The build and the import check. The line needs no guest reading beyond the installer's own (it reads two well-known marks and writes nothing), so none is planned here.

## 8. Removal before release

The maintainers removed the installer line before release because rdc-winwdm
v1.4 removes its WPA supplicant. The line and its marker checks are no longer
built. The other plan and Summary entries keep their order and numbering.

Verify the Windows 95 and NT installer routes, the rdc-winwdm detection and
the wizard with the targeted host suites.
