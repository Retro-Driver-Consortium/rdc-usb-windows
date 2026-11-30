/*
 * rdcu_qry.h - the answer of rdcuxhci.sys's query request,
 * IOCTL_RDCU_QUERY: the driver's log ring, its counter block and the
 * controller's PCI configuration, asked of the controller's own device
 * (\\.\RDCUXHC<k> on NT, \\.\HCD<n> on 98 SE and ME) in the framing
 * rdcucm.sys's IOCTL_XHCICM_LOG uses (its CM_QL_*). Shared byte for byte
 * by the driver (rdcu_hcd_door.c, rdcu_qry.c), the USB Tree and the host
 * tests, so it uses no DDK or Windows type: constants only.
 *
 * Every field is a little-endian 32-bit unsigned value at a fixed offset,
 * or a byte string; a reader takes bytes, never a structure overlay. A
 * layout change is a new XHQ_VERSION. Version 2 grows the header to 80
 * bytes - its first 64 version 1's, word for word - with the driver's
 * version and the storage transport part; a reader of version 2 takes
 * version 1 too, which has neither. Version 3 grows it to 88 bytes - its
 * first 80 version 2's - with the ports part; a reader of version 3 takes
 * versions 1 and 2 too. Version 4 grows it to 96 bytes with decoded
 * state words; its first 88 bytes keep version 3's header offsets.
 */

#ifndef RDCU_QRY_H
#define RDCU_QRY_H

/*
 * CTL_CODE(FILE_DEVICE_UNKNOWN 0x22, 0xA48, METHOD_BUFFERED,
 * FILE_ANY_ACCESS): a function code in the vendor range, beside
 * rdcucm.sys's 0xA40 to 0xA44 and this driver's 0xA49 (XHA_IOCTL,
 * rdcu_acpi.h), and none of the USB hub or USBUSER codes the door already
 * answers. No input. Opened with no access rights; a standard user may
 * read. Not gated by the door's enable step: what it serves follows
 * RdcUsbLogVerbosity instead (below).
 *   - output buffer < XHQ_HDR_BYTES_V1: STATUS_BUFFER_TOO_SMALL, nothing;
 *   - output buffer < the whole answer: STATUS_SUCCESS with the header
 *     alone, XHQ_O_BYTES the size needed (at most XHQ_MAX_BYTES) - only
 *     its first XHQ_HDR_BYTES_V1 bytes in a buffer under XHQ_HDR_BYTES,
 *     so a version 1 reader's 64-byte ask still reads the flags;
 *   - otherwise STATUS_SUCCESS, the whole answer.
 * A driver from before it answers STATUS_INVALID_DEVICE_REQUEST.
 */
#define XHQ_IOCTL               0x00222920UL
#define XHQ_MAGIC               0x51434858UL    /* 'XHCQ' */
#define XHQ_VERSION             4UL
#define XHQ_VERSION_1           1UL     /* a 64-byte header, no version
                                           word and no transport part   */
#define XHQ_VERSION_2           2UL     /* an 80-byte header, no ports
                                           part                         */

#define XHQ_VERSION_3           3UL

#define XHQ_HDR_BYTES           96UL
#define XHQ_HDR_BYTES_V3        88UL
#define XHQ_HDR_BYTES_V1        64UL
#define XHQ_HDR_BYTES_V2        80UL
#define XHQ_O_MAGIC             0UL
#define XHQ_O_VERSION           4UL
#define XHQ_O_BYTES             8UL     /* the whole answer; in a header
                                           alone, the size to ask for */
#define XHQ_O_FLAGS             12UL    /* XHQ_F_* */
#define XHQ_O_VERBOSITY         16UL    /* RdcUsbLogVerbosity applied */
#define XHQ_O_VERBOSITY_READ    20UL    /* ... as read from the registry */
#define XHQ_O_CTR_OFFSET        24UL    /* the counter block: XHCIHC_COUNTERS */
#define XHQ_O_CTR_BYTES         28UL    /* as little-endian words, 0 below
                                           level 1 */
