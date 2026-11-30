/*
 * rdcu_streams.h - the Windows requests of rdcuxhci.sys, the bus driver,
 * for bulk streams, for a function driver of this project's own: the UAS
 * class driver, a separate binary that includes this header and nothing
 * else of the bus. Beside rdcu_xfer.h.
 *
 * The maintainers split the streams header (roadmap question 123, design
 * record 0011, section 5.6): what streams MEAN is rdc-usb-core's
 * src/include/rdcustream.h, in the core's names; this file holds the
 * Windows side alone:
 *   - the extension (record 0011, section 5.2): IOCTL_RDCU_STREAMS_EXT,
 *     its operations, RDCU_STREAMS_EXT, its signature and version, and the
 *     bus's new flag RDCU_STREAMS_F_HC_FLAGGED;
 *   - xHCI98's private open and close as they arrived (rdc-usb-core's
 *     candidate/xhci98/rdcu_streams.h, from xHCI98 3.6.0.0's
 *     src/xhci98_streams.h), kept as requests until this project's UAS driver has moved to the Windows 8 shape with
 *     the extension (question 119), with every code, value, name and layout
 *     unchanged (question 23);
 *   - the RDCU_STREAMS_* status values and flags, the same for both;
 *   - the mapping between those and rdcustream.h's names, which is
 *     declared only where rdcustream.h was included first (the bus; a UAS
 *     client never sees it).
 * The values a client sees are frozen: tests/host/test_streams_map.c holds
 * every one of them, with the sizes of both structures on x86 and amd64,
 * and every row of the mapping in both directions.
 *
 * Self-contained: it needs only the DDK's base types and CTL_CODE, so a
 * driver includes it after <wdm.h> or <ntddk.h>. C89. No Microsoft driver
 * sends or answers these requests; a bus that is not rdcuxhci.sys completes
 * them with an error (STATUS_NOT_SUPPORTED or STATUS_INVALID_DEVICE_REQUEST
 * on every target's own stack), which is how the caller learns that the
 * extension, or the private pair, is not there: it then has the Windows 8
 * requests alone (record 0011, section 4.2), or takes its streamless path.
 *
 * THE MODEL. Streams are opened on a pipe handle the caller already holds -
 * a bulk endpoint of a SuperSpeed device, as SELECT_CONFIGURATION or
 * SELECT_INTERFACE returned it - and each stream comes back as a pipe handle
 * of its own: by URB_FUNCTION_OPEN_STATIC_STREAMS (record 0011, section 3),
 * or by the private IOCTL_RDCU_OPEN_STREAMS below. A transfer on stream n is
 * an ordinary URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER whose PipeHandle is
 * stream n's handle: the stream ID rides on the handle, so no URB carries a
 * private field and every URB the caller already builds works unchanged.
 * Stream handles are opaque, like every USBD_PIPE_HANDLE.
 *
 * What the bus does with each request on an endpoint with streams open,
 * however they were opened (rdcustream.h's guarantees G1 to G10 carried by
 * the Windows requests):
 *
 *   a transfer on a stream handle   queued on that stream's ring, its
 *                                   doorbell rung with the Stream ID (G1);
 *   a transfer on the endpoint's    refused, USBD_STATUS_INVALID_PIPE_HANDLE
 *     own handle                    (a streams endpoint has no stream 0;
 *                                   G2);
 *   ABORT_PIPE on a stream handle   that stream's requests complete as
 *                                   cancelled; the other streams run on and
 *                                   every handle stays valid (G3);
 *   ABORT_PIPE on the endpoint's    every stream's requests complete as
 *     own handle                    cancelled; the streams stay OPEN and
 *                                   every handle stays valid (no Configure
 *                                   Endpoint, no CLEAR_FEATURE) - only
 *                                   a close, a select and removal close
 *                                   them (G4);
 *   RESET_PIPE on either            the whole endpoint: every stream's
 *                                   requests cancelled, the endpoint reset
 *                                   on both sides (CLEAR_FEATURE(
 *                                   ENDPOINT_HALT) to the device), the
 *                                   streams left open, every handle valid
 *                                   (G5);
 *   CLOSE_STATIC_STREAMS or         every stream's requests complete as
 *     CLOSE_STREAMS                 cancelled and the streams are CLOSED:
 *                                   the stream handles go invalid and the
 *                                   endpoint is an ordinary bulk pipe again
 *                                   (open them again to continue); on an
 *                                   endpoint that carried data the device
 *                                   is sent CLEAR_FEATURE(ENDPOINT_HALT)
 *                                   first, and if it refuses, the close
 *                                   fails with the streams still open (G6);
 *   IOCTL_INTERNAL_USB_RESET_PORT   the device restored with its streams
 *                                   open, every handle valid, what was in
 *                                   flight cancelled (G7);
 *   SELECT_CONFIGURATION,           the endpoint's pipe closes and its
 *     SELECT_INTERFACE of its         streams with it; their handles go
 *     interface, device removal       invalid (G8).
 *
 * An open cancels anything pending on the endpoint's own handle first. A
 * request on a controller or endpoint without streams fails with Status
 * saying which, and the endpoint is left as it was (G9). An endpoint held
 * to the contract (RDCU_STREAMS_F_ACK_CONTRACT) is held as G10 says.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCU_STREAMS_H
#define RDCU_STREAMS_H

/* FILE_DEVICE_UNKNOWN, as FILE_DEVICE_USB is (usbioctl.h); function codes
 * from 0x800 are the private range, and 0xF98 to 0xF9D are no USB IOCTL's.
 * rdcu_xfer.h holds 0xF9A to 0xF9C. */
