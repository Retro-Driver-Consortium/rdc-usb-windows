# 0267 - USB4 networking through the system's own NDIS on Windows 98 first edition, 95 and NT 3.1 to 4.0

Status: Proposed, revised after an independent design review (agree with
changes; every change taken). Roadmap task 17.3. Nothing is implemented.

## 1. What this record settles

USB4 and Thunderbolt networking is offered today on Windows 98 SE and later
only (`rdcunet.sys`, NDIS 5.0, a WDM lower edge). rdc-winwdm 1.4 removed its
NDIS translators, so Windows 95 and NT 3.1, 3.5, 3.51 and 4.0 have none, and
98 first edition (98 FE) is not offered it. This record gives those systems
networking through each system's own NDIS, reaching the connection manager
`rdcucm` by the table of `src/wdm/rdcu_cmnet.h`.

Settled here: what each system runs (section 2), the file split and the
interfaces the lanes code against (section 3), how each gets the table
(section 4), the changes to `rdcucm` (section 5), NT 3.1 (section 6), the
installer, packages and upgrade (section 7), tests (section 8), what
rdc-winwdm v1.4 is asked (section 9), user text (section 10), and the order
and lanes (section 11).

What stays: `rdcunet.sys` NDIS 5.0 and `rdcunet6.sys` on 98 SE and later,
and the table's shape (`XHCI_CM_NET_INTERFACE`, version 1). No controller
logic is added; frame splitting and joining is `net_frame.c`'s.

### 1.1 No rdc-winwdm NDIS part, anywhere

rdc-winwdm v1.4 has no NDIS feature, and nothing here depends on one.

- The native drivers use only each system's own NDIS (`NDIS.SYS` on NT,
  `NDIS.VXD` on 95 and 98) and rdc-winwdm's WDM side: WDMHOST's named
  devices on NT. On 95, rdc-winwdm is asked for nothing new (section 9); the
  hand-off goes through this repository's `RDCUPFW.VXD`.
- Nothing imports, loads, opens or checks for any rdc-winwdm NDIS part:
  `WKNDIS*`, `WKN51`, `WKN6`, `RDCN51P`, `NdisMaxLevel`, or any translator.
  The installer does not look for, ask for or name rdc-winwdm's NDIS
  component.
- `scripts/check-no-winwdm-ndis.ps1`, run by `make check` and the cut checks,
  checks built native driver imports, the network INF and OEMSETUP
  scripts of this record, and installer source files. It fails on matches
  for `wkndis`, `wkn51`, `wkn6`, `rdcn51p`, or `ndismaxlevel`.
  Host fixtures cover altered inputs and a missing source directory.
  The native pair rig lives in lane scratch and is outside the repository
  and the release gate for this release.
- Final guest legs run on a v1.4 kit. Until one exists, early legs may use
  v1.3 and each such record says it is not v1.4 proof.
- A machine with v1.3's NDIS translator still installed: v1.4 Setup refuses
  to install over v1.3 and the documents tell the user to remove v1.3 first
  with its own uninstaller. No migration code, no detection. The install and
  known-limitations pages repeat that line where networking is described.

### 1.2 Prior art carried over

rdc-winwdm's own translators already implement these native edges and passed
traffic on guests: `WKNDIS31` (an NDIS 3.0 full MAC for NT 3.1,
`src/ndis/wkn31mac.c`), `WKNDIS3` (a serialized NDIS 3.0 miniport for NT 3.50
to 4.0, `wkn3mini.c`), `WKNDIS95` (`wkn95.c`, `wkn95vmm.asm`, a `.SYS` miniport
loaded by `NDIS.VXD`), with the shared `wkntr.c`, `wkntrnt.c` and `wknimage.c`,
and rdc-winwdm record 0030 sections 3.6 to 3.7a. The edges here are based on
them, with `XHCI_CM_NET_INTERFACE` (through the core) in place of their
`WKN_HOST_INTERFACE` underneath. They are read with `git show` at rdc-winwdm
905ac1928, since v1.4 deletes them. Both repositories are GPL-2.0-or-later, so
code may be carried over: each carried file gets its row in
`docs/legal-provenance.md` (repository, path, blob, notices kept) and is named
in the file's own header. Readings of the originals (NT 3.1 with a real
adapter, 10 of 10 pings; NT 3.51 and 4.0 DHCP; NT 3.50 pended-OID pass) are
evidence for the shape, not for this driver.

## 2. What each system runs

Facts are from public documentation or the repository's own records, and
marked [inf] where no guest of that system has read them.

| System | Image | NDIS | Notes |
|---|---|---|---|
| 98 SE, ME and later | existing `rdcunet.sys` (NDIS 5.0) | unchanged | |
| 98 FE | first leg: the existing `rdcunet.sys` and `rdcunet.inf`, with a serialized, deferred mode on first edition | the system's own, Microsoft lists 4.1 | see below |
| NT 3.5, 3.51, 4.0 | one new `rdcunet.sys`, NDIS 3.0 serialized miniport | 3.0 on 3.5 and 3.51, 4.0 on NT 4.0 (NT 4.0 loads 3.0 miniports) | one build, one import list, one lane |
| 95 | new miniport, NT image format, `NDIS.SYS` names only | 3.1 `NDIS.VXD` | hand-off through `RDCUPFW.VXD` |
| NT 3.1 | full MAC | 3.0 MAC only | section 6 |

**98 FE.** Record 0226 section 2 checked the 46 imports of the NDIS 5.0
`rdcunet.sys` against the first edition's tables and none is missing;
`scripts/imports/systems-9x.list` already holds `rdcunet.sys-x86.allow` for
98 FE; `docs/gap-analysis/facts.md` F10 and F11 record that 98 FE's
`NDIS.VXD` registers `NdisMGetDeviceProperty` and the imports of two NDIS 5.0
WDM-lower-edge miniports. The maintainers' statement that 98 FE is NDIS 4.0
and Microsoft's 4.1 stand beside that reading. What is unknown is only
whether 98 FE's NDIS accepts deserialized operation: it is unread there
(Microsoft's table lists deserialized drivers for 98 SE, and vendors built
serialized 5.0 even for SE and Me). The lower edge is read: an NDIS 5.0 USB
test fixture, serialized, using `NdisMGetDeviceProperty` and `IoCallDriver`,
passed DHCP, ping, unplug and replug and a cold start on 98 FE natively
(rdc-winwdm `docs/testing/ndis-host.md`, section 28), and 98 FE's NDIS and
NTKERN name catalogs hold every name the 5.0 `rdcunet.sys` imports. So 98 FE
takes the existing image with a first-edition flavour that registers
serialized (no `NDIS_ATTRIBUTE_DESERIALIZE`) with its upcalls made by
the NDIS miniport timer (section 4.2). `NetCmIfAcquire` works unchanged, since the net PDO is a real NTKERN devnode and the miniport
finds it by `NdisMGetDeviceProperty`. The change is chosen at run time: one
image, a first-edition check at initialize (the system's version, as the
image already reads it through `RdcuPlatIsNt` and its siblings) that registers
serialized; on 98 SE and later nothing changes. The receive path stays
`NdisMIndicateReceivePacket`, whose import resolves on 98 FE, for the first
leg; an indicate-plus-TransferData path is added only if the reading shows
packet indication fails. Lane 3 owns the change in `ndis5/rdcu_n5_main.c` and
`rdcu_n5_data.c`. The first 98 FE leg is the existing
image and INF on the 98 FE PCI base, in that mode: adapter appears, link,
ping. If it fails, 98 FE takes the 95 image, with the 95 hand-off and devnode
binding (section 4.3). The 98 FE reading is a task of
its own (section 11).

**Why one NDIS 3.0 image for NT.** NT 3.5, 3.51 and 4.0 all load an NDIS 3.0
miniport. NDIS 4.0 serialized offers this driver nothing: one send at a time
and whole-frame indications. One image means one build, one list, one leg
set, one lane.

