# 0062 - Windows 98 SE and ME, Setup cannot offer every staged driver folder to Windows because of the DevicePath limit

External drivers removed in 0.1.2.0 (maintainers). See [design record 0137](../design/0137-single-release-download.md).

**State:** Fixed in 0.1.2.0. Reported on 0.1.1.0.

## Seen

On a real Windows 98 SE computer with 0.1.1.0, Setup reported that it could not install some devices because of the `DevicePath limit`, and told the user to point the hardware wizard at `C:\RDCUSB\USBDRV\video\98-me`.

## Cause

The Windows 98 SE and ME hardware wizard finds the staged offer folders through the `DevicePath` registry value. An overlong value can cause the wizard to miss drivers or stop responding. If adding a folder would take the value past 280 characters on 98 SE or 259 on ME, Setup leaves that folder out. The limits are `INST_9X_DEVICEPATH_MAX` and `INST_ME_DEVICEPATH_MAX` in `src/installer/rdcu_inst_core.h`, chosen by `inst_9x_devicepath_max` and checked by `inst_9x_devicepath_room`. In 0.1.1.0, most offers were staged under `USBDRV\<kind>\98-me`. Experimental UAC1 used `USBDRV\test\uac1\98-me`, and Setup excluded `USBDRV\storage\` from the flat copy and recorded the Realtek offer separately.

In 0.1.2.0, Setup uses one local folder, `USBDRV\98-ME`, for selected function-driver offers. It removes its old per-kind entries and puts the shared entry before the install root, which still holds controller INFs. Setup leaves the shared entry off if it exceeds the remaining space and tells you where to browse. The separate Realtek storage folder retains its own entry when selected.

An upgrade from 0.1.1.0 could also show every External drivers choice
unavailable. The preview counted earlier paths that Setup would remove.
It now accounts for those withdrawals and the shared function-driver
entry before checking each external folder. External packages retain their
own INF and media layout and still use a separate DevicePath slot per
staged folder.

With the default install folder, about four or five external packages
fit on Windows 98 SE and about four on ME, while a longer install path
fits fewer and the External drivers page names the folder in the
extracted download for each package that exceeds the limit.

## Workaround for 0.1.1.0

When Windows' Found New Hardware wizard asks for a driver, point it at the folder Setup names, such as `C:\RDCUSB\USBDRV\video\98-me`. Setup names the path under the install folder you chose.
