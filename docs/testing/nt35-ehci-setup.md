# NT 3.5 EHCI text-mode Setup

Design record 0002, question 2026. A single QEMU reading used NT 3.5
Workstation Setup and the ready EHCI driver disk, with the USB target
disk and keyboard attached to the same ICH9 EHCI controller.

NT 3.5 EHCI text-mode Setup fails; cause under repair. The attachment
check passed. Setup stayed at its recognized mass-storage list, which
showed the NCR PCI (53c810) adapter and the RDC USB drivers under
WINWDM. The partition prompt and text-mode completion checks failed.
A passing NT 3.5 reading is still owed.
