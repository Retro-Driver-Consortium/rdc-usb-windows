# wdm/hlpr

`rdcuhlpr.sys`, the x86 helper of the USB 3 controller driver `rdcuxhci.sys`: a small kernel service of 32-bit Windows 2000 to 10 that hands `rdcuxhci.sys` the addresses of kernel routines its one x86 image cannot import. It arrived from the xHCI98 3.6.0.0 snapshot, its `src/hlpr` (`xhcihlpr.sys`), by `scripts/arrival-wdm` (design record 0001, section 7.1 and F5; roadmap task 6.2). It sits under `src/wdm` because `README.md` places xHCI98's `src/hlpr` there, with the driver it serves; it is a folder of its own because it is a second image with its own toolchain, as `src/hlpr` was beside xHCI98's `src`.

What follows was read from these paths in the xHCI98 3.6.0.0 snapshot: `src/hlpr/*`, `src/xhci_hlpr.c` and `.h`, `src/xhci98.inf`, `scripts/build-driver.cmd`, `scripts/check-helper-build.ps1`, `scripts/import-gate/xhcihlpr-imports.allow` and the `hlprx86` baselines, `test/test_msi.c`, and its design record `docs/contributing/design/18-msi-helper-x86.md`, sections 2, 8.1 and 15.

## Why a separate image

`rdcuxhci.sys` for x86 is one image for Windows 98 SE, ME and 32-bit Windows 2000 to 10, built with MSVC 6.0 and the Windows 2000 DDK, so it may import only what Windows 98's kernel exports: an image with an import the running kernel lacks is refused by the loader before its entry point runs. Three routines it needs on NT are not among them:

| Routine | Needed for | Exported by |
|---|---|---|
| `IoConnectInterruptEx`, `IoDisconnectInterruptEx` | A message-signalled interrupt (MSI or MSI-X), the operating system's own, on Vista and later | Vista and later only |
| `ExSetTimerResolution` | The finer system timer while a controller is polled (`RdcUsbPollFineTimer`, off by default) | Windows 2000 and later; not Windows 98 |
| `MmGetSystemRoutineAddress` | Finding any other routine by name: `rdcuxhci.sys`'s look for `ZwCreateKey` (the Intel port switchover's first-session guard, `HcdMsgNtFindRoutine` in `rdcu_hcd_msi86.c`), and the connection manager's x86 image, which also loads on 98 and ME | Windows 2000 and later; not Windows 98 |

The 64-bit image has no such limit (it loads on no Windows 98) and asks `MmGetSystemRoutineAddress` itself; it has no helper. So on 32-bit NT the helper, installed only there, takes the addresses and hands them over:

- **The timer service**, 2000 and later: `ExSetTimerResolution`, imported statically, so the value is what the loader wrote into the helper's import address table from the running kernel's exports.
- **The MSI service**, Vista and later: `IoConnectInterruptEx` and `IoDisconnectInterruptEx`, asked of `MmGetSystemRoutineAddress` with no version test before it, and kept only when both are found and differ. They are not imported, so the image still loads on 2000 and XP.
- **The routine service** (channel minor 1), 2000 and later: `ZwOpenKey` and `ZwClose` from the helper's imports, and every other name through `MmGetSystemRoutineAddress` (design record 0009, sections 13.1 and 13.2).

The routine lookup runs in the helper, which stays loaded for the boot; the addresses it answers are the kernel's own. The timer and MSI services still hand out the kernel's addresses directly. It creates one device object, `\Device\RdcuHelper`, secured to the system alone (`IoCreateDeviceSecure`, `SDDL_DEVOBJ_SYS_ALL`), opened only by a kernel-mode create with no trailing name; it answers one internal device control (`METHOD_NEITHER`, the block of `xhci_hlpr.h`, channel version 2, whose validation and fill are `XhciHlprAnswer` in `xhci_hlpr.c`), a close and a cleanup. It never pends an IRP, allocates no pool, touches no hardware, starts nothing and has no Unload routine.

