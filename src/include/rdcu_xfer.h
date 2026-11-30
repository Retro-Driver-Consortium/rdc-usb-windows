/*
 * rdcu_xfer.h - the private transfer-size interface of rdcuxhci.sys, the bus
 * driver, for a function driver of this project's own: the UAS class
 * driver. Beside rdcu_streams.h and separate from it: a High-Speed UAS
 * device opens no streams, and still asks this.
 *
 * Self-contained: it needs only the DDK's base types and CTL_CODE, so a
 * driver includes it after <wdm.h> or <ntddk.h>. C89. No Microsoft driver
 * sends or answers these requests; a bus that does not know them
 * completes them STATUS_NOT_SUPPORTED (the default of its internal device
 * control, rdcu_hcd_urb.c), which the caller takes as "64 KiB" and "no
 * telemetry".
 *
 *   IOCTL_RDCU_TRANSFER_POLICY    IRP_MJ_INTERNAL_DEVICE_CONTROL to the
 *                                 device's PDO, Parameters.Others.Argument1
 *                                 = a PRDCU_TRANSFER_POLICY. Pointer-free;
 *                                 answered synchronously at <= DISPATCH_LEVEL
 *                                 from what the controller's start read
 *                                 (RdcUsbMaxTransferKB), never from the map
 *                                 registers or the streams of the moment.
 *   IOCTL_RDCU_TELEMETRY          the same, Argument1 = a
 *                                 PRDCU_TELEMETRY: the caller's bounded
 *                                 record, copied whole into the bus's own
 *                                 storage before the IRP completes, so the
 *                                 bus never holds a pointer into the caller.
 *                                 Sent at <= DISPATCH_LEVEL, never waited
 *                                 for under the caller's lock. The same
 *                                 request also carries a PRDCU_FAILURES,
 *                                 told apart by its first word; a bus that
 *                                 does not know that record refuses it
 *                                 STATUS_INVALID_PARAMETER.
 *   IOCTL_RDCU_RESUME_STATE       the same, Argument1 = a
 *                                 PRDCU_RESUME_STATE, so that a UAS drive
 *                                 busy when a resume re-initializes the
 *                                 controller can be kept rather than
 *                                 dropped: the function's quiet declaration
 *                                 before a sleep, its withdrawal, the
 *                                 controller's resume state and the
 *                                 device's resume epoch after one, and the
 *                                 wake check's outcome for the bus's log.
 *                                 Pointer-free; answered synchronously at
 *                                 <= DISPATCH_LEVEL. A bus that does not
 *                                 know it completes it STATUS_NOT_SUPPORTED
 *                                 and never keeps a device across a
 *                                 re-initialization.
 */

#ifndef RDCU_XFER_H
#define RDCU_XFER_H

/* rdcu_streams.h's device type; the next three function codes. */
#define RDCU_XFER_DEVICE_TYPE       0x00000022UL
#define IOCTL_RDCU_TRANSFER_POLICY                                            \
    CTL_CODE(RDCU_XFER_DEVICE_TYPE, 0xF9A, METHOD_NEITHER, FILE_ANY_ACCESS)
#define IOCTL_RDCU_TELEMETRY                                                  \
    CTL_CODE(RDCU_XFER_DEVICE_TYPE, 0xF9B, METHOD_NEITHER, FILE_ANY_ACCESS)
#define IOCTL_RDCU_RESUME_STATE                                               \
    CTL_CODE(RDCU_XFER_DEVICE_TYPE, 0xF9C, METHOD_NEITHER, FILE_ANY_ACCESS)

/* ---- the transfer policy --------------------------------------------- */

#define RDCU_POLICY_SIGNATURE       0x50383958UL    /* 'X98P' */
#define RDCU_POLICY_VERSION         1UL

/* The command size's range and step, in bytes: 64 KiB to 2 MiB in 4 KiB
 * steps, 1 MiB when the value is absent or not usable. */
#define RDCU_POLICY_MIN_BYTES       0x00010000UL
#define RDCU_POLICY_MAX_BYTES       0x00200000UL
#define RDCU_POLICY_STEP_BYTES      0x00001000UL
#define RDCU_POLICY_DEFAULT_BYTES 0x00100000UL

/* Status: the bus's answer, beside the IRP's NTSTATUS. */
#define RDCU_POLICY_SUCCESS         0UL     /* STATUS_SUCCESS              */
#define RDCU_POLICY_INVALID         1UL     /* signature, version or size;
                                             * STATUS_INVALID_PARAMETER    */

