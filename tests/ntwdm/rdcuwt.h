/*
 * rdcuwt.h - the requests the test driver rdcuwtst.sys answers and the test
 * program rdcuwctl.exe sends (docs/design/0013-nt-wdm-shim-below.md,
 * section 13). Test code only; nothing of it is shipped.
 *
 * Copyright (c) 2026 Retro Driver Consortium
 */

#ifndef RDCUWT_H
#define RDCUWT_H

/* The test driver's own name for its first device, so that the test program
   finds it with the same call on Windows 98 and on NT, before any interface
   lookup: \Device\RdcuWtst0, \DosDevices\RdcuWtst0. */
#define RDCUWT_DOS_NAME_A "\\\\.\\RdcuWtst0"

/* CTL_CODE(FILE_DEVICE_UNKNOWN, function, METHOD_BUFFERED, FILE_ANY_ACCESS),
   written out so the header needs no kit's winioctl.h or wdm.h. */
#define RDCUWT_CTL(f) (0x00220000UL | ((unsigned long)(f) << 2))

/* Output: the driver's text log, ASCII lines ending in CR LF, as far as the
   buffer holds; the bytes returned say how much. */
#define IOCTL_RDCUWT_GET_LOG     RDCUWT_CTL(0x900)
/* Input: one ULONG; nonzero makes the next IRP_MN_QUERY_REMOVE_DEVICE fail
   with STATUS_UNSUCCESSFUL, zero lets it succeed. */
#define IOCTL_RDCUWT_REFUSE      RDCUWT_CTL(0x901)
/* Input: none, or one ULONG, bit 0 set to raise and catch a structured
   exception as well: runs the self-tests again (the spin lock, the
   interlocked calls, the timer and deferred call, the tick count) and logs
   their results. */
#define IOCTL_RDCUWT_SELFTEST    RDCUWT_CTL(0x902)
/* Input: one ULONG, a count up to 64: the driver asks that many device
   power requests (D0) for its device at once with PoRequestPowerIrp and
   returns without waiting; it holds each of them, pending, for 300 ms
   before it passes it down, so that a removal right after finds them in
   flight. */
#define IOCTL_RDCUWT_POREQ       RDCUWT_CTL(0x903)
/* No buffers: the driver asks for one wait or wake request for its device
   with PoRequestPowerIrp and holds it, pending, for 300 ms before it
   passes it down, so that a removal right after finds it accepted and
   on its way to the device. */
#define IOCTL_RDCUWT_WAKE        RDCUWT_CTL(0x904)
/* Input: one ULONG, the number of processors the system runs on, 0 when
   not known. Above 1, or 0, the driver clears its unload routine and so
   stays loaded until shutdown: on more than one processor a deferred
   call of its own can still be in its last instructions when its counts
   say it is done, and nothing in WDM 1.0 proves it has returned, so its
   image must not be freed (design record 0013, section 17). On one
   processor that cannot happen and the unload is kept. */
#define IOCTL_RDCUWT_RESIDENT    RDCUWT_CTL(0x905)

#endif