#define XHQ_O_LOG_OFFSET        32UL    /* the log's text, oldest first; */
#define XHQ_O_LOG_BYTES         36UL    /* 0 below level 2 */
#define XHQ_O_PCI_OFFSET        40UL    /* configuration space 00h..FFh, */
#define XHQ_O_PCI_BYTES         44UL    /* 256 when read, else 0 */
#define XHQ_O_APPENDS           48UL    /* records the ring accepted */
#define XHQ_O_DROPPED           52UL    /* bytes the ring's wrap overwrote */
#define XHQ_O_PCI_STATE         56UL    /* XHQ_PCI_* */
#define XHQ_O_FLAVOUR           60UL    /* XHCI_SNAPSHOT_FLAVOUR_* (xhci.h) */
/* Version 2. */
#define XHQ_O_DRIVER_VERSION    64UL    /* the driver's version, a byte a
                                           field from the most
                                           significant (rdcu_verpk.h) */
#define XHQ_O_XPORT_OFFSET      68UL    /* the storage transport part:  */
#define XHQ_O_XPORT_BYTES       72UL    /* records, at every level      */
#define XHQ_O_XPORT_RECORD      76UL    /* one record, in bytes         */
/* Version 3. */
#define XHQ_O_PORTS_OFFSET      80UL    /* the ports part: one byte per */
#define XHQ_O_PORTS_BYTES       84UL    /* root port, at every level    */

/* Version 4: decoded state, little-endian words at every rung from 1.
 * No extension offsets or kernel addresses are part of this contract.
 * A reader takes exactly XHQ_FIELDS_WORDS words, so a word added or
 * moved is a new XHQ_VERSION, as any other layout change is. */
