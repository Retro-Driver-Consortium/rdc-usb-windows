# 0062 - Windows 98 SE and ME, Setup cannot offer every staged driver folder to Windows because of the DevicePath limit

**State:** Open. Reported on 0.1.1.0. A fix is planned for the next release: one shared folder for the Windows 98 SE and ME function drivers, so that one `DevicePath` entry covers them, or devices installed directly by Setup's helper.

## Seen

On a real Windows 98 SE computer with 0.1.1.0, Setup reported that it could not install some devices because of the `DevicePath limit`, and told the user to point the hardware wizard at `C:\RDCUSB\USBDRV\video\98-me`.

## Cause

The Windows 98 SE and ME hardware wizard finds the staged offer folders through the `DevicePath` registry value. An overlong value can cause the wizard to miss drivers or stop responding. If adding a folder would take the value past 280 characters on 98 SE or 259 on ME, Setup leaves that folder out. The limits are `INST_9X_DEVICEPATH_MAX` and `INST_ME_DEVICEPATH_MAX` in `src/installer/rdcu_inst_core.h`, chosen by `inst_9x_devicepath_max` and checked by `inst_9x_devicepath_room`. Most offers are staged under `USBDRV\<kind>\98-me`. Experimental UAC1 uses `USBDRV\test\uac1\98-me`, and Setup excludes `USBDRV\storage\` from the staged offer folders it adds to `DevicePath`.

## Workaround

When Windows' Found New Hardware wizard asks for a driver, point it at the folder Setup names, such as `C:\RDCUSB\USBDRV\video\98-me`. Setup names the path under the install folder you chose.