typedef struct _RDCU_TRANSFER_POLICY {
    ULONG Signature;            /* in:  RDCU_POLICY_SIGNATURE             */
    ULONG Version;              /* in:  RDCU_POLICY_VERSION               */
    ULONG Size;                 /* in:  sizeof(RDCU_TRANSFER_POLICY)    */
    ULONG Status;               /* out: RDCU_POLICY_*                   */
    ULONG CommandBytes;         /* out: the command size in effect        */
    ULONG MinBytes;             /* out: RDCU_POLICY_MIN_BYTES             */
    ULONG MaxBytes;             /* out: RDCU_POLICY_MAX_BYTES             */
    ULONG StepBytes;            /* out: RDCU_POLICY_STEP_BYTES            */
    ULONG Reserved[4];          /* in: 0; out: 0                          */
} RDCU_TRANSFER_POLICY, *PRDCU_TRANSFER_POLICY;

/* ---- the class driver's telemetry ------------------------------------- */

#define RDCU_TELE_SIGNATURE         0x54383958UL    /* 'X98T' */
#define RDCU_TELE_VERSION           1UL

/* Command lengths are counted in these buckets: up to 4 KiB, 16 KiB,
 * 64 KiB, 128 KiB, 256 KiB, 512 KiB, 1 MiB, 2 MiB, and above (the bus's
 * own data URBs use the same nine, XhciXstatBucket). */
#define RDCU_TELE_BUCKETS           9UL
/* Commands outstanding as each one starts, this one included: 1, 2, 3-4,
 * 5-8, 9-16, 17 and more. */
#define RDCU_TELE_DEPTHS            6UL

/* The record's words. A reader walks by Size, so a later version appends. */
#define RDCU_TELE_SIG               0   /* RDCU_TELE_SIGNATURE              */
#define RDCU_TELE_VER               1   /* RDCU_TELE_VERSION                */
#define RDCU_TELE_SIZE              2   /* sizeof(RDCU_TELEMETRY)         */
#define RDCU_TELE_SEQUENCE          3   /* each send, from 1                */
#define RDCU_TELE_COMMAND_BYTES     4   /* the command size it advertises   */
#define RDCU_TELE_POLICY_SOURCE     5   /* RDCU_TELE_SRC_*                */
#define RDCU_TELE_STREAMED          6   /* streams open                     */
#define RDCU_TELE_QUEUE_DEPTH       7   /* commands in flight at most       */
#define RDCU_TELE_ACTIVE            8   /* commands in flight now           */
#define RDCU_TELE_ACTIVE_MAX        9   /* ... at most, since its start     */
#define RDCU_TELE_COMMANDS          10  /* commands started                 */
#define RDCU_TELE_DATA_COMMANDS     11  /* ... with a data phase            */
#define RDCU_TELE_DATA_LO           12  /* their data lengths' sum          */
#define RDCU_TELE_DATA_HI           13
#define RDCU_TELE_LENGTH_MAX        14  /* the longest                      */
#define RDCU_TELE_HIST              15  /* RDCU_TELE_BUCKETS words        */
#define RDCU_TELE_DEPTH_HIST        24  /* RDCU_TELE_DEPTHS words         */
#define RDCU_TELE_COUNTERS          30  /* UAS_CTR_*: 8 words (uas.h)       */
/* Starts whose transfer-policy question went each way but the bus's
 * valid answer, since the driver loaded. */
#define RDCU_TELE_UNSUPPORTED       38  /* an older bus                     */
#define RDCU_TELE_MALFORMED         39  /* a reply out of contract          */
#define RDCU_TELE_TRANSPORT         40  /* the request itself failed        */
#define RDCU_TELE_WORDS             41UL

/* Where its command size came from. */
#define RDCU_TELE_SRC_UNASKED       0UL /* not asked yet: 64 KiB            */
#define RDCU_TELE_SRC_BUS           1UL /* the bus's valid reply            */
#define RDCU_TELE_SRC_UNSUPPORTED 2UL /* an older bus: 64 KiB             */
#define RDCU_TELE_SRC_MALFORMED     3UL /* a reply out of contract: 64 KiB  */
#define RDCU_TELE_SRC_TRANSPORT     4UL /* removal or no memory: 64 KiB     */
#define RDCU_TELE_SRC_DEVICE        5UL /* the device's own usbstor limit  */

typedef struct _RDCU_TELEMETRY {
    ULONG Word[RDCU_TELE_WORDS];
} RDCU_TELEMETRY, *PRDCU_TELEMETRY;

