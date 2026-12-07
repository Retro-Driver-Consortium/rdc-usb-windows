# Stock Windows compatible ids of QEMU USB devices

Design record [0251](../design/0251-whole-device-compatible-ids.md), sections 2 and 6. Emulator readings, not hardware: QEMU emulated devices plugged one at a time into Windows' own host controller and hub, with no rdc driver loaded, and the ordered hardware and compatible ids read from the registry's `Enum\USB` key after each plug. Each cell is a single reading.

Systems: 98 SE 4.10.2222 without NUSB, Me 4.90.3000, 2000 SP4 and XP SP3. Controllers: PIIX3 UHCI on all four; on 2000 and XP also an ICH9 EHCI with its UHCI companions. 98 SE and Me have no stock EHCI driver, so a high-speed-only device was not reachable there.

Ids below are written in one case for reading, each prefixed `USB\`; the systems differ only in letter case (98 SE and Me capitals, 2000 and XP mixed case with lower-case hex digits). Only the compatible ids are shown; the hardware ids are `USB\VID_vvvv&PID_pppp&REV_rrrr` and `USB\VID_vvvv&PID_pppp`, except for the two 2000 high-speed hubs, whose hardware ids carry `HUB_` before `VID` as the table says. A child's shorter ids (`Class_01&SubClass_nn`, `Class_01`) are left out. Each cell is one reading per controller kind.

## Compatible ids by device

| Device (device descriptor, first interface) | 98 SE | Me | 2000 SP4 | XP SP3 |
|---|---|---|---|---|
| `usb-net`, two configurations (02/00/00; RNDIS 02/02/FF first) | `Class_02&SubClass_02&Prot_FF`, `Class_02&SubClass_02`, `Class_02` | the same | the same | the same |
| CDC ACM with IAD, one configuration (EF/02/01; 02/02/00) | composite: `DevClass_00&SubClass_00&Prot_00`, `DevClass_00&SubClass_00`, `DevClass_00`, `COMPOSITE` | whole: `Class_02&SubClass_02&Prot_00`, `Class_02&SubClass_02`, `Class_02` | whole, as Me | composite, as 98 SE |
| class-00 audio (00/00/00; audio control and streaming) | composite, `MI_00` child `Class_01&SubClass_01&Prot_00` | composite, `MI_00` child as 98 SE | composite | composite |
| uac1 (00/00/00) | composite, `MI_00` child as above | composite, `MI_00` child as above | composite | composite, `MI_00` child as above |
| uac2 (EF/02/01, high speed only), EHCI | not reachable | not reachable | whole: `Class_01&SubClass_01&Prot_20`, `Class_01&SubClass_01`, `Class_01` | composite, `MI_00` child `Class_01&SubClass_00&Prot_20` |
| UAC3 BADD (EF/02/01, high speed only), EHCI | not reachable | not reachable | whole: `Class_01&SubClass_01&Prot_30`, `Class_01&SubClass_01`, `Class_01` | not captured |
| hub, full speed, no TT (09/00/00) | `Class_09&SubClass_00&Prot_00`, `Class_09&SubClass_00`, `Class_09` | the same | the same | the same |
| hub, single TT (09/00/01, interface protocol 00), EHCI | not reachable | not reachable | hardware `HUB_VID_0409&PID_55AB&REV_0200`; compatible `HubClass&SubClass_00&Prot_00`, `HubClass&SubClass_00`, `HubClass` | `Class_09&SubClass_00&Prot_00`, `Class_09&SubClass_00`, `Class_09` |
| hub, multi-TT (09/00/02, interface protocol 01), EHCI | not reachable | not reachable | hardware `HUB_VID_0409&PID_55AC&REV_0200`; compatible `HubClass&SubClass_00&Prot_01`, `HubClass&SubClass_00`, `HubClass` | `Class_09&SubClass_00&Prot_01`, `Class_09&SubClass_00`, `Class_09` |

"Composite" means the compatible ids end in `USB\COMPOSITE` and the device is named by `DevClass_00`. Where a composite's generic driver started, `MI_nn` children appeared; where it did not (a wizard left cancelled), none was recorded, so the table does not claim children for those cells.

The 2000 and XP readings over UHCI and over EHCI agreed for every device read on both.

## The first-interface rule for non-composites

Every non-composite device read except the two 2000 high-speed hubs, which that system names by a hub scheme of its own (`HubClass`, in the table), (usb-net, CDC ACM on Me and 2000, a vendor-class FF serial bridge, a vendor-class FF MIDI device, a mass storage stick, hubs, HID keyboard and mouse) was named from the first interface of configuration index 0, never from a nonzero device-class triple: usb-net's device descriptor is 02/00/00, the ACM board's EF/02/01 and the hubs' 09/00/01 and 09/00/02, and none of those appeared in the ids. The stick (device 00/00/00, interface 08/06/50) was `Class_08&SubClass_06&Prot_50` on all four systems.

## What this confirms for record 0251

`usb-net` with two configurations is kept whole on all four systems, with the first interface's CDC ids (`Class_02&SubClass_02&Prot_FF` and the shorter two), as record 0251 does for the NT family. 98 SE and Me name it the same way. Record 0251 leaves the drivers' ids on those two systems on the base rule (the device descriptor's triple when its class is nonzero), so there the stock names and the drivers' ids differ; that is recorded here, not changed.

## Known difference, recorded as a limit

A single-configuration CDC ACM board with an interface association (device EF/02/01) is composite under XP and 98 SE, but kept whole by 2000 and Me (`Class_02&SubClass_02&Prot_00`). `rdcuehci.sys` on the NT family calls such a board composite (`USB\COMPOSITE`) on 2000 as well, so on 2000 the driver and the stock stack differ for it. This is recorded as a limit of the readings; nothing is changed by it.

## Not captured

- 98 SE and Me on EHCI: no stock driver.
- OHCI: not read.
- A device of class FF or 08 over a storage interface: stock QEMU cannot present a storage device with a nonzero device class. The one real example found is a phone whose device descriptor is 08/06/50 beside an interface 08/06/50.
- usb-braille: it needs a backend and never enumerated.
- A second two-configuration device: `usb-net` is the only QEMU model with two configurations.
- UAC3 BADD on XP: not read.
