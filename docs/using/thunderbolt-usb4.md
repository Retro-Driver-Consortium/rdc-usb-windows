# Thunderbolt and USB4 devices

The Windows 95 and Windows NT 3.1 to 4.0 routes described here run under rdc-winwdm.

`rdcucm.sys` is the Thunderbolt and USB4 connection manager. It brings the devices behind a Thunderbolt or USB4 dock, enclosure or drive to Windows 98 SE, ME and Windows 2000 to 10 (x86 and x64). It is the function driver of each Thunderbolt or USB4 host interface, the upper filter of each tunnel bridge on 2000 to 10, and the child filter of a device behind an active tunnel. A fifth INF, `rdcucmw.inf`, packaged in `95\cm\` and `nt3-4\cm\`, installs it on Windows 95 and NT 3.1 to 4.0 under rdc-winwdm, in the older systems' form. Every `RdcUsb` value named below is on the settings page.

## Which computers and controllers are served

- Thunderbolt 2 and 3 controllers, and USB4 controllers while the computer's firmware runs its own connection manager. The firmware announces each device, and the driver approves it.
- A USB4 host whose firmware has no connection manager. The driver is the connection manager: it builds the PCI Express tunnel and, where the device has one, a USB3 tunnel beside it (`RdcUsbCmUsb3Tunnel`), and it bonds the link's two lanes (`RdcUsbCmLaneBonding`). Both are `1` by default.
- `RdcUsbCmMode` decides how the driver meets the controller: `0` off (the controller is bound and left alone); `1` automatic, the default; `2` an unlisted Intel controller driven as an Alpine Ridge, **at your own risk**; `3` the driver's own USB4 connection manager forced, **at your own risk**.

## The firmware

For firmware requirements, see [Installing with the Setup window](install.md#thunderbolt-and-usb4). The firmware decides which kind of host the driver meets: a Thunderbolt 2 or 3 controller, or a USB4 controller whose firmware runs its own connection manager, is served as that firmware presents its devices, and a USB4 host whose firmware has no connection manager is run by the driver's own.

`RdcUsbCmPreOsCleanup` says what the driver does with tunnels found at the start of Windows: `0` keeps every tunnel the driver can verify, `1` removes what it cannot verify, `2` removes them all. The INF writes `0`.

## Changing a value

The connection manager's values are `DWORD`s in the Thunderbolt or USB4 controller's driver key, unless their rows say otherwise; `RdcUsbCmTunnelBridge` is a string. They may also be set for every controller at once in `HKLM\System\CurrentControlSet\Services\RdcUsb`; a value there wins. The INF writes each value at its default only where it is missing, so a value you changed stays as you set it.

1. Open the controller's driver key, or `HKLM\System\CurrentControlSet\Services\RdcUsb`, and set the value.
2. Restart Windows, or disable and enable the controller in Device Manager. The values are read at each start of that controller.

The PCI-port filter's value and the mark service's two values are in their own keys, given on the settings page.

## Approving a device

`RdcUsbCmApprove` `1` approves every Thunderbolt or USB4 device, and `0` approves none. The INF writes `1`. Approval and the device's tunnel go together: the driver's status record reads an approved device as one whose tunnel exists, and the devices behind an approved dock or enclosure are then for Windows to find. A device that is not approved has no tunnel. With `RdcUsbCmMode` `0` the controller is left alone: the driver does no approval work, but it revokes no approval already given and closes no tunnel that the firmware or an earlier start built, so devices behind such a tunnel stay for Windows to find. Mode `0` is not a way to isolate the computer from them: an inert start or stop changes no tunnel or approval, and tunnels and approvals survive every stop (`src/wdm/cm/rdcu_cm_nhi.c`).

Under a firmware connection manager, `RdcUsbCmApproveTimeoutMs` is the wait for an approval's answer: `1000` to `60000` ms, `10000` by default.

## Safe removal

`RdcUsbCmSafeEject` `1` offers the devices behind a tunnel for safe removal, and `0` does not. The INF writes `1`. Where the offer is made depends on the system:

| System | Where a tunnelled device is offered for safe removal |
|---|---|
| 98 SE, ME | In the USB Tree and the script installer only |
| 2000 to 10 | By the connection manager itself; the mark service (below) keeps the child filter on a device across the device's driver rebuilds |

On 2000 to 10 the connection manager is also the child filter of a device newly reported behind an active tunnel bridge, and of a device named in the device's `LowerFilters` by the mark service.

On USB4, `RdcUsbCmInferAtStart` `1` lets the driver work out the port of a device already attached at the start, on a controller that does not say which port leads where, when one such device is attached and two readings agree, so that its safe removal closes its connection. `0`, the default, leaves the connection open until the device is unplugged.

## Standby and hibernation

1. Leave `RdcUsbCmSleepEntry` at its installed `1`. At standby and hibernation the Thunderbolt and USB4 devices are put to sleep in order, and their connections are built again afterwards.
2. On 2000 to 10, leave `RdcUsbCmWakePowerUp` at `1`, its default. A drive behind a tunnel, run by Stor98, that did not power up at a wake is powered up again once its tunnel is back; a drive another driver runs is left as it is.
3. On 7 to 10, leave `RdcUsbCmWakeOrder` at `0`, its default. At `1` a device behind a tunnel is powered up only after its controller at a wake.
4. A change is read at the controller's next start: restart Windows, or disable and enable the controller.

## The parts that work beside the driver

### The tunnel bridge filter

On 2000 to 10, `rdcucm.sys` is the upper filter of each tunnel bridge. `rdcucmf.inf` sets it as a device-specific `UpperFilters` entry on each tunnel bridge model; it is never used on 98 SE or ME, where a WDM driver on a bridge devnode breaks the bridge. `RdcUsbCmTunnelBridge` is `auto`, the driver finding the tunnel ports itself, or a comma-separated list of PCI bridges as `bb:dd.f` that replaces what it finds; an empty value is `auto`.

### XHCIPFW

`RDCUPFW.SYS`, x86 only, closes every PCI-to-PCI bridge's prefetchable window lying wholly above 4 GB before the PCI driver reads the bridges. On 2000 to 7 it does so at its own start, as a boot-start driver (service `rdcupfw`); on 8, 8.1 and 10 it is an upper filter of each PCI root bus (service `rdcupff`). On 98 SE and ME the same step is `RDCUPFW.VXD`, a static VxD that runs at `Sys_Critical_Init` and also frees the controller's IRQ where `RdcUsbPfwNhiLine` asks. That value, `1` by default, frees the IRQ of the Thunderbolt or USB4 controller and of its PCI port at each start, so that Windows starts them where the BIOS gave them an IRQ already in use; `0` leaves the BIOS's IRQ. The installer writes `1`. No INF installs either image; the installer does.

### The safe-removal mark service

`rdcumark`, a Win32 service on 2000 to 10, keeps the child filter on a device across the device's driver rebuilds; the child filter is what safe removal uses. Its images are `RDCUMARK.EXE` and `RDCUMK64.EXE`, and its log is `RDCUMARK.LOG`, which the uninstall removes with its folder. `RdcUsbMarkRestart` `1` restarts the stack of a device first plugged in while the service rebuilt its marks, so that the mark applies at once; `0` never does, and the device is listed after its next start. The installer writes `1`. `RdcUsbMarkLogBytes` is the largest size of the log in bytes; below `4096` is `4096`, and the default is `262144`.

## USB4 networking

Two computers joined by one Thunderbolt or USB4 cable share a network connection, in the frame format of Linux's Thunderbolt networking. Networking starts out off. When you turn it on, Setup writes `RdcUsbCmNet` `2` on Windows 95 for native-client mode and `1` on other systems to carry the network adapter's traffic. The controller's side is set by `RdcUsbCmNetPollMs` (`1` to `100` ms, `1` by default), `RdcUsbCmNetRxFrames` and `RdcUsbCmNetTxFrames` (`32` to `1024` buffers of 4 KB each, `128` each by default), `RdcUsbCmNetE2E` (`1` by default) and `RdcUsbCmNetInterrupt` (`1` by default).

On systems that use the NDIS 5 or NDIS 6 miniport (Windows 98 first edition through Windows 10), `RdcUsbNetMtu` in the adapter's driver key sets the largest IP packet (`1500` to `65522` bytes, `1500` by default). Raise it on both computers together.

USB4 and Thunderbolt networking is offered on Windows 98 first edition, Windows 95 and Windows NT 3.1 to 4.0 through each system's own NDIS. USB4 and Thunderbolt networking does not work on Windows 95 yet. USB4 and Thunderbolt networking does not work on Windows 98 first edition yet. On Windows NT 3.5 to 4.0, restart Windows after stopping the USB4 network adapter or adding it again. See the adapter installation and removal steps for [Windows 95](install-winwdm.md#usb4-networking-on-windows-95) and [Windows NT 3.1 to 4.0](install-winwdm.md#usb4-networking-on-windows-nt). Before moving to rdc-winwdm v1.4, remove v1.3 first with its own uninstaller.

Windows 95 uses rdcun95.sys. Windows NT 3.1 uses rdcun31.sys, and
Windows NT 3.5 to 4.0 uses rdcunet.sys. Windows 98 first edition uses
the 98-me rdcunet.sys image. Windows 98 SE to 7 uses rdcunet.sys,
and Windows 8, 8.1 and 10 use rdcunet6.sys.

### USB4 networking on Windows 98 first edition

1. Run Setup with `/thunderbolt /tbnet`. Setup uses the `98-me` network INF and image.
2. Restart Windows. If the Add New Hardware wizard opens, direct it to the install folder when asked for the driver.
3. To remove the adapter, run Setup with `/notbnet` and restart Windows.

## NVMe drives behind a tunnel

This project ships no NVMe driver of its own, and its installer neither bundles nor installs one. That is a deliberate narrowing of what xHCI98 does, which bundles Stor98. The driver the project points users to for a drive behind a tunnel is NVMENT, by the author of WINUSB and WINUSB 1.4, at https://github.com/ages2001/NVMENT; nothing of it is bundled or installed by this project. On Windows 95, 98 SE and ME, set `HOTPLUG=1` in NVMENT's `AdapterSettings`: at NVMENT's default on those systems, its once-a-second check for a disconnected drive is off, so a write in flight when the connection to the drive drops is not failed at once: NVMENT's own recovery can keep the processor busy for tens of seconds before the write fails. The recorded 98 SE reading is in `docs/testing/nvment-connection-manager.md` ("98 SE"). `HOTPLUG=1` bounds no more than that once-a-second check: a request in NVMENT's polling mode, the fallback for a tunnelled drive with no interrupt line, can keep the processor for up to 60 seconds with the check shut out, and NVMENT's reset of the controller, reached after a timed-out request or at a wake whose tunnel is not back, can take 30 seconds (`docs/testing/nvment-connection-manager.md`, "No notification"). The connection manager's wake power-up acts for drives run by Stor98. On Windows 98 SE and ME the start with no interrupt also serves drives bound to NVMEW9X.MPD, which it assumes can poll; RDC NVMe driver 3.5 or later is needed, and an older one may fail to start (Code 10) where the tunnel gives no interrupt. A driver written to read the state of the connection to a drive behind a tunnel can use the link-state channel (`link-state-channel.md`); it is off by default (`RdcUsbCmLinkState` `0`).

### First plug on Windows 98 SE and ME

The first time a Thunderbolt or USB4 device with PCI Express bridges of its own is plugged in, Windows 98 SE and ME open an Add New Hardware wizard for each "PCI standard PCI-to-PCI bridge" and may ask for a restart. Finish each wizard (a restart is not needed). On Windows 98 SE a PCI Express device behind the tunnel was read to get its memory address only once it has a driver of its own, so a device with no driver for 98 SE stays at problem 28 in Device Manager.

### Large requests to NVMENT on Windows 98 SE and ME

On Windows 98 SE and ME, NVMENT ships its speed layer as NVMENTVS.VXD and installs it through its own nvment9x.inf. Use the NVMENT package from rdc-nvmewin (branch rdc/changes) that includes the layer.
