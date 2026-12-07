/*
 * rdcu_usbid.h - the class triple of a whole CDC device's compatible ids, the
 * pure half shared by rdcuxhci.sys (rdcu_hcd_pdo.c) and rdcuehci.sys
 * (src/wdm/ehci/usbdi.c, built by path).
 *
 * Both bus drivers give a device they present whole the USB\Class_ ids of
 * its device descriptor's triple when bDeviceClass is nonzero. Windows'
 * own hub on 2000 and XP gave QEMU's usb-net, whose device descriptor says
 * 02/00/00 and whose configuration index 0 begins with the RNDIS control
 * interface 02/02/FF, the ids of that interface (rdc-usb-function-drivers'
 * INF readings; design record 0251). So for a device of class 02 on the NT
 * family the triple is its first interface's; every other class, and every
 * device on Windows 98 SE and ME, where no reading of the stock hub is
 * held, keeps the drivers' base ids.
 *
 * The rule applies only to a sound device: a device descriptor of 18 bytes
 * and type 1 with class 02 and one configuration or more, and configuration
 * index 0 whole - a header of 9 bytes or more and type 2 that fits both the
 * bytes read and wTotalLength, a descriptor chain that ends exactly at
 * wTotalLength (each bLength 2 or more, none past it), every interface
 * descriptor in it 9 bytes or more and numbered below 32, no interface
 * with a second alternate-0 descriptor, and as many distinct
 * interface numbers as bNumInterfaces (alternate settings not counted) -
 * whose first interface descriptor is itself of class 02. That last test
 * keeps the base ids for a configuration rdc-usb-core ran in place of
 * index 0 (a vendor configuration, first interface FF, chosen over an ECM
 * or NCM one by RdcUsbVendorConfig; rdcuehci.sys passes the active
 * configuration, which its device's driver sees as index 0), so the ids
 * never name a configuration the device is not in. Anything else answers
 * RDCU_USBID_BASE. A class-02 device is never composite to Windows (its
 * class is neither 00 nor EF), whatever its count of configurations.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 *
 * DDK-free: part of the pure core. C89. IRQL: any; nothing here takes a
 * lock.
 */

#ifndef RDCU_USBID_H
#define RDCU_USBID_H

#include "xhci_types.h"

#define RDCU_USBID_BASE         0UL     /* the driver's base ids          */
#define RDCU_USBID_CDC          1UL     /* the first interface's triple   */

/*
 * Whether the whole device with the 18-byte `device` descriptor and the
 * PDO's enumeration configuration `config` (`length` bytes read: physical
 * index 0 for rdcuxhci.sys; for rdcuehci.sys the configuration the core
 * chose, index 0 or its active substitute) takes its first
 * interface's class triple; `nt` is RdcuPlatIsNt(). RDCU_USBID_CDC with
 * the triple in triple[0..2] (class, subclass, protocol), else
 * RDCU_USBID_BASE with `triple` untouched. A NULL `device`, `config` or
 * `triple` answers RDCU_USBID_BASE.
 * IRQL: any (it reads its arguments alone). Takes no lock.
 */
ULONG RdcuUsbIdCdc(ULONG nt, const UCHAR *device, const UCHAR *config,
                   ULONG length, UCHAR *triple);

/*
 * rdcuehci.sys's compatible-id query: whether a whole device its base
 * Composite() calls composite advertises the USB\DevClass_ forms and
 * USB\COMPOSITE. On the NT family (`nt`, RdcuPlatIsNt()) only with one
 * configuration, Microsoft's composite criterion; on 98 SE, ME and an
 * unsure system as the base did, whatever the count. 1 or 0. Composite()
 * itself, the device text and the naming of a composite's functions are
 * unchanged.
 * IRQL: any (it reads its arguments alone). Takes no lock.
 */
ULONG RdcuUsbIdCompositeIds(ULONG nt, ULONG composite, ULONG configurations);

#endif /* RDCU_USBID_H */