#define RDCU_STREAMS_DEVICE_TYPE    0x00000022UL

/* ---- the extension (record 0011, section 5) ---------------------------- */

/*
 *   IOCTL_RDCU_STREAMS_EXT      IRP_MJ_INTERNAL_DEVICE_CONTROL to the
 *                               device's PDO, Parameters.Others.Argument1 =
 *                               a PRDCU_STREAMS_EXT. Sent at IRQL <=
 *                               DISPATCH_LEVEL; completed before the call
 *                               returns, never pended. 0x00223E77.
 *
 * One request with three operations. It opens and closes no streams: that
 * is URB_FUNCTION_OPEN_STATIC_STREAMS's and _CLOSE_STATIC_STREAMS's.
 *   RDCU_STREAMS_OP_QUERY      any time: Version, Streams (the device's
 *                              count, as GUID_USB_CAPABILITY_STATIC_STREAMS
 *                              answers it) and RDCU_STREAMS_F_HC_FLAGGED.
 *   RDCU_STREAMS_OP_DECLARE    on the endpoint's own handle, no streams
 *                              open on it: records the client's half of
 *                              Flags for every later open of that
 *                              endpoint's streams, until another DECLARE
 *                              or the pipe closes; answers HC_FLAGGED.
 *                              Streams open: RDCU_STREAMS_ALREADY_OPEN,
 *                              nothing recorded. A stream's handle or an
 *                              unknown one: RDCU_STREAMS_INVALID_PIPE.
 *   RDCU_STREAMS_OP_READ       on the endpoint's own handle, streams open:
 *                              RDCU_STREAMS_F_ACK_CONTRACT as the open
 *                              decided it, and Streams (those open). None
 *                              open: RDCU_STREAMS_NOT_OPEN.
 * The IRP's status mirrors Status: STATUS_SUCCESS; STATUS_INVALID_PARAMETER
 * for a bad request, handle or state; STATUS_DEVICE_BUSY for ALREADY_OPEN;
 * STATUS_NO_SUCH_DEVICE once the device has left.
 *
 * Versions: the bus answers in the lower of the client's Version and its
 * own and fills only that version's fields; a later version only appends
 * fields and flag bits. A Size smaller than version 1's, a wrong
 * Signature or an unknown Operation is RDCU_STREAMS_INVALID_REQUEST with
 * STATUS_INVALID_PARAMETER, Status written only when Size covers it.
 */
#define IOCTL_RDCU_STREAMS_EXT                                                \
    CTL_CODE(RDCU_STREAMS_DEVICE_TYPE, 0xF9D, METHOD_NEITHER,               \
             FILE_ANY_ACCESS)

