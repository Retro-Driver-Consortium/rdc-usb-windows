# The 64-bit build on XP x64, Server 2003 x64 and Windows 8 x64

Readings of this project's 64-bit build, `rdcuxhci.sys` (amd64) with its `rdcuxhci.inf` (`src/wdm/rdcuxhci-amd64.inf` as built), on the three 64-bit systems of parity that `tests/guests/rdcu-nt/run_rdcu.py` had not read: Windows XP Professional x64 Edition SP2, Windows Server 2003 Standard x64 Edition and Windows 8 Pro x64 (roadmap task 8.5). Vista, 7, 8.1 and 10 x64 were read with the same scripts in `rdcuxhci-first-reading-nt-family.md`. Every reading here is an emulator reading, in QEMU, and single; nothing here was read on a real machine, and nothing here is described as tested.

## Answer

**The 64-bit package installed, loaded and served every device read on XP x64, Server 2003 x64 and Windows 8 x64, in both flavours.**

1. **XP x64 SP2 and Server 2003 x64 (NT 5.2):** the INF installed from `[Xhci.Dev.NTAMD64]` (models section `[XhciModels.NTamd64]`), the root hub from `[RootHub.Dev.NTAMD64]`; the controller and root hub started (problem code 0), the service `rdcuxhci` running; a USB keyboard, mouse and tablet worked, and a stick at SuperSpeed and at High Speed gave back a written file with a matching SHA-256; the restart and the uninstall phases ran to their end. `RdcUsbResumeKeepBot` was written 0 (on Windows 8 x64 too, in both flavours). The unsigned-driver policy was Ignore (set by the script at the set-up start, as on 32-bit XP; these systems have no test-signing mode), and Windows' log named the package's throwaway-signed catalog and image "will be installed (Policy=Ignore)".
2. **Windows 8 x64 (6.2.9200):** the INF installed from `[Xhci.Dev6.NTamd64]` over Microsoft's `usbxhci`, which ran the controller before; in the same start, about a minute after the install and with no restart between, the controller and the root hub `USB\RDCUXHCI_ROOT_HUB` (`[RootHub.Dev6.NTamd64]`) started; the catalog was taken as "signed with an Authenticode(tm) catalog from a trusted publisher" in test-signing mode (on in the image); the devices as above.
3. **The root hub on NT 5.2** was installed at the second try on both systems: Windows' own first install of it, the one it makes without a window, stopped with "#E358 ... blocked (server install). Error 1168: Element not found" and "#E122 Device install failed", and the Found New Hardware wizard it then opened, which the host walked with its defaults, installed it ("will be installed (Policy=Ignore)"), with the root hub started in the same start. Nothing was asked of the user beyond that wizard. Read on XP x64 and Server 2003 x64 in both flavours (one `#E358` line in each of the four install logs); not read on 32-bit XP in this record.
4. **Server 2003 x64 is read on the media held**, Standard x64 Edition, the first x64 release; the system reported "Service Pack 1" (WMI's `CSDVersion`) at 5.2.3790. Service Pack 2, which `test-plan.md` names, is not held (`media-and-kits.md`) and was not read.

## What was read

| Commit | This repository's `wt/next15` at `c50b9825` (`dev` `c3481506` with the profiles `xp64` and `864` added to `run_rdcu.py`), built on the second build host in a separate clone; rdc-usb-core at `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`, the commit `src/wdm/core.commit` names. The Server 2003 x64 readings ran `run_rdcu.py` at `bf924f8b`, which adds the profile `2003x64` and changes nothing else |
|---|---|
| Build | `scripts/build-wdm.ps1`, x86 and amd64, `qemu` and `release`: each exit 0. amd64 as built: `rdcuxhci.inf` `a67e5c6ffde855336c716be3abcd2d1c91752810263f0331e411d59bb5c52d0c` (both flavours), `rdcuxhci.sys` qemu `dc502014cfdb5ee4dafc83f288a6415ccc9ed98465b7ecb94643f5e2108dc20a`, release `bf2298a8e3eab14bded2fc15ae944560957e6d6547569fb3c171eef5e4ed276a` |
| Package | `tests/guests/rdcu-nt/make-package.ps1` per flavour, on the main build host (the second host's account could not make the throwaway certificate: `New-SelfSignedCertificate`, "Access is denied. 0x80070005"). The signed amd64 image: qemu `646d93c229d1d533b208829f260b4a7eb6f808f168c2532e426d9fa853608ea5`, release `d5de3a549f4e07aa4da327ac30086ac85ce2086204fd8e9955e868b3001b21b6`; catalogs qemu `777436959eea019321b8f016a1c0b097ea2cc0b6c1057b512362c6ba8997ca02`, release `49f63aadc4fb91a77faea733d30cae458ac02a8fcbf5fcc0c6a64db1a89e0902`. Each certificate deleted with its key by the script |
| Emulator | QEMU 11.1.0 (commit `e470268ff4`), TCG |
| Controller | `qemu-xhci`, `p2=4,p3=4`; `p3=0` for the High-Speed stick (phase 3), as `run_rdcu.py` runs it |
| Where | XP x64 on the second build host (its copy of the XP x64 base); Server 2003 x64 and Windows 8 x64 on the main build host, the only host that holds their bases |

**The guests.**

| Profile | Image | Machine |
|---|---|---|
| `xp64` | xHCI98's XP x64 SP2 image (`t27/winxp64-base.qcow2`, SHA-256 `68a3c6049d0407e80db9e7e8f10b7a61d0e8f5ce6206d43be79fe1290a799f13`), as `installer-first-installs-more-systems.md` used it | i440FX, `qemu64`, two processors, 2048 MB, `VGA`, IDE, as `tests/guests/installer/inst_run.py` runs it |
| `2003x64` | A base installed for this reading from `ws2003-std-x64-en.iso` (SHA-256 `86d26ed95ec1278198076c0b564f3753d549cf8a3dfed41d14f4c2b321d79b48`): text mode unattended by a `WINNT.SIF` on a floppy (no product key in it), the key typed into graphical Setup's key page from the maintainers' key list, never written; Administrator with autologon, US keyboard, no network, not activated; the Shutdown Event Tracker turned off by policy and Manage Your Server kept from logon; flattened, SHA-256 `170b8b31cd45f89bed19d0722daaa8abb8d5758337fed63a130b2bddc0db09f3`, kept beside this project's guests, never written after | i440FX, `qemu64`, two processors, 2048 MB, `VGA`, IDE |
| `864` | xHCI98's q35 base of Windows 8 Pro x64 (SHA-256 `14bed75e25ca3d104b9a523d7736883a356d25dd48cdd36919947dbeef0167f2`, its own record: test signing on, autologon) | as `8164`: q35, `qemu64,+3dnowprefetch`, two processors, 4096 MB, ICH9 AHCI, `qemu-xhci` behind a PCIe root port |

Phase 3's uninstall: `remove` on XP x64 and Server 2003 x64, `restore` (Microsoft's `usbxhci.inf` put back) on Windows 8 x64, as on 8.1 and 10.

## Per system and check

"Yes" is read working; "-" was not read. The stick's hash is the SHA-256 of the file the guest wrote, read back from the stick image on the host, against the file it copied.

| System | Flavour | INF install, section | Controller | Root hub | Names, provider, version | Keyboard | Mouse | Tablet | Stick SuperSpeed | Stick High Speed | 0xE9 trace | Restart, uninstall |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| XP x64 SP2 | qemu | yes, `Xhci.Dev.NTAMD64` (Have Disk) | started, code 0 | started (note 3 of the answer) | yes | yes | yes | yes | yes, D:, hash matches | yes, D:, hash matches | 1,246 lines in three starts, no error line | yes, yes |
| XP x64 SP2 | release | yes, the same | started, code 0 | started (note 3 of the answer) | yes | yes | yes | yes | yes, D:, hash matches | yes, D:, hash matches | - (no trace in this flavour) | yes, yes |
| Server 2003 x64 | qemu | yes, `Xhci.Dev.NTAMD64` (Have Disk) | started, code 0 | started (note 3 of the answer) | yes | yes | yes | yes | yes, E:, hash matches | yes, E:, hash matches | 1,244 lines in three starts, no error line | yes, yes |
| Server 2003 x64 | release | yes, the same | started, code 0 | started | yes | yes | yes | yes | yes, E:, hash matches | yes, E:, hash matches | - (no trace in this flavour) | yes, yes |
| 8 Pro x64 | qemu | yes, `Xhci.Dev6.NTamd64`, over Microsoft's `usbxhci` | started, code 0 | started | yes | yes | yes | yes | yes, E:, hash matches | yes, E:, hash matches | 1,275 lines in three starts, no error line | yes, yes |
| 8 Pro x64 | release | yes, the same | started, code 0 | started | yes | yes | yes | yes | yes, E:, hash matches | yes, E:, hash matches | - (no trace in this flavour) | yes, yes |

"No error line": the lines `result.json` lists as error-like are the driver's counter lines, each with the value 0 (for example "URBs refused - malformed=00000000"); none had another value. Windows 10's two refused URBs (`rdcuxhci-first-reading-nt-family.md`, note 7) were not seen on 8.

**The names Windows showed**: the controller "USB 3 Controller (RDC)", the root hub "USB 3 Root Hub (RDC)", manufacturer and provider "Retro Driver Consortium", `DriverVersion` 0.1.0.0; the service `rdcuxhci`, "USB 3 Controller Driver (RDC)", demand start (3), running (state 4).

**What the uninstall and the cleanup after it left**, read after phase 4 had deleted the services, images and package files that remained and phase 5 had restarted Windows, against the state before the install (`result.json`, `snap_diff`). After the uninstall's restart, before that cleanup, the stopped service and its image were still there. Then: on XP x64 and Server 2003 x64 the controller with no driver (problem 1), the service `rdcuxhci` and its image gone, and kept: `usbd.sys` (7,552 bytes; the INF copies it, as `installer-first-installs-more-systems.md` found on XP x64), the root hub's device node, not present, with its class key entry naming `oem0.inf`, and Windows' own HID and storage drivers the devices brought in. On Windows 8 x64 Microsoft's `usbxhci` back on the controller with problem 10 on `p3=0` (as on 8.1 and 10: `rdcuxhci-first-reading-nt-family.md`, note 8, its later reading), the root hub's device node not present with its class key entry, and `oem0.pnf`.

## Not read

- Installing either NT 5.2 system through the F6 floppy (task 8.3); Server 2003 x64 with Service Pack 2; Windows 8 x86; a cold start after the uninstall with the USB 3 ports present on 8.
- The root hub's install on NT 5.2 with no one to walk the wizard (an unattended install): note 3 says only that the wizard installed it.
- A real machine.

## Evidence

The readings' folders (not tracked): `result.json`, `host.log`, `serial-<start>.log`, `debugcon-<start>.log`, the guest's logs (`logs/`) and the screens of each. Run times: XP x64 qemu 1,048 s and release 1,070 s, Server 2003 x64 qemu 910 s and release 905 s, Windows 8 x64 qemu 1,413 s and release 1,490 s.