What `rdcunet.sys`'s NDIS 5.0 code uses that NT 3.50 to 4.0 lack, and its
replacement in the NT edge (export lists read from the systems' own
`NDIS.SYS`): `NdisMSetAttributesEx` and `NDIS_ATTRIBUTE_DESERIALIZE` become
`NdisMSetAttributes(h, ctx, FALSE, NdisInterfaceInternal)` with the four
interrupt handlers NULL (non-NULL no-ops crashed NT 4.0); `NdisMIndicateReceivePacket`
becomes `NdisMEthIndicateReceive` (the miniport block's `EthDB` at D8h) with the
whole frame as lookahead and a synchronous `TransferData`;
`NdisMGetDeviceProperty` becomes the name lookup of section 4.1;
`NdisAllocateMemoryWithTag` becomes `NdisAllocateMemory`; `NdisMSleep` becomes
`KeDelayExecutionThread`; `NdisAdjustBufferLength`, `NdisFreePacket` and
`NdisFreePacketPool` become their 3.0-era forms; completions are
`NdisMQueryInformationComplete` and `NdisMSetInformationComplete`; shutdown is
`NdisMRegisterAdapterShutdownHandler`; and the direct DPC upcalls are never
taken, since a serialized miniport may not call NDIS from `rdcucm`'s DPC.

Shape of the 3.0 miniport: serialized, so NDIS serializes its entry points.
The table's callbacks (`LinkChange`, `Receive`, `TxDone`) run on `rdcucm`'s
thread and DPC; they copy into the core's queues under the core's lock and
`Kick` the edge. The edge's NDIS timer routine, which NDIS runs serialized,
drains the queues (`RdcuNcRun`), indicates frames and completes sends. On NT a
0 ms `NdisMSetTimer` fires on the next clock tick (about 10 to 15 ms), so the
receive queue holds a tick's worth of frames and the expected throughput is
stated in the release text as modest; on 95 the edge runs a periodic timer
instead (section 4.3).

Names: images are `rdcunet.sys` in each family's `cm\tbnet\`; source files
take the `rdcu_` prefix. Toolchain: MSVC 6.0 and the Windows 2000 DDK with
`NDIS30_MINIPORT`, per-level allow lists under `scripts/imports/`. The NT
list holds `NDIS.SYS` names found in the kit's `ndis.lib` for NDIS 3.0, the
HAL's port and spin-lock names, and the few kernel names of section 4.1. The
95 list holds `NDIS.SYS` names only: no kernel and no HAL name.

## 3. File split and interfaces

`src/wdm/net` (existing, with `ndis5`, `ndis6`) gains `src/wdm/net/ndisn`,
the new miniport folder. `net_frame.c` is the core's `src/usb4` file already
linked by `ndis5`.

| File | Lane | Holds |
|---|---|---|
| `src/wdm/net/rdcu_net_cmif.c/.h`, `rdcu_net_upq.c/.h` | exists | unchanged. WDM-only glue (it calls `IoAllocateIrp`, `KeWaitForSingleObject`, and so on): linked ONLY through `rdcu_nc_lookup_nt.c`, never into the 95 image |
| `ndisn/rdcu_nc.h` | core | the core interface below |
| `ndisn/rdcu_nc.c`, `rdcu_nc_oid.c` | core | the core and the OID answers, as pure functions of core state; no NDIS and no WDM header; the table's wrappers (reserve, commit, query) stay pure |
| `ndisn/rdcu_nc_lookup.h` | core | the lookup interface below |
| `ndisn/rdcu_nc_mbox.h` | core | the 9x mailbox layout (3.3); `RDCUPFW.VXD` code (memory, header, DDB reference) is lane 3's, coded against it |
| `ndis5/rdcu_n5_main.c`, `rdcu_n5_data.c` | lane 3 | the 98 FE flavour of the existing NDIS 5 image (section 2) |
| `ndisn/rdcu_nc_lookup_nt.c` | NT lane | name lookup, work-item attach and re-attach (4.1) |
| `ndisn/rdcu_nc_lookup_95.c` | 95 lane | the `RDCUPFW.VXD` mailbox client (4.3) |
| `ndisn/rdcu_nt_main.c`, `rdcu_nt_data.c`, `sources`, `makefile`, `rdcunet.rc`, `oemsetup.inf` | NT 3.5-4.0 lane | the NDIS 3.0 miniport edge and its NT build |
| `ndisn/rdcu_95_main.c`, `rdcu_95_data.c`, `sources95`, `rdcun95.inf` | 95 lane | the 95 edge, image and Net-class INF |
| `ndisn/rdcu_31_mac.c`, `sources31`, `oemsetup31.inf` | NT 3.1 lane | the full MAC edge |

Lane 1 (core and shared areas, landing first) alone owns, besides the files
marked core: the `rdcucm` change (section 5), the installer rows and upgrade
(section 7), the package script, `scripts/imports/systems-*.list` and the
per-level allow-list skeletons, `scripts/check-no-winwdm-ndis.ps1`, the
`tests/host` registration, the `tests/guests/ndis3net` harness skeleton,
`docs/using/settings.md`, the release text, and the roadmap rows. Edge lanes
deliver only their own files, their allow list, their INF and their guest
leg, and never edit a shared file.

### 3.1 The core interface (`rdcu_nc.h`)

No NDIS and no WDM header; plain types are defined in the header. Status
numbers are the values of `ndis.h`, written out. This text is frozen: the edge
lanes code against it, and a change goes through the lane that owns the core.

```c
/* rdcu_nc.h - the pure core of the native network miniports. */
typedef unsigned char  RDCU_U8;
typedef unsigned short RDCU_U16;
typedef unsigned long  RDCU_U32;

#define RDCU_NC_OK            0x00000000UL   /* NDIS_STATUS_SUCCESS */
#define RDCU_NC_PENDING       0x00000103UL   /* NDIS_STATUS_PENDING */
#define RDCU_NC_FAILURE       0xC0000001UL
#define RDCU_NC_NOT_SUPPORTED 0xC00000BBUL
#define RDCU_NC_INVALID_LEN   0xC0010014UL
#define RDCU_NC_INVALID_DATA  0xC0010015UL
#define RDCU_NC_BUF_TOO_SHORT 0xC0010016UL
#define RDCU_NC_RESOURCES     0xC000009AUL

#define RDCU_NC_SEND_ACCEPTED 0   /* queued to the USB4 ring */
#define RDCU_NC_SEND_FULL     1   /* no descriptor: the edge fails RESOURCES;
                                   * RdcuNcRun later calls SendResources */
#define RDCU_NC_SEND_DOWN     2   /* link down: edge completes OK, dropped (counted) */

typedef struct _RDCU_NC RDCU_NC;           /* opaque */
typedef void *RDCU_NC_TOKEN;               /* the edge's send handle (a packet) */

/* LOCK RULE. The core's lock is the host's Lock/Unlock. RdcuNcRun calls
 * Indicate, IndicateDone, SendDone, LinkStatus and SendResources with that
 * lock RELEASED, and RdcuNcSend, RdcuNcQuery and RdcuNcSet may be called from
 * inside any of them (a protocol sending from its receive handler on the full
 * MAC, and the MAC's own loopback). The core never calls a host callback
 * other than Lock, Unlock, NowMs and Kick while holding the lock, and an edge
 * must not hold the lock Lock takes while it calls the core. On NT 3.1 Lock
 * and Unlock are the MAC adapter's spin lock; the MAC does not hold it across
 * a call into the core. */
typedef struct _RDCU_NC_HOST {
    RDCU_U32 Size;                         /* sizeof(RDCU_NC_HOST) */
    void *EdgeContext;
    /* Memory, nonpaged, IRQL <= DISPATCH. */
    void *(*Alloc)(void *ctx, RDCU_U32 bytes);
    void  (*Free)(void *ctx, void *p, RDCU_U32 bytes);
    /* One lock around the core's queues; DISPATCH or above, never nested.
     * NT: NdisAcquireSpinLock. 95: the system's masking lock. */
    void  (*Lock)(void *ctx);
    void  (*Unlock)(void *ctx);
    /* Milliseconds from a free-running clock; any IRQL. */
    RDCU_U32 (*NowMs)(void *ctx);
    /* Ask for RdcuNcRun at the edge's next timer. May be called from any
     * thread or DPC; on 95 it only sets an interlocked flag. */
    void  (*Kick)(void *ctx);
    /* Copy n bytes of the send `token` from `offset` into dst. The core
     * copies once, straight into the reserved USB4 frames. DISPATCH. */
    void  (*CopyPacket)(void *ctx, RDCU_NC_TOKEN token, RDCU_U32 offset,
                        RDCU_U8 *dst, RDCU_U32 n);
    /* Receive indication, only from RdcuNcRun, at DISPATCH, lock released.
     * The frame is valid until the call returns. The edge indicates the WHOLE
     * frame as the lookahead (14-byte header, lookahead and size = the rest);
     * TransferData copies from that frame during the indication, before
     * Indicate returns, synchronously. */
    void  (*Indicate)(void *ctx, const RDCU_U8 *frame, RDCU_U32 len);
    /* Once after each RdcuNcRun batch that indicated any frame. */
    void  (*IndicateDone)(void *ctx);
    /* A send completed; `ok` 1 or 0. Only from RdcuNcRun. */
    void  (*SendDone)(void *ctx, RDCU_NC_TOKEN token, RDCU_U32 ok);
    /* Descriptors freed after a RDCU_NC_SEND_FULL: the edge may send again
     * (NT and 95: NdisMSendResourcesAvailable; the full MAC retries from its
     * own queue). Only from RdcuNcRun. */
    void  (*SendResources)(void *ctx);
    /* The link changed. Only from RdcuNcRun. */
    void  (*LinkStatus)(void *ctx, RDCU_U32 up);
    void  (*Log)(void *ctx, const char *what, RDCU_U32 value);
} RDCU_NC_HOST;

typedef struct _RDCU_NC_LINKINFO {
    RDCU_U32 Size;
    RDCU_U32 LinkUp;
    RDCU_U8  Mac[6];
    RDCU_U8  Pad[2];
    RDCU_U32 Mbps;                 /* 0 when unknown */
    RDCU_U32 MaxFrame;             /* Ethernet frame, 1514 */
} RDCU_NC_LINKINFO;

typedef struct _RDCU_NC_STATS {
    RDCU_U32 Size;
    RDCU_U32 TxOk, TxErr, RxOk, RxErr, RxNoBuf, TxDown, RxNotUp, TxFullWaits;
    RDCU_U32 TxBytesLo, TxBytesHi, RxBytesLo, RxBytesHi;
} RDCU_NC_STATS;

struct _RDCU_LK;                            /* rdcu_nc_lookup.h */

/* PASSIVE_LEVEL. Create does no lookup. OK or FAILURE (nothing allocated). */
RDCU_U32 RdcuNcCreate(const RDCU_NC_HOST *host, RDCU_NC **out);
/* PASSIVE_LEVEL, bounded. Frees the core; the edge has completed DetachStep
 * (or never attached). */
void     RdcuNcDestroy(RDCU_NC *nc);

/* Attach and detach are steps, <= DISPATCH_LEVEL, called from the edge's
 * timer until they stop returning RDCU_NC_PENDING. They never wait.
 * AttachStep: RdcuLkReady for the table; the table's QueryInfo polled for a
 * MAC that is not all zero (no wait, PENDING until it is, FAILURE after 5000
 * ms by NowMs); then RdcuLkServiceOpen and RdcuLkServiceDone (on NT the lookup's
 * work item does the PASSIVE Open; on 95 the mailbox does). Returns OK once the
 * service is open, PENDING to be called again on the next tick, or FAILURE (the
 * edge retries from the start after RdcuNcDetachStep). DetachStep: the
 * lookup's ServiceClose and ServiceDone; OK once closed, so that no callback
 * comes after. */
RDCU_U32 RdcuNcAttachStep(RDCU_NC *nc, struct _RDCU_LK *lk);
RDCU_U32 RdcuNcDetachStep(RDCU_NC *nc);
RDCU_U32 RdcuNcIsAttached(const RDCU_NC *nc);

/* <= DISPATCH_LEVEL. */
RDCU_U32 RdcuNcSend(RDCU_NC *nc, RDCU_NC_TOKEN token, RDCU_U32 len); /* RDCU_NC_SEND_* */
/* DISPATCH_LEVEL, the edge's timer routine. Drains receive and send
 * completions into the host callbacks; the only caller of Indicate,
 * IndicateDone, SendDone, SendResources and LinkStatus. */
void     RdcuNcRun(RDCU_NC *nc);

/* <= DISPATCH_LEVEL. `oid` is the NDIS OID; results are RDCU_NC_*. */
RDCU_U32 RdcuNcQuery(RDCU_NC *nc, RDCU_U32 oid, void *buf, RDCU_U32 buflen,
                     RDCU_U32 *written, RDCU_U32 *needed);
RDCU_U32 RdcuNcSet(RDCU_NC *nc, RDCU_U32 oid, const void *buf, RDCU_U32 buflen,
                   RDCU_U32 *read, RDCU_U32 *needed);
void     RdcuNcLinkInfo(RDCU_NC *nc, RDCU_NC_LINKINFO *out);
void     RdcuNcGetStats(RDCU_NC *nc, RDCU_NC_STATS *out);
```

Contract notes. Sends while the link is down complete with success and are
dropped and counted (`RDCU_NC_SEND_DOWN`), as NDIS 3.0 protocols expect.
`OID_GEN_MEDIA_CONNECT_STATUS` is answered only where the level has it. The
full MAC loops back its own sends itself (`EthShouldAddressLoopBack`, then
indicate through the filter), since NDIS does not do it for a MAC; its
`Lock`/`Unlock` are the MAC adapter's spin lock and it does not hold that lock
across a call into the core (the lock rule above); its timer is
non-serialized (section 6). Filter changes
(`OID_GEN_CURRENT_PACKET_FILTER`, multicast list) reach the core by
`RdcuNcSet`. The core's table wrappers (reserve, commit, query) are in
`rdcu_nc.c` and call the table's function pointers directly; `rdcu_net_cmif.c`
is not linked into the core.

### 3.2 The lookup interface (`rdcu_nc_lookup.h`)

The one thing that differs between NT and 95. The lookup yields the table
(`XHCI_CM_NET_INTERFACE`) with its reference held, and tells the edge when it
goes away. Frozen with section 3.1.

```c
/* rdcu_nc_lookup.h - how an edge finds rdcucm's network table. */
#include "../../rdcu_cmnet.h"        /* XHCI_CM_NET_INTERFACE */

typedef struct _RDCU_LK RDCU_LK;     /* opaque, one per adapter instance */

/* PASSIVE_LEVEL. Starts looking for adapter `ordinal` (0 for the first NHI)
 * and keeps looking until RdcuLkClose or the platform's wait limit.
 * On 95, `waitSeconds` sets when the mailbox poll slows (0 = normal rate).
 * Never blocks the caller. NT: a work item; 95: the mailbox. */
RDCU_U32 RdcuLkOpen(RDCU_U32 ordinal, RDCU_U32 waitSeconds, RDCU_LK **out);
/* 1 when a table is held and usable. Valid until RdcuLkGone reads 1 or
 * RdcuLkClose. <= DISPATCH_LEVEL (a flag read). */
RDCU_U32 RdcuLkReady(const RDCU_LK *lk, XHCI_CM_NET_INTERFACE *table);
/* 1 when the held table was revoked (NHI stopped or removed): the edge
 * detaches, and the lookup, still open, looks again by itself. <= DISPATCH. */
RDCU_U32 RdcuLkGone(const RDCU_LK *lk);
/* The table's Open and Close, run on the lookup's own context (NT: its work
 * item, at PASSIVE_LEVEL; 95: the mailbox, performed by rdcucm's thread). Both
 * are callable at <= DISPATCH_LEVEL and never wait: they post the request and
 * return OK (done at once) or PENDING. RdcuLkServiceDone reads 1 when the
 * last posted request (Open or Close) has finished, with its result in
 * *status (an XHCI_CM_NET_* value). After a Close is done, no callback of the
 * table comes. */
RDCU_U32 RdcuLkServiceOpen (RDCU_LK *lk, const XHCI_CM_NET_CALLBACKS *cb,
                            void *ctx, const XHCI_CM_NET_CONFIG *cfg);
RDCU_U32 RdcuLkServiceClose(RDCU_LK *lk);
RDCU_U32 RdcuLkServiceDone (RDCU_LK *lk, long *status);
/* PASSIVE_LEVEL, bounded. Releases the table and the lookup; nothing is held
 * after. On 95 the halt may transfer the claim before closing the lookup. */
void     RdcuLkClose(RDCU_LK *lk);
```

`RdcuNcAttachStep` and `RdcuNcDetachStep` are written over these and the
table's own function pointers.

### 3.3 The mailbox layout (`rdcu_nc_mbox.h`)

Owned by lane 1 and frozen with the core headers. Three components share it:
`RDCUPFW.VXD` (lane 3 owns the VxD code: it holds the memory and the DDB), the
`rdcucm` publish side (lane 1), and `rdcu_nc_lookup_95.c` (lane 3). It carries
no NDIS and no WDM header; it includes `rdcu_cmnet.h` only for the table type.

```c
/* rdcu_nc_mbox.h - the 9x rendezvous between rdcucm and a native miniport. */
#include "rdcu_nc.h"

#include "../../rdcu_cmnet.h"

/* Finding it: the VMM service Get_DDB(Undefined_Device_ID = 0, "RDCUPFW ")
 * returns RDCUPFW.VXD's DDB; its DDB_Reference_Data (DDB + 2Ch) is the
 * address of one RDCU_MBOX in the VxD's locked data, valid while the VxD is
 * loaded (static, never unloads). Both sides check Magic and Version. */
#define RDCU_MBOX_DDB_NAME      "RDCUPFW "
#define RDCU_MBOX_MAGIC         0x3158424DUL        /* 'MBX1' */
#define RDCU_MBOX_VERSION       1UL
#define RDCU_MBOX_SLOTS         4UL                 /* one per NHI ordinal */

/* Slot states. */
#define RDCU_MBOX_EMPTY         0UL   /* nothing published */
#define RDCU_MBOX_PUBLISHED     1UL   /* Table valid, no miniport owns it */
#define RDCU_MBOX_CLAIMED       2UL   /* a miniport owns it (Owner) */
#define RDCU_MBOX_REVOKED       3UL   /* Table withdrawn; owner must release */

/* The slot's volatile 32-bit words are read and written with interlocked
 * operations. Writers are named beside the fields. Structure
 * fields (Table, OpenCallbacks, OpenConfig) are written by their one writer
 * before the interlocked Seq or State write that publishes them, and are read
 * only after it. A reader that sees State PUBLISHED or CLAIMED reads
 * Generation before and after it reads anything else and discards the read if
 * it changed.
 *
 * REFERENCES AND RELEASE. rdcucm's publish reference (taken by cmNetFill)
 * belongs to the slot; rdcucm drops it itself after a revoke. A claimant takes
 * its OWN InterfaceReference after its claim compare-exchange succeeds, and at
 * release calls InterfaceDereference FIRST, then compare-exchanges State
 * CLAIMED -> PUBLISHED. If that compare-exchange fails because the slot is
 * REVOKED, the claimant writes Released = 1 (exactly once) and nothing else; it
 * does the same at once, without the compare-exchange, if it finds the slot
 * REVOKED after its claim and before it took the reference. The claimant reads
 * Table and Generation only AFTER its claim has succeeded, never before, so a
 * claim that succeeds against a newer publication than the one it saw is
 * simply a claim of that publication. Only a revoked claimant writes
 * Released = 1. rdcucm clears it before leaving REVOKED, after the
 * claimant has finished. Claims are exclusive.
 *
 * TRANSITIONS. After ending service, rdcucm exchanges State to REVOKED,
 * then increments Generation. If the prior state was CLAIMED, it waits
 * for Released == 1 or Owner == 0xFFFFFFFF in cmNetMboxWithdraw's loop
 * (CM_NET_REF_WAIT_MS). A timeout retains the slot and its publish
 * reference for a later retry. A claimant checks
 * State as well as Generation when accepting a result: State can already
 * be REVOKED before the generation increment becomes visible. Once no
 * claimant is outstanding, rdcucm retires any pending request sequences,
 * drops its publish reference, clears Released and Owner, and sets State
 * EMPTY. A new publication starts in EMPTY.
 *
 * ABANDONED. Owner == 0xFFFFFFFF means that the claimant detached its
 * resident callback record, drained forwarding calls, posted Close
 * without waiting, and transferred its InterfaceReference to rdcucm.
 * If Close was already posted, the claimant leaves its sequence as is.
 * If the slot is already REVOKED, the claimant leaves the request
 * sequences as they are because the publisher is already ending service.
 * The interlocked Owner write is the claimant's last slot access. The
 * claimant never writes Released and never calls InterfaceDereference.
 * A new claimant writes its own Owner cookie after claiming as usual.
 *
 * After ending service on revoke, rdcucm accepts either Released == 1
 * or Owner == 0xFFFFFFFF for a formerly CLAIMED slot. It tests both
 * conditions throughout the wait, including on retries of a timed-out
 * revoke. In the ABANDONED case rdcucm drops the claimant's reference
 * itself, once, in addition to its publish reference. It retires both
 * request sequences, clears Released and sets EMPTY. A claimant that
 * signals Released still drops its own reference before signalling.
 *
 * The publisher skips outstanding Open and Close requests once it
 * observes ABANDONED. An already selected Close may finish harmlessly
 * because the resident record has been detached. If a selected Open
 * races with abandonment, the publisher still ends service and drains
 * publisher-side callbacks before retiring or reusing the slot.
 *
 * REQUESTS AND CLOSE. Normal release requires the service closed and all
 * requests finished. On observing REVOKED, the claimant completes any
 * outstanding Open locally with XHCI_CM_NET_E_STATE and any pending or
 * subsequent Close locally with XHCI_CM_NET_OK, without updating the shared
 * request or done words. It makes no further mailbox access after signalling
 * Released. After the claimant is gone, rdcucm catches each DoneSeq up to
 * its ReqSeq (OpenStatus = XHCI_CM_NET_E_STATE before an abandoned Open's
 * DoneSeq). A new claimant increments the current ReqSeq for each posted
 * request. This prevents a revoked request from running on the next table. */
typedef struct _RDCU_MBOX_SLOT {
    volatile RDCU_U32 State;       /* rdcucm: EMPTY/PUBLISHED/REVOKED;
                                    * publish writes Table and Generation first;
                                    * miniport: PUBLISHED -> CLAIMED by
                                    * compare-exchange, CLAIMED -> PUBLISHED
                                    * after InterfaceDereference */
    volatile RDCU_U32 Generation;  /* rdcucm: +1 at every publish and revoke */
    volatile RDCU_U32 Owner;       /* Owner is a claimant cookie or 0xFFFFFFFF (ABANDONED). The claimant
                                    * sets the cookie after claiming and may replace it with ABANDONED
                                    * once after taking its reference. Before making a new publication
                                    * visible, the publisher clears Owner so a revoke racing with a new
                                    * claim cannot mistake a stale marker for a transferred reference. */
    volatile RDCU_U32 Released;    /* miniport: 1 on REVOKED after its last use;
                                    * rdcucm clears it before leaving REVOKED */
    XHCI_CM_NET_INTERFACE Table;   /* rdcucm: a copy, holding one reference */
    /* Open request: the miniport writes everything but OpenDoneSeq and
     * OpenStatus, then increments OpenReqSeq last. rdcucm's thread performs
     * Open when OpenReqSeq != OpenDoneSeq, then writes OpenStatus and sets
     * OpenDoneSeq = OpenReqSeq last. */
    volatile RDCU_U32 OpenReqSeq;           /* miniport */
    XHCI_CM_NET_CALLBACKS OpenCallbacks;    /* miniport */
    void * volatile OpenContext;             /* miniport */
    XHCI_CM_NET_CONFIG OpenConfig;          /* miniport */
    volatile RDCU_U32 OpenDoneSeq;          /* rdcucm */
    volatile long OpenStatus;               /* rdcucm: XHCI_CM_NET_* */
    /* Close request, the same way: CloseReqSeq (miniport), CloseDoneSeq
     * (rdcucm). After CloseDoneSeq matches, no callback comes. */
    volatile RDCU_U32 CloseReqSeq;          /* miniport */
    volatile RDCU_U32 CloseDoneSeq;         /* rdcucm */
} RDCU_MBOX_SLOT;

typedef struct _RDCU_MBOX {
    RDCU_U32 Magic;                /* RDCUPFW.VXD, at its init */
    RDCU_U32 Version;
    RDCU_U32 Size;                 /* sizeof(RDCU_MBOX) */
    RDCU_U32 Slots;                /* RDCU_MBOX_SLOTS */
    RDCU_MBOX_SLOT Slot[RDCU_MBOX_SLOTS];
} RDCU_MBOX;
```

RDCUPFW.VXD publishes the mailbox at the start of a locked allocation.
Immediately after it, the locked STB1 version 1 table contains its size,
four stdcall entry points, and four per-ordinal records. The entry
points select the record through the callback context. The mailbox
version, byte count, slot layout and DDB reference retain their values.
rdcucm runs the requests on its own thread. The miniport claims the slot
and owns the record until it releases or abandons the claim. Before
another claimant can attach its record, the publisher must finish
ending service and drain all invocations of the preceding publication's
callbacks. The header comment defines the reference and revoke protocol.

## 4. How each system obtains the table

### 4.1 NT 3.5, 3.51, 4.0 (and 3.1's lookup)

`rdcucm` runs hosted in `WDMHOST.SYS`. In rdc-winwdm's `src/host/hdriver.c`,
`WhIoCreateDevice` makes real named NT devices and `WhAdoptDevice` marks a
hosted driver that owns an adopted device as references- and IRPs-unknown and
holds its unload (`WhUnloadHold`; its comment says native dispatch can enter
without a host thunk). So a native driver can open the PDO by name and send it
IRPs that reach `rdcucm`'s own dispatch.

1. The PDO's own name `\Device\RdcuCmNet<serial>` grows with each re-creation,
   so `rdcucm` also makes a symbolic link per NHI ordinal,
   `\DosDevices\RdcuCmNet<ordinal>` (`IoCreateSymbolicLink`, present on NT 3.1
   and passed through by WDMHOST), pointing at the current PDO and deleted at its
   retirement. The miniport opens the link. (Prior art: WKNDIS3 and WKNDIS31
   open `\Device\WkNdis` this way, `wkntrnt.c`.)
2. `MiniportInitialize` waits, bounded, for the core to attach before it
   returns, so that NDIS is given the adapter's real station address. The
   reason: NDIS 3.0 builds its Ethernet filter from the station address right
   after Initialize, the filter drops directed frames to any other address, and
   an NDIS 3.0 miniport cannot change the address later (a zero address at
   registration led to failing traffic on a guest). Initialize opens the lookup
   unlimited (`RdcuNtLookupStart`, whose own system thread runs for the
   lifetime of the adapter, section 6.2), and drives
   `RdcuNcAttachStep` itself at PASSIVE_LEVEL for at most
   `RdcUsbNetWaitSeconds` seconds (maintainer-approved: the default is 10, 0
   also means 10, and the wait is capped at 60 seconds whatever the setting
   says, so the loading thread is never held longer; the parameter accepts 0 to
   3600). A core FAILURE during the wait is detached and attached again until
   the deadline. On a timeout it runs rundown as described below and fails with
   `NDIS_STATUS_ADAPTER_NOT_FOUND`, as the NT 3.1 `AddAdapter` does (section 6,
   same default and cap). The address Initialize attached with is kept: the
   permanent and current address OIDs and the vendor id answer from it. A later
   re-attach that reports another MAC logs once, and the adapter stays down
   until its next start. The lookup's thread, once a second, runs
   `IoGetDeviceObjectPointer`, then the internal
   IOCTL `XHCI_CM_NET_IOCTL_INTERFACE`, then the table is ready for the attach
   step. After the adapter is up, the edge's timer drives later attach and detach
   steps. The IRP is built with `IoAllocateIrp`, as `netCmIfAsk` does, and not by
   `IoBuildDeviceIoControlRequest` alone: the code is METHOD_NEITHER, which puts
   the input in `Type3InputBuffer` (Argument4), while `rdcucm` reads
   `Parameters.Others.Argument1`, which overlaps `OutputBufferLength`. The file
   object stays referenced while the table is held. When the table goes away
   (`E_STATE` from `QueryInfo` or `Open`, or `RdcuLkGone`) the edge detaches and
   the poll looks again, so an NHI restart re-attaches with the adapter's link
   down meanwhile. Windows 95 reads the station address synchronously and
   opens the service asynchronously (section 4.3).
3. The host must be running before the adapter starts. On an NT 4.0 SP1 guest
   the adapter's service `rdcunet` has `Start` 2 (the Service Control Manager
   starts it), group `NDIS`, and no `DependOnService`: neither the dependencies
   argument of `AddSoftwareComponent` nor an explicit `AddValueList` in OEMSETUP
   left the value in the key after the Network applet added the adapter, so a
   dependency cannot be relied on. With the host at `Start` 3 the SCM tried the
   adapter first and logged event 7000 (error 31) at every boot. With `/tbnet`
   in force, Setup therefore sets WDMHOST to system start (`Start` 1, the
   setting HOSTCTL boot makes), as section 7 describes. The host then loads
   before the SCM starts the adapter, and loads `rdcucm` in its `DriverEntry`
   (rdc-winwdm `src/host/hmain.c`, `hostStart`). On NT 4.0 SP1 the SCM starts
   the adapter at `Start` 2, after the system-start pass. The NT 4.0 SP1
   emulator boot reading passed with WDMHOST at `Start` 1 and no service
   group or manual starts. The adapter got an address, passed pings and
   transfers in both directions, and logged no SCM errors. The adapter keeps
   its existing lookup and wait. See section 7 for the NT 3.x readings.