#define RDCU_STREAMS_EXT_SIGNATURE  0x58434452UL    /* 'RDCX' */
#define RDCU_STREAMS_EXT_VERSION    1UL

#define RDCU_STREAMS_OP_QUERY       1UL
#define RDCU_STREAMS_OP_DECLARE     2UL
#define RDCU_STREAMS_OP_READ        3UL

/* 0x24 bytes on x86, 0x28 on amd64; PipeHandle at 0x10 on both. */
typedef struct _RDCU_STREAMS_EXT {
    ULONG Signature;            /* in:  RDCU_STREAMS_EXT_SIGNATURE        */
    ULONG Version;              /* in:  the highest the client knows;
                                 * out: the one the bus answered in       */
    ULONG Size;                 /* in:  sizeof(RDCU_STREAMS_EXT)          */
    ULONG Operation;            /* in:  RDCU_STREAMS_OP_*                 */
    PVOID PipeHandle;           /* in:  the endpoint's own pipe handle
                                 * (DECLARE, READ); QUERY ignores it      */
    ULONG Flags;                /* in: 15:0 RDCU_STREAMS_F_CLIENT_*
                                 * (DECLARE), the bus's half 0; out:
                                 * 31:16 RDCU_STREAMS_F_ACK_CONTRACT and
                                 * _HC_FLAGGED, written on every answer   */
    ULONG Status;               /* out: RDCU_STREAMS_*                    */
    ULONG Streams;              /* out: QUERY the device's count; READ
                                 * the streams open on the endpoint       */
    ULONG Reserved;             /* in:  0                                 */
} RDCU_STREAMS_EXT, *PRDCU_STREAMS_EXT;

/* ---- xHCI98's private open and close, as they arrived ------------------ */

/*
 *   IOCTL_RDCU_OPEN_STREAMS     IRP_MJ_INTERNAL_DEVICE_CONTROL to the
 *                               device's PDO, Parameters.Others.Argument1 =
 *                               a PRDCU_STREAMS_REQUEST. PASSIVE_LEVEL to
 *                               send (the bus answers it from its own
 *                               thread, so it may pend); the request
 *                               structure must stay valid until the IRP
 *                               completes.
 *   IOCTL_RDCU_CLOSE_STREAMS    the same, with PipeHandle the endpoint's own
 *                               handle (not a stream's); the other fields
 *                               but Status are not read.
 *
 * Kept until this project's UAS driver reads on the Windows 8 shape with
 * the extension, then removed from the interface; the machinery under it
 * stays as the one under URB_FUNCTION_OPEN_STATIC_STREAMS (question 119).
 */
#define IOCTL_RDCU_OPEN_STREAMS                                               \
    CTL_CODE(RDCU_STREAMS_DEVICE_TYPE, 0xF98, METHOD_NEITHER,               \
             FILE_ANY_ACCESS)
#define IOCTL_RDCU_CLOSE_STREAMS                                              \
    CTL_CODE(RDCU_STREAMS_DEVICE_TYPE, 0xF99, METHOD_NEITHER,               \
             FILE_ANY_ACCESS)

#define RDCU_STREAMS_SIGNATURE      0x53383958UL    /* 'X98S' */
#define RDCU_STREAMS_VERSION        1UL

/* Streams per endpoint, at most: Stream IDs 1..31. The bus grants what the
 * endpoint's companion descriptor, the controller's array size and this
 * bound all allow, and never more than was asked. The size of
 * StreamPipeHandle below, so frozen here; the core's implementation limit
 * (rdcustream.h, RDCU_STREAM_LIMIT) is the same number today and is not
 * bound to stay it. */
#define RDCU_STREAMS_MAX            31UL

