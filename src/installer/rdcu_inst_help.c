/*
 * inst_help.c - the windowed installer's Help texts, one a page, and which
 * page opens which (design record 26 section 5.10; roadmap-usb4 task
 * 45.66; owner). Pure: no Windows call, so the host suite
 * test\test_inst.c links it with inst_core.c and checks every text and
 * route; the window (xhciwiz.c) links it too. The console front end does
 * not: its questions carry their own explanations.
 *
 * A file of its own, not in inst_core.c, which the tray tool, the mark
 * service and several host suites link: those images have no use for the
 * texts. C89, ASCII.
 */

#include <stddef.h>
#include "rdcu_inst_core.h"


/* One entry a topic, in INST_HELP_* order: the title after "Help: ", and
 * the text: a short paragraph a choice, starting with the page's label,
 * then what it does, then when to change it, the paragraphs (an intro
 * among them) apart by one empty line (owner). A text longer
 * than the window scrolls there. */
static const struct {
    int Topic;
    const char *Title;
    const char *Text;
} instHelpTexts[INST_HELP_COUNT] = {
    { INST_HELP_WELCOME, "Welcome",
      "The list shows each device this package has a driver for, its "
      "current driver, and what Setup will do. The note under it says what "
      "to do first if needed, such as finishing a hardware wizard Windows "
      "has open.\n\n"
      "Nothing is chosen on this page. Next continues; Cancel exits with "
      "nothing changed.\n\n"
      "The log file named above records what Setup reads and does. Keep it "
      "when you report a problem." },
    { INST_HELP_UWELCOME, "Uninstall",
      "Setup will remove all of this package's drivers, tools and "
      "records.\n\n"
      "The box: tick it once you have a keyboard/mouse that does not use "
      "these drivers (PS/2, a laptop's built-in one, or a USB controller "
      "run by another driver). When only the connection manager is "
      "removed: once all programs using Thunderbolt / USB4 devices are "
      "closed.\n\n"
      "Next shows what will be removed. Nothing is changed before Remove." },
    { INST_HELP_COMP, "Components",
      "RDC USB 3 driver: runs the USB 3 controllers listed on the Welcome "
      "page. Untick it to skip the USB 3 driver. Other component choices "
      "still apply.\n\n"
      "Replace another manufacturer's driver on USB 3 controllers: shown "
      "when another manufacturer's driver runs a USB 3 controller. Ticked, "
      "RDC USB replaces it there, one controller at a time; uninstalling "
      "gives the controller back.\n\n"
      "RDC USB 2.0 driver: runs eligible USB 2.0 (EHCI) controllers on "
      "Windows 98 SE, ME, 2000 before SP4 and 32-bit XP before SP1. It "
      "starts ticked where offered. It stays ticked if the RDC driver "
      "already runs a controller. The UHCI and OHCI companions stay on "
      "their drivers.\n\n"
      "USB Mass Storage drivers: on Windows 98 SE this box starts ticked "
      "when Setup can install rdcumsc.sys. If Setup finds signs of NUSB "
      "storage, the box starts unticked. Tick it to also install RDC's "
      "driver. Windows may keep NUSB's binding for drives it already "
      "knows.\n\n"
      "Thunderbolt / USB4 support: the connection manager. Tick it if "
      "this computer has such a port; the next page has its options.\n\n"
      "Start RDC USB Tree (tray icon) at login: the tool that lists USB "
      "devices and stops them for removal. It is installed either way.\n\n"
      "Notify me when a USB device can run faster: the USB Tree's "
      "notification for a device on a slower port than it supports.\n\n"
      "Replace the driver files Windows has stored for this package: "
      "available when Windows' driver store holds this version with "
      "different files. Ticked, that copy is replaced and the devices are "
      "installed again.\n\n"
      "Settings...: the USB settings.\n\n"
      "Change folder...: where the tools and Setup go.\n\n"
#ifdef RDCU_NOBOOT
      "USB boot will be available in release 2."
#else
      "Boot from USB: both choices start clear. When there is no room, "
      "the next page shows them under Show advanced settings."
#endif
    },
    { INST_HELP_TBT, "Thunderbolt and USB4",
      "Find Thunderbolt / USB4 controllers and devices placed above 4 GB: "
      "RDCUPFW.VXD on 98 SE and ME, RDCUPFW.SYS on 2000 to the 32-bit 8.1. "
      "At each start it closes the PCI bridge windows above "
      "4 GB this Windows cannot use, so the controllers and devices behind "
      "them are found. It changes nothing where there are none. Leave it "
      "ticked.\n\n"
      "NVMe drives behind Thunderbolt or USB4 need an NVMe driver; this "
      "package carries none.\n\n"
      "Connect PCIe devices automatically: each device plugged in is "
      "connected and can read and write this computer's memory. Only for "
      "devices you trust. Some controller firmware can control this "
      "instead.\n\n"
      "Do not connect PCIe devices: no new PCIe connection is made; a "
      "device may still work over USB. Connections made before Windows "
      "starts are kept unless RdcUsbCmPreOsCleanup is set.\n\n"
      "Change only takes effect after restart.\n\n"
      "Thunderbolt networking: network with another computer over a TB / "
      "USB4 cable, file sharing included. Ticked, the network adapter "
      "appears after restart; unticked later, it is removed after the next "
      "restart. Greyed when this package has no network driver for this "
      "Windows.\n\n"
      "Settings...: the Thunderbolt / USB4 settings." },
    { INST_HELP_SET_USB, "USB settings",
      "RdcUsbSilentInstall (98 SE and ME): installs hubs, keyboards, mice and "
      "Bulk-Only disks without the Add New Hardware wizard.\n\n"
      "RdcUsbIntelPortSwitch (Intel controllers with shared ports): moves the "
      "shared ports from EHCI controller to xHCI. Use 2 only if the release "
      "notes advise it.\n\n"
      "A greyed row is for another system or controller and cannot be "
      "changed here.\n\n"
      "More >: the next rows, when they do not all fit.\n\n"
      "Advanced...: the other USB settings, each explained.\n\n"
      "Only the settings you change are saved for all controllers, when "
      "you click Install. They take effect after restart.\n\n"
      "OK keeps your choices; Cancel discards them." },
    { INST_HELP_SET_TB, "Thunderbolt / USB4 settings",
      "RdcUsbCmMode: Thunderbolt / USB4 support, 1 automatic (default) or 0 "
      "off. Use 2 and 3 only if the release notes advise it. Change only "
      "takes effect after restart.\n\n"
      "RdcUsbCmSafeEject: 1 offers Safely Remove for devices behind a dock; 0 "
      "does not, and also removes the safe-removal mark service and its "
      "marks.\n\n"
      "RdcUsbCmAsm4242Structural (98 SE and ME, shown when Setup finds an "
      "ASMedia ASM4242 whose firmware it does not know): 1 sends the USB4 "
      "handover if the firmware's handover code matches a known build's. "
      "Without the handover the TB / USB4 ports do not work.\n\n"
      "Whether PCIe devices connect automatically is on the Thunderbolt / "
      "USB4 page.\n\n"
      "More >, when shown: the next rows.\n\n"
      "Advanced...: the other Thunderbolt / USB4 settings.\n\n"
      "Only the settings you change are saved for all controllers, when "
      "you click Install.\n\n"
      "OK keeps your choices; Cancel discards them." },
    { INST_HELP_ADV, "Advanced settings",
      "The settings not on the tab, one row each with its current value. "
      "Select a row to read what it does under the list, then choose its "
      "value under Setting.\n\n"
      "Only the settings you change are saved for all controllers, when "
      "you click Install. Change one only if the release notes or a "
      "problem report advise it.\n\n"
      "OK keeps your choices; Cancel discards them." },
    { INST_HELP_SUMMARY, "Summary",
      "What Install will do: the devices, components, settings saved and "
      "install folder, and what to know before you continue. Nothing has "
      "been changed yet.\n\n"
      "Back: change a choice.\n\n"
      "Install: make the changes.\n\n"
      "USB keyboards and mice on a controller whose driver changes stop "
      "working for a moment. Have a keyboard/mouse that uses alternative "
      "connections like PS/2." },
    { INST_HELP_USUMMARY, "Summary",
      "What Remove will remove: all of this package's drivers, tools and "
      "records. Nothing has been changed yet.\n\n"
      "Remove: make the changes.\n\n"
      "Cancel: exit with nothing changed." },
    { INST_HELP_PROGRESS, "Progress",
      "The steps as they run. Windows may open its own windows, such as "
      "Found New Hardware or a driver-signing question: answer them (Next, "
      "Yes or Continue, then Finish). Setup waits for them.\n\n"
      "Cancel stops at the next step; what was done is kept. While Setup "
      "waits for a Thunderbolt drive to reconnect, Cancel skips only that "
      "wait and Setup continues." },
    { INST_HELP_STEPS, "Steps left for you",
      "Devices Setup could not install by itself, each with the steps to "
      "follow after the restart.\n\n"
      "Save as text file...: saves the steps to read after the "
      "restart.\n\n"
      "Open Device Manager: where the steps are done." },
    { INST_HELP_FINISH, "Finish",
      "What was done, what is left, and where the log file is.\n\n"
      "Restart Windows now: Finish restarts Windows, and what was "
      "installed starts.\n\n"
      "Restart Windows later: to save your work or follow the steps first. "
      "Restart before using the devices." },
    { INST_HELP_FINISH_NONE, "Finish",
      "No changes were made, so no restart is needed. The last line above "
      "says why. Finish closes Setup." },
    { INST_HELP_UFINISH, "Finish",
      "What was removed, what is left, and where the log file is.\n\n"
      "Restart Windows now: Finish restarts Windows, and what was removed "
      "is gone.\n\n"
      "Restart Windows later: to save your work or follow the steps left "
      "first." },
    { INST_HELP_PROGRESS_9X, "Progress",
      "The steps as they run. Windows may open its own windows, such as the "
      "Add New Hardware Wizard: answer them (Next, then Finish). Setup "
      "waits for them.\n\n"
      "Cancel stops at the next step; what was done is kept. While Setup "
      "waits for a Thunderbolt drive to reconnect, Cancel skips only that "
      "wait and Setup continues." },
    /* Roadmap task 11.1 (design record 0002, section 9.5; a draft). */
    { INST_HELP_CLASS, "Basic, Class and Manufacturer drivers",
      "Setup copies all drivers for this Windows to the install folder. "
      "Only the ticked drivers are staged so Windows can install them automatically. "
      "For a manual installation, use Have Disk or Update Driver and browse "
      "to the driver's folder under USBDRV in the install folder.\n\n"
      "Basic drivers start selected where Windows needs the driver. "
      "Windows 8 and later use their own UAS driver. Class drivers start "
      "selected on a first install. Manufacturer drivers for devices Setup "
      "detects appear by name. The remaining manufacturer drivers are listed "
      "under Other manufacturer drivers, one box each; its box ticks or "
      "clears them all. Both start clear on a first install.\n\n"
      "Setup remembers earlier selections. Focus a box for its description "
      "and status. Scripts can use /basic, /class, /mfr, /drv:<id>, "
      "/nodrv:<id>, /allclass, /uas or /nouas." },
#ifdef RDCU_NOBOOT
    { INST_HELP_BOOT, "Boot from USB", "USB boot will be available in release 2." },
#else
    { INST_HELP_BOOT, "Boot from USB",
      "Choose Make this system bootable from a USB disk or Create a Setup "
      "driver disk. On this page, unticking Show advanced settings clears "
      "the operation and its target. Back and Next keep a visible choice.\n\n"
      "The converter displays the plan before asking you to continue. "
      "Keep the whole RDCUBAK directory and a separate way to start Windows. "
      "For recovery, start from that alternate path and use /restore.\n\n"
      "For a Setup driver disk, choose a target Windows, medium and "
      "destination. A folder copy may need a physical or virtual floppy for "
      "Setup. Supply matching Windows CD files for full x86 Setup media.\n\n"
      "/boot:convert [/bootctl:<BDF>], or /boot:disk with /bootsys, "
      "/bootmedia and /bootdst. The BDF is bb:dd.f or dddd:bb:dd.f. "
      "Choose folder media on Windows 98 SE or ME. /bootcd names the matching "
      "I386 folder on a host with the catalog, Setup and version APIs. "
      "/boot:none selects ordinary Setup. Use /list to see a plan or /yes "
      "for unattended consent." },
#endif
    { INST_HELP_COMP_95, "Components",
      "USB 1.1 and 2.0 controllers (UHCI, OHCI, EHCI): one box for the "
      "three, because one driver runs them. It starts ticked where they "
      "have no driver or the RDC driver. If another driver runs one, "
      "ticking the box replaces that driver.\n\n"
      "USB 3 controllers (xHCI): the same for the USB 3 driver.\n\n"
      "Unticking a box that starts ticked takes the RDC driver away from its "
      "controllers.\n\n"
      "Thunderbolt / USB4 support: the connection manager. Tick it if "
      "this computer has such a port.\n\n"
      "USB audio and MIDI: tick it to use USB sound cards, headsets and MIDI "
      "devices.\n\n"
      "USB Mass Storage drivers: USB sticks, disks, floppy drives and "
      "CD or DVD drives, also UAS drives and those in USB4 enclosures "
      "that connect over USB.\n\n"
      "USB serial ports: USB serial adapters, each as a COM port. USB "
      "printer: USB printers.\n\n"
      "These three start ticked. Untick one to leave its driver out; if "
      "it is installed, Setup removes it. Setup remembers this: an "
      "update does not bring the driver back. Tick the box to install "
      "it later.\n\n"
      "Without its driver such a device does not work. Windows 95 asks "
      "for a driver once when you plug it in. Click Next and Finish, or "
      "choose not to install a driver.\n\n"
      "Next shows the plan for these choices. Nothing is changed before "
      "Install." },
    { INST_HELP_COMP_NT, "Components",
      "UHCI, OHCI, EHCI and xHCI: the drivers for these USB "
      "controllers. Windows cannot list the controllers here, so all "
      "start ticked. UHCI, OHCI and EHCI act as one.\n\n"
      "Thunderbolt / USB4 support: the connection manager. Thunderbolt "
      "networking connects two computers through such a port.\n\n"
      "USB audio and MIDI: tick it to use USB sound cards, headsets and "
      "MIDI devices.\n\n"
      "USB Mass Storage drivers: USB sticks, disks, floppy drives and "
      "CD or DVD drives, also UAS drives and those in USB4 enclosures "
      "that connect over USB.\n\n"
      "USB serial ports: USB serial adapters, each as a COM port. USB "
      "printer: USB printers.\n\n"
      "These three start ticked. Untick one to leave its driver out; if "
      "it is installed, Setup removes it. Setup remembers this: an "
      "update does not bring the driver back. Tick the box to install "
      "it later.\n\n"
      "Without its driver such a device does not work, and Windows says "
      "nothing about it.\n\n"
      "Next shows the plan for these choices. Nothing is changed before "
      "Install." }
};