4. Halt and failed Initialize close timer and KickDpc admission under
   CoreLock. KickDpc holds early kicks in one flag until Initialize has
   attached and committed to success. Initialize arms the data timer once
   for those kicks. A failed Initialize joins any queued KickDpc without
   depending on NDIS to run a serialized timer during Initialize. A revoked
   Open can require the core to drain link work before retrying. Initialize
   drains it directly with receive indications disabled. The lookup's
   thread takes no system worker, so Halt can join it when every worker is
   occupied.
   An armed timer keeps its pending flag until cancellation succeeds or its
   callback starts. The callback then holds an active
   count until its last adapter access. KickDpc keeps its queued flag
   until it finishes under the same lock. The PASSIVE caller waits for
   these owners before stepping detach, then releases the table and file
   through the lookup. After the 60-second rundown deadline the NT
   miniport logs once and keeps waiting at PASSIVE_LEVEL. If the lookup
   worker exceeds its separate two-second wait, the miniport likewise
   waits for it before returning. Returning on either timeout could
   unload the image while asynchronous code is still using it. A service
   or callback that never returns can therefore block Halt or failed
   Initialize. The host fixtures delay uncancelled timers and the worker,
   including beyond the respective timeouts, and check release order.
5. The native thread rule: `Open` waits up to 5 s on `rdcucm`'s thread, and
   `TxCommit` runs at DISPATCH; both reach WDMHOST-provided kernel routines from
   a thread WDMHOST did not register. Section 9 asks for a confirmation.

