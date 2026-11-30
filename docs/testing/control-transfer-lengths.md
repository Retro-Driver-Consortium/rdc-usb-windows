# Control-transfer lengths: Windows' own USB stacks, rdcuehci.sys and rdcuxhci.sys

Asked by the maintainers on roadmap question 640 (what `rdcuehci.sys` should do with a control transfer above 20,416 bytes until rdc-usb-core's fix; design record 0021, rdc-usb-core's record 0055 on its branch `wt/ctlsplit`): "What about other OS under than XP? Will a test be useful?" `AGENTS.md` allows a driver here to refuse only what the system's own stack is shown to refuse, so this reads which lengths each system's own stack takes. It decides nothing; the maintainers answered the question on it (maintainers: "Refuse above 20,416 (Recommended)"; the roadmap has the question as put), and the bound is built ("With question 640's bound" below; every other section is of the driver before it).

Every reading here is an emulator reading, under TCG, in a local QEMU altered to carry such transfers, and each is single. Nothing was read on real hardware.

## Answer

**Windows 98 SE, ME, 2000 SP3, 2000 SP4 and XP SP3 each refuse, with their own USB stack, every control transfer read above 4,096 bytes on the default pipe, on every controller and speed read, with `USBD_STATUS_INVALID_PARAMETER` (80000300h) and `STATUS_INVALID_PARAMETER`, and nothing of it reaches the device; 4,096 bytes are carried.** So does NUSB 3.3's EHCI stack on 98 SE, which is not Windows' own there. On XP SP3 this holds at high speed on `usbehci` too, where the page that rdc-usb-core's record 0055, section 4.1, and design record 0021 cite gives 64 KB; the reading found 4,096.

`rdcuehci.sys` carried every length read to 20,416, with the data right both ways; above it the defect is there (below). `rdcuxhci.sys` carried every length to 65,535.

## Windows' own stacks

Lengths read: 64, 2,048, 4,096, 4,097, 8,192, 16,384, 20,416, 20,417, 32,767, 32,768, 65,472 and 65,535 bytes, IN and OUT, as `URB_FUNCTION_VENDOR_DEVICE` (V) and as `URB_FUNCTION_CONTROL_TRANSFER` (C). "Carried": success, the count the length, every byte right in the client's buffer (IN) or at the device (OUT). "Refused": 80000300h with C000000Dh, the IN buffer untouched, no SETUP seen by the device. IN and OUT are the same in every row.

| System | Controller, speed | V: 64 to 4,096 | V: 4,097 to 65,535 (nine lengths) | C: 64 to 4,096 | C: 4,097 to 65,535 |
|---|---|---|---|---|---|
| 98 SE | UHCI, full | Carried | Refused | (1) | (1) |
| 98 SE | OHCI, full | Carried | Refused | (1) | (1) |
| 98 SE with NUSB 3.3 | UHCI, full | Carried | Refused | (1) | (1) |
| 98 SE with NUSB 3.3 | NUSB's EHCI driver, high (**not Windows' own**) | Carried | Refused | Carried | Refused |
| 98 SE with NUSB 3.3 | NUSB's EHCI driver, full behind a high-speed hub (**not Windows' own**) | Carried | Refused | Carried | Refused |
| ME | UHCI, full | Carried | Refused | (1) | (1) |
| ME | OHCI, full | Carried | Refused | (1) | (1) |
| 2000 SP3 | UHCI, full | Carried | Refused | (1) | (1) |
| 2000 SP3 | OHCI, full | Carried | Refused | (1) | (1) |
| 2000 SP4 | UHCI, full | Carried | Refused | (1) | (1) |
| 2000 SP4 | OHCI, full | Carried | Refused | (1) | (1) |
| 2000 SP4 | `usbehci`, high | Carried | Refused | Carried | Refused |
| 2000 SP4 | `usbehci`, full behind a high-speed hub | Carried | Refused | Carried | Refused |
| XP SP3 | UHCI, full | Carried | Refused | Carried | Refused |
| XP SP3 | OHCI, full | Carried | Refused | Carried | Refused |
| XP SP3 | `usbehci`, high | Carried | Refused | Carried | Refused |
| XP SP3 | `usbehci`, full behind a high-speed hub | Carried | Refused | Carried | Refused |