int inst_help_topic(int kind, int uninstall, int variant)
{
    switch (kind) {
    case INST_HK_WELCOME:
        return uninstall ? INST_HELP_UWELCOME : INST_HELP_WELCOME;
    case INST_HK_COMP:
        return variant == INST_CV_95 ? INST_HELP_COMP_95 :
               variant == INST_CV_NT ? INST_HELP_COMP_NT : INST_HELP_COMP;
    case INST_HK_TBT:
        return INST_HELP_TBT;
    case INST_HK_SET_USB:
        return INST_HELP_SET_USB;
    case INST_HK_SET_TB:
        return INST_HELP_SET_TB;
    case INST_HK_ADV:
        return INST_HELP_ADV;
    case INST_HK_SUMMARY:
        return uninstall ? INST_HELP_USUMMARY : INST_HELP_SUMMARY;
    case INST_HK_PROGRESS:
        /* Each system's own wizard named (98 SE and ME: the Add New
         * Hardware Wizard). */
        return variant == INST_PV_9X ? INST_HELP_PROGRESS_9X
                                     : INST_HELP_PROGRESS;
    case INST_HK_STEPS:
        return INST_HELP_STEPS;
    case INST_HK_CLASS:
        return INST_HELP_CLASS;
    case INST_HK_BOOT:
        return INST_HELP_BOOT;
    case INST_HK_FINISH:
        if (variant == INST_FV_NONE) {
            return INST_HELP_FINISH_NONE;
        }
        if (uninstall) {
            return INST_HELP_UFINISH;
        }
        return INST_HELP_FINISH;
    default:
        return -1;
    }
}

const char *inst_help_text(int topic)
{
    return topic >= 0 && topic < INST_HELP_COUNT ?
           instHelpTexts[topic].Text : "";
}

const char *inst_help_title(int topic)
{
    return topic >= 0 && topic < INST_HELP_COUNT ?
           instHelpTexts[topic].Title : "";
}
