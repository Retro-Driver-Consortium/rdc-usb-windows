/*
 * urb32io.h - the one request between the test client U32CLI.EXE and the
 * test-only function driver urb32t.sys (tests/guests/urb32/README.md).
 * Test scaffolding: no part of any driver this repository ships.
 */

#ifndef URB32IO_H
#define URB32IO_H

#define URB32_DEVICE_NAME   L"\\Device\\Urb32Test"
#define URB32_LINK_NAME     L"\\DosDevices\\URB32T"
#define URB32_USER_NAME     "\\\\.\\URB32T"

/* FILE_DEVICE_UNKNOWN, function 0x832, METHOD_BUFFERED, FILE_ANY_ACCESS */
#define IOCTL_URB32_RUN     0x002220C8

/* Which pipe handle the URB carries. */
#define URB32_PIPE_DEFAULT_FLAG  0   /* NULL handle, USBD_DEFAULT_PIPE_TRANSFER */
#define URB32_PIPE_NULL          1   /* NULL handle, no default-pipe flag */
#define URB32_PIPE_FIRST         2   /* the first pipe of the configuration selected at start */

typedef struct _URB32_IN {
    ULONG Function;          /* URB function code: 0x32 or 0x08 */
    ULONG Timeout;           /* _URB_CONTROL_TRANSFER_EX.Timeout */
    ULONG TransferFlags;     /* USBD_TRANSFER_DIRECTION_IN, USBD_SHORT_TRANSFER_OK */
    ULONG PipeSel;           /* URB32_PIPE_... */
    LONG  LengthDelta;       /* added to the header's Length */
    ULONG BufferLength;      /* TransferBufferLength, at most 256 */
    ULONG WaitLimitMs;       /* how long the driver waits before it cancels */
    UCHAR Setup[8];
    UCHAR OutData[16];       /* the first bytes of an OUT data stage */
} URB32_IN, *PURB32_IN;

typedef struct _URB32_OUT {
    LONG  NtStatus;          /* the IRP's final status */
    LONG  CallStatus;        /* what IoCallDriver returned */
    ULONG UsbdStatus;        /* the URB header's Status */
    ULONG Bytes;             /* TransferBufferLength after completion */
    ULONG Microseconds;      /* IoCallDriver to completion */
    ULONG CancelledByTest;   /* 1: the wait limit passed and the test cancelled */
    ULONG HeaderLength;      /* the Length the URB carried */
    ULONG StructSize;        /* sizeof(struct _URB_CONTROL_TRANSFER_EX) */
    ULONG TimeoutOffset;     /* FIELD_OFFSET of Timeout */
    ULONG PipeHandleLow;     /* the handle passed, low 32 bits */
    ULONG Configured;        /* 1: the start selected a configuration */
    UCHAR Data[32];          /* the first bytes of the buffer after completion */
} URB32_OUT, *PURB32_OUT;

#endif
