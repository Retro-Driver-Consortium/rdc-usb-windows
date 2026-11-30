# 0013 - A second, never-ready CD letter on NT

**State:** open. An observation; the cause is not established. Not fixed.

## What was observed

`docs/testing/rdcu-nt-cd-refusals.md`: QEMU's usb-storage on an ISO (`media=cdrom`), the driver bound as a type 5 slot, the letter helper running. On NT 4.0 SP1 (UHCI and EHCI), with the image before and the one after rdc-usb-class-drivers `a5592e7`, two CD drive letters after logon: G: (`\Device\CdRom0`) and H: (`\Device\CdRom1`). The CD's volume is H:; a directory listing of G: answers "The device is not ready." at every reading. After the CD was pulled, H: was gone and G: stayed. On NT 3.51 the letter listing showed the same pair, but G: was never opened in a recorded reading (a first attempt to list it held the guest at a prompt; that attempt was not kept).

The guest was started with no CD drive of its own on the readings in that record, so whether G: is a device of the guest, a second class object the CD class driver made for the slot, or something the driver presents is not known. Nothing observed shows that both CD objects belong to the USB slot.

## Hypotheses

- A separate CD device of the guest (an emulated drive the guest has apart from the USB one).
- A duplicate class object for the one slot: the code that enumerates CD objects (`src/nt/rdcumon/devmap.c`, the loop over `\Device\CdRom0` to 15 at line 98) and the letter helper's rule for a CD that is not a slot's target (`src/nt/rdcumon/usbmon.c`, line 333) both depend on telling a slot's CD object from another; if the map misses one, the helper treats it as a local CD.

## What to capture next time

- The SCSI address (port, path, target, LUN, from `IOCTL_SCSI_GET_ADDRESS`) of `\Device\CdRom0` and `\Device\CdRom1`, and which of them `rdcuejct /list` ties to slot 0.
- The same listing on a guest with the driver not loaded, and with the driver loaded and no USB CD.
- The driver's log lines for the slot's creation and the SCSI port's inquiry answers for the four slots.