(1) Refused at every length, 64 bytes included, with `USBD_STATUS_INVALID_PIPE_HANDLE` (80000600h) and C000009Ch: those stacks did not take the default-pipe flag, which the Windows 2000 DDK does not name. It says nothing of lengths.

98 SE and ME have no EHCI driver of Windows' own, and 2000 SP3 as installed has none: high speed there can only be another's driver.

The refusal's `TransferBufferLength` was left as sent, except V on OHCI on 98 SE, ME and 2000, where it was 0.

## rdcuehci.sys

The release image of `dev` `8e2a026`, on 98 SE and on 2000 SP4 (there in `usbehci`'s place), on QEMU's `usb-ehci`: high speed (H) and full speed behind a high-speed hub (F). Both systems gave the same where both were read.

| Length | Read | What happened |
|---|---|---|
| 64 to 20,416 (seven lengths), IN and OUT | V and C: 98 SE H and F, 2000 SP4 F. V: 2000 SP4 H (C there at 64 and 8,192) | Carried |
| 20,417, IN (V) | 98 SE H, 2000 SP4 H | The emulated controller stopped ("cpage out of range (5)", "processing error - resetting ehci HC"). The request ended `USBD_STATUS_DEVICE_GONE` (C0007000h), C000000Eh, count 0, the buffer untouched; the device and everything after it on that controller gone until the next start |
| 32,767, IN (V) | 2000 SP4 H | The same end |
| 32,768, IN (V, C) | 98 SE H and F, 2000 SP4 H and F | `USBD_STATUS_STALL_PID` (C0000004h), C0000001h, **count 32,768, the client's buffer overwritten with bytes the device did not send for this request**: zeros, or earlier requests' bytes (below) |
| 32,768, OUT (V, C) | The same four | The same status and count; the device took the transfer as unfinished and checked none of it. The next request worked |
| 40,000, IN (V, C) | The same four | The same status, count 40,000: the first 7,232 bytes (40,000 less 32,768) the device's, the rest zeros or earlier requests' bytes |
| 40,000, OUT (V, C) | The same four | As 32,768 OUT |
| 65,472, IN (V) | 98 SE H, 2000 SP4 H | The controller stopped, as at 20,417 |
| 65,535, IN and OUT (V, C) | 98 SE H, 2000 SP4 H | Refused by the driver: 80000300h, C000000Dh, the buffer untouched |

After a controller stop the rest of that start's table is no reading of its lengths (the device is gone), so OUT at 20,417, 32,767 and 65,472 was not read.

**Earlier requests' bytes.** Each transfer's pattern carries its own seed, so a byte's origin shows.

- 32,768 IN, first in its run: 98 SE H, 20,257 bytes were of the OUT of 20,416 of the run before; F, on both systems, 20,258 were of the OUT of 20,416 earlier in the same run. 2000 SP4 H: 32,616 zeros, 24 other bytes.
- 32,768 IN, the second in its run: H, on both systems, 32,512 bytes were of the OUT of 32,768 before it, which the device had not taken; F, 20,256 of the OUT of 20,416.
- 40,000 IN: H, on both systems, 952 and 954 bytes of the OUT of 8,192 before it; F, 25,336 and 25,337 of the OUT of 32,768.

This is design record 0021's reading of the code (its section 2), met in a guest, with one difference: where it expects a transfer that completes with a wrong count, the model device stalled the STATUS stage of a data stage cut short, so every one of these ended in an error status, with the count and the bytes as above. A device that takes the STATUS early was not read.

What a real controller does at 20,417 to 32,767 and above 53,184 is not shown: the stop is this emulator's answer to a qTD beyond its five pages.

## With question 640's bound

`rdcuehci.sys` as `Control` (`src/wdm/ehci/usbdi.c`) now ends a data stage above 20,416 bytes, on the same test: 98 SE and 2000 SP4, thirteen lengths (the twelve above and 40,000), IN and OUT, V and C; every row is an emulator reading, single.

| System, driver | Speed | 64 to 20,416 (seven lengths) | 20,417, 32,767, 32,768, 40,000, 65,472, 65,535 |
|---|---|---|---|
| 98 SE, release | High | Carried | Refused |
| 98 SE, release | Full behind a high-speed hub | Carried | Refused |
| 2000 SP4 (in `usbehci`'s place), release | High | Carried | Refused |
| 2000 SP4, release | Full behind a high-speed hub | Carried | Refused |
| 2000 SP4, qemu flavour | High | Carried | Refused, with the log line for each but 65,535: "control transfer of 20417 bytes refused, 20416 at most" and so on, 20 of them, one a request (65,535 is refused by the older check, with no line) |

"Carried" and "Refused" are as above: 80000300h with C000000Dh, the count as sent, no byte of the IN buffer changed, no SETUP of it at the device (the emulator's log holds none above 20,416). The 64-byte IN after each request succeeded every time, so the device was there throughout; no byte past a buffer changed; the emulated controller did not stop. The stop at 20,417, the buffers overwritten from 32,768 on and the gone device of the section above were not seen.

Also read, not a reading of the driver: 2000 SP4 with the EHCI alone stopped twice (C000026Ch, `usbhub20.sys` not found: in its first session, after the message box that says so, and at the next start) before anything of this project's was installed; with UHCI and OHCI beside it, Windows put that file in place. ME, 2000 SP3 and XP were not read with the bound.

| What was run | |
|---|---|
| `rdcuehci.sys` | Branch `wt/i640` from `dev` `8d9c4ef`, rdc-usb-core at `86e0fd7e8b15f0a006f8fc1913b2141853daa9ff`; release `ded1df24a723183f0a40dab509d3cd8360e707cd55aca1abcf727d5dc89286c7`, qemu `dce9fdeeab84b7685c98a0c7107b70bdaabd3fa4f5e94e84f644615d946c98d9` |
| QEMU | Build 3 of the table below |
| `ctllen.sys` | The source as it was before the changes of "The test driver afterwards", built again, `200c2e23731bc9ece2767e4a3f1242b869eee42a0ab8ab9ac2095778d214e2d1` |
| Images | 98 SE and 2000 SP4 of the table below, only read |

## On record 0055

`rdcuehci.sys` on rdc-usb-core `46435a5`, whose EHCI cuts a control data stage into up to four qTDs (its record 0055), with question 640's refusal out (branch `wt/ehcipin`): the same test, thirteen lengths, IN and OUT, V and C. Every row is an emulator reading, single.

| System, driver | Speed | 64 to 65,472 (twelve lengths) | 65,535 |
|---|---|---|---|
| 98 SE, release | High | Carried | Refused, as before (the older cap) |
| 98 SE, release | Full behind a high-speed hub | Carried | Refused, as before (the older cap) |
| 2000 SP4 (in `usbehci`'s place), release | High | Carried | Refused, as before (the older cap) |
| 2000 SP4 (in `usbehci`'s place), release | Full behind a high-speed hub | Carried | Refused, as before (the older cap) |

"Carried" and "Refused" are as above: every byte right in the client's buffer (IN) or at the device (OUT), or 80000300h with C000000Dh. The lengths of the defect, 20,417, 32,767, 32,768, 40,000 and 65,472, are among those carried. The 64-byte IN after each request succeeded every time; no byte past a buffer changed; the emulated controller did not stop. A real controller was not read.

| What was run | |
|---|---|
| `rdcuehci.sys` | Release, `a9718c596632db2f47981ca0c5515aaed067aa52a30cb723a330d149ecdc4c66` |
| `ctllen.sys` | The same source as for the section above, built, `c7bd1ea785970a75cdef61a464d0bd4a12ab2139a5b583c7c6658f56220bde93` |
| QEMU and images | As for the section above |

## rdcuxhci.sys

The test build (qemu flavour) of `dev` `8e2a026` on XP SP3, `qemu-xhci`, high speed: all twelve lengths to 65,535, IN and OUT, V and C, carried, every byte right. Full speed and the other systems were not read.

## What it means for question 640, per system

Not a decision.

- **98 SE, ME.** Windows' own stack (full speed; none at high speed) refuses above 4,096, and NUSB's EHCI on 98 SE does too. A refusal in `rdcuehci.sys` above 20,416 would refuse nothing these readings found the system's own stack to take.
- **2000 SP3.** The same: no EHCI driver of its own, 4,096 at full speed.
- **2000 SP4, XP SP3.** Their own `usbehci` refuses above 4,096 at high speed and at full speed behind a hub: the same.
- **2000's first release, SP1 and SP2, XP's first release, SP1 and SP2:** not read. Nothing here shows them different, and nothing shows them the same.
- **The status.** What these stacks give, 80000300h with C000000Dh, is what `Control` gives above 65,472 bytes: a client refused there has the answer Windows' own stack gives it at 4,097.
- **The options.** Option (a), a refusal of exactly what one qTD cannot hold, meets the rule on every system read. Option (b), nothing changed, leaves the client's buffer overwritten with other requests' bytes, read on two systems. A refusal from 4,097 would match the systems too, but nothing needs it: `rdcuehci.sys` carries 4,097 to 20,416 correctly, and `rdcuxhci.sys` to 65,535.
- **The fix in the core** (rdc-usb-core's record 0055) is then for clients that send more than Windows' own stack takes on these systems; nothing read here sends one.

Limits of it: the default pipe, vendor requests, a `TransferBuffer` (no MDL), control packets of 64 bytes, one device. A control endpoint other than 0, class and standard requests, low speed, and Windows XP x64, Vista and later were not read; `rdcuehci.sys` is for 98 SE, ME and 32-bit 2000 and XP.

## What was run

| | |
|---|---|
| This repository | Branch `wt/ctllen` from `dev` `8e2a026`; the test driver and script are `tests/guests/ctllen` |
| `rdcuehci.sys` | `scripts\build-ehci.ps1`, rdc-usb-core at `e5884efead15b013e20e94f3b7219b78c3628567` (`src/wdm/ehci/core.commit`), release, SHA-256 `d4396c3958d22cc32578bcf332b3078d1ced6ecf7e9948cbc94bd10e180166a0` |
| `rdcuxhci.sys` | `scripts\build-wdm.ps1 -Arch x86 -Flavour qemu`, rdc-usb-core at `2f08e065b253547b8f9eef3db1e9f0f5e7a9d155`, whose files staged are those of `src/wdm/core.commit` (the build's own check), SHA-256 `1bdb1f550ba3e367855887cfc5da94184e9ee7c4c7c18a5759fb421845d59831`; `rdcuhlpr.sys` `f42d34c2638eb9067c9183abf17adfa2a584b471c43ed157aef6a6b3241948ae` |
| QEMU | 11.1.2 with the hub and EHCI work of `ehci-split-hs-hub.md` (its source at `4cb9ba4e02e8cc6f5c7138c474d29ad5c129331c`, a local commit) and the changes `tests/guests/ctllen/README.md` describes. Three builds: 1, without the OHCI limit's change and `mask`, `640d512cfef96b046d412857f06ab389289a0140e1e4e688efd57019eac5e6a9`; 2, with the OHCI change, `8c85e85383c2e139bcba96243ba4f0afe0780364de7c0ae43d550b23bc9035f4`; 3, with `mask` too, `346e31d69de755dd59e6562f48b972b40aad9a3885224c5b7181a4555deb2de8` |
| `ctllen.sys` | The table's twelve lengths, `b809aeeeecf28e1d0203db8034efadec35806241f1050a45866b49f3b5f5a1f7`, and that source built again for 2000 SP3, `434f6d888dcdef364e350f38cd1bf86bde34e434806d503089d68ee8b272347d`; with the mask, `751216146bedff2205fbe2f4aea852831572ce1a8623c3a74b60ec24d3e6e6a5`; with 40,000 added, as tracked, `89f1e32d9c54fbe8e4899219ee3aeb7d294af94dd5029d1ffac1ff1ca82712a8` |

| Guest | Image, only read, through a qcow2 overlay deleted after | SHA-256 |
|---|---|---|
| 98 SE | `w98se-nonusb.qcow2` (`ehci-base-images.md`) | `4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9` |
| 98 SE, NUSB 3.3 | xHCI98's `vm/t26/win98-clean.qcow2` | `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee` |
| ME | xHCI98's `vm/t37me/winme-stock-base.qcow2` | `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` |
| 2000 SP3 | `w2k-sp3.qcow2` (`ehci-base-images.md`) | `48b7a4c3dcc327a28b410d799de1d7dd221d485ed9e687121c3bac9732cc677c` |
| 2000 SP4 | xHCI98's `vm/t26/win2k-clean.qcow2` | `6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df` |
| XP SP3 | xHCI98's `vm/t28pre/winxp-base.qcow2` | `533887683b6f368cfb6fe5a198b305a6d709ec97f5d3e524ccdffbab01ad236d` |

Build 1 gave the UHCI rows but 2000 SP3's, NUSB's rows and XP's high-speed row; build 2 the OHCI rows, 2000 SP3's, 2000 SP4's `usbehci` rows, XP's row behind the hub and 2000 SP4's first `rdcuehci.sys` table (64 to 20,417); build 3 the rest. The controllers were `piix3-usb-uhci`, `pci-ohci`, `usb-ehci` (no companion) and `qemu-xhci` (`p2=4,p3=0`), the device plugged on one after another. The controllers' drivers on 98 SE came from the system's own files. The driver files' versions in the guests were not read; the systems and service packs are the images' records'.

## What was set aside

- A first `ctllen.sys` (`42ca7e8c2a1411f1e1b604888c9b1874cf0890f9dad45a233cc5255fbeaa7f54`) hung in its select-configuration request on 98 SE, ME, 2000 SP4 and XP, the test's own fault (the request ran past its one interface); the overlays were made again.
- OHCI on QEMU build 1: an OUT of 2,048 bytes stopped the emulated controller (`tests/guests/ctllen/README.md`), the request stuck on 98 SE, ME and 2000 SP4 and cancelled on XP. Read again on build 2.
- ME started with the EHCI added to the machine, for `rdcuehci.sys`: an error screen at the start (0E at 016F:DFF62170), before any driver of this project's was installed, then a hardware-found box that did not end. `rdcuehci.sys` was not read on ME.
- 2000 SP3: "msgina.dll failed to load" (question 235's message) at about a dozen starts of five overlays; the one start that reached the logon box gave the rows above. `rdcuehci.sys` was not read there.

## The test driver afterwards

After the readings the test driver was changed, for its own end and not for what it sends: a request stuck in the select-configuration step stops the run and keeps its memory; a removal waits for the thread's end (2000 and later, on the thread's object; 98 and ME, on the event the thread sets last); the image is never unloaded; the output byte goes through `WRITE_PORT_UCHAR` and no inline assembly is left. So the tracked driver is no longer the `89f1e32d...` of the table above but `267a1790d68bc4c1423e84bc460cf6d3a22fc2f93c594eaf143cc05160f2202f` (one build; the link's time stamp makes each build's hash its own).

Read again with it, 98 SE alone (the same base, a new overlay), QEMU build 3, single: the UHCI and OHCI tables to 65,535 gave the same status, count and data as the first readings in every row (one untouched buffer's `good` differed by one, since a transfer's number, which is its seed, is another one with 40,000 in the table), and 40,000 was refused like its neighbours; the device was unplugged after each table and once during a run and plugged again, with no fault. No reading of this record changes. The wait on the thread's object (2000, XP) and the stuck path were not run.

On the way there, on 98 SE: a removal that waited on the ended thread's referenced object (`KeWaitForSingleObject`) stopped Windows with a fatal exception 0E at 0028:C00312F7, and one that waited on its kept handle (`ZwWaitForSingleObject`) at 0028:C0031A5A, single each, the device unplugged after the table had ended. `src/wdm/rdcu_hcd_ctl.c` records the first (at 0028:C00312EE).
