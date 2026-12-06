# 0240 - Setup removes machine-wide UAS settings on uninstall

**State.** Agreed by the maintainer for the correction in
[issue 0085](../issues/0085-uninstall-leaves-uas-settings.md).

Keep a separate table of machine-wide values written by pinned class
driver INFs and absent from Setup's settings table. It starts with
RdcUsbUasMaxCommands, RdcUsbUasFixedTag and RdcUsbUasMaxPieceKB from
rdc-usb-function-drivers design record 0087, and later RdcUsbUasMaxRequestKB
(record 0089) and RdcUsbUasPerf (record 0095), which the 0.1.4.0 class INFs
also write there. Setup removes them by name
on uninstall, including builds without Thunderbolt networking. Use the
existing messages and failure handling for saved settings. Keep /list
read-only, keep the settings UI as it is, and remove the key only when
it is empty.

The host guard checks the class INFs in this tree and, when available,
the function-driver checkout's release INFs against both tables. A UAS
fixture covers the five settings with either checkout arrangement.
An engine host test exercises /list and deletion with those values
present. Repeat uninstall on the affected xHCI98 upgrade legs to
confirm the key is gone.
