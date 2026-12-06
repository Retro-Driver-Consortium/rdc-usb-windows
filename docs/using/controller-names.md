# Controller names

The Windows 95 and Windows NT 3.1 to 4.0 routes described here run on rdc-winwdm 1.2 from 0.1.4.0, with the limits listed in [Installing on Windows 95 and NT 3.1 to 4.0](install-winwdm.md#limits-inherited-from-rdc-winwdm-12).

The names Device Manager shows for the controllers this project's drivers run: the USB 3 controllers `rdcuxhci.sys` serves, by PCI vendor and device id; the Thunderbolt and USB4 host interfaces the connection manager serves; the USB 2.0 controllers `rdcuehci.sys` serves; and, on Windows 95 and NT 3.1 to 4.0, the controllers the older systems' INFs (`rdcuxhcw.inf`, `rdcuehcw.inf` and `rdcucmw.inf`) bind.

- **Windows 98 SE, ME, 2000 and 32-bit XP:** each controller in the table below has its own entry in `rdcuxhci.inf`, and Device Manager shows the name in the table's last column. Any other xHCI controller (PCI class `0C0330`) is "USB 3 Controller (RDC)".
- **64-bit XP and Server 2003, and Vista to 10:** the INFs (`rdcuxhci.inf`, and `rdcuxhci-amd64.inf` for 64-bit Windows) match xHCI controllers by their class alone, under the one name "USB 3 Controller (RDC)"; on Windows 8 to 10 a line for a single controller would outrank Windows' own xHCI driver. The installer gives each controller in the table a name in Device Manager that carries its product name after the install (task 11.5 of `docs/roadmap.md`), and takes the name away at the uninstall; a name the user or another program gave a controller is left as it is.
- **Windows 95 and NT 3.1 to 4.0, under rdc-winwdm:** the older systems' INF (`rdcuxhcw.inf`) carries the same ids and names as the table below.

The devices the driver creates beneath a controller are named "USB 3 Root Hub (RDC)", "USB Hub (RDC)", "USB 3 Hub (RDC)" and "USB Composite Device (RDC)".

The Thunderbolt and USB4 controllers belong to the connection manager, `rdcucm.sys`; their names are in the section below.

The table is the controllers `rdcuxhci.inf` names, with the names of its `[Strings]` section; the installer's own table of names (`src/installer/rdcu_inst_core.c`) lists the same controllers. The list of controllers comes from xHCI98 3.6.0.0 (snapshot, `docs/using/controller-names.md`), with this project's names.

| Controller | PCI ids | In Device Manager |
|---|---|---|
| AMD Navi 10 | `1002:7316` | USB 3 Controller (AMD Navi 10) (RDC) |
| AMD Krackan | `1022:1118`, `1022:111C`, `1022:111E`, `1022:1128` | USB 3 Controller (AMD Krackan) (RDC) |
| AMD Krackan2 USB 2 | `1022:1135` | USB 3 Controller (AMD Krackan2 USB 2) (RDC) |
| AMD Krackan2 | `1022:1138`, `1022:1139`, `1022:113A` | USB 3 Controller (AMD Krackan2) (RDC) |
| AMD Ariel | `1022:13ED`, `1022:13EE` | USB 3 Controller (AMD Ariel) (RDC) |
| AMD Family 17h | `1022:145C` | USB 3 Controller (AMD Family 17h) (RDC) |
| AMD Zeppelin | `1022:145F` | USB 3 Controller (AMD Zeppelin) (RDC) |
| AMD Starship | `1022:148C` | USB 3 Controller (AMD Starship) (RDC) |
| AMD Matisse | `1022:149C` | USB 3 Controller (AMD Matisse) (RDC) |
| AMD Strix | `1022:151A`, `1022:151B`, `1022:151E`, `1022:151F` | USB 3 Controller (AMD Strix) (RDC) |
| AMD Strix Halo | `1022:1587`, `1022:1588`, `1022:1589`, `1022:158B` | USB 3 Controller (AMD Strix Halo) (RDC) |
| AMD Raphael | `1022:15B6`, `1022:15B7` | USB 3 Controller (AMD Raphael) (RDC) |
| AMD Raphael USB 2 | `1022:15B8` | USB 3 Controller (AMD Raphael USB 2) (RDC) |
| AMD Phoenix2 | `1022:15BB`, `1022:15C2`, `1022:15C3` | USB 3 Controller (AMD Phoenix2) (RDC) |
| AMD FireFlight | `1022:15D4`, `1022:15D5` | USB 3 Controller (AMD FireFlight) (RDC) |
| AMD Rembrandt | `1022:15D6`, `1022:15D7`, `1022:161A`, `1022:161B`, `1022:161C`, `1022:161D`, `1022:161E`, `1022:161F` | USB 3 Controller (AMD Rembrandt) (RDC) |
| AMD Raven | `1022:15E0`, `1022:15E1` | USB 3 Controller (AMD Raven) (RDC) |
| AMD Raven2 | `1022:15E5` | USB 3 Controller (AMD Raven2) (RDC) |
| AMD Renoir/Cezanne | `1022:1639` | USB 3 Controller (AMD Renoir/Cezanne) (RDC) |
| AMD Van Gogh | `1022:163A`, `1022:163B` | USB 3 Controller (AMD Van Gogh) (RDC) |
| AMD X370 | `1022:43B9` | USB 3 Controller (AMD X370) (RDC) |
| AMD X399 | `1022:43BA` | USB 3 Controller (AMD X399) (RDC) |
| AMD 300 Series | `1022:43BB` | USB 3 Controller (AMD 300 Series) (RDC) |
| AMD A320 | `1022:43BC` | USB 3 Controller (AMD A320) (RDC) |
| AMD 400 Series | `1022:43D5` | USB 3 Controller (AMD 400 Series) (RDC) |
| AMD A520 | `1022:43EC` | USB 3 Controller (AMD A520) (RDC) |
| AMD 500 Series | `1022:43EE` | USB 3 Controller (AMD 500 Series) (RDC) |
| AMD 600 Series | `1022:43F7` | USB 3 Controller (AMD 600 Series) (RDC) |
| AMD A620 | `1022:43FA` | USB 3 Controller (AMD A620) (RDC) |
| AMD 800 Series | `1022:43FC`, `1022:43FD` | USB 3 Controller (AMD 800 Series) (RDC) |
| AMD FCH | `1022:7812`, `1022:7814`, `1022:7914` | USB 3 Controller (AMD FCH) (RDC) |
| NEC uPD720200 | `1033:0194` | USB 3 Controller (NEC uPD720200) (RDC) |
| TI TUSB73x0 | `104C:8241` | USB 3 Controller (TI TUSB73x0) (RDC) |
| NVIDIA TU102 | `10DE:1AD6` | USB 3 Controller (NVIDIA TU102) (RDC) |
| NVIDIA TU104 | `10DE:1AD8` | USB 3 Controller (NVIDIA TU104) (RDC) |
| NVIDIA TU106 | `10DE:1ADA` | USB 3 Controller (NVIDIA TU106) (RDC) |
| NVIDIA TU116 | `10DE:1AEC` | USB 3 Controller (NVIDIA TU116) (RDC) |
| VIA VL800/VL801 | `1106:3432` | USB 3 Controller (VIA VL800/VL801) (RDC) |
| VIA VL805/VL806 | `1106:3483` | USB 3 Controller (VIA VL805/VL806) (RDC) |
| VMware USB3 xHCI | `15AD:0778`, `15AD:0779` | USB 3 Controller (VMware USB3 xHCI) (RDC) |
| Renesas uPD720201 | `1912:0014` | USB 3 Controller (Renesas uPD720201) (RDC) |
| Renesas uPD720202 | `1912:0015` | USB 3 Controller (Renesas uPD720202) (RDC) |
| ASMedia ASM1040 | `1B21:1040` | USB 3 Controller (ASMedia ASM1040) (RDC) |
| ASMedia ASM1041 | `1B21:1041` | USB 3 Controller (ASMedia ASM1041) (RDC) |
| ASMedia ASM1042 | `1B21:1042` | USB 3 Controller (ASMedia ASM1042) (RDC) |
| ASMedia ASM1042A | `1B21:1142` | USB 3 Controller (ASMedia ASM1042A) (RDC) |
| ASMedia ASM1142 | `1B21:1242` | USB 3 Controller (ASMedia ASM1142) (RDC) |
| ASMedia ASM1143 | `1B21:1343` | USB 3 Controller (ASMedia ASM1143) (RDC) |
| ASMedia ASM2142 | `1B21:2142` | USB 3 Controller (ASMedia ASM2142) (RDC) |
| ASMedia ASM4242 | `1B21:2426` | USB 3 Controller (ASMedia ASM4242) (RDC) |
| ASMedia ASM3042 | `1B21:3042` | USB 3 Controller (ASMedia ASM3042) (RDC) |
| ASMedia ASM3142 | `1B21:3142` | USB 3 Controller (ASMedia ASM3142) (RDC) |
| ASMedia ASM3241 | `1B21:3241` | USB 3 Controller (ASMedia ASM3241) (RDC) |
| ASMedia ASM3242 | `1B21:3242` | USB 3 Controller (ASMedia ASM3242) (RDC) |
| Red Hat QEMU xHCI | `1B36:000D` | USB 3 Controller (Red Hat QEMU xHCI) (RDC) |
| Etron EJ168 | `1B6F:7023` | USB 3 Controller (Etron EJ168) (RDC) |
| Etron EJ188/EJ198 | `1B6F:7052` | USB 3 Controller (Etron EJ188/EJ198) (RDC) |
| Fresco Logic FL1000 | `1B73:1000` | USB 3 Controller (Fresco Logic FL1000) (RDC) |
| Fresco Logic FL1009 | `1B73:1009` | USB 3 Controller (Fresco Logic FL1009) (RDC) |
| Fresco Logic FL1100 | `1B73:1100` | USB 3 Controller (Fresco Logic FL1100) (RDC) |
| Fresco Logic FL1400 | `1B73:1400` | USB 3 Controller (Fresco Logic FL1400) (RDC) |
| Zhaoxin ZX-100 | `1D17:9202` | USB 3 Controller (Zhaoxin ZX-100) (RDC) |
| Zhaoxin ZX-200 | `1D17:9203` | USB 3 Controller (Zhaoxin ZX-200) (RDC) |
| Zhaoxin KX-6000 | `1D17:9204` | USB 3 Controller (Zhaoxin KX-6000) (RDC) |
| Zhaoxin KH-40000 | `1D17:9205` | USB 3 Controller (Zhaoxin KH-40000) (RDC) |
| Zhaoxin KH-50000 | `1D17:9207` | USB 3 Controller (Zhaoxin KH-50000) (RDC) |
| Intel 400 Series LP | `8086:02ED` | USB 3 Controller (Intel 400 Series LP) (RDC) |
| Intel 400 Series | `8086:06ED`, `8086:A3AF` | USB 3 Controller (Intel 400 Series) (RDC) |
| Intel Broxton | `8086:0AA8`, `8086:1AA8` | USB 3 Controller (Intel Broxton) (RDC) |
| Intel Goshen Ridge | `8086:0B27` | USB 3 Controller (Intel Goshen Ridge) (RDC) |
| Intel Bay Trail | `8086:0F35` | USB 3 Controller (Intel Bay Trail) (RDC) |
| Intel Maple Ridge | `8086:1135`, `8086:1138` | USB 3 Controller (Intel Maple Ridge) (RDC) |
| Intel Alpine Ridge | `8086:15B5`, `8086:15B6`, `8086:15C1`, `8086:15D4`, `8086:15DB` | USB 3 Controller (Intel Alpine Ridge) (RDC) |
| Intel Titan Ridge | `8086:15E9`, `8086:15EC`, `8086:15F0` | USB 3 Controller (Intel Titan Ridge) (RDC) |
| Intel Denverton | `8086:19D0` | USB 3 Controller (Intel Denverton) (RDC) |
| Intel 7 Series | `8086:1E31` | USB 3 Controller (Intel 7 Series) (RDC) |
| Intel Cherryview | `8086:22B5` | USB 3 Controller (Intel Cherryview) (RDC) |
| Intel Pentium Silver | `8086:31A8` | USB 3 Controller (Intel Pentium Silver) (RDC) |
| Intel Ice Lake-LP | `8086:34ED` | USB 3 Controller (Intel Ice Lake-LP) (RDC) |
| Intel 500 Series | `8086:43ED` | USB 3 Controller (Intel 500 Series) (RDC) |
| Intel Alder Lake | `8086:461E` | USB 3 Controller (Intel Alder Lake) (RDC) |
| Intel Alder Lake-N | `8086:464E`, `8086:54ED` | USB 3 Controller (Intel Alder Lake-N) (RDC) |
| Intel Elkhart Lake | `8086:4B7D` | USB 3 Controller (Intel Elkhart Lake) (RDC) |
| Intel Jasper Lake | `8086:4DED` | USB 3 Controller (Intel Jasper Lake) (RDC) |
| Intel Alder Lake PCH | `8086:51ED` | USB 3 Controller (Intel Alder Lake PCH) (RDC) |
| Intel Barlow Ridge | `8086:5782`, `8086:5785` | USB 3 Controller (Intel Barlow Ridge) (RDC) |
| Intel Apollo Lake | `8086:5AA8` | USB 3 Controller (Intel Apollo Lake) (RDC) |
| Intel Core Ultra 200 | `8086:777D`, `8086:7EC0`, `8086:A831`, `8086:A87D` | USB 3 Controller (Intel Core Ultra 200) (RDC) |
| Intel 700 Series | `8086:7A60` | USB 3 Controller (Intel 700 Series) (RDC) |
| Intel 600 Series | `8086:7AE0` | USB 3 Controller (Intel 600 Series) (RDC) |
| Intel Meteor Lake-P | `8086:7E7D` | USB 3 Controller (Intel Meteor Lake-P) (RDC) |
| Intel 800 Series | `8086:7F6E` | USB 3 Controller (Intel 800 Series) (RDC) |
| Intel Ice Lake | `8086:8A13` | USB 3 Controller (Intel Ice Lake) (RDC) |
| Intel 8 Series | `8086:8C31` | USB 3 Controller (Intel 8 Series) (RDC) |
| Intel 9 Series | `8086:8CB1` | USB 3 Controller (Intel 9 Series) (RDC) |
| Intel C610/X99 | `8086:8D31` | USB 3 Controller (Intel C610/X99) (RDC) |
| Intel Tiger Lake | `8086:9A13`, `8086:9A17` | USB 3 Controller (Intel Tiger Lake) (RDC) |
| Intel 8 Series LP | `8086:9C31` | USB 3 Controller (Intel 8 Series LP) (RDC) |
| Intel 9 Series LP | `8086:9CB1` | USB 3 Controller (Intel 9 Series LP) (RDC) |
| Intel 100 Series LP | `8086:9D2F` | USB 3 Controller (Intel 100 Series LP) (RDC) |
| Intel 300 Series LP | `8086:9DED` | USB 3 Controller (Intel 300 Series LP) (RDC) |
| Intel 500 Series LP | `8086:A0ED` | USB 3 Controller (Intel 500 Series LP) (RDC) |
| Intel 100 Series | `8086:A12F` | USB 3 Controller (Intel 100 Series) (RDC) |
| Intel C620 Series | `8086:A1AF`, `8086:A22F` | USB 3 Controller (Intel C620 Series) (RDC) |
| Intel 200 Series | `8086:A2AF` | USB 3 Controller (Intel 200 Series) (RDC) |
| Intel 300 Series | `8086:A36D` | USB 3 Controller (Intel 300 Series) (RDC) |
| Intel Raptor Lake | `8086:A71E` | USB 3 Controller (Intel Raptor Lake) (RDC) |

## The Thunderbolt and USB4 controllers

The names Device Manager shows for the Thunderbolt and USB4 host interfaces the connection manager runs, by PCI vendor and device id. Each controller in the table below has its own entry in `rdcucm.inf` (and `rdcucm-amd64.inf` for 64-bit Windows) on every system the connection manager installs on, and Device Manager shows the name in the table's last column; the installer gives them no name of its own. The two Thunderbolt 1 controllers have their entries on Vista and later alone. Any other USB4 host interface (PCI class `0C0340`) is "USB4 Router (RDC)".

The table is the controllers `rdcucm.inf` names, with the names of its `[Strings]` section; the installer's own table of names (`src/installer/rdcu_inst_core.c`) lists the same controllers.

| Controller | PCI ids | In Device Manager |
|---|---|---|
| Intel Light Ridge | `8086:1513` | TB1 Controller (Intel Light Ridge) (RDC) |
| Intel Cactus Ridge | `8086:1547` | TB1 Controller (Intel Cactus Ridge) (RDC) |
| Intel Falcon Ridge | `8086:156A`, `8086:156C` | TB2 Controller (Intel Falcon Ridge) (RDC) |
| Intel Alpine Ridge | `8086:1575`, `8086:1577`, `8086:15BF`, `8086:15D2`, `8086:15D9` | TB3 Controller (Intel Alpine Ridge) (RDC) |
| Intel Titan Ridge | `8086:15E8`, `8086:15EB` | TB3 Controller (Intel Titan Ridge) (RDC) |
| Intel Ice Lake | `8086:8A0D`, `8086:8A17` | TB3 Controller (Intel Ice Lake) (RDC) |
| AMD Krackan | `1022:1120`, `1022:1121` | USB4 Router (AMD Krackan) (RDC) |
| AMD Krackan2 | `1022:113B`, `1022:113C` | USB4 Router (AMD Krackan2) (RDC) |
| AMD Strix | `1022:151C`, `1022:151D` | USB4 Router (AMD Strix) (RDC) |
| AMD Strix Halo | `1022:158D`, `1022:158E` | USB4 Router (AMD Strix Halo) (RDC) |
| AMD Phoenix | `1022:15C4`, `1022:15C5` | USB4 Router (AMD Phoenix) (RDC) |
| AMD Rembrandt | `1022:162E`, `1022:162F` | USB4 Router (AMD Rembrandt) (RDC) |
| AMD Pink Sardine | `1022:1668`, `1022:1669` | USB4 Router (AMD Pink Sardine) (RDC) |
| ASMedia ASM4242 | `1B21:2425` | USB4 Router (ASMedia ASM4242) (RDC) |
| Intel Maple Ridge | `8086:1134`, `8086:1137` | USB4 Router (Intel Maple Ridge) (RDC) |
| Intel Alder Lake | `8086:463E`, `8086:466D` | USB4 Router (Intel Alder Lake) (RDC) |
| Intel Wildcat Lake | `8086:4D33` | USB4 Router (Intel Wildcat Lake) (RDC) |
| Intel Barlow Ridge | `8086:5781`, `8086:5784` | USB4 Router (Intel Barlow Ridge) (RDC) |
| Intel Meteor Lake | `8086:7EB2`, `8086:7EC2`, `8086:7EC3` | USB4 Router (Intel Meteor Lake) (RDC) |
| Intel Tiger Lake | `8086:9A1B`, `8086:9A1D`, `8086:9A1F`, `8086:9A21` | USB4 Router (Intel Tiger Lake) (RDC) |
| Intel Raptor Lake | `8086:A73E`, `8086:A76D` | USB4 Router (Intel Raptor Lake) (RDC) |
| Intel Lunar Lake | `8086:A833`, `8086:A834` | USB4 Router (Intel Lunar Lake) (RDC) |
| Intel Panther Lake | `8086:E333`, `8086:E334`, `8086:E433`, `8086:E434` | USB4 Router (Intel Panther Lake) (RDC) |

The PCI port filter's INF (`rdcucmf.inf`, and its 64-bit form) names the switch ports behind such a controller, not a host interface: "Thunderbolt PCI Bridge (RDC)" for the Thunderbolt 2 and 3 generations' ports, "USB4 PCI Bridge (RDC)" for the USB4 generation's, "USB4 PCI Bridge (ASMedia ASM4242) (RDC)" and "USB4 Switch Port (ASMedia ASM4242) (RDC)" for ASMedia's, and "PCI Bridge (RDC)" for the emulator's generic bridges.

On Windows 95 and NT 3.1 to 4.0 under rdc-winwdm, `rdcuxhcw.inf` and `rdcucmw.inf` carry the same ids and names as the two tables above; `rdcucmw.inf` leaves out the two Thunderbolt 1 controllers, as `rdcucm.inf` does before Vista.

## The USB 2.0 controller driver (approved names)

The names Device Manager shows for what `rdcuehci.sys` runs, on Windows 98 SE, ME, 2000 and 32-bit XP. The maintainers approved these names (roadmap question 30). `rdcuehci.inf` and the driver carry every row below.

| What | Name |
|---|---|
| The EHCI controller (PCI class `0C0320`, any vendor and device: the INF names the class alone) | USB 2.0 Enhanced Host Controller (RDC) |
| The root hub beneath it | USB 2.0 Root Hub (RDC) |
| The service (Windows 2000 and XP) | RDC USB 2.0 Enhanced Host Controller Driver |
| A hub beneath it | USB 2.0 Hub (RDC) |
| A composite device beneath it | USB Composite Device (RDC) |

The driver has no table of controllers by PCI id: every EHCI controller has the one name above. On 32-bit Vista and later the INF matches no controller, and Windows' own EHCI driver serves them. The companion USB 1.1 controllers (UHCI or OHCI) of each EHCI controller keep Windows' own drivers and names.

On Windows 95 and NT 3.1 to 4.0 under rdc-winwdm, the older-systems INF (`rdcuehcw.inf`) binds the UHCI, OHCI and EHCI controllers and their devices; the EHCI part keeps the names above, and the other two are these, also approved by the maintainers. The UHCI controllers are named by their PCI class alone, and so are the OHCI ones; the EHCI ones by class and, for Windows 95's PCI enumerator, by vendor and device id.

| What | Name |
|---|---|
| The UHCI controller (PCI class `0C0300`, any vendor and device) | USB Universal Host Controller (RDC) |
| The OHCI controller (PCI class `0C0310`, any vendor and device) | USB Open Host Controller (RDC) |
| The root hub beneath either | USB Root Hub (RDC) |