/* ---- the class driver's last failures --------------------------------- */

/*
 * The last RDCU_FAIL_RECORDS commands that did not end GOOD, oldest
 * overwritten, as IOCTL_RDCU_TELEMETRY's second record: a header, then
 * the ring. COUNT is how many have been recorded since the class driver's
 * start; the newest is entry (COUNT - 1) % RDCU_FAIL_RECORDS. Each entry
 * is RDCU_FAIL_WORDS words:
 *   word 0  event 31:24 (RDCU_FAIL_E_*), origin 23:16
 *           (RDCU_FAIL_O_*), tag 15:8, the CDB's operation code 7:0
 *   word 1  SRB status 31:24 (without its flag bits), SCSI status 23:16,
 *           ASC 15:8, ASCQ 7:0
 *   word 2  sense key 31:24 (0xFF: no sense), the command's slot state
 *           23:16, its transfers 15:8 (RDCU_FAIL_X_*), the timeout in
 *           seconds 7:0 (255 and above as 255)
 *   word 3  the command's data length, in bytes
 */
#define RDCU_FAIL_SIGNATURE         0x46383958UL    /* 'X98F' */
#define RDCU_FAIL_VERSION           1UL
#define RDCU_FAIL_RECORDS           8UL
#define RDCU_FAIL_WORDS             4UL

#define RDCU_FAIL_SIG               0
#define RDCU_FAIL_VER               1
#define RDCU_FAIL_SIZE              2
#define RDCU_FAIL_COUNT             3
#define RDCU_FAIL_AT                4
#define RDCU_FAIL_TOTAL_WORDS       (RDCU_FAIL_AT + RDCU_FAIL_RECORDS * \
                                     RDCU_FAIL_WORDS)

/* Events. */
#define RDCU_FAIL_E_SENSE           1UL /* ended CHECK CONDITION            */
#define RDCU_FAIL_E_TIMEOUT         2UL /* its timeout ran out (recorded
                                         * then, before any recovery)       */
#define RDCU_FAIL_E_ENDED           3UL /* ended by recovery or teardown:
                                         * the SRB status says how          */
#define RDCU_FAIL_E_REFUSED         4UL /* a RESPONSE IU refused it         */
#define RDCU_FAIL_E_LOCAL           5UL /* answered by the class driver,
                                         * never sent (RdcUsbUasNoAta-
                                         * PassThrough)                     */
