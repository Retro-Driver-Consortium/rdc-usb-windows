# The connection manager and Thunderbolt networking in 95\cm\ and nt3-4\cm\: readings

The networking checks below describe the package layout through 0.1.7.0. The later packages carry the connection manager alone on Windows 95 and NT 3.1 to 4.0.

Roadmap task 18.10 (maintainers: "Align in next release"): the connection manager (`rdcucmw.inf`, `rdcucm.sys`, and `rdcucmf.inx` on NT 3.1 to 4.0) moved from loose in `95\` and `nt3-4\` to `95\cm\` and `nt3-4\cm\`, and Thunderbolt networking (`rdcunetw.inf`, `rdcunet.sys`) moved from `USBDRV\network\95\` and `USBDRV\network\nt3-4\` to `95\cm\tbnet\` and `nt3-4\cm\tbnet\`. The installer's table `instPkgFiles` names the new places, the Windows 95 and NT routes read the files through it, and `scripts/make-packages.ps1` places them by it. These readings are emulator readings, each a single reading per leg and kit.

## What was run

- **Package:** the 0.1.5.0 download (`rdc-usb-windows-0.1.5.0.zip`, SHA-256 `a1318719e109eabc8f140805b7e1c757647e2109fd82994660d5e76eaf5cb160`), re-laid out as this task places the files, with this change's installer programs built from source (unsigned; noboot scope; `scripts/build-installer.ps1`). The driver files are the download's, unchanged. No whole build of this change was made for these readings; the packaging itself is read by the `tests/test-checks.ps1` cases named below.

| File | SHA-256 |
|---|---|
| `95\cm\rdcucmw.inf`, `nt3-4\cm\rdcucmw.inf` | `1e7a45003aa6ff6ad5a4e0fea46a72c91c761da1ff8e7aae78cd43621f4bd0d4` |
| `95\cm\rdcucm.sys`, `nt3-4\cm\rdcucm.sys` | `2e8e75695b1e94722d07a6225ec84b1ed29fbf54b01b3a033d3c88cbbc8d45ca` |
| `nt3-4\cm\rdcucmf.inx` | `07730ff3202a69f68cdf5dd8fcb2e03ada848335849508c9d9fddb8ecd93f225` |
| `95\cm\tbnet\rdcunetw.inf`, `nt3-4\cm\tbnet\rdcunetw.inf` | `4511990aaacef0d0e80ef88a736c435fb7a909e9cc1aabfcf8814f5407f683a8` |
| `95\cm\tbnet\rdcunet.sys`, `nt3-4\cm\tbnet\rdcunet.sys` | `6605dac23a40d4f7215627b52e20367ff3c63f67e91e8ef53fde7a35da0ec584` |
| `tools\rdcuinst\RDCUINST.EXE` | `c719192fde9fbad9704f708c7cff1b6c0967086d9336f5f0fe4f56399f5917c2` |
| `tools\rdcuinst\RDCUDI.EXE` | `d4d17fc7b88148525819576ef522492b675b2975d499fa84cb54d8dbd10dc42e` |

- **rdc-winwdm:** the published `rdc-winwdm-1.2.zip` (SHA-256 `a6c3a7639e1a5589e1227924a3bae043d0da3e6d02afd14ad3efdaa512354ac0`; `WINWDM.386` `6fab3ddf82a68b520bd73a1de91d02ba9d19fb51a581c3eddcf5b68bc39d0044`), and an unsigned v1.3 test kit built at rdc-winwdm commit `89fda3a2` (`rdc-winwdm-TEST-89fda3a2.zip`, SHA-256 `87d482671a8f9f7236310dbde2e3e16d5b5e79f9e18318209879aaff35d75f05`; its `WINWDM.386` `b5cc48cb88edbb7987b6284f49258abf2309f54ab3651ab79766007af3913b35`).
- **Rigs:** `tests/guests/installer/inst_w95.py`, new leg `t1` (Windows 95 first release, `qemu-xhci`; start 1 `RDCUINST.EXE /thunderbolt /tbnet /yes`, start 2 the restart, start 3 `/uninstall /yes`, start 4 the restart), and leg `r4` (the same without the Thunderbolt switches); `tests/guests/installer/inst_ntw.py`, new leg `j1t` (NT 4.0, `qemu-xhci` with a keyboard; `/list`, then `/thunderbolt /tbnet /yes`, the host started, `/uninstall`, the restart), and leg `j1` (`/yes`). Both rigs now copy the package's `cm\` and `cm\tbnet\` folders to the guest's medium. The check that the medium holds the files there and not loose was added to `t1` and `j1t` after these runs; the package hashes above, which the queue logs carry, show the places read.
- **Machines:** QEMU TCG on the second machine, one copy-on-write overlay per reading. Bases: Windows 95 first release (`win95-rtm-first.img`) and NT 4.0 (`nt40-base.img`, SHA-256 `433B8135DE12E9E717A23C75768C57A5ADB09AB1049972FC24070D7CD7196010`).

## What was observed

| Leg | System | rdc-winwdm | Result |
|---|---|---|---|
| `t1` | Windows 95 first release | 1.2 | PASS, 19 of 19 checks: the plan shows "[x] Thunderbolt networking"; `rdcucmw.inf` and `rdcunetw.inf` in `INF\OTHER`, `rdcucm.sys` and `rdcunet.sys` in `SYSTEM32\DRIVERS`, and the record's SUM lines for both INFs after start 1; the xHCI controller started on `WINWDM.386` with `rdcuxhci.sys` after the restart; after the uninstall and its restart, none of those INFs or images is left |
| `r4` | Windows 95 first release | 1.2 | PASS, 17 of 17 checks (the install, the controller served after the restart, the uninstall and nothing left) |
| `j1t` | NT 4.0 | 1.2 | PASS, 47 of 47 checks: `/list` plans `rdcucm.sys` "copied ... hosted by rdc-winwdm as rdcucm"; `/thunderbolt /tbnet /yes` exit 0 with "[x] Thunderbolt networking"; `rdcucm.sys` and `rdcunet.sys` in `System32\drivers`, each the same bytes as the package's (FC, 5 of 5); `Drivers\rdcucm` and `Drivers\rdcunet` under `WDMHOST`, `rdcucm`'s `HardwareIds` those of `nt3-4\cm\rdcucmw.inf` and `nt3-4\cm\rdcucmf.inx`; the controller, its root hub and the keyboard on `rdcuxhci`; after `/uninstall` (exit 3) and the restart, no image, no `Drivers` key and nothing of the package left |
| `j1` | NT 4.0 | 1.2 | PASS, 41 of 41 checks |
| `j1t` | NT 4.0 | v1.3 test kit `89fda3a2` | PASS, 47 of 47 checks, as on 1.2 |
| `t1` | Windows 95 first release | v1.3 test kit `89fda3a2` (its `WINWDM.386` registered by the rig) | PASS, 19 of 19 checks, as on 1.2 |

Nothing was read of the networking adapter itself: QEMU here has no Thunderbolt or USB4 host, so the connection manager and the network adapter are installed and removed but not started. The traffic readings stay with task 19.1.

## Host checks

- `tests/run-host-tests.ps1`, every suite: exit 0 (`test_parts` 539 checks, `test_ext_w95w` 437, `test_ext_ntw` 633, `test_ntinst` 1538, `test_w95` 718, each with 0 failures).
- `tests/test-checks.ps1`, groups 14, 22 and 25 (`-Shard 15/100`, `23/100`, `26/100`): 85, 43 and 41 cases, all passed, among them "the cm\ folders, tools\rdcumark and the table check: a clean fixture" (the files in `95\cm\` and `nt3-4\cm\`), "the connection manager is in 95\cm\ and nt3-4\cm\, not loose in 95\ or nt3-4\", "the hosted networking pair goes to 95\cm\tbnet and nt3-4\cm\tbnet", "no USBDRV\network\95 folder is made" and the two cases where a missing networking image or INF stops the packaging.
- `scripts/check-text.ps1`, `check-lists.ps1` and `check-paths.ps1`: OK.