#define XHQ_O_FIELDS_OFFSET     88UL
#define XHQ_O_FIELDS_BYTES      92UL
#define XHQ_FIELDS_VERSION      1UL
#define XHQ_FLD_VERSION         0UL
#define XHQ_FLD_WORDS           1UL
#define XHQ_FLD_EVENT_32                 2UL /* EventCounts[0] */
#define XHQ_FLD_EVENT_33                 3UL /* EventCounts[1] */
#define XHQ_FLD_EVENT_34                 4UL /* EventCounts[2] */
#define XHQ_FLD_EVENT_35                 5UL /* EventCounts[3] */
#define XHQ_FLD_EVENT_36                 6UL /* EventCounts[4] */
#define XHQ_FLD_EVENT_37                 7UL /* EventCounts[5] */
#define XHQ_FLD_EVENT_38                 8UL /* EventCounts[6] */
#define XHQ_FLD_EVENT_39                 9UL /* EventCounts[7] */
#define XHQ_FLD_PORT_EVENTS_MAPPED       10UL /* PortEventsMapped */
#define XHQ_FLD_PORT_EVENTS_UNMAPPED     11UL /* PortEventsUnmapped */
#define XHQ_FLD_PORT_EVENT_CHANGES       12UL /* PortEventChanges */
#define XHQ_FLD_ROOT_HUB_INVALIDATES_OWED 13UL /* RootHubInvalidatesOwed */
#define XHQ_FLD_ROOT_HUB_INVALIDATES     14UL /* RootHubInvalidates */
#define XHQ_FLD_ROOT_HUB_INVALIDATES_GATED 15UL /* RootHubInvalidatesGated */
#define XHQ_FLD_LAST_PORT_EVENT_ID       16UL /* LastPortEventId */
#define XHQ_FLD_TOL_TOLERANCE            17UL /* Tol.Stats.Tolerance */
#define XHQ_FLD_TOL_CAP_MODE             18UL /* Tol.Stats.CapMode */
#define XHQ_FLD_TOL_AVG_TRB_MODE         19UL /* Tol.Stats.AvgTrbMode */
#define XHQ_FLD_TOL_CAP_APPLIED          20UL /* Tol.Stats.CapApplied */
#define XHQ_FLD_TOL_CONTAINED            21UL /* Tol.Stats.Contained */
#define XHQ_FLD_TOL_UNREADABLE           22UL /* Tol.Unreadable */
#define XHQ_FLD_TOL_CLOCK                23UL /* Tol.Clock */
#define XHQ_FLD_TOL_OBS_VALID            24UL /* Tol.Obs.Valid */
#define XHQ_FLD_TOL_OBS_INDEX            25UL /* Tol.Obs.Index */
#define XHQ_FLD_TOL_OBS_CYCLE            26UL /* Tol.Obs.Cycle */
#define XHQ_FLD_TOL_OBS_DRAIN_GEN        27UL /* Tol.Obs.DrainGen */
#define XHQ_FLD_TOL_OBS_START_GEN        28UL /* Tol.Obs.StartGen */
#define XHQ_FLD_TOL_OBS_STAMP            29UL /* Tol.Obs.Stamp */
#define XHQ_FLD_TOL_WINDOW_COUNT         30UL /* Tol.Window.Count */
#define XHQ_FLD_TOL_WINDOW_STAMP_0       31UL /* Tol.Window.Stamp[0] */
#define XHQ_FLD_TOL_WINDOW_STAMP_1       32UL /* Tol.Window.Stamp[1] */
#define XHQ_FLD_TOL_WINDOW_STAMP_2       33UL /* Tol.Window.Stamp[2] */
#define XHQ_FLD_TOL_WINDOW_REFUSED       34UL /* Tol.Window.Refused */
#define XHQ_FLD_TOL_DEAD_ARMED           35UL /* Tol.Dead.Armed */
#define XHQ_FLD_TOL_DEAD_START_GEN       36UL /* Tol.Dead.StartGen */
#define XHQ_FLD_TOL_DEAD_STAMP           37UL /* Tol.Dead.Stamp */
#define XHQ_FLD_IMOD_STATUS              38UL /* ImodStatus */
#define XHQ_FLD_IMOD_REQUESTED           39UL /* ImodRequested */
#define XHQ_FLD_IMOD_INTERVAL            40UL /* ImodInterval */
#define XHQ_FLD_IMOD_READBACK            41UL /* ImodReadback */
#define XHQ_FLD_REMOVED_DOORBELLS        42UL /* RemovedDoorbells */
#define XHQ_FLD_REMOVED_ERDP             43UL /* RemovedErdp */
#define XHQ_FIELDS_WORDS        44UL
#define XHQ_FIELDS_BYTES        (XHQ_FIELDS_WORDS * 4UL)

/*
 * The ports part: byte n - 1 is root port n's XHQ_PT_*, the fastest that
 * port can run as the controller's Supported Protocol capability states it
 * (XhciPortTop), for HCSPARAMS1.MaxPorts ports; none while the controller
 * is not started. The USB Tree's "can run faster" notice reads it.
 */
#define XHQ_PORTS_MAX           255UL
#define XHQ_PT_NONE             0UL     /* no protocol group claims it  */
#define XHQ_PT_USB2             1UL     /* a USB 2.0 port               */
#define XHQ_PT_SS               2UL     /* USB 3.x, 5 Gbit/s at most    */
#define XHQ_PT_SSP              3UL     /* USB 3.x, SuperSpeedPlus      */

/*
 * The storage transport part: one record per device record holding a
 * storage decision (the decision kept on the device record, which the
 * snapshot and the query read without walking a PDO chain), in Slot ID
 * order, at most XHQ_XPORT_MAX; the words of the snapshot's
 * XHCI_SNAPSHOT_HCD_X_* in the same order, to be kept equal to them.
 */
#define XHQ_XPORT_RECORD_BYTES  40UL
#define XHQ_XPORT_MAX           32UL    /* XHCI_MAX_SLOTS */
#define XHQ_X_SLOT              0UL     /* Slot ID */
#define XHQ_X_PORT              4UL     /* root port, 1-based */
#define XHQ_X_ROUTE             8UL     /* Route String */
#define XHQ_X_IFACE             12UL    /* bInterfaceNumber; 0xFF a device
                                           PDO */
