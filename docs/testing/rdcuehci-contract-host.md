# rdcuehci.sys on rdc-usb-core's host contract

Branch `wt/step9` moves `rdcuehci.sys` (`src/wdm/ehci`) from rdc-usb-core's interim seam to its host contract (`src/include/rdcuhost.h`), the step 9 of rdc-usb-core's design record 0056: `rdcu_ehci_os.c` onto the contract's services (`RdcuSvc*`), `rdcu_ehci_pnp.c` onto its entries (`RdcuCtlCreate` to `RdcuCtlDestroy`, the deferred and work entries on the worker), `usbdi.c` and the tree onto the device layer (P1 to P6, `RDCU_XFER`) and its presentation upcalls, the door onto `RdcuDevControl`; `src/wdm/ehci/core.commit` moved from rdc-usb-core `46435a5` to `b8eb202`, the core with record 0056's step 7's rest. Questions 1352 to 1359 record what the contract leaves to the host. Host-only: nothing here was read in a guest, and no reading is made by this branch.

## What was run

| Check | Result |
|---|---|
| `scripts/build-ehci.ps1 -CoreDir <rdc-usb-core at b8eb202>`, both flavours, MSVC 6.0 and the Windows 2000 DDK | release `rdcuehci.sys` 191,181 bytes, qemu 192,845 bytes, 0 compiler or linker warning lines each |
| `scripts/check-imports.ps1` on each image | release 68 imports, qemu 72, each in `scripts/imports/rdcuehci.sys-x86.allow`, every row registered by Windows 98 first edition and answered under rdc-winwdm |
| The arrival check of `usbdi.c` (`scripts/arrival-nt/arrival.py check`, plan `ehci-usbnt.json`) | 22,803 code tokens compared, 130 permitted regions, 0 differences |
| `tests/run-host-tests.ps1 -CoreDir <rdc-usb-core at b8eb202>`, MSVC 6.0 (the amd64 legs with WDK 7.1) | 68 suites, every one 0 failures; `test_ehci` 1,941 checks; run at the branch's first commit; the fixes after it changed no file a suite but `test_ehci` builds or reads |
| `test_ehci` with GCC 32-bit under WSL, after those fixes too | 1,941 checks, 0 failures |
| 25 altered copies of the pure parts this branch adds (`rdcu_ehci_pure.c`: the clock's resolution, the start's table of settings, `RdcUsbDisableControllers` by type, the strings made ASCII and their language, the speeds and the statuses), `test_ehci` built against each with GCC 32-bit | each fails: 1 or 2 failures each |
| `scripts/check-text.ps1` | 1,314 files, ASCII with CRLF endings |
| `scripts/check-lists.ps1` | 33 ticked tasks, every summary sentence agrees |
| `scripts/check-settings.ps1` | 214 settings; the exemption row of `RdcUsbAmdSmbusRev` in `src/wdm/ehci` removed, since the host now gives it by its index of the contract's table and reads no name |

The kernel-side code (the services, the lifecycle, the worker, the device layer's rows, the port reset's upcalls) has no host suite: it needs the kernel, and is read in a guest only. What the build and the import check hold of it: it compiles with no warning against the core's contract build (`RDCU_ON_CONTRACT`), and every service the core's units call is defined by this host, or the link would fail.

## Not read

- No guest: the driver on 98 SE, ME, 2000 or XP, a device through the device layer, a hub, a composite device, the port reset, the suspend and resume, a controller's stop, the door's answers. On the interim seam a stick, a keyboard, a mouse, a hub and the standby were read (`rdcuehci-device-layer.md`, `rdcuehci-pin-46435a5.md`); the door was never read in a guest (`rdcuehci-user-mode-door.md`); nothing on the contract.
- The UHCI and OHCI cores on NT 3.1 to 4.0 and Windows 95 under rdc-winwdm.
- A hub with no device presented below it, which has no devnode on the contract (question 1353).
- The door's multiple-TT answer is the host's own: `rdcu_ehci_tree.c` sets `HubMtt` from the hub's descriptor and the setting `RDCU_SET_HUB_MULTI_TT`, not from the core's `USB_DEV.HubMtt`. Where the core's `HubSelectTt` (`src/common/usbhub.c` at the pinned core) falls back to single-TT, its alternate 1 missing or refused, the door still reports multiple. `RDCU_DEV_INFO` at the pinned core does not carry the core's value; a core change to carry it, and this host's copy of it, are for the pair's next step.