#### 4.1.1 QEMU startup recording

The native NT 3.50, 3.51 and 4.0 QEMU image writes best-effort DriverEntry
and MiniportInitialize records at PASSIVE_LEVEL. The standalone build
defaults to release, which compiles out the recording. The QEMU image
writes DWORDs with RtlWriteRegistryValue and RTL_REGISTRY_ABSOLUTE under
`\Registry\Machine\System\CurrentControlSet\Services\rdcunet\Parameters`.
When a write fails, RtlCreateRegistryKey can create Parameters under the
installed service and the write is retried. The retail NT 3.50 kernel
exports both routines (docs/gap-analysis/usbnt-exports.csv, kernel NT 3.5).

- `RdcUsbQemuDrvEntryCount` increments on DriverEntry, before wrapper initialization.
- `RdcUsbQemuDrvWrapperNull` is 1 for a null wrapper handle and 0 otherwise.
- `RdcUsbQemuDrvRegStatus` holds the result of NdisMRegisterMiniport when called.
- `RdcUsbQemuInitEnterCount` increments on entry before the first Initialize
  failure check. The counters are image-local.
- `RdcUsbQemuSvcLastInitStatus` is the returned NDIS_STATUS.
- `RdcUsbQemuSvcLastInitExit` is 1 for media, 2 for adapter allocation, 3 for
  core or lookup creation, 4 for attach timeout, and 5 for success.
- `RdcUsbQemuSvcLastInitStartMs` and `RdcUsbQemuSvcLastInitEndMs` are kernel uptime in
  milliseconds at entry and at exit before registry writes. The end
  sample includes any cleanup.
- `RdcUsbQemuSvcLastInitWaitSec` is the effective startup wait in seconds
  after defaulting and clamping. An exit before the normal configuration
  read records the default (10 seconds).
- `RdcUsbQemuSvcLastInitCount` is the Initialize call sequence since the image
  loaded, normally since boot. It is shared across adapter instances.
- `RdcUsbQemuSvcLastInitTableMs` and `RdcUsbQemuSvcLastInitMacMs` are elapsed
  milliseconds from Initialize entry to the first borrowed usable table and
  first nonzero station address accepted by the attach step. Zero also
  represents a milestone reached in the same kernel tick as entry.
- `RdcUsbQemuSvcLastInitOpen` is the last CM Open result the lookup worker
  published by the end of the attach wait. Zero is both success and
  the initial value before any result.

The service record is shared by all instances and its exit sequence identifies
the call that produced it. The values survive reboot. Clear a previous record
before a diagnostic boot or compare its uptime and sequence with the rest of
the capture. Each write is independent, so partial records are possible. The
wait setting, defaults and INFs stay as specified above.

The QEMU recorder drops the former per-instance values and their write-status
field. Initialize receives an opaque wrapper context, and the service record
already supplies the rig with each field. See section 7 for the NT 3.5/3.51
stop readings. Verify all five exit codes, wrapper and registration outcomes,
service-key creation, and the configuration call counts in the NT edge host
harness. Check both images against the NT import allowlist.


### 4.2 98 FE

First leg: the existing image and `rdcunet.inf` (section 2). A pass needs no
lookup, since `rdcucm` runs natively under the system's own `NTKERN.VXD` and
the NDIS 5 miniport finds the PDO by the PnP stack as on 98 SE.