#define XHQ_X_TRANSPORT         16UL    /* XHCI_XPORT_NONE .. _REFUSED */
#define XHQ_X_WHY               20UL    /* XHCI_XPORT_WHY_* */
#define XHQ_X_ALTERNATE         24UL    /* the setting selected */
#define XHQ_X_INPUTS            28UL    /* XHCI_XPORT_F_* */
#define XHQ_X_TRIPLE            32UL    /* class 7:0, subclass 15:8,
                                           protocol 23:16 */
#define XHQ_X_COUNT             36UL    /* storage interfaces decided */

#define XHQ_F_COUNTERS          0x01UL  /* level >= 1: the counters served */
#define XHQ_F_RECORDING         0x02UL  /* level >= 2: the ring fills */
#define XHQ_F_REFUSED           0x04UL  /* the value read was out of range
                                           and refused (the default applied) */
#define XHQ_F_EMITTED           0x08UL  /* RdcUsbLogDebugView drains the
                                           ring as it fills: the log is
                                           what it has not emitted yet */
#define XHQ_F_LOG_CUT           0x10UL  /* the oldest bytes may be the tail of
                                           a record: the log starts at the
                                           next one */
#define XHQ_F_WITHHELD          0x20UL  /* level 4: the ring holds kernel
                                           addresses. Set with
                                           XHQ_F_ADDRESSES and the log is
                                           served; a reader that knows this
                                           flag alone takes it as no log
                                           shown, and so does not call
                                           level 4 off */
#define XHQ_F_STARTED           0x40UL  /* the controller is started */
#define XHQ_F_FAILED            0x80UL  /* failed with no recovery coming:
                                           latched or contained, a
                                           terminal of XHQ_TERMINAL_LATCHED
                                           or more; the USB Tree's icon
                                           turns red on it */
#define XHQ_F_ADDRESSES         0x100UL /* level 4: the log is served as at
                                           levels 2 and 3, kernel addresses
                                           included */

/* XHCI_TOL_TERMINAL_FAILURES (xhci_tol.h), which this header cannot
 * include for a tool; the two are to be kept equal. 1, a failure with a
 * recovery still owed, is the driver putting it right itself. */
#define XHQ_TERMINAL_LATCHED    2UL

#define XHQ_PCI_READ            1UL     /* the 256 bytes as read */
#define XHQ_PCI_FAILED          3UL     /* a read was refused */
#define XHQ_PCI_ABSENT          4UL     /* the first DWORD read all ones */

#define XHQ_PCI_BYTES           256UL
#define XHQ_CTR_MAX             2048UL  /* room for the block to grow */
#define XHQ_LOG_MAX             16384UL /* XHCI_LOG_RING_BYTES */
#define XHQ_MAX_BYTES           (XHQ_HDR_BYTES + XHQ_CTR_MAX + XHQ_LOG_MAX + \
                                 XHQ_PCI_BYTES +                         \
                                 XHQ_XPORT_MAX * XHQ_XPORT_RECORD_BYTES + \
                                 XHQ_PORTS_MAX + XHQ_FIELDS_BYTES)
#define XHQ_ASK_BYTES           32768UL /* the reader's first buffer */

/*
 * IOCTL_RDCU_HOLDS: the tolerance's hold of every location
 * (XHCI_TOL_LOC.Hold, XHCI_TOL_HOLD_*), asked of the same device as the
 * query, at every RdcUsbLogVerbosity value: a hold is what the USB Tree
 * tells the user, not the log. A request of its own rather than a
 * part of the query, whose new version a reader of version 3 would refuse
 * whole. CTL_CODE(FILE_DEVICE_UNKNOWN 0x22, 0xA4A, METHOD_BUFFERED,
 * FILE_ANY_ACCESS); no input; no access rights needed.
 *   - output buffer < XHH_HDR_BYTES: STATUS_BUFFER_TOO_SMALL, nothing;
 *   - output buffer < the whole answer: STATUS_SUCCESS with the header
 *     alone, XHH_O_BYTES the size needed;
 *   - otherwise STATUS_SUCCESS, the whole answer: the header, then root
 *     port n's hold at byte n - 1 of the root part (XHH_O_ROOT bytes), then
 *     the hub locations in the driver's order (XHH_O_HUB bytes; location i
 *     is hub object i / XHH_O_HUB_PORTS, port i % XHH_O_HUB_PORTS + 1).
 * A driver from before it answers STATUS_INVALID_DEVICE_REQUEST. The bytes
 * are read with no lock, as the snapshot's windows read them: each whole,
 * the set not one instant.
 */