/* 0xA0 bytes on x86, 0x128 on amd64. */
typedef struct _RDCU_STREAMS_REQUEST {
    ULONG Signature;            /* in:  RDCU_STREAMS_SIGNATURE            */
    ULONG Version;              /* in:  RDCU_STREAMS_VERSION              */
    ULONG Size;                 /* in:  sizeof(RDCU_STREAMS_REQUEST)    */
    PVOID PipeHandle;           /* in:  the endpoint's own pipe handle    */
    ULONG StreamsRequested;     /* in:  1..RDCU_STREAMS_MAX (OPEN)      */
    ULONG StreamsGranted;       /* out: 1..StreamsRequested (OPEN)        */
    ULONG Status;               /* out: RDCU_STREAMS_*                  */
    ULONG Flags;                /* in: 15:0 RDCU_STREAMS_F_CLIENT_*; out:
                                 * 31:16 RDCU_STREAMS_F_ACK_*, written
                                 * by a bus that knows the field; an
                                 * older bus leaves it as sent (it was
                                 * Reserved, in: 0)                     */
    /* out (OPEN): StreamPipeHandle[n] is Stream ID n's handle for
     * n = 1..StreamsGranted; [0] and the rest are NULL. */
    PVOID StreamPipeHandle[RDCU_STREAMS_MAX + 1];
} RDCU_STREAMS_REQUEST, *PRDCU_STREAMS_REQUEST;

/* ---- status, for both -------------------------------------------------- */

/* Status: the bus's answer, beside the IRP's NTSTATUS. */
#define RDCU_STREAMS_SUCCESS            0UL /* STATUS_SUCCESS              */
#define RDCU_STREAMS_NO_CONTROLLER      1UL /* MaxPSASize 0: this xHC has no
                                             * streams; STATUS_NOT_SUPPORTED */
#define RDCU_STREAMS_NO_ENDPOINT        2UL /* not a SuperSpeed bulk
                                             * endpoint with MaxStreams > 0;
                                             * STATUS_NOT_SUPPORTED        */
#define RDCU_STREAMS_INVALID_PIPE       3UL /* not an open pipe of this PDO,
                                             * or a stream's handle;
                                             * STATUS_INVALID_PARAMETER    */
#define RDCU_STREAMS_INVALID_REQUEST    4UL /* signature, version, size,
                                             * count or operation;
                                             * STATUS_INVALID_PARAMETER    */
#define RDCU_STREAMS_ALREADY_OPEN       5UL /* STATUS_DEVICE_BUSY          */
#define RDCU_STREAMS_NOT_OPEN           6UL /* CLOSE or READ with none open;
                                             * STATUS_INVALID_PARAMETER    */
#define RDCU_STREAMS_NO_RESOURCES       7UL /* memory, common buffer, or the
                                             * controller's Resource Error;
                                             * STATUS_INSUFFICIENT_RESOURCES */
#define RDCU_STREAMS_FAILED             8UL /* a command or the device failed,
                                             * or the device left;
                                             * STATUS_UNSUCCESSFUL or
                                             * STATUS_NO_SUCH_DEVICE       */

/* ---- flags, for both ---------------------------------------------------- */

/*
 * The client sets its half before every OPEN_STREAMS or DECLARE, the bus's
 * half 0; a bus that knows the field writes its half on every answer, so an
 * older bus, which leaves the field as it was, never looks like one that
 * acknowledged.
 *   RDCU_STREAMS_F_CLIENT_RECOVERS    in: the client runs the stream
 *                                     recovery itself (an endpoint
 *                                     recycle or a device reset), since
 *                                     it alone knows whether a device
 *                                     task has ended;
 *   RDCU_STREAMS_F_ACK_CONTRACT       out: this endpoint is held to it - a
 *                                     cancel or abort that takes a TD off a
 *                                     stream holds the endpoint until the
 *                                     client's RESET_PIPE or RESET_PORT;
 *   RDCU_STREAMS_F_HC_FLAGGED         out (the extension's QUERY and
 *                                     DECLARE): this controller would
 *                                     acknowledge a declaring client. Not
 *                                     ACK_CONTRACT, and neither implies the
 *                                     other on an endpoint: a flagged
 *                                     controller acknowledges only an
 *                                     endpoint whose client declared.
 */
#define RDCU_STREAMS_F_CLIENT_MASK       0x0000FFFFUL
#define RDCU_STREAMS_F_CLIENT_RECOVERS 0x00000001UL
#define RDCU_STREAMS_F_ACK_MASK          0xFFFF0000UL
#define RDCU_STREAMS_F_ACK_CONTRACT      0x00010000UL
#define RDCU_STREAMS_F_HC_FLAGGED        0x00020000UL

/* ---- the mapping to rdc-usb-core's meanings ----------------------------- */