The driver's end: at the resource-requirements filter and at each start on NT (and at the timer thread's look on 2000 and later), `rdcu_hcd_msi86.c` opens `\Device\RdcuHelper` and sends the query; `XhciHlprAccept` judges the answer (the channel, then each service on its own). Without the helper, or with a helper that answers no MSI service, the x86 driver on Vista and later strips the message-signalled configurations from the resources Windows offers and runs on the interrupt line, and the timer stays at the clock tick.

## Which systems load it

`rdcuxhci.inf` (32-bit) names it in the controller's NT sections and nowhere else: `[Xhci.Dev.NTx86]` (Windows 2000), `[Xhci.Dev5.NTx86]` (XP and later NT 5.x) and `[Xhci.Dev6.NTx86]` (Vista and later, 8.1 and 10 included), each with `XhciHlpr.CopyFiles` in its `CopyFiles` and `AddService=rdcuhlpr,,XhciHlpr.AddService` in its `.Services`. `[XhciHlpr.AddService]`: a kernel driver, boot start (`StartType` 0), `ErrorControl` 1, `%12%\rdcuhlpr.sys`, display name `XhciHlprSvcDesc`. Windows 98 SE and ME never get it; nor does the 64-bit INF. xHCI98's `xhci98.inf` names it in its `[Xhci.Dev.NTx86]` (2000 and XP together) and `[Xhci.Dev6.NTx86]`; the split of 2000 from XP here (maintainers: "Split 2000 from XP in the INF") gave XP the same lines in `[Xhci.Dev5.NTx86]`.

A boot-start service is not started by the install that adds it, so the helper is there from the next start. `[Xhci.Dev6.NTx86]` asks for a restart (`Reboot`) for that reason, MSI being what the helper brings there; 2000 and XP ask for none, and their controller runs as it would without the helper until the next start.

## How it is built

| | xHCI98 | Here |
|---|---|---|
| Source | `src/hlpr/hlpr_entry.c`, `xhcihlpr.rc`, `sources`, `makefile`; `src/xhci_hlpr.c` and `.h`, shared with the driver | `rdcu_hlpr_entry.c`, `rdcuhlpr.rc`, `sources`, `makefile` here; `xhci_hlpr.c` and `.h` in `src/wdm`, shared with the driver (from rdc-usb-core's `candidate/xhci98`, where they arrived first, since design record 0018) |
| Toolchain | WDK 7.1, `setenv <WDK> fre|chk x86 WXP no_oacr`, the libraries of `lib\wxp\i386`, `SUBSYSTEM_VERSION=5.00`, `/GS` on | The same |
| Flavours | release (`BUILD_ALT_DIR=fre`) and qemu (`chk_qemu`), as the driver's; the qemu flavour adds the injection value and nothing else | The same |
| Architectures | x86 alone: `sources` refuses any other | The same |
| Built by | `scripts/build-driver.cmd`, `:buildhlpr`, after each x86 flavour | `scripts/build-wdm.ps1`, after each x86 flavour, into `out\wdm\x86\<flavour>\rdcuhlpr.sys` beside `rdcuxhci.sys` and the INF that names it |
| Image held to the toolchain | `scripts/check-helper-build.ps1`: the build log's `BUILDMSG: _NT_TARGET_VERSION SET TO WINXP`, every library from `lib\wxp\i386` but `lib\crt\i386\safecrtnt.lib`, and the header's subsystem Native 5.00, section alignment 0x80 and a non-zero checksum | `scripts/check-helper-build.ps1`, the same rules, written anew |
| Imports | `scripts/import-gate/xhcihlpr-imports.allow`, profile `hlprx86`: each row resolved in the export tables of every kernel and HAL of Windows 2000 SP4, XP SP3, Vista SP2 and 7 SP1 x86; `IoConnectInterruptEx` and `IoDisconnectInterruptEx` denied | `scripts/imports/rdcuhlpr.sys-x86.allow`, its rows and their evidence as notes; the export tables are not read here (as for `rdcuxhci.sys`) |

The toolchain differs from the driver's because the helper loads on no Windows 98: none of the reasons that keep the x86 driver on MSVC 6.0 and the Windows 2000 DDK bind it, and WDK 7.1's own headers and `wdmsec.lib` stand where a hand-made import library would. WDK 7.1 has no Windows 2000 environment and, for a target it does not know, builds for Windows 7 without stopping, which no header field shows; hence the log's target line is read, and the subsystem version is stamped 5.00 so that no loader is asked about a later one.

## Its tests in xHCI98

- The channel's pure half, `xhci_hlpr.c` (both ends' validation, the answer and the acceptance), in xHCI98's host suite `test/test_msi.c`; it is `tests/host/test_msi.c` here since design record 0018, run by `tests/run-host-tests.ps1`.
- `check-helper-build.ps1`'s self-tests (a valid log and header accepted; a `wlh` library, a missing target line and each header field moved refused) and the import gate's.
- Guest readings in its design record 18, section 15.12, on QEMU: the helper on 2000 and XP (the service running after the next start, the timer service bound, MSI "not asked"); Driver Verifier on 2000; the injections (below) on 7 x86; MSI through the channel on Vista and 7 x86; updates, a downgrade and mixed versions; F6 text-mode Setup; the 98 SE and ME installs (no helper copied); the 64-bit package (no helper).

