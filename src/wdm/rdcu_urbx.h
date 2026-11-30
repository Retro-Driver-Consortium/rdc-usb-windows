/*
 * rdcu_urbx.h - URB_FUNCTION_CONTROL_TRANSFER_EX (0x32): the layout this bus
 * driver reads it by and the two rules it holds it to (design record 0005,
 * section 3, adopted for the work). Pure: no kernel call, so the host suite
 * tests/host/test_urbx.c compiles it as it stands.
 *
 * The layout (WDK 7.1 inc\api\usb.h, struct _URB_CONTROL_TRANSFER_EX, for
 * _WIN32_WINNT 0x0600 and later; the Windows 2000 DDK, which builds the x86
 * driver, does not declare it): the fields of struct _URB_CONTROL_TRANSFER
 * at the same offsets, with Timeout (ULONG, milliseconds, 0 for none) where
 * that structure has UrbLink, and on 64-bit Windows a padding ULONG after
 * it; the two structures have the same size. The sizes and offsets below
 * are asserted against _URB_CONTROL_TRANSFER where this header is used in
 * the driver (rdcu_hcd_urb.c).
 *
 * The rules, each read against Windows' own stacks
 * (docs/testing/urb32-control-transfer-ex.md):
 *   - the header's Length is the structure's size exactly, or the URB is
 *     refused before any field past the header is read (every Microsoft
 *     stack read refuses both a short and a long one);
 *   - USBD_DEFAULT_PIPE_TRANSFER is required whatever the pipe handle; the
 *     handle is not read (Windows 7's and 10's stacks refuse every handle
 *     without the flag).
 * The data stage's direction is taken from the SETUP packet by the 0x08
 * path (xhci_pipe.c, XhciPipeCheckRawSetup), not from TransferFlags.
 */

#ifndef RDCU_URBX_H
#define RDCU_URBX_H

#define RDCU_URBX_FUNCTION          0x0032UL

#define RDCU_URBX_SIZE_32           80UL
#define RDCU_URBX_SIZE_64           136UL
#define RDCU_URBX_TIMEOUT_OFF_32    36UL
#define RDCU_URBX_TIMEOUT_OFF_64    56UL

#if defined(_WIN64)
#define RDCU_URBX_SIZE              RDCU_URBX_SIZE_64
#define RDCU_URBX_TIMEOUT_OFF       RDCU_URBX_TIMEOUT_OFF_64
#else
#define RDCU_URBX_SIZE              RDCU_URBX_SIZE_32
#define RDCU_URBX_TIMEOUT_OFF       RDCU_URBX_TIMEOUT_OFF_32
#endif

/* USBD_DEFAULT_PIPE_TRANSFER (usbdi.h, usb.h). */
#define RDCU_URBX_DEFAULT_PIPE      0x00000008UL

/*
 * 1 when a 0x32 header's Length is the structure's size, else 0.
 * IRQL: any. No lock.
 */
static ULONG RdcuUrbxLengthOk(ULONG length, ULONG size)
{
    return length == size ? 1UL : 0UL;
}

/*
 * 1 when a 0x32's TransferFlags name the default pipe, else 0.
 * IRQL: any. No lock.
 */
static ULONG RdcuUrbxPipeOk(ULONG transferFlags)
{
    return (transferFlags & RDCU_URBX_DEFAULT_PIPE) != 0 ? 1UL : 0UL;
}

/*
 * The Timeout, read as one little-endian ULONG at its offset; only after
 * RdcuUrbxLengthOk has passed. Read and traced, not enforced: a transfer
 * the device never completes is held as an 0x08 is (design record 0005,
 * step 1). IRQL: any. No lock.
 */
static ULONG RdcuUrbxTimeout(const UCHAR *urb, ULONG offset)
{
    return (ULONG)urb[offset] | ((ULONG)urb[offset + 1] << 8) |
           ((ULONG)urb[offset + 2] << 16) | ((ULONG)urb[offset + 3] << 24);
}

#endif