#ifdef RDCUSTREAM_H

/*
 * One row for each flag and each status (record 0011, section 5.6, risk 1):
 * the Windows value on the left, the core's name it carries on the right.
 * The values on the two sides are not the same and are never passed through
 * unmapped; the bus converts with the macros below, built from these rows,
 * and test_streams_map.c checks every row both ways.
 *
 * The client's half of Flags to the core's declaration, and back:
 */
#define RDCU_STREAMS_MAP_DECL(X)                                              \
    X(RDCU_STREAMS_F_CLIENT_RECOVERS, RDCU_STREAM_CLIENT_RECOVERS)

/* The bus's half of Flags from the core's answer, and back. Two rows, two
 * meanings: the controller's restriction is not the endpoint's
 * acknowledgment (risk 3). */
#define RDCU_STREAMS_MAP_ANSWER(X)                                            \
    X(RDCU_STREAMS_F_HC_FLAGGED, RDCU_STREAM_HC_RESTRICTED)                   \
    X(RDCU_STREAMS_F_ACK_CONTRACT, RDCU_STREAM_EP_ACKNOWLEDGED)

/* Status from the core's reason, and back. */
#define RDCU_STREAMS_MAP_STATUS(X)                                            \
    X(RDCU_STREAMS_SUCCESS, RDCU_STREAM_R_NONE)                               \
    X(RDCU_STREAMS_NO_CONTROLLER, RDCU_STREAM_R_NO_HC)                        \
    X(RDCU_STREAMS_NO_ENDPOINT, RDCU_STREAM_R_NO_EP)                          \
    X(RDCU_STREAMS_INVALID_PIPE, RDCU_STREAM_R_NOT_ENDPOINT)                  \
    X(RDCU_STREAMS_INVALID_REQUEST, RDCU_STREAM_R_BAD_REQUEST)                \
    X(RDCU_STREAMS_ALREADY_OPEN, RDCU_STREAM_R_ALREADY_OPEN)                  \
    X(RDCU_STREAMS_NOT_OPEN, RDCU_STREAM_R_NOT_OPEN)                          \
    X(RDCU_STREAMS_NO_RESOURCES, RDCU_STREAM_R_NO_RESOURCES)                  \
    X(RDCU_STREAMS_FAILED, RDCU_STREAM_R_FAILED)

/* The flag conversions, one term per row; a bit no row names is dropped. A
 * status has no macro: the bus writes a switch from RDCU_STREAMS_MAP_STATUS
 * (a case per row, each value a constant). */
#define RDCU_STREAMS_ONE(from, bit, to)                                       \
    ((((from) & (bit)) != 0) ? (to) : 0UL)
#define RDCU_STREAMS_DECL_TO_CORE(w)                                          \
    RDCU_STREAMS_ONE((w), RDCU_STREAMS_F_CLIENT_RECOVERS,                    \
                     RDCU_STREAM_CLIENT_RECOVERS)
#define RDCU_STREAMS_DECL_TO_WIN(c)                                           \
    RDCU_STREAMS_ONE((c), RDCU_STREAM_CLIENT_RECOVERS,                       \
                     RDCU_STREAMS_F_CLIENT_RECOVERS)
#define RDCU_STREAMS_ANSWER_TO_WIN(c)                                         \
    (RDCU_STREAMS_ONE((c), RDCU_STREAM_HC_RESTRICTED,                        \
                      RDCU_STREAMS_F_HC_FLAGGED) |                           \
     RDCU_STREAMS_ONE((c), RDCU_STREAM_EP_ACKNOWLEDGED,                      \
                      RDCU_STREAMS_F_ACK_CONTRACT))
#define RDCU_STREAMS_ANSWER_TO_CORE(w)                                        \
    (RDCU_STREAMS_ONE((w), RDCU_STREAMS_F_HC_FLAGGED,                        \
                      RDCU_STREAM_HC_RESTRICTED) |                           \
     RDCU_STREAMS_ONE((w), RDCU_STREAMS_F_ACK_CONTRACT,                      \
                      RDCU_STREAM_EP_ACKNOWLEDGED))

#endif /* RDCUSTREAM_H */

#endif /* RDCU_STREAMS_H */