## What rests on MSI4NT or interrupt mode 4

Nothing in the helper's own files. Its routine service was designed in xHCI98 to serve interrupt mode 4 as well (record 18, section 15.16, "a design, not built"), but no code of mode 4 is in the helper or in its channel; the service is carried because the port switchover's `ZwCreateKey` look in `rdcu_hcd_msi86.c` and the connection manager use it. So no region of these files is cut (design record 0001, section 7.1: what rests on msi4nt is not carried; the operating system's own MSI on Vista and later is carried as xHCI98 handles it, the helper's part included).

## What changed on arrival

`src/wdm/ARRIVAL.tsv` holds each file's row. The snapshot evidence and the live SHA-256 checks are described in `docs/legal-provenance.md`:

- The names of design record 0001, section 6: `rdcuhlpr.sys`, the service `rdcuhlpr`, `\Device\RdcuHelper` (in `xhci_hlpr.h`), the flavour markers `RDCUXHCI_FLAVOUR_RELEASE` and `RDCUXHCI_FLAVOUR_QEMU` (the driver's, so one flavour check reads both images), the version string `"rdcuhlpr "` and the version 0.1.0.0 (`rdcu_version.h`), the file names by the `rdcu_` rule, the version resource's strings (approved, roadmap question 30).
- The test build's value `XhciHlprInject` is `RdcUsbQemuHlprInject` (as `XhciMsi86NoStrip` became `RdcUsbQemuMsi86NoStrip`), read by the qemu flavour alone from `HKLM\SYSTEM\CurrentControlSet\Services\rdcuhlpr\Parameters` (`docs/using/settings.md`). The release flavour reads no registry.
- A new class GUID for `IoCreateDeviceSecure`, `{58F40CAC-3CF6-438B-A844-8A8C3ABDE429}`, in place of xHCI98's, so that nothing xHCI98 leaves applies here (proposed, then decided: below).
- Decided (maintainers: "Accept all three"), put to them as: "The x86 helper driver rdcuhlpr.sys arrived in src/wdm/hlpr (xHCI98 had src/hlpr), with a new device class GUID {58F40CAC-3CF6-438B-A844-8A8C3ABDE429} and the test value named RdcUsbQemuHlprInject. Accept these?" The folder `src/wdm/hlpr`, the class GUID and the test value's name `RdcUsbQemuHlprInject` stand; the version resource's strings stay drafts (`docs/roadmap.md`, questions 30 and 42).

  The maintainers subsequently approved those version resource strings (roadmap question 30).
- The include and source paths: the build stages these files flat beside `src/include`'s headers and `xhci_hlpr.*` (the core's at the arrival, `src/wdm`'s since design record 0018).
- The comments that cite xHCI98's own tasks and records, rewritten with their reasons. The `#error` and `!ERROR` texts are code and arrived as they stand, as the driver's did.
