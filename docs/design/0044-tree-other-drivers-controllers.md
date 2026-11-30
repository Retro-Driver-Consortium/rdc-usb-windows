# 0044. The USB Tree names the driver of a controller it does not run

**Status:** Agreed under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it.

**Roadmap task:** 12.8 (a controller another driver runs, another manufacturer's or the system's own, shown by this Tree as that driver's). Running beside xHCI98's Tree is not supported (side by side with xHCI98 is dropped), and is not changed here.

**Read at:** this repository's `c3481506`: `src/tree/rdcutree.c` (`ctrl_add`, `build_usb`'s controller rows, `details_of`'s `K_CTRL` case, `details_devnode`, `dn_read`), `src/tree/rdcu_tr_core.c` (`tr_ctrl_suffix`), `src/tree/rdcutree.rc` (the View menu), `src/tree/README.TXT` ("The window").

## 1. What is there

- **Which controllers the Tree lists.** It opens each controller's door (`RDCUXHC<n>` on NT, then `HCD<n>`, then on NT each interface of the host controller class) and asks it for its driver key; the device-tree node with that driver key is the controller's node (`ctrl_add`, `walk_find_driver`). A controller is this project's (`Ours`) where that node's driver is `rdcuxhci`. The others are listed too, under View > "Windows' own USB controllers", ticked by default (`TR_V_DEFAULT` holds `TR_V_WINUSB`).
- **What the driver is.** The device-tree walk reads each node's driver (`dn_read`): on 2000 and later the node's service (`CM_DRP_SERVICE`); on 98 SE and ME, from the node's driver key, `NTMPDriver` without its extension (a WDM driver, as `uhcd` for `uhcd.sys`), else `PortDriver` or `DevLoader`. The details' Device Manager entry prints it as "Driver:", and the provider as "Provider:" where Windows recorded one (`details_devnode`).
- **What a controller is called.** The tree's row: its description, two spaces, then `(rdcuxhci)` for this project's or `(Windows)` for every other, then the manufacturer and the PCI ids (`tr_ctrl_suffix`). The details' first line, and so the report's: "USB host controller (rdcuxhci)" or "USB host controller (Windows)". A controller another manufacturer's driver runs is called Windows', which it is not.

## 2. What changes

1. **The name in brackets** (Q1) is the driver that runs the controller: `rdcuxhci` for this project's, as now; for any other the driver the walk read for its node, the same text as its "Driver:" line, as `uhcd` for the UHCI on 98 SE and 2000, `usbuhci` on XP, and `usbehci` for the EHCI on 2000 and XP; and "driver not read" where the walk read none or the controller's node was not found. The tree's row and the details' first line both take it. The details' first line is written whole (`TR_FIT_WHOLE`), since a driver's name is a read value.
   - The pure half is `tr_ctrl_driver` in `rdcu_tr_core.c`, so the host suite `test_tr` reads it; `rdcutree.c` passes it the node's driver.
2. **The View menu item** (Q2): "&Other drivers' USB controllers" in place of "&Windows' own USB controllers", since it shows or hides every controller this project's driver does not run, whoever's driver that is. The flag, its default and its saved value stay as they are.
3. **The text:** the Tree's `README.TXT`, "The window", says what the name in brackets is and what the View item does.

## 3. What stays

- Which controllers are listed and how they are found; what the Tree does with a controller it does not run (no driver log or PCI configuration item under it, as before; `build_usb`); the details below the first line, the provider among them; the Settings window's "Watch Windows' own USB ports too", which is about ports, not about which controllers are shown.
- No setting, no import, no package file, no change to any driver.

## 4. Options considered

For the name: the provider's name where Windows recorded one ("Microsoft", or a manufacturer's), set aside in Q1: the provider is already in the details, a provider name can be long, and the driver's own name is what Device Manager's driver details and the Tree's own "(rdcuxhci)" show. Keeping "Windows": the task's text rules it out.

## 5. How it is tested

- **Host suite `test_tr`:** `tr_ctrl_driver` for this project's controller (with and without a driver read), Windows' own drivers on NT and on 98 SE, another manufacturer's driver by its own name, and none read.
- **The installer and Tree arrival check** (`scripts/arrival-installer/arrival.py check`): the changes as permitted regions of change set 0044, each with its reason; 0 differences. The arrival manifests' rows by `scripts/refresh-arrival-sha.ps1`.
- **The text check** and the Tree's own build step (x86 and amd64).
- **A guest reading** (emulator; `tests/guests/ctlown`): Windows XP SP3 and 2000 SP4 in QEMU with this project's driver on `qemu-xhci` and Windows' own drivers on QEMU's PIIX3 UHCI (`piix3-usb-uhci`) and its EHCI (`usb-ehci`), and 98 SE with the PIIX3 UHCI; `RDCUTR32 /report` lists each controller with its own driver's name in its row and in its details' first line, equal to its "Driver:" line, and none as Windows. A controller another manufacturer's driver runs is not read in a guest: QEMU emulates no controller whose maker's driver the images hold, so that case is the host suite's alone, and task 12.8 is not ticked on these readings alone (Q3).

## 6. Questions

Decided, each not by the maintainers' own choice but under their standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option taken, [an independent review] agreeing. The words in brackets stand in for a name in the instruction as given.

- **Q1. What a controller another driver runs is called** (roadmap question 1008). (a) Its driver's own name, as the device-tree walk read it, the details' "Driver:" text (`usbehci`, `uhcd`, a manufacturer's driver by its name), and "driver not read" where none was read. (b) "Windows" where the driver's provider is Microsoft, else the provider's name. (c) "Windows", as now. Recommended: (a). It is what the Tree already reads for every controller and prints below; it names a manufacturer's driver as that driver's on every system without a table of providers; and it matches "(rdcuxhci)" for this project's own.
- **Q2. The View menu item that shows them** (roadmap question 1009). (a) "&Other drivers' USB controllers". (b) "&Windows' own USB controllers", as it arrived. Recommended: (a). The item shows or hides every controller this project's driver does not run, a manufacturer's among them; the access key O is free in that menu.
- **Q3. Whether task 12.8 is ticked on the guest readings** (roadmap question 1010). (a) Not ticked: the guest readings cover the system's own drivers; another manufacturer's driver is read by the host suite alone until a guest or a machine runs one, and the task stays open. (b) Ticked, the host suite standing for the other manufacturer's case. Recommended: (a). The task's text names another manufacturer's driver, and a host suite is not a reading (`AGENTS.md`: "Nothing is described as tested that was not").
