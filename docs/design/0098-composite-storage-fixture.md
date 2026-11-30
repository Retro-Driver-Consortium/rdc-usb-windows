# 0098 - Composite storage and keyboard fixture

Status: Agreed.

Task 11.27 maintainer decision. This record covers the composite-storage
fixture for the NUSB matrix in record 0002 section 7.4. The other matrix
cases and Windows pass criteria are in record 0002.

## What it was written from

- QEMU 11.1.2, the `src/qemu` tree of [usb4-emu](https://github.com/yeokm1/usb4-emu),
  QEMU commit `7a1ff11a2c6bdc4f31e148b3c2d464b53c6550c4`. The
  usb4-emu repository's build instructions are at commit
  `043bd51623e1f1a4e2d343f44d0edd7358accced`.
- In that QEMU tree, `hw/usb/dev-storage-classic.c` supplies the BOT
  device, `hw/input/hid.c` supplies keyboard input, `ui/input.c`
  selects the input handler, and `tests/rdc/storejet.py` supplies qtest
  and OHCI helpers.
- USB 2.0 section 9.6.6 gives endpoint interval encoding. BOT 1.0
  sections 3 and 6 give the storage requests and transport. HID 1.11
  sections 6.2 and 7.2 give the HID descriptor and class requests.
  Appendices B.1 and E.6 give the keyboard report layout and descriptor
  bytes. Appendix F.3 specifies boot polling before Set_Idle, which is
  defined in section 7.2.4.

## What changes

Use a single USB 2.0 device with one serial and one configuration at Full
or High Speed. Interface 0 is SCSI transparent Bulk-Only storage on 81 IN
and 02 OUT. Interface 1 is a boot keyboard on 83 IN. Add
`hw/usb/dev-storage-kbd.c` and its Meson entry, using the classic storage
device as parent and QEMU's HID engine. The optional `display=ID` property
binds the keyboard to the QEMU console identified by that display device.
Display-targeted QMP input reaches the fixture keyboard while unbound input
can reach PS/2 for setup. With no property, the fixture keyboard uses
QEMU's ordinary unbound input routing. The Windows installer and driver
sources stay as they are. Extend `tests/rdc/storejet.py` so the composite
qtest can select its device and disk, add a VGA console, and send QMP
arguments. StoreJet keeps its defaults.

Keep the RDC-authored fixture patch and Windows install-tree copy fallback
under `tests/qemu/src/patches`. The fixture instructions convert scratch
copies to LF for the QEMU tree. These patches are the task 11.27
exception to the model-change rule in `docs/build-and-test.md`. The QEMU
tree, binary and firmware are external inputs.

## Order of work and readings

1. Apply the patches to the pinned QEMU base and build x86_64-softmmu
   using [the fixture instructions](../../tests/qemu/README.md).
2. Read both interfaces, single serial and keyboard report descriptor
   over Full Speed OHCI. Check BOT writes and reads against the backing
   file and read a key press and release in boot and report protocols.
   Repeat with a VGA console and display binding. Verify that unbound
   events produce PS/2 bytes while the USB transfer stays pending, and
   that display-targeted events complete it. Run both StoreJet
   self-tests against the rebuilt executable.
3. Check QMP attachment and removal through a High Speed xHCI port.
   This reads the reported port, speed, serial and capture header.
4. The Windows 98 SE leg will reuse the matrix backing disk and record
   binding, file comparison, host readback and input on the same device.
   Check that setup keys go through PS/2, that only the identified HID
   wizard receives the HID search keys, and that the test key reaches
   Windows through the display-bound fixture.
   Before sending the key, require the script process to own the foreground
   dialog and its child edit field to have focus. Match the InputBox title
   exactly, with or without the "VBScript: " prefix observed on Windows 98
   SE. The host gate test covers both captions and rejects unrelated or
   extended captions. The readiness marker and the evaluator's ordered
   checks for key delivery and script success stay the same.

## What is not decided

The High Speed descriptor and transfer reading can use a direct xHCI qtest
or a guest capture. A direct qtest is proposed for isolated coverage.