#define RDCU_FAIL_E_OTHER           6UL /* another status from the device
                                         * (BUSY, a short transfer's error) */
#define RDCU_FAIL_E_FAST_RESET      7UL /* RdcUsbUasFastReset: the device
                                         * reset at once - a second timeout
                                         * after an answered ABORT TASK, or
                                         * a data cancel that never came
                                         * back (its transfers say which)   */
#define RDCU_FAIL_E_FINAL_TIMEOUT 8UL /* timed out with its
                                         * final IU in and its data
                                         * transfer outstanding - the
                                         * device reset, no ABORT TASK      */
#define RDCU_FAIL_E_REPLAYED        9UL /* answered by the class
                                         * driver with the drive's own
                                         * earlier refusal (5/20/00) of
                                         * that ATA PASS-THROUGH, never
                                         * sent                             */
#define RDCU_FAIL_E_GIVEN_UP       10UL /* due for event 8's
                                         * reset after 3 of them with no
                                         * data delivered between: the
                                         * drive given up until replugged */

/* Origins. */
#define RDCU_FAIL_O_CLASS           0UL /* the storage class driver's SRB   */
#define RDCU_FAIL_O_PROGRAM         1UL /* a program's pass-through or SMART */
#define RDCU_FAIL_O_INTERNAL        2UL /* the class driver's own command   */

/* Transfers, as the event found them. */
#define RDCU_FAIL_X_STATUS          0x01UL  /* the status read in flight    */
#define RDCU_FAIL_X_DATA            0x02UL  /* the data transfer in flight  */
#define RDCU_FAIL_X_COMMAND         0x04UL  /* the COMMAND IU in flight     */
#define RDCU_FAIL_X_CANCELLING      0x08UL  /* one of them being cancelled  */
#define RDCU_FAIL_X_FINAL           0x10UL  /* its SENSE or RESPONSE IU in  */
#define RDCU_FAIL_X_DATA_POSTED     0x20UL  /* a data transfer was posted   */

typedef struct _RDCU_FAILURES {
    ULONG Word[RDCU_FAIL_TOTAL_WORDS];
} RDCU_FAILURES, *PRDCU_FAILURES;

/*
 * Version 2, the same header and ring, then each entry's time - the class
 * driver's own seconds since its start, entry i's at RDCU_FAIL_TIMES_AT
 * + i - and the LUNs' ATA refusal bits (the drive's refusal of ATA
 * PASS-THROUGH, replayed; LUN n's two bits at 2n, bit 0 for (12), bit 1
 * for (16), LUNs 0 to 15). A bus that does not know version 2 refuses it;
 * the class driver then sends version 1.
 */
#define RDCU_FAIL_VERSION2          2UL
#define RDCU_FAIL_TIMES_AT          RDCU_FAIL_TOTAL_WORDS
#define RDCU_FAIL_ATA_AT            (RDCU_FAIL_TIMES_AT + RDCU_FAIL_RECORDS)
#define RDCU_FAIL_TOTAL_WORDS2      (RDCU_FAIL_ATA_AT + 1)

typedef struct _RDCU_FAILURES2 {
    ULONG Word[RDCU_FAIL_TOTAL_WORDS2];
} RDCU_FAILURES2, *PRDCU_FAILURES2;

/* ---- the resume state ------------------------------------------------ */

#define RDCU_RESUME_SIGNATURE       0x52383958UL    /* 'X98R' */
#define RDCU_RESUME_VERSION         1UL

/* Op. */
#define RDCU_RESUME_OP_QUERY        0UL /* State and Epoch only             */
#define RDCU_RESUME_OP_DECLARE      1UL /* the function is quiet: nothing in
                                         * flight, nothing sent until its
                                         * wake check (void at its next
                                         * transfer and at every resume's
                                         * end)                             */
#define RDCU_RESUME_OP_WITHDRAW     2UL /* any declaration void             */
#define RDCU_RESUME_OP_REPORT       3UL /* Value, the wake check's outcome,
                                         * for the bus's log only           */
#define RDCU_RESUME_OP_CYCLE        4UL /* the function's own device reset
                                         * failed: the device is cycled, the
                                         * cycle charged to its location as
                                         * a failed RESET_PORT's; a bus
                                         * that does not know the op
                                         * refuses it as INVALID            */

/* Status, beside the IRP's NTSTATUS. */
#define RDCU_RESUME_SUCCESS         0UL /* STATUS_SUCCESS                   */
#define RDCU_RESUME_INVALID         1UL /* signature, version, size or op;
                                         * STATUS_INVALID_PARAMETER         */

/* State: the controller's, as the request finds it. */
#define RDCU_RESUME_RUNNING         0UL /* its last resume finished: none
                                         * re-initialized it, or the
                                         * thread's pass that followed one
                                         * has kept or dropped the devices  */
#define RDCU_RESUME_PENDING         1UL /* suspended, or resumed with that
                                         * pass still to end                */
#define RDCU_RESUME_FAILED          2UL /* a resume failed, or the
                                         * controller is contained or
                                         * failed                           */

/* REPORT's Value: the wake check's outcome (the UAS class driver). */
#define RDCU_RESUME_RPT_RELEASED    1UL /* released, nothing to check       */
#define RDCU_RESUME_RPT_SAME        2UL /* released, the epoch unchanged    */
#define RDCU_RESUME_RPT_VERIFIED    3UL /* released, every LUN's medium
                                         * checked                          */
#define RDCU_RESUME_RPT_FAILED      4UL /* failed: the port cycled          */

typedef struct _RDCU_RESUME_STATE {
    ULONG Signature;            /* in:  RDCU_RESUME_SIGNATURE             */
    ULONG Version;              /* in:  RDCU_RESUME_VERSION               */
    ULONG Size;                 /* in:  sizeof(RDCU_RESUME_STATE)       */
    ULONG Op;                   /* in:  RDCU_RESUME_OP_*                */
    ULONG Value;                /* in:  REPORT's value; else 0            */
    ULONG Status;               /* out: RDCU_RESUME_SUCCESS / _INVALID  */
    ULONG State;                /* out: RDCU_RESUME_RUNNING etc.        */
    ULONG Epoch;                /* out: the device's resume epoch: one
                                 * more each time a re-initialization
                                 * kept it                                */
    ULONG Reserved[2];          /* in: 0; out: 0                          */
} RDCU_RESUME_STATE, *PRDCU_RESUME_STATE;

#endif /* RDCU_XFER_H */
