/*
 * rdcu_coex.c - whether a controller's start may take it beside WINUSB's
 * NT driver, the pure half (rdcu_coex.h; design record 0061, section 7).
 *
 * DDK-free: part of the pure core. C89. IRQL: any.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include "rdcu_coex.h"

/* IRQL: any at which the text may be read; pure, no lock (the kernel half
 * calls it at PASSIVE_LEVEL). */
unsigned int RdcuCoexMajor(const unsigned short *text, unsigned long bytes,
                           unsigned long *major)
{
    unsigned long chars;
    unsigned long i;
    unsigned long value;
    unsigned short c;

    *major = 0;
    if (text == 0) {
        return 0;
    }
    chars = bytes / 2UL;
    value = 0;
    for (i = 0; i < chars; i++) {
        c = text[i];
        if (c < '0' || c > '9') {
            break;
        }
        if (i == RDCU_COEX_MAJOR_DIGITS) {
            return 0;
        }
        value = value * 10UL + (unsigned long)(c - '0');
    }
    if (i == 0) {
        return 0;
    }
    /* After the digits: the end, a zero character or the period before the
     * minor version. Anything else is not a version this reads. */
    if (i < chars && text[i] != 0 && text[i] != '.') {
        return 0;
    }
    *major = value;
    return 1;
}

/* IRQL: any; pure, no lock. */
unsigned int RdcuCoexAsk(unsigned int nt, unsigned int have,
                         unsigned long major)
{
    /* Not surely NT: Windows 95 under WINWDM.386, 98, ME, or facts that
     * disagree. The Windows 95 half waits for rdc-winwdm's way to tell a
     * loaded VxD (design record 0061, section 7). */
    if (!nt) {
        return 0;
    }
    /* A version that was not read is asked: on 2000 and later the read
     * does not fail, and where WINUSB is absent the opens find nothing. */
    if (have && major >= RDCU_COEX_MAJOR_NOT_ASKED) {
        return 0;
    }
    return 1;
}

/* IRQL: any; pure, no lock. */
unsigned int RdcuCoexOpen(unsigned long status)
{
    if (status == RDCU_COEX_STATUS_NAME_NOT_FOUND) {
        return RDCU_COEX_OPEN_ABSENT;
    }
    /* NT_SUCCESS: the severity bit clear. */
    if ((status & 0x80000000UL) == 0) {
        return RDCU_COEX_OPEN_FOUND;
    }
    /* Any other failure: the name may be there and refuse this open (an
     * exclusive device already open, a create the driver fails), so the
     * stack is taken as present. */
    return RDCU_COEX_OPEN_UNSURE;
}

/* IRQL: any; pure, no lock. */
unsigned long RdcuCoexVerdict(unsigned int ask, unsigned long newer,
                              unsigned long older)
{
    unsigned int a;

    if (!ask) {
        return RDCU_COEX_KIND_NOT_ASKED | (RDCU_COEX_NAME_NONE << 8);
    }
    a = RdcuCoexOpen(newer);
    if (a == RDCU_COEX_OPEN_FOUND) {
        return RDCU_COEX_KIND_FOUND | (RDCU_COEX_NAME_WINUSBDEV << 8);
    }
    if (a == RDCU_COEX_OPEN_UNSURE) {
        return RDCU_COEX_KIND_UNSURE | (RDCU_COEX_NAME_WINUSBDEV << 8);
    }
    a = RdcuCoexOpen(older);
    if (a == RDCU_COEX_OPEN_FOUND) {
        return RDCU_COEX_KIND_FOUND | (RDCU_COEX_NAME_USBNTDEV << 8);
    }
    if (a == RDCU_COEX_OPEN_UNSURE) {
        return RDCU_COEX_KIND_UNSURE | (RDCU_COEX_NAME_USBNTDEV << 8);
    }
    return RDCU_COEX_KIND_ABSENT | (RDCU_COEX_NAME_NONE << 8);
}

/* IRQL: any; pure, no lock. */
unsigned int RdcuCoexTakes(unsigned long verdict)
{
    unsigned long kind = RDCU_COEX_KIND(verdict);

    return (kind == RDCU_COEX_KIND_NOT_ASKED || kind == RDCU_COEX_KIND_ABSENT)
               ? 1U : 0U;
}

/* IRQL: any; pure, no lock. */
const char *RdcuCoexWhy(unsigned long verdict)
{
    unsigned long kind = RDCU_COEX_KIND(verdict);
    unsigned long name = RDCU_COEX_NAME(verdict);

    if (kind == RDCU_COEX_KIND_FOUND && name == RDCU_COEX_NAME_WINUSBDEV) {
        return "WINUSB's NT driver is loaded (\\Device\\WinUsbDev opened): "
               "this controller is left to it";
    }
    if (kind == RDCU_COEX_KIND_FOUND && name == RDCU_COEX_NAME_USBNTDEV) {
        return "WINUSB's earlier NT driver is loaded (\\Device\\UsbNtDev "
               "opened): this controller is left to it";
    }
    if (kind == RDCU_COEX_KIND_UNSURE && name == RDCU_COEX_NAME_WINUSBDEV) {
        return "\\Device\\WinUsbDev could not be opened and was not missing: "
               "WINUSB's NT driver taken as loaded, this controller left to it";
    }
    if (kind == RDCU_COEX_KIND_UNSURE && name == RDCU_COEX_NAME_USBNTDEV) {
        return "\\Device\\UsbNtDev could not be opened and was not missing: "
               "WINUSB's earlier NT driver taken as loaded, this controller "
               "left to it";
    }
    if (kind == RDCU_COEX_KIND_ABSENT) {
        return "WINUSB's NT driver is not loaded";
    }
    return "WINUSB's NT driver not asked on this system";
}
