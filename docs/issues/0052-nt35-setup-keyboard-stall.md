# 0052 - Windows NT 3.5 Setup stops accepting keys after the OEM driver loads

**State:** fixed on the branch. The keyboard probe was replaced in
`f96965fe`. Design record 0068, section 4.1, specifies the replacement.
The before and after guest readings are emulator readings.

## Seen

Windows NT 3.5 Workstation build 807 with an emulated ICH9 EHCI
controller, an NCR 53c810 adapter, a sole USB hard disk, a USB keyboard
and PS/2 input. With the earlier EHCI provider (SHA-256
`946540d6adbb557121ba3b7ccd22aad94888795c5dd97362760773192a5301fc`),
text-mode Setup accepted the OEM selection and returned to the
mass-storage summary listing both the NCR and RDC adapters. The guest
read PS/2 Enter and F3 make/break codes. The test also sent USB Enter.
The summary stayed on screen. Without the OEM driver, Enter advanced
to the expected no-hard-disk screen.

## Diagnosis

Execution breakpoints in the NT 3.5 guest showed Setup reading from
its trusted file object on `\Device\KeyboardClass0`. The boot piece's
presence probe made a separate CREATE on the same device through
`IoGetDeviceObjectPointer` with `FILE_READ_ATTRIBUTES`. The probe's
CLEANUP had trusted context 1 and took the trusted-cleanup branch.
At CLOSE the device-extension bytes had changed from `00 00` to
`00 01`. Setup's READ on its original file object then remained
pending. SETUPDD was waiting for the translated-key slot, which
stayed zero. Both keyboard routes feed the affected class device.

In stock NT 3.5 `KBDCLASS.SYS`, preferred addresses `104ee` through
`10536` mark the privileged open, `1035d` through `10374` set the
device-wide cleanup flag for that context, and `10838` through
`1092a` bypass normal read servicing while that flag is set. Stock
NT 3.51 checks for an existing trusted open at `105a8` through `105bf`
and skips device-wide cleanup for the second file at `103e1` through
`103e8`. The media and binary hashes are in
[the keyboard mapping record](../testing/ntboot-keyboard-map.md).
The NT 3.51 control with the old probe reached text-mode completion.

## Fix

The provider queries the volatile keyboard-class device mapping
without opening the live device. In the NT 3.5 EHCI Setup reading
with the fix, the adapter summary accepted Enter and the USB keyboard
opened the partition size prompt. See
[the keyboard mapping record](../testing/ntboot-keyboard-map.md)
for the build and both systems' Setup readings.