On x86, after a positive VMM classification, MiniportInitialize calls
Get_VMM_Version (service 0 in the Windows 98 DDK's VMM.INC). With VMM
4.0 or later it reads
`HKLM\Software\Microsoft\Windows\CurrentVersion\VersionNumber` for the
9x major, minor and build. FE requires VMM 4.10 and a matching 4.10 build
number below 2222. VersionNumber is an OS-owned value outside
the rule that a driver's registry settings are written by its installation
file. The Windows 98 DDK VMM.INC service table and
VMMREG.H calling conventions give the registry dynalinks _RegOpenKey
(148h), _RegCloseKey (149h) and _RegQueryValueEx (151h), also present in
the Windows 95 DDK. These leave the import list intact. The NTKERN
registry query and open exports in wdm9x.csv would add imports, and the
existing NDIS configuration reader is scoped to the adapter. A missing
or invalid version keeps the default attributes. FE uses attributes
zero and the existing deferred receive, send and reset upcalls. The
adapter keeps its registration mode. On serialized FE, link status
(including the worker's D3 disconnect) is queued for the NDIS miniport
timer. The worker queues the power OID completion for the same timer,
after the data upcalls have drained. With a D0 completion queued, the
timer completes the power request before indicating the latest queued
media state. A successful D0 clears PowerD3 before calling
NdisMSetInformationComplete. For D3 and when no power completion is
queued, the timer indicates the latest queued media state before taking
the next frame or completing D3. The timer stops delivery at D3
completion and D0 opens it again. The deserialized paths keep their
previous upcall routing. Host tests check the version fields, attributes,
upcall context and ordering, coalesced link changes, and the halt drain. Before the CM log is
available, the x86 QEMU build emits the net.* diagnostics on the existing
port E9h trace channel,
including the wrapper's raw registration status and the FE decision
with its build. Initialize failure labels end in the exit number and
carry the returned NDIS status.
For the 0.1.8.0 fix, the FE guest trace reaches a successful version 1
query-interface and then Open returns XHCI_CM_NET_E_STATE. The CM zeros the
PDO extension in cmNetPdoCreate, and CmNetPdoPnp sets Started only on
IRP_MN_START_DEVICE. STOP, surprise removal and REMOVE clear it.
cmNetQueryInterface fills the table without testing Started. In ordinary
PnP mode (RdcUsbCmNet = 1), cmNetOpenImpl requires Started and also returns
E_STATE if the PDO's NHI gate has already been revoked. In netInitialize,
the FE version check selects attributes zero, NDIS supplies the lower
device, and the miniport acquires the table, reads the station address
and calls Open. Before this fix, a failed Open removed the live adapter,
stopped the worker and failed Initialize.

The Windows 98 DDK's WIN98DDK.CHM, sections 3.1 and 3.1.1 (Starting a
Device and Starting a Device in a Function Driver), specifies that the
bus PDO handles START before the function driver performs its start
operations. The trace is consistent with FE entering MiniportInitialize
before the lower PDO handles START. The trace does not identify the NDIS
caller or establish whether FE initializes within the FDO START dispatch
before forwarding, in AddDevice, or via another entry. The CM return
also does not identify which of its two E_STATE checks fired. The retry
allows the native PnP stack to finish starting while the miniport is
already registered. On NT 3.1 through 4.0, WDMHOST starts the CM PDO
independently as a raw device (RawDeviceOK). Both the full MAC and the
native miniport use the named lookup, which drops readiness on E_STATE
and discovers the table again after detach. Their bounded initial
attach loops already retry while WDMHOST starts the PDO. A startup
timeout still fails registration if the PDO never becomes usable
within that bound.

On 9x only, E_STATE from the initial CM Open leaves Initialize successful
with media disconnected through OID_GEN_MEDIA_CONNECT_STATUS. The
existing PASSIVE_LEVEL worker tries again at 250 ms intervals, up to 240
attempts (60 seconds of delays, plus execution and scheduling time).
That gives PnP time to finish after Initialize returns and bounds the
work without adding a setting or an import. D3 pauses the startup retry
budget and D0 resumes it. After retry exhaustion, D0 tries Open again.
If Open fails, D0 completes successfully with media disconnected and
the retry state stays exhausted so a later D0 can try again.
A successful Open resumes normal receive,
send and link-change handling. FE still indicates media and delivers
frames through the serialized timer. Persistent E_STATE after the last
try logs net.open.timeout once and leaves the adapter disconnected.
Other initial Open errors still fail Initialize. Another error during
retry logs net.open.fail and ends the retry. Halt closes retry admission
under TxLock and joins the worker before closing any successful open,
including one already admitted when Halt started.

The host startup-retry tests run in both build flavours. They exercise
E_STATE followed by late success and frame delivery in FE serialized and
SE deserialized modes, exhaustion and its single log, a D0 that completes
disconnected followed by a successful D3/D0 cycle, and halt before admission
and during a successful Open.

The 9x markers in the x86 QEMU build are net.entry, net.reg.ver,
net.reg.size, net.reg.status, net.init.enter, net.init.attrs, net.dev.pdo,
net.dev.fdo, net.dev.lower, net.mac.timeout, net.cm.qi.target,
net.cm.qi.immediate, net.cm.qi.final, net.cm.qi.ver, net.cm.qi.size,
net.cm.ioctl.target, net.cm.ioctl.immediate, net.cm.ioctl.final,
net.cm.ioctl.ver, net.cm.ioctl.size, net.cm.open.status, net.cm.open.retry
(the one-based retry attempt) and net.cm.open.late (its CM status).
The x86 QEMU image alone records the net.dp.* OID, media, send, CM,
receive and counter-summary markers on port E9h for the first 16
events at each site and every 64th thereafter.

The full-98fe-r73 emulator run used the release CM with the QEMU
miniport. The version 1 QUERY_INTERFACE to the network PDO succeeded.
Initialize completed with media disconnected, and the initial Open
and all 240 late attempts returned FFFFFFFE (XHCI_CM_NET_E_STATE).
Missing or delayed PDO START is inferred from those results. The release
CM did not trace the PnP minors or identify the Open rejection branch, so
the run could not distinguish the START guard from a closed NHI gate.

In DriverEntry the CM verifies VMM 4.0 or later before calling the same
registry services and requires VMM 4.10 for its FE decision. Version 1
QUERY_INTERFACE and the internal IOCTL return the same table and take a
reference only while the PDO is live. The IOCTL remains available when
the stack does not answer QUERY_INTERFACE. After REMOVE, a current PDO
that remains reported and wanted can still answer both routes while
its gate is open. This lets 98 FE Initialize acquire the table during
re-enable or Update Driver before the next START. Open still waits for
START after REMOVE. Surprise removal alone, retirement and deletion reject
fresh acquisition through either route. The VMM 4.00 hosted probe also
requires a successful thunk allocation and a WDMKIT DDB.

Every interface Open checks the PDO and NHI under PdoLock, the PDO lock
and the session lock. Early Open in mode 1 requires confirmed 98 FE, a
current, reported PDO, and an active NHI with no pending stop. The PDO must
still be awaiting its first START and have received no STOP, SURPRISE_REMOVAL
or REMOVE. A cached table can become usable after reporting or NHI
activation. A real START permits ordinary Open and preserves an existing
session. STOP, SURPRISE_REMOVAL and REMOVE revoke the affected PDO's
interface session
under the same lock order as Open, then run the service close and drain
with the spin locks released before completing the IRP. The drain waits
out a worker pass that already sampled an Open request. A work
acknowledgement covers only requests present before its pass. The
interface START guard remains on the other systems. The mode 2 worker
owns its mailbox session and publication. A child STOP followed by START
keeps the live claim usable for transmit.

With the QEMU CM image, cm.net.pdo.pnp records the minor in bits 0-7
and the pre-dispatch Started, Reported, removal-received, retired and
deleted flags in bits 8-12. cm.net.open.st identifies a closed NHI gate
(1), an unavailable mailbox PDO or NHI (2), the ordinary START guard
(3), or a revoked or noncurrent PDO or an unavailable NHI on the early
FE route (4).
These records go straight to port E9h, independent of the NHI log.
On x86 the CM uses the same OUT instruction as the miniport, so the
QEMU image no longer needs the HAL.dll!WRITE_PORT_UCHAR import. The
release image has no markers. Host fixtures cover missing and late
START, retries on a cached table, Open racing STOP, surprise removal
and REMOVE. The re-enable fixture takes references through both
acquisition routes after REMOVE and checks Open before and after START.
A surprise-removal case checks rejection and reference counts on both routes.
The new markers and early Open still need a guest reading on 98 FE.

If the NHI starts while child REMOVE is unlinking an unreported PDO,
a busy PDO slot defers creation and preserves the report request.
When REMOVE releases the slot, it invalidates BusRelations if the
child is wanted. The next relations pass can create a replacement
under the existing publication rules. The host fixture starts the
NHI during alias unlink and checks the replacement relations answer.

#### 4.2.1 Session rundown across child PnP

Close and PnP revoke cancel any transmit completion still queued for the
DPC and release its callback reference under the session lock. A DPC
that already took the completion owns the reference until it returns.

Open owns its publication through the post-apply check of the PDO and
session generation under the session lock. Session revocation advances
that generation independently of link changes. If revoke won, Open waits
out callbacks and returns E_STATE so the FE miniport retries.
A successful version 1 Open owns its matching Close on that PDO even
across START. START may permit a new Open after a revoked success only
once its client has called Close. The mailbox retains its own ownership
protocol and the interface and mailbox layouts stay the same.

A drained slot becomes available after the worker has applied Wanted=0
or the NHI has completed network teardown. A work acknowledgement or a
timeout alone does not make the slot available. Host cases cover a queued
TxDone, a DPC already delivering it, revoke during apply, the previous
Open's Close across START, and retry after a timed-out or skipped pass.

#### 4.2.2 Serialized receive ownership at halt

The XP DDK pages NdisMIndicateReceivePacket, MiniportReturnPacket and
NDIS_GET_PACKET_STATUS describe the two ownership rules. After a serialized
SUCCESS indication, SUCCESS on return gives the packet back immediately
and PENDING defers its return to MiniportReturnPacket. A deserialized
SUCCESS indication always gets MiniportReturnPacket. For both modes,
RESOURCES gives the packet back at the end of the indication without
a callback. The deserialized path decides from the status it supplied.

The high-pool SUCCESS path on 98 FE left implicitly returned packets
counted in RxOut, so the halt waited for a callback NDIS would never make.
Use RESOURCES for every serialized indication and reclaim the packet
with NetReturnPacket as soon as the call returns. Whether to reclaim follows
from the status the driver supplied, as on the deserialized path, so the
status is not read back and there is no receive return to wait for. NDIS then
gives the data to the protocols through ProtocolReceive (XP DDK, "Indicating
Receive Packets with NdisM(Co)IndicateReceivePacket" and "ProtocolReceive"),
and a protocol that accepts the data copies what it needs during the
indication, which is the cost.

With VMM 4.10 and an unread build, use RESOURCES for every receive and
reclaim it on return from the indication. The fallback keeps the
NDIS_ATTRIBUTE_DESERIALIZE registration and leaves the serialized media
and power paths inactive. Link changes are indicated from the CM
callback, and the D3 disconnect and D0/D3 power OID completions are
indicated by the worker. The miniport timer still handles deferred
receives, sends and resets on 9x. It does not coalesce or order media
and power with those upcalls, stop delivery at the serialized D3
completion, or use the serialized drain and rearm rules for queued
media, power or stopped work. If rdcucm's own version read fails,
CmWin98Fe stays clear and normal PnP mode still requires PDO START
before Open. Other deserialized starts keep the existing low-pool
threshold and order.

NetSendPackets marks each send PENDING, and the timer completes queued
sends with NdisMSendComplete and the reset with NdisMResetComplete.
The worker handles the pended power request and queues its timer
completion with NdisMSetInformationComplete. None needs a packet return.
Halt wakes and joins the worker, closes CM, drains sends, and quiesces
and cancels both upcall timers. Worker exit, active sends and timer
quiescence have no timeout if their work stops making progress. Host
tests cover the serialized pool, the halt's receive count after the timer
has run, deserialized returns, and a split frame through the upcall routine.
The timer's quiescence and the first edition's scheduling are for the guest
readings.

Found in the same pass by reading, older than this change and not changed
here; no reading has shown either
([issue 0108](../issues/0108-ndis5-reset-while-asleep-and-link-before-wake.md)):

- a MiniportReset that NDIS makes while the upcall queue is stopped for D3
  pends until the queue is started again (D0, the halt, or a further sleep
  request if one is dispatched), on 98 SE and Me also;
- on the first edition a link up during D0 can be indicated before the power
  request is completed. The XP DDK's page for OID_PNP_SET_POWER asks for an
  immediate SUCCESS, while this driver pends it as its general page for
  MiniportSetInformation allows.

#### 4.2.3 Reading the version through VMM

The VMM registry services can change EAX, ECX and EDX. The inline assembly of
RdcuRead9xVersion did not show the compiler that ECX and EDX change, so both
x86 flavours of rdcunet.sys and rdcucm.sys compared the saved _RegOpenKey
result with a zero kept in ECX across the dynalink. A nonzero ECX made a
successful open look like a failure: the build stayed unread and the key open.
Before the fix, the build was read in every adapter start during Windows
startup and stayed unread in every start after startup on the emulator guests:
xdpepoch-crit3-01 through xdpepoch-crit3-04 (98 first edition, install start on
all eight guests and the start after disable and enable where reached),
xdpepoch-fixreg-98se-1 and xdpepoch-restart-98se-2 through xdpepoch-restart-98se-4
(98 SE), and xdpepoch-restart-me-1 and xdpepoch-fixreg-me-1 (Me).
The probe with saved registers read "4.10.2222" in xdpepoch-vprobe-se-1
(98 SE) and build 1998 in xdpepoch-vprobe-fe-1 (98 first edition), in both
emulator guests at the install start of each pair.

In a separate 98 FE reading before the fix, the failed read made the
miniport register deserialized, leaving the serialized media and power paths
inactive. The early Open still followed the decision rdcucm made at its own
load, and the data upcalls were still deferred.

The general registers are saved around each VMM dynalink of the version read,
and the result is taken from EAX before they are restored. A new dynalink in
compiled code saves the general registers across the call, and a wrapper that
returns a service output in a register goes into the check's list of reviewed
calls.

#### 4.2.4 The adapter's node when the bus is enumerated again

Whenever Windows 98 First Edition enumerated the bus of the network PDO a
second time (a refresh in Device Manager, or the enumeration after a disable
and enable), it removed the adapter: NDIS halted the miniport and the device
node was gone from the tree, with TCP/IP and the network client below it.
Network programs could then stop responding. A restart brought it back.

Cause, read in a memory image of the emulator guest taken at that halt
(u4-fe-7), with the call stack of the halt:

- For each child in the parent's relations NTKERN.VXD sends QUERY_CAPABILITIES
  and QUERY_ID to the top of the child's stack. When one fails, it looks for
  the child's node and calls CONFIGMG's Remove_SubTree on it.
- The top is the device object NDIS.VXD made. In its driver object every entry
  NDIS does not serve, IRP_MJ_PNP among them, is NTKERN's default routine,
  which completes with STATUS_INVALID_DEVICE_REQUEST. The PDO, which answers
  both, is never asked. The first enumeration passes because NDIS has not
  attached yet.

So on first edition the miniport passes these two requests from NDIS's object
to the PDO (`rdcu_n5_fepnp.c`). The handler goes into the driver object as
soon as Initialize knows both objects, since the bus can be enumerated while
the start waits for the MAC, and only where the entry still equals the one of
IRP_MJ_CREATE_NAMED_PIPE, which no network driver serves. It comes out when
the last adapter is freed, at the end of Halt or of a failed start. Requests on
their way down are counted, and the adapter is freed only when its own are
back, so the PDO is not used after that.

No request for the adapter overlaps its Initialize or Halt on first edition,
a system for one processor. CONFIGMG.VXD runs enumerations, starts and removals
from one queue, one entry after another: in the call stacks read, the halt of a
disable and the halt of a removal after an enumeration both came out of that
queue. So the time before Initialize knows the objects, and the time between
the adapter's free and NDIS's detach, are not seen by an enumeration, and the
image is not unloaded while one is asking. All other PnP requests keep the default's answer, as before.
98 SE, ME and the NT systems are not touched: there NDIS has a PnP handler. On
a 4.10 system whose build could not be read the same test of the entry decides,
so first edition is served there too.

### 4.3 95 (and the 98 FE fallback): the `RDCUPFW.VXD` mailbox

The 95 miniport is an `NDIS.VXD`-loaded PE image that can import `NDIS.SYS`
names only, so it cannot call `IoGetDeviceObjectPointer`. `rdcucm` and the
miniport are both ring 0 flat code, so the table's pointers work as they stand.
Missing is a rendezvous and a lifetime protocol, which this repository's own
static `RDCUPFW.VXD` (already staged on 95 and 98 FE with the connection
manager, record 0053) provides. rdc-winwdm is asked for nothing.

On Windows 95, rdc-winwdm rejected the NHI at AddDevice with
STATUS_INVALID_PARAMETER. The extension and DEVICE_OBJECT exceeded the
0xFFFF limit of DEVICE_OBJECT.Size. AddDevice allocates one zeroed
nonpaged block for the ICM and USB4 protocol state and the larger status,
query and log storage. Dispatch, interrupt and networking rundown state
stay in the extension. The block survives stop and restart and is freed
on attach failure or after final removal drains its users. Compile-time
checks and a host test using the kit headers guard the total size of all
rdcucm device extensions in both flavours and architectures.

- **Finding it.** `RDCUPFW.VXD` has `UNDEFINED_DEVICE_ID` and no services
  (record 0075). The mailbox is found by the VMM's `Get_DDB(Undefined_Device_ID,
  "RDCUPFW ")`, whose `DDB_Reference_Data` points at a mailbox in the VxD's
  locked data: magic, version, and N slots (one per NHI), each with state,
  generation, owner, a copy of `XHCI_CM_NET_INTERFACE`, and the async open and
  close request fields. `rdcucm` already calls VMM and CONFIGMG by `int 20h`
  dynalink (`rdcu_cm_cfgmg.c`, record 0075), so a `Get_DDB` call is precedented
  here.
- **Publish.** On 9x in native-client mode, the NHI thread waits for the
  network PDO and the local MAC. It takes a PDO interface reference through
  `cmNetFill` and publishes the slot before allowing the first BusRelations
  answer to include that PDO. If a pass cannot publish yet, later passes
  retry. Local identity is independent of the peer cable and service Open.
  Under rdc-winwdm's VMM host the PDO is unnamed and the NHI skips the
  named diagnostic query device. The CM requires VMM 4.00 from
  Get_VMM_Version and the WDMKIT DDB (Get_DDB, VMM.INC service 146h).
  The diagnostic query device needs a DOS link to its device name.
  The other platforms keep both names. The host fixture exercises the
  version and DDB checks with stub VMM results, including failure to
  allocate the Get_DDB thunk on VMM 4.00.
- **Claim.** `rdcu_nc_lookup_95.c` finds the DDB (the old 95 translator did the
  same by `int 20h`; design precedent only), claims the slot by interlocked
  compare-exchange, and watches the generation.
- **Asynchronous open and close.** `Open` needs PASSIVE_LEVEL and waits on
  `rdcucm`'s thread, so the miniport never calls it. It posts the open request
  and its callbacks in the slot; `rdcucm`'s own thread (woken by its work queue
  on its next pass, or a short poll on the `rdcucm` side) performs `Open` and
  sets the result, which the miniport sees on a timer tick.

  The native image requires STB1. It posts the resident LinkChange, Receive,
  TxDone and Stats entries with the ordinal's record as their context. The
  stubs count forwarding calls and recheck attachment before entering the
  miniport. Normal Close and revoke completion clear attachment.

- **Startup and station address.** The NHI thread invalidates BusRelations
  after the publication is visible and after dropping PdoLock. BusRelations
  also checks publication on unsolicited queries. Initialize takes a
  temporary reference to the published table and reads its nonzero MAC via
  QueryInfo in one non-blocking attempt, checking the generation before
  accepting the result. The read can use a claimed slot while the NHI
  thread drains an abandoned binding. Without a valid address Initialize
  fails with NDIS_STATUS_ADAPTER_NOT_FOUND. The timer takes the exclusive
  claim and posts Open. Both
  address OIDs answer from the saved address for the life of the binding.
  If a later attach reports a different address, the edge detaches before
  draining receive traffic and remains down until restarted. The host
  fixture queries both addresses before the first timer tick, checks directed
  receive after Open, and exercises a changed address and failed startup.

  On the Windows 95 rdc-winwdm host, the export forwards the invalidation
  to WkPnpInvalidateRelations (src/kernel/vxd_hio.c:1343-1345 in
  rdc-winwdm). It queues REQUEST_RELATIONS and signals requestEvent
  (src/kernel/vxd_pnp.c:5083-5087, 711, 551-580). The PnP thread serves
  the request (4350-4351, 4432-4469, 4296), issues BusRelations and records
  new children (3537-3542, 3566-3585). For native CONFIGMG, it schedules a
  CallAtAppyTime callback to reenumerate (3315-3345, 3205-3222,
  6007-6011). The CONFIG_ENUMERATE handler publishes the child devnodes
  for CONFIGMG to install and start (4756-4758, 4794-4804). The NHI thread
  returns after queueing the request. Both request allocation and the
  newChild node allocation (3435-3447) can fail without a status reaching
  rdcucm, the latter after a successful BusRelations reply. The publisher
  can retry that invalidation up to 20 times per mailbox publication at
  intervals of at least 250 ms, outside PdoLock and subject to the
  existing stop guards. A QUERY_CAPABILITIES or START_DEVICE sent to the
  PDO acknowledges that the PnP host knows the child. The acknowledgement
  follows the PDO for its lifetime. Reported still records the successful
  BusRelations reply for the existing PDO lifetime rules. The host fixture
  drops the initial request before BusRelations and drops a subsequent
  successful reply before child registration, then checks discovery after
  recovery, cessation after acknowledgement and the retry cap.

  The publisher caches the completed RDCUPFW lookup for the NHI's
  lifetime and logs cm.net.mbox.none once if the mailbox is absent or
  incompatible. Design record 0275 adds cm.net.mbox.why immediately after
  it with the lookup failure code. Thunk allocation failure leaves lookup
  pending for a later pass, at intervals of at least 250 ms, and has its own one-shot
  diagnostic. If a previous
  owner still holds the slot, it logs cm.net.mbox.busy once and checks the
  cached slot on later passes. It takes the PDO reference for publication
  only once the slot is ready.

- **Pending Open during revoke.** The 95 lookup completes an outstanding
  Open locally with `XHCI_CM_NET_E_STATE` when it sees REVOKED or loses the
  claimed generation. It ignores late replies and acknowledges release only
  once REVOKED is visible.

- **Halt.** At PASSIVE level the edge suppresses timer work and
  indications. Halt sets `Halted` under the interrupt mask and cancels
  the timer. Retail Windows 95 RTM NDIS.VXD (SHA-256
  `f532d3c2869af149e21e842d19cc29f08918bc682959a938f1f74f5b9f66b874`)
  marks the adapter closing at file offset 0x128DD before calling Halt
  at 0x12942. The timeout trampoline clears the timer handle at 0x2CF5
  before the wrapper tests the closing flag at 0x539C. Cancellation
  can therefore return FALSE after NDIS consumes an expiry and skips
  the miniport routine.

  The timer checks `Halted` and sets `InTimer` under the same mask at
  entry. A call already selected for delivery that reaches the check
  after Halt starts returns before touching core or lookup state. An
  admitted call clears `InTimer` under the mask at its last action. On
  one processor, only an admitted call that yielded can still be
  running at Halt. Halt waits on `InTimer` regardless of the cancellation
  result. If a call was active when admission closed, Halt cancels again
  after the join to remove any arm already underway. The NDIS wrapper
  rejects delivery once the adapter is closing, so timer entry cannot
  outlive the adapter. Halt closes the resident callback gate and waits
  without a timeout for admitted calls to return through
  the resident stub. The waits release the processor with interrupts
  enabled and no core or mailbox lock held. The callback wait logs once
  at the previous time or poll limit. Receive, TxDone and Stats work
  with local core state. LinkChange may query CM synchronously, and Kick
  just sets an edge flag. None of those paths waits for Halt or for the
  mailbox worker to complete a request.

  Halt then runs the core and polls detach at most twice without delay.
  If detach is still pending, Halt leaves a posted Close in place or
  posts one if needed. It transfers the claim as ABANDONED and forgets
  the slot as in section 3.3. The publisher can be the Halt caller, so
  Halt does not wait for a mailbox Close reply. Halt frees the core,
  lookup and adapter before returning.

- **Revoke.** On NHI stop or removal rdcucm ends service, sets REVOKED and
  advances Generation. If the claimant still holds the slot, the publisher
  waits for release or handover and retains the publication for a later
  retry if the wait expires. When rdcucm sees ABANDONED for the same
  still-wanted PDO, it drains Close, retires the old requests and drops the
  abandoned claim reference before allowing a new claim. The published
  table and its generation stay available for Initialize across REMOVE and
  immediate START. Withdrawal still retires both references when the PDO
  changes or the NHI stops.

- **Build and checks.** The native files are `rdcun95.sys` and
  `rdcun95.inf`. Build the x86 image with MSVC 6.0 and check its 17 NDIS
  imports. The edge test checks that `OID_GEN_DRIVER_VERSION` returns
  `0x030A`, matching the INF's NDIS 3.10 version. Exercise immediate and unanswered Close, pending Open, Open selected
  before Halt that succeeds after it, revoke, and reclaim of the same
  ordinal. Cover a live binding halted with Close pending, a station read
  before the publisher drains Close, and a fresh claim and station read
  afterward. Exercise REMOVE and immediate START, a failed thunk allocation
  followed by successful publication, and a dropped first invalidation
  followed by deferred BusRelations. Check that cancellation returning
  FALSE for a suppressed expiry adds no wait, that Halt joins a paused
  timer and cancels an arm already underway, and that a late entry
  returns without touching released core or lookup state.
- **Timer and context.** `Kick` only sets an interlocked flag. The edge runs a
  periodic miniport timer (for example 2 ms while open, 50 ms while down), so
  `NDIS.VXD` is never called from a foreign context, and the table's callbacks
  never call `NdisMSetTimer`. The mailbox uses only interlocked operations, one
  writer per field.
- **Binding.** Retail 95's `NDIS.VXD` has no `NdisMGetDeviceProperty` and
  loads a miniport `.SYS` through its PE loader (imports `NDIS.SYS`, `HAL.DLL`
  and `NTOSKRNL.EXE` names of a small set: no `IoGetDeviceObjectPointer`, no
  `IoCallDriver`), so the mailbox is the only route. It must not use the
  `WDMKIT` `DDB_Reference_Data` anchor that `WKNDIS95` used, which would be an
  rdc-winwdm change. The devnode: the Net-class INF binds the miniport to the
  `RDCUCM\TBNET` devnode that `WINWDM.386` enumerates, with `DevLoader=*ndis`;
  `NDIS` then loads the miniport only after `rdcucm` reports the PDO and halts
  it (`CONFIG_REMOVE`) before the PDO is removed, with no wait. Open item for the
  95 lane's first reading: whether `WINWDM.386` lets that devnode's loader be
  `*ndis` rather than `WDMKIT`, since a devnode whose loader is `NDIS.VXD` is
  not started by `WINWDM.386` (which is why section 5 needs native-client mode
  on 95). If it does not, the proven alternative is `WKNDIS95`'s: the miniport
  reports its own `*ndis` devnode through CONFIGMG by `int 20h` and matches the
  adapter by MAC (`wkn95.c`, `onlyNode`, `configuredAddress`); the lane carries
  that code over (section 1.2). `WaitSeconds` stays only as the mailbox poll
  bound. The first reading also covers the initialize context, the timer
  resolution, the callback-to-NDIS rule and the remove order. Locks on 95 are
  `cli` on one processor (`Wkn95Lock`), as in `wkn95.c`.
- Cost, about: 100 lines in `RDCUPFW`, 60 in `rdcucm`, 80 in the lookup, plus
  host tests of the protocol.

#### 4.3.1 Mailbox retries and Halt

Initialize resolves the static VxD mailbox once per binding. The address
read and every claim poll use that pointer. After the configured find
interval expires, report it once per binding and probe the slot at one-second
intervals until it can be claimed. Zero keeps the normal polling interval.
A rejected Open starts a separate retry delay of 250 ms, doubling on each
failure up to 4 seconds. Report the first failure once per binding and reset
the delay after a successful Open or a new claim. Poll an outstanding Open
or Close at the normal rate. An orphan posts Close only for a posted Open
that still needs Close.

Halt joins an active timer call and the admitted resident callbacks
before releasing the core, lookup and adapter. Incomplete detach uses
the same orphan handover to release the mailbox claim.

The NDIS 5 worker waits on its work event during the 250 ms retry interval.
Queued power requests and Halt wake it. It checks for queued work again
under TxLock before admitting a retry.

The host fixtures hold an active timer call and an admitted callback
past the old limits, then complete them and check that Halt frees all storage.
They also cover continued find polling, bounded Open retry, orphaning an
unstarted claim, and a power request arriving in the retry wait.


## 5. The `rdcucm` change (lane 1)

The firmware connection manager derives its MAC from the NHI's PCIe Device
Serial Number when it can read it. If the serial is unreadable, as on Windows
9x where NHI configuration access ends at 256 bytes, rdcucm supplies a
per-start serial mixed from the full system time, the tick count, the NHI's
PCI identity and its device extension address. The MAC can change on the next
start. The CM PDO host suite checks that varying either word of the system
time changes the generated serial, that the serial avoids the reserved values,
and that a readable PCIe serial takes precedence.

The 100 ns system time at bind can distinguish otherwise identical machines,
and clones started on the same tick with the same clock reading can receive
the same MAC. Persisting a generated serial in the adapter key is a follow-up
for a later release.

`cmNetOpen` fails with `XHCI_CM_NET_E_STATE` unless `pdo->Started`, set only by
`IRP_MN_START_DEVICE`. The PDO reports `RawDeviceOK = FALSE`, and WDMHOST does
not start a node with no hosted function driver (`WhNodeStart` sets
`WH_NODE_NODRIVER`); `WINWDM.386` has no handler for a driverless child; on 98
FE NTKERN starts a PDO only if a driver is bound. The native miniport is not a
hosted function driver, so no `Open` would ever succeed. Two ways were
weighed. On NT, `rdcucm` answering `RawDeviceOK = TRUE` when it is hosted
under WDMHOST (the PDO is then started by `WhNodeStart` as a raw device, so the
ordinary `Started` path and every existing check stand) is one line and
changes no state machine; a native-client mode there would add a second path to
test. On 95, `WINWDM.386` has no `RawDeviceOK` handling and a devnode whose
loader is `NDIS.VXD` is never sent a start, so there the mode is needed. So:

- NT 3.1 to 4.0: `RawDeviceOK = TRUE` when hosted on NT (`CmHostedNt`); the
  value `RdcUsbCmNet` stays 1. The PDO is started by WDMHOST and `Open` works
  as it does today. No mode.
- Windows 95: Setup writes `RdcUsbCmNet` 2 for `/tbnet`. In this mode
  `cmNetOpen` accepts a PDO that exists, is not deleted and whose NHI is active,
  with no PnP start. The Windows 95 miniport claims slot 0, so only the
  ordinal-zero NHI reports a network PDO in this mode. Its first report
  waits for publication as in section 4.3. A reported PDO that is kept
  after REMOVE while its active NHI still wants it keeps its mailbox
  publication, so re-enable can read the MAC before the next NHI pass.
  Windows 98 first edition uses mode 1 with the shared image.
- The symbolic link of section 4.1 on NT, made at PDO creation and deleted at
  retirement.
- Retirement and deletion stay NHI-owned; the path for an unreported PDO never
  waits for an `IRP_MN_REMOVE_DEVICE` that will not come.
- Host tests: the `RawDeviceOK` answer by host kind; `Open` on an unstarted PDO
  with the mode on and off; the symbolic link's make and delete; the mailbox
  protocol (publish, claim, revoke, async open and close, a stale generation).
  Exercise a BusRelations query before publication, publication with the
  MAC already ready or arriving on a later pass, a higher ordinal arriving
  first, an absent mailbox, a slot held by a previous owner and re-enable
  before the next NHI pass. Exercise both deferred enumeration and inline
  reentry in the host fixture. Guest readings cover cold boot with the
  cable attached and a late peer attach.

## 6. NT 3.1

NT 3.1's `ndis.sys` has no miniport entry, only full MAC drivers
(`NdisRegisterMac`, `NdisRegisterAdapter`) [inf]. The route: `rdcu_31_mac.c`, a
full MAC over the same core with a filter from the Ethernet filter library,
carried over from `WKNDIS31` (`wkn31mac.c`, section 1.2; a provenance row).
NT 3.1's `NDIS.SYS` exports 97 names, none beginning `NdisM`, so there is no
miniport route (export list read from the system's own file). Registration is
`NdisInitializeWrapper`, `NdisRegisterMac` with the 0x38-byte NT 3.1
characteristics (a `UINT Reserved` at 0x04, ten handlers, no
`QueryProtocolStatistics`) and one `NdisRegisterAdapter` per instance with an
all-zero adapter information. NT 3.1 maps a driver image only in the process that
loaded it, so, as `WKNDIS31` does (`wknimage.c`), `DriverEntry` copies its own
image into `NdisAllocateMemory` nonpaged memory, applies the relocations and runs
every later entry point from the copy; the PE checksum must be valid; and the
image imports `ObDereferenceObject`, not `ObfDereferenceObject`. The image is named
`rdcun31.sys`. Four things differ from a miniport and are the lane's:
it loops back its own sends itself; it has no NDIS serialization, so its `Lock` and `Unlock` host
callbacks are the MAC adapter's spin lock (never held across a call into the
core) and its timer is non-serialized (`NdisInitializeTimer`);
requests map to `RdcuNcQuery` and `RdcuNcSet`, with filter changes arriving
through the filter library's callbacks; and the characteristics block is the 3.0
MAC layout. It uses the same `rdcucm` lookup as NT 3.5 to 4.0 (section
4.1). The registration deadline below applies to this full MAC. If a guest reading shows NT 3.1
cannot be given a MAC this way, main is told at once with the evidence, for the
maintainers; nothing else depends on it.

The NT 3.1 guest reading found that the loader refused `rdcun31.sys` with
`SectionAlignment` and `FileAlignment` both at 0x20. `net start` reported
system error 193. With `SectionAlignment` at 0x1000 and `FileAlignment` at
0x200, the service started and the connection manager attached. The build
requires `SectionAlignment` of 0x1000.

At PASSIVE_LEVEL, AddAdapter waits for the core to attach before calling
NdisRegisterAdapter. The maintainers approved a default startup wait of 10
seconds. RdcUsbNetWaitSeconds accepts 0 to 3600. Zero gives a 10-second startup
wait, and AddAdapter caps the wait at 60 seconds. AddAdapter passes zero
and selects the critical work queue in RdcuNtLookupOpen so discovery can run
during startup and continue without a deadline afterward. On attach timeout,
AddAdapter returns NDIS_STATUS_ADAPTER_NOT_FOUND after bounded detach cleanup.
During an attach retry or startup cleanup, a pending detach runs the core at
DISPATCH_LEVEL before the next poll. This drains link work after a revoked
Open while the timer is disabled and lets the lookup worker release its table.
If detach times out, the adapter, core and lookup are retained. The full MAC executes from a nonpaged relocated copy.
After registration the copy stays resident on unload. If registration
fails after a lookup was started or an adapter was retired, DriverEntry
also retains the copy, so an abandoned lookup worker, timer or service
callback can finish there after the original image is gone. After attach,
AddAdapter copies the station address and creates the Ethernet filter with
that address before registering the adapter. A failed registration deletes
the filter before detaching the core.
The MAC keeps the address for the life of the binding and logs a different
address on reattach.

The filter lock serializes admission of sends, requests and filter callbacks
against removal. Admitted sends and requests are counted until their work is
done, including the send's loopback enqueue. Filter setters execute under the
filter lock. During removal they return success without calling the core so
that protocols can close their bindings. Removal stops the timer, takes
ownership of the drain, and waits for the in-flight calls before detaching.
While detach is pending, the timer runs the core to drain send completions.
Removal does the same at DISPATCH_LEVEL while it owns the drain. Receive
indications are suppressed during removal. Each successful detach calls
RdcuNtLookupDetached before another attach or before RdcuLkClose, allowing the
lookup worker to release a revoked table and discover a new one. Removal
destroys the core only after detach completes.

The NT 3.1 host suite checks attach and registration order, startup deadlines
for the default and configured waits, critical and unlimited lookup, timeout
cleanup, a revoked startup Open with pending link work, detach with accepted
sends, reattachment after table revocation, and removal with a send in flight. The import gate checks the image against its
own allow list and checks that list against the retail NT 3.1 exports.

### 6.1 First receive fault in the NT event log

Both NT network images attempt one System event per adapter lifetime, in
both build flavours. The first invalid non-NULL miniport EthDB or nonempty
transfer buffer with a NULL mapping claims the event. A NULL EthDB drops the
frame silently and leaves the first event available. The existing NT setup event
source resolves the Windows 2000 DDK `netevent.h` message
`EVENT_NDIS_DRIVER_FAILURE` (0xC000138D). One driver-specific DWORD in the
event data identifies the fault: 0x52440001 for EthDB and 0x52440002 for
the NULL transfer buffer. The counters continue to count later faults.
A rejected non-NULL EthDB still produces its QEMU trace. A NULL transfer
buffer still produces a partial transfer.

The miniport claims the event in the serialized receive path. The full
MAC protects its adapter's count and first-event flag with AdapterLock,
then drops the lock before calling NDIS with the registered adapter handle.
The WDK 7.1 `inc/ddk/ndis.h` declaration of `NdisWriteErrorLogEntry`
specifies `__drv_maxIRQL(DISPATCH_LEVEL)`.
The retail NT 3.1 and 3.50 export catalogs name the entry, and the NT 3.1
entry is cdecl and uses the registered full-MAC adapter handle.

The two host flavours check silent drops with NULL EthDB, repeated faults,
the event data and handle, adapter lifetime, and the unlocked call at
DISPATCH_LEVEL. The full MAC
host variants check the exact QEMU null-buffer marker and release silence.
The import gates check both images against their retail export catalogs.

### 6.2 Rundown, image lifetime and installer rollback

On NT 3.5 through 4.0 the miniport's image can leave memory after the last Halt,
and the driver can then be started again without a restart of Windows. NT 4.0
refuses the stop while TCP/IP is bound to the adapter (NT 3.5 and 3.51: not
read), and the image stays until the restart when its code may still be in use (below). Up to 0.2.3.0 the driver held a reference to its own driver object
until the restart, because two kinds of its code could still be on their
way out of the image after their last access to the adapter: the lookup's
work item, in a system worker nobody can wait for, and the raw kick DPC.
On NT 4.0 with TCP/IP disabled, 2 of 2 pairs of emulated computers with that
driver hung at the first stop on the computer that stops second. Why is not
known, nor whether the image that stays has a part in it. With the changes
below, 48 of 48 stops and starts passed. With TCP/IP bound, NT itself refuses
to stop the adapter's driver, before and after.

- **The lookup** runs in a system thread of its own (`RdcuNtLookupStart`,
  `PsCreateSystemThread`), once a second as before, and Join wakes it. Join
  waits for the thread object, which is signaled only when the thread has
  left the image, however long that takes.
- **The DPCs** (the kick DPC and the two NDIS timers) are joined by their
  flags as before. The lookup's thread then runs on each processor in turn
  before it ends (`ZwSetInformationThread`, `ThreadAffinityMask`). A
  processor runs no thread before the DPC it was running has returned, so
  after the last processor none of them is in the image.
- **When that is not certain** the driver object is referenced as before and
  the image stays until the restart: a processor that could not be visited, or
  a lookup request that was answered as pending, since a driver above
  `rdcucm.sys` may then complete it on a thread of its own.

NT 3.50 exports every routine this uses (docs/gap-analysis). NT 3.1 does not
export `ZwSetInformationThread`, and its full MAC keeps the work item: it already retains its relocated image when its callbacks can
outlive rundown, and its original image is not needed once the copy runs.

On Windows 95 the lookup is polled by the serialized NDIS miniport
timer and has no independent worker. NDIS.VXD can unload the PE image
after the last Halt. Halt closes timer admission, cancels the timer
and joins any call admitted before it closed, as described in section 4.3.
It also waits for the resident stub's count to reach zero. The stub
decrements the count after control returns from the miniport image.
Both waits use Time_Slice_Sleep (00010161h in the Windows 95 DDK
VMM.INC service table). Halt then owns all adapter cleanup.

NT Setup compares WDMHOST Start with the value written by the failed
operation before attempting to undo it. On opt-out, Setup restores
networking only after restoring system start. If that restore cannot
proceed, the opt-out remains in effect and Setup reports the save failure.
The expected-value comparison is best effort. The registry read and
write are separate operations, so an administrative write between them
can still be overwritten.

Verify the publication gate from 0267 with the delayed-MAC and inline
BusRelations fixture. Exercise image retention across a callback handoff,
timer expiry on both sides of the cleanup transfer, and administrator
edits during failed promotion and opt-out saves. Rebuild the affected
images and check their platform imports.

## 7. Installer, packages and upgrade

On Windows 95, a plan that leaves native networking enabled selects the
package's validated mailbox-capable RDCUPFW.VXD. This also applies when
Setup keeps the installed CM. The existing VxD placement and registration
path can install a missing VxD or queue an upgrade over a recorded older
one. Setup refuses /nordcupfw with networking enabled, and refuses an
enabled plan without the package VxD, before installing files or writing
settings. /notbnet can still be used to turn networking off. If the run
will also remove RDCUPFW.VXD, Setup saves the opt-out first. Before
staging the network pair or saving mode 2, Setup verifies the static-VxD
registration and the package VxD in SYSTEM or in the owned rename queue
for the next boot. Setup still preserves foreign files.

The machine-wide networking value takes precedence at driver start.
For /nordcupfw, Setup checks the driver keys named by persistent Enum
bindings to rdcucm.sys, including absent hardware and bindings outside
the package's models. Every CM key must read zero or have no value
(the driver's default is off). The machine-wide value must be readable
if present and must permit native networking to stay off. An opt-out
writes and reads back zeros for enabled CM keys and the machine-wide
setting. Setup checks again after retired-network cleanup and /defaults,
before removing the VxD. Cleanup keeps an override while a replacement
is pending or clearing it could expose an enabled CM. Without an opt-out,
Setup refuses a masked enabled CM even if the override currently holds.
The host fixtures cover an unreadable value, an absent live CM, /defaults
with a masked mode-2 key, and retired cleanup with a native INF receipt.

- **Package files.** `cm\tbnet\` under `95`, `nt3-4` and `98-me` keeps its name.
  `nt3-4\cm\tbnet\` holds `rdcunet.sys` (the NT 3.0 miniport), `oemsetup.inf`
  (NT 3.5 to 4.0's script). `nt3-4\cm\tbnet\nt31\` holds `rdcun31.sys` and
  `oemsetup.inf` for NT 3.1. `95\cm\tbnet\` holds `rdcun95.sys` and
  `rdcun95.inf`. Windows 98 first edition uses `rdcunet.inf` and `rdcunet.sys`
  from the shared `98-me\cm\tbnet\` folder. The old hosted pair
  (`rdcunetw.inf`) is not restored.
- **NT: the Network applet.** NT 3.1 uses the `OEMSETUP.INF` in its own
  subfolder and checks for `CurrentVersion` 3.1 before dispatching the setup
  mode. NT 3.5 to 4.0 use the `OEMSETUP.INF` beside `rdcunet.sys`. Both
  are installed by the Network applet. NT has no Device Manager, so the
  display name is the applet's. `/tbnet` stages the files
  and the INF and sets the connection manager value; the user adds the
  adapter by Network, Adapters, Add, Have Disk (the guide has numbered steps
  with screenshots) and removes it the same way. Setup's uninstall warns while
  the adapter is still configured and does not edit the applet's state by hand.
  Guest legs drive the applet or an unattended run.
- **NT: host start (accepted policy).** Setup refuses networking
  when the host Start is missing, disabled, or cannot be read as a DWORD.
  With the hosted registrations and native files staged, Setup reads Start
  again. For demand or automatic start it saves the prior DWORD in a reserved
  `set|` entry for `Services\WDMHOST\Start` before setting 1, then reads
  back the value. Start 0 or 1 is left alone. A repeat or upgrade carries
  any existing entry. A failed promotion is rolled back in the same run;
  an interruption leaves a record for the next run. On uninstall, on
  `/notbnet`, or when the console answer turns networking off, Setup restores
  the saved value only while Start is still 1. It reports the restored
  demand or automatic start when it writes the value,
  then clears the entry. A missing key needs no restoration. Setup asks for
  a restart with the host running or set to system start. The exception is
  a networking repeat with a running system-start host, no changes to
  hosted registrations, adapter files or host Start, and no deferred
  restart work. Host tests cover the first install on a running
  system-start host, a repeat with no such changes, a stopped host
  promoted to system start, and the existing running demand-start rule.
  They also cover record ordering, rollback and release on NT 3.1 and 4.0.
  The host suite also checks that declining networking at the console
  prompt restores the saved Start and drops the record entry.
  The guest rig checks Start after install and uninstall.
  If a boot fails after Setup sets the host to system start, select Last
  Known Good Configuration at boot, then run Setup with `/notbnet` or
  uninstall.
- **NT 3.1 system-start evidence.** rdc-winwdm's HOSTCTL usage
  (`src/qa/hostctl.c`, lines 87-89) describes `HOSTCTL boot` as system
  start and `boot auto` as Service Control Manager start, and says NT 3.1
  keeps demand start with `WDMWAVE.DLL` starting the host. The earlier
  WinMM reading (`docs/testing/nt-imported-readings.md`, line 39) passed
  on demand start and stopped with 0x0000000A at system start, so
  `WDMWAVE.DLL` starts the host on first use. The later reading (line 40
  of that file) traced stops 0x0A and 0x1E to 28 dispatch entries written
  into NT 3.1's 22-entry `DRIVER_OBJECT`. Two of four runs stopped before
  the fix. After the fix, four of four demand-start runs passed and the
  logon sounds played at system start. rdc-winwdm's
  `docs/testing/readme-results.md`, line 83, confirms that with
  `HOSTCTL boot` the host started with the kernel and NT 3.1's logon
  sound played through `ICHAUD.SYS`. Setup applies the same host Start
  policy on NT 3.1 as on NT 3.5 to 4.0.
- **Guest adapter startup readings.** In a single NT 3.1 emulator reading
  with WDMHOST at `Start` 1 and no service group, the adapter loaded at boot
  with no SCM error. In a single NT 3.5 emulator reading with the same
  WDMHOST settings, `DriverEntry` ran once and `NdisMRegisterMiniport`
  returned success, and `MiniportInitialize` ran once and returned success
  about a second after it started, with the connection manager table and the
  MAC at 10 ms. The adapter still did not come up, and Tcpip logged event
  4193 at bind time. The adapter's `Parameters\Tcpip` key lacked `IPAddress`
  and `SubnetMask` after the dialog, including in the corrected r57 and r61
  reruns. The cause of the NT 3.5 dialog failure remains OPEN (under
  investigation). The gateway answer explained the r47 failure on NT 3.1 only.
  The NT 3.5 and 3.51 proof legs set the address by registry as a bind
  control. The dialog path remains unverified. On NT 3.5, Initialize found
  the CM table at boot, so it needed no WDMHOST service group. NT 3.51 has
  no reading. The NT 4.0 SP1 emulator boot reading in section 4.1 passed
  without a WDMHOST service group.
- **NT 3.5/3.51 STOP 0x1E at TCP/IP commit.** Earlier NT 3.5 emulator pair readings stopped with STOP 0x0000001E (0xC0000005, 0x80117FDD, 0, 1) at the fifth logon, which is the first start with the address in place. That is a read of address 1 at offset 17FDDh in the kernel image (base 80100000h, build 807). Those readings were intermittent: run `boot-nt35-dump-r61` stopped on guest a, `boot-nt35-r63b` on both guests, and `boot-nt35-r64` on guest b only, while guest a ran on past the logon. A static audit of the NDIS upcalls found no serialization violation. The suspect was the miniport block's EthDB, read at the fixed offset D8h, which has been checked only against the Windows 2000 header. Run `boot-nt35-r64` (QEMU flavour, a kit built at commit 2303aaa20) refutes it as the cause: on the guest that stopped, the 0xE9 console has no `nt.*` marker at all. There is no block dump, no `nt.ind.pre` and no `nt.ind.skip`, and there are no send-completion, send-resource or TransferData markers. Its last lines are the connection manager's `cm.net.open` and `cm.net.wanted`. The fault therefore comes before the first receive indication, send completion or transfer, and EthDB is never read. The model's trace shows no network ring or link coming up before the stop. The part of the stack shown on the stop screen holds only kernel and HAL addresses. The QEMU flavour's block dump at the first indication reads only [C0h, DCh), which ends at the EthDB pointer that the release path reads itself, so the dump assumes no larger block than the release image does.

  The QEMU-only Initialize exit recorder caused the stop by opening the
  NDIS wrapper configuration context, writing nine NdisParameterInteger
  values, and closing the handle. In emulator runs r67a a+b, r69 a+b and
  r70 b on NT 3.5 and r68 on NT 3.51, the kernel read NDIS pool tags as
  pointers during the NCPA TCP/IP commit. The last miniport marker was
  `nt.init.shut.out` (shutdown registration returned), before any OID query.
  VarA retained the recording calls and stopped. VarB removed that block
  and passed the commit on both guests. The release image in r71c passed on
  both guests and has never made the recorder's configuration calls.
  The QEMU recorder now writes to the service key only. The NT import
  allowlist rejects NdisWriteConfiguration, and the host guard checks that
  Initialize uses only the normal configuration open, read and close, with
  no configuration calls on earlier exits.
  The maintainers withdrew the TCP/IP dialog limit after the release image
  passed address setup through the dialog, ping and transfer on NT 3.5
  (run `dlg-nt35-rel-r71c`) and NT 3.51 (run `dlg-nt351-rel-r78`, judged with
  the corrected event check), and the drafts register marks it withdrawn.
- **NT 3.1 end-to-end reading.** In a single NT 3.1 emulator reading (run `boot-nt31-r55`, a kit built at commit 5e92ee003, QEMU flavour; run folder `vm/ndis3net/ndis3net-boot-nt31-r55` on test box 2), both guests had WDMHOST at `Start` 1 and no service group, and took the address and mask from the TCP/IP dialog. Each answered ping and moved 1 MiB of N3XFER data in both directions, with no rdcunet, NDIS or Service Control Manager error.
  The pair rig judged that run FAIL as it ran: its address check read `ipconfig`, which NT 3.1 does not have, and its ping check expected the text of the newer PING. The saved run was judged again with the corrected checks (judge: the rig script `n3pair.py`, SHA-256 7204868d86c2da2bdc43666c6b23ab3b29bbdd3fde8c8eb3f591e40b0d457c27, with this repository at commit efaa720b5) and passes all 26 checks, 13 for each guest. The final-kit run remains the release proof.
  An earlier run, `boot-nt31-r46`, wrote the address by registry as a control. TCP/IP then read `IPAddress` and failed on `ForwardBroadcasts`, so a registry write of the address alone does not stand for the dialog. The first dialog run, `boot-nt31-r47`, did not store the address: the rig pressed Enter on "Your default gateway does not belong to one of the configured interfaces. Do you want to change it?", which chose Yes and sent the dialog back. No change to `oemsetup31.inf` was needed.
- **Windows 98 and Me readings.** The first readings of the NDIS 5 miniport on Windows 98 first edition, 98 SE and Me found the adapter installed and bound (Config Manager problem 0, started and driver loaded) with frames not crossing: `ipconfig` listed only the Dial-Up Adapter on first edition and Me, and the adapter without traffic on 98 SE; `arp` was empty, no unicast frame was counted and every ping was lost.
  A first reading of the QEMU build's trace on Me (run `full-me-trace-r59`, a kit built at commit fefb313b2) covered the deserialized path on Me only. It does not cover the serialized path on 98 first edition. The 0xE9 console showed registration with status 0, a successful `MiniportInitialize` (NDIS 5.0, deserialized, build 0xBB8), the connection manager table taken by the first route (the query and the PDO the same, version 1, size 0x2C, immediate and final status 0) and the open accepted. In the starts that used DHCP the packet filter was set to 0xB, the link came up, and frames were sent through the connection manager and received and indicated up with status 0 in both directions.
  In the start that used the static address the miniport initialized the same way, then MSTCP set the packet filter to 0 at once and no frame was offered to it for the whole start, although the link stayed up. The test rig is the likely cause. The r62 reruns are needed to confirm it. In the earlier runs it wrote the same static address and mask into every `Class\NetTrans` instance, so the Dial-Up Adapter's TCP/IP binding (`0000`) and the adapter's (`0001`) held one address and TCP/IP used the first. The rig now writes them only into the adapter's instance. Until the reruns with that change are read, 98 SE, 98 first edition and Me have no traffic reading of this driver. An earlier trace of the same builds showed nothing because the trace helper wrote the byte of a C local named `ch`, which the inline assembler read as register CH; it now has another name, and the NDIS 5 host test rejects a register-named C name outside an `__asm` block.
- **9x.** A Net-class INF binds the miniport to `RDCUCM\TBNET` with
  `DevLoader=*ndis`. On Windows 95 uninstall, Setup removes the matching
  Enum instance and its linked Net class key before removing the miniport
  files. The native INF identifies its image in `DeviceVxDs`. Other
  bindings are left alone. Host fixtures cover native removal, unrelated
  bindings and retry after a registry delete failure.
- **Switches and rows.** `instPkgFiles` and the package tables gain the network
  rows for 95 and NT 3.1 to 4.0. `/tbnet` requires the native package pair and
  a connection manager. Use `/thunderbolt /tbnet` when Setup also needs to
  install the connection manager.
  On Windows 95, `/thunderbolt` stages the connection manager INF and image
  even when no controller is found, so `/tbnet` can stage networking in the
  same run.
  `/notbnet` turns networking off and keeps the staged native files. Windows
  98 SE and later accept `/notbnet` with no networking files and write no
  networking setting in that case. `/tbnet` writes `RdcUsbCmNet` 1 on NT 3.1 to 4.0 and 2 on 95, and what it writes today on 98 SE and later. Networking keeps its default off. The family
  question uses the value in force as its answer; `/yes` preserves it; `/list`
  writes nothing.
- **Upgrade from 0.1.7.x.** That release carried the hosted pair
  (`rdcunetw.inf`, `rdcunet.sys` under `Services\WDMHOST\Drivers\rdcunet`), and
  the file name is the native image's. So Setup, in this order: (1) removes the
  hosted driver key `Services\WDMHOST\Drivers\rdcunet`, and on 95 removes or
  rewrites the old devnode's driver key (`RDCUCM\TBNET`, the copied
  `INF\OTHER\rdcunetw.inf`, `DevLoader *WDMKIT`, `NTMPDriver`) so the new
  Net-class INF wins; (2) copies the native image; (3) writes the value. A
  rollback never leaves the hosted key pointing at a native image, since WDMHOST
  would try to host an NDIS miniport. On NT the staged `oemsetup.inf` in the
  install record identifies the native install even after moving Setup's
  folder. If staging fails after removal of the hosted driver, run Setup
  again. v1.3's translator is as section 1.1.

### 7.1 Installer dependency and removal follow-up

- On NT 3.1 to 4.0, Setup checks the Network applet's NetworkCards entries
  before uninstall and again before applying the plan. A configured
  `rdcunet` service blocks removal unless /force is given. Setup leaves the
  applet's registrations in place.
- On Windows 95, uninstall and /notbnet remove the native adapter's Enum
  instance and Net class key. Each protocol named by its Bindings is kept
  while another Enum instance binds it. Setup removes an exclusive
  protocol's NetTrans class key before its Enum instance so a retry can
  still follow the Driver link. /notbnet keeps the staged files.
- On Windows 95 and hosted NT, /tbnet selects the packaged connection
  manager, including on an update. Without /thunderbolt the existing
  installed-manager prerequisite still applies. On 98 SE and later,
  /tbnet requires networking media and /notbnet can still turn off an
  existing installation without that media.
- Host fixtures exercise NT refusal and /force, Windows 95 shared and
  exclusive bindings and retry, package CM selection on the hosted routes,
  and the ordinary route's /tbnet package refusal.

## 8. Tests

- **Host.** The core and OID files against a recorder `RDCU_NC_HOST` and a fake
  table; the Indicate, TransferData and IndicateDone contract with a stub NDIS;
  the lookup protocols (the `rdcucm` mode, the mailbox); each edge's stub-NDIS
  test; the per-level import gates; the INF and OEMSETUP checks; the installer
  cases (switches, refusals, upgrade order and rollback, the record); the
  no-winwdm-NDIS check with altered copies and a missing source directory.
  The Windows 95 installer cases cover conflicting switches, absent VxD
  media, /tbnet with an installed CM, a queued VxD upgrade, and a VxD
  that could not be staged.
- **Guest.** QEMU with the Thunderbolt and USB4 model, two guests over the link
  pinging each other, a 1514-byte frame and a large ping, then a transfer. The
  native two-guest pair rig (`rig/n3pair.py`) lives in lane scratch and is not
  checked in for this release. Systems: 98 FE (first, the existing image), NT 4.0,
  NT 3.51, NT 3.50, 95 OSR2 and a first-release 95 or a stated reason for OSR2
  only, NT 3.1. Each: the adapter appears, the link comes up, ping both ways,
  the Tree's network row, then removal. Added legs: an NHI stop and restart
  (re-attach), a cold boot with the adapter configured (start order), a send
  while the NHI stops (stress), and an upgrade leg on NT 4.0 and 95 (the 0.1.7.x
  hosted pair, then native). Legs use `--machine either` where the bases exist
  on the second queue, `stagesync.py --box3` and `--preflight-only`. Legs before
  a v1.4 kit exists are marked not v1.4 proof.

## 9. What rdc-winwdm v1.4 is asked

Confirmations only, all WDM-side and needing no code, through main to the
ndisremove lane:

1. WDMHOST keeps hosted `IoCreateDevice` with a name as a real NT device,
   `IoCreateSymbolicLink` passed through, a node with `RawDeviceOK` started
   (`hbus.c` `WhNodeStart`), and `WhAdoptDevice`'s unload hold (all already
   in v1.4).
2. The routines `rdcucm`'s network path uses at the stated IRQL (spin locks,
   events, the work-queue wake, waits, `IoDeleteDevice`) are valid on a native
   thread WDMHOST did not register.
3. No NDIS part is kept or added (section 1.1). Nothing is asked of
   `WINWDM.386`.

## 10. User text and settings (drafts, for approval)

The adapter's name on NT is the Network applet's entry and on 9x
"USB4 and Thunderbolt Network (RDC)"; the setting `RdcUsbNetWaitSeconds`
(`docs/using/settings.md`); the numbered-steps pages for each system's
installation and removal with the Network applet's screenshots; the "remove
v1.3 first" line of section 1.1 on the install pages; release note and readme
lines; the known-limitations row (emulator traffic on NT 3.1 and NT 4.0
only, with the remaining coverage limits listed there). The branch
replaces the recut's wording that networking is no longer offered on 95 and NT
(the release notes, readme, `install-winwdm.md`, record 0032's amendment, the
17.2 and 17.3 roadmap rows), with drafts rows for the maintainers' approval.

After a revocation (the connection manager's network device goes away),
background discovery on NT continues without a deadline (sections 4.1 and 6).
On Windows 95, `RdcUsbNetWaitSeconds` sets when rediscovery slows.

## 11. Order and lanes

Order: 98 FE reading and NT 3.5 to 4.0 first, then 95, then NT 3.1.

1. **Core and shared areas** (landing first): section 3's core and lookup
   headers and code, the `rdcucm` change (5), installer, package, lists, check
   script, harness skeleton, docs.
2. **NT 3.5 to 4.0 edge** (`rdcu_nt_*`, `rdcu_nc_lookup_nt.c`).
3. **95 edge and the 98 FE fallback** (`rdcu_95_*`, `rdcu_nc_lookup_95.c`, the
   `RDCUPFW.VXD` mailbox).
4. **NT 3.1 full MAC** (`rdcu_31_mac.c`).
5. **98 FE reading**, a task: the existing image and INF on the 98 FE base; its
   result picks the 98 FE route (section 2).

## 12. Windows 98 first edition: networking not supported

Maintainers' decision, from 0.1.9.0: USB4 and Thunderbolt networking is not
supported on Windows 98 first edition. Nothing else changes: Setup,
`rdcunet.inf`, the package lists, the upgrade path and the network device
`rdcucm` reports stay as they are, so networking selected in Setup (`/tbnet`
with `/thunderbolt` or `/cmonly`, or the Thunderbolt networking box) still
installs the shared `98-me` `rdcunet.sys` and its INF on the first edition. The connection
manager and USB4 and Thunderbolt controller and device support stay on the
first edition.

There is no notice (maintainers): no release-note line and no limit
sentence. The user documents list the systems networking supports without
the first edition; the first edition's networking steps and limit sentences
are removed from them. The 98 FE leg of section 8, the 98 FE reading of
section 11 and the early Open and marker reading of section 4.2 are no longer
owed; sections 2, 4.2 and 4.3 stand as written for
the code that ships.