#define XHH_IOCTL               0x00222928UL
#define XHH_MAGIC               0x48434858UL    /* 'XHCH' */
#define XHH_VERSION             1UL
#define XHH_HDR_BYTES           32UL
#define XHH_O_MAGIC             0UL
#define XHH_O_VERSION           4UL
#define XHH_O_BYTES             8UL     /* the whole answer */
#define XHH_O_FLAGS             12UL    /* XHH_F_* */
#define XHH_O_ROOT              16UL    /* root locations, 0 not started */
#define XHH_O_HUB               20UL    /* hub locations, 0 not started */
#define XHH_O_HUB_PORTS         24UL    /* hub locations per hub object */
#define XHH_O_RESERVED          28UL
#define XHH_F_STARTED           0x01UL
#define XHH_ROOT_MAX            255UL   /* XHCI_TOL_ROOT_PORTS */
#define XHH_HUB_MAX             224UL   /* XHCI_TOL_HUB_LOCS */
#define XHH_MAX_BYTES           (XHH_HDR_BYTES + XHH_ROOT_MAX + XHH_HUB_MAX)

/*
 * The recovery-status request: why the controller was last reset (every
 * reset request gives its reason) and where it stands, for the USB Tree's
 * line of a controller stopped after repeated failures; beside the holds
 * request and for the same reason - a new query version would make every
 * installed reader of version 3 refuse the whole answer.
 * CTL_CODE(FILE_DEVICE_UNKNOWN 0x22, 0xA4B, METHOD_BUFFERED,
 * FILE_ANY_ACCESS); no input; no access rights; answered at every logging
 * level.
 *   - output buffer < XHR_HDR_BYTES: STATUS_BUFFER_TOO_SMALL, nothing;
 *   - output buffer < XHR_MAX_BYTES: STATUS_SUCCESS with the header alone,
 *     XHR_O_BYTES the size to ask for (XHR_LIFE_BYTES from a driver that
 *     serves the lifetime part), XHR_F_LIFETIME clear;
 *   - output buffer < XHR_LIFE_BYTES: STATUS_SUCCESS, the earlier whole
 *     answer: the header, XHR_REC_MAX records of XHR_REC_BYTES (newest
 *     first, XHR_O_RECORDS of them valid, the rest zero), then XHR_COUNTS
 *     words of the counts by reason; XHR_O_BYTES XHR_MAX_BYTES,
 *     XHR_F_LIFETIME clear;
 *   - otherwise STATUS_SUCCESS, the whole answer: the earlier one, then the
 *     lifetime part, XHR_O_BYTES XHR_LIFE_BYTES,
 *     XHR_F_LIFETIME set.
 * A controller not started answers the header with XHR_F_STARTED clear and
 * nothing else filled but the lifetime part. A driver from before it
 * answers STATUS_INVALID_DEVICE_REQUEST. Read with no lock but the
 * snapshot's windows' rule: each word whole, the set copied at one moment
 * under the controller lock, the lifetime part and XHR_F_STARTED inside
 * the door gate that every start and stop holds.
 *
 * The lifetime part, by which a reader that restarts a controller can tell
 * that a new start answers: the system time at the image's DriverEntry,
 * its two words as returned, and the image-wide number of the start this
 * FDO last began (CountersStart, 0 for none). Two answers whose three
 * words differ were made by different starts; equal words do not show the
 * same start. A reader of
 * the earlier layout asks with XHR_MAX_BYTES and keeps its whole answer.
 */
#define XHR_IOCTL               0x0022292CUL
#define XHR_MAGIC               0x52434858UL    /* 'XHCR' */
#define XHR_VERSION             1UL
#define XHR_HDR_BYTES           64UL
#define XHR_O_MAGIC             0UL
#define XHR_O_VERSION           4UL
#define XHR_O_BYTES             8UL     /* the whole answer */
#define XHR_O_FLAGS             12UL    /* XHR_F_* */
#define XHR_O_TERMINAL          16UL    /* 0 running, 1 owed, 2 and 3
                                           latched, 4 and 5 contained, 6
                                           the lost message */
#define XHR_O_RECOVERIES        20UL    /* recoveries begun, this start */
#define XHR_O_CALLS             24UL    /* reset requests, this start */
#define XHR_O_INVOLVED          28UL    /* records naming the newest's place */
#define XHR_O_ISO_VALUE         32UL    /* RdcUsbDeviceIsolation read */
#define XHR_O_ISO_LISTED        36UL
#define XHR_O_ISO_APPLIES       40UL
#define XHR_O_RETRY_VALUE       44UL    /* RdcUsbFailedRetrySec in
                                           effect: 0, or 2 to 600 */
#define XHR_O_RETRY_TRY         48UL    /* tries since the backing off last
                                           ended, held at 65534; the next
                                           try's number is this plus 1 */
#define XHR_O_RETRY_NEXT_S      52UL    /* about, seconds (the nominal
                                           tick); 0 due; XHR_NONE none */
#define XHR_O_CLOCK             56UL    /* the tolerance clock, ticks */
#define XHR_O_RECORDS           60UL    /* valid records, newest first */
#define XHR_F_STARTED           0x01UL
#define XHR_F_ISOLATION         0x02UL  /* the isolation fields are served */
#define XHR_F_RETRY             0x04UL  /* the retry fields are served */
/* With XHR_F_RETRY, the driver has seen this controller and will not try
 * it again by itself (EXCLUDED: its common buffer pinned, closed off, or
 * its interrupts lost). */
#define XHR_F_RETRY_NEVER       0x08UL
#define XHR_F_LIFETIME          0x10UL  /* the lifetime part follows the
                                           counts */
#define XHR_NONE                0xFFFFFFFFUL
#define XHR_REC_MAX             4UL
#define XHR_REC_BYTES           36UL
#define XHR_R_REASON            0UL     /* XHCI_WHY_* (xhci_tol.h) */
#define XHR_R_EXTRA             4UL
#define XHR_R_SLOT              8UL
#define XHR_R_ROOT              12UL    /* root port, 0 none named */
#define XHR_R_ROUTE             16UL    /* Route String */
#define XHR_R_VIDPID            20UL    /* (idVendor << 16) | idProduct */
#define XHR_R_CLOCK             24UL    /* the tolerance clock at it */
#define XHR_R_RECOVERIES        28UL    /* recoveries begun before it */
#define XHR_R_FLAGS             32UL    /* XHR_RF_* */
#define XHR_RF_LATCH            0x01UL  /* the record named at the latch */
#define XHR_COUNTS              26UL    /* XHCI_WHY_COUNTERS */
#define XHR_O_COUNTS            (XHR_HDR_BYTES + XHR_REC_MAX * XHR_REC_BYTES)
#define XHR_MAX_BYTES           (XHR_O_COUNTS + XHR_COUNTS * 4UL)
#define XHR_O_LIFE_TIME_LO      XHR_MAX_BYTES           /* 312 */
#define XHR_O_LIFE_TIME_HI      (XHR_MAX_BYTES + 4UL)   /* 316 */
#define XHR_O_LIFE_START        (XHR_MAX_BYTES + 8UL)   /* 320 */
#define XHR_LIFE_WORDS          3UL
#define XHR_LIFE_BYTES          (XHR_MAX_BYTES + XHR_LIFE_WORDS * 4UL)
#define XHR_REC_WORDS           9UL     /* one record's words, as passed in */
#define XHR_TICK_MS             100UL   /* XHCI_TOL_TICK_MS */

#endif /* RDCU_QRY_H */
