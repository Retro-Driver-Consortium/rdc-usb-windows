/*
 * rdcumsbq.h - the pure decisions of RDCUMSBV.VXD's host and of its -Own
 * build (design record 0049, section 13): the ownership of a controller
 * decided from its devnode's driver key (question 1141 (a); question 1141,
 * the conditions: a driver positively identified, one that cannot be read
 * is not ours), and the PCI configuration mechanism's address (section
 * 13.4). No system header; the VxD (rdcumsbv.c, rdcumsbo.c) and the host
 * test (tests/host/rdcumsbq.c) build it alike, as rdcumsbp.h's pure part
 * builds.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#ifndef RDCUMSBQ_H
#define RDCUMSBQ_H

/* The two controllers' driver keys that are ours (design record 0049,
   section 13.3, question 1141 (a)): the service names whose .sys the WDM
   controller drivers install, matched by the base name, without regard to
   case. */
#define RDCUMS_BQ_XHCI  "rdcuxhci"
#define RDCUMS_BQ_EHCI  "rdcuehci"
#define RDCUMS_BQ_SYS   ".sys"

/* 1 when the devnode's driver key names one of our two services; 0 for any
   other, a value that could not be read (Value NULL or Len 0: unreadable
   means not ours, never guessed) and one too short to be a name. The value
   is matched by its base name: a path is cut at its last '\' or '/', a
   trailing ".sys" (any case) is not part of the name, and the comparison
   is case-insensitive (ASCII). A name that only begins like ours
   ("rdcuxhci2") is not ours. */
int RdcuMsBqOwn(const char *Value, unsigned long Len);

/* The PCI configuration mechanism #1 (PCI Local Bus Specification 3.0,
   section 3.2.2.3.2): the value written to CF8h for bus, device, function
   and the register's offset - bit 31 enabled, the bus in 23-16, the
   device in 15-11, the function in 10-8, the offset in 7-2, bits 1-0 0.
   The caller bounds Bus to 255, Dev to 31, Fn to 7 and Off to 255. */
unsigned long RdcuMsBqPciAddr(unsigned long Bus, unsigned long Dev,
                              unsigned long Fn, unsigned long Off);

/* Named location, or the native enumerator's devfn path to the root.
   Native is built from PCI bridges, never from an assumed bus zero. */
int RdcuMsBqLocation(const char *Instance, unsigned long Bdf, const char *Native);
/* Driver is a relative class key, terminated within Len. Reject truncated,
   empty or traversal values; Out receives the full class path. */
int RdcuMsBqClassKey(const char *Driver, unsigned long Len, char *Out, unsigned long Room);

/* Read-only FAT diagnostic walk: MBR primary/logical, superfloppy and GPT.
   Read fills one block (512..4096 bytes). Report sees its BPB before reuse.
   Returns 0 on malformed/failed/truncated input, 1 on a completed walk. */
typedef int (*RDCUMS_BQ_READ)(void *Context, unsigned long Lba, unsigned char *Block);
typedef void (*RDCUMS_BQ_BPB)(void *Context, unsigned long Lba, const unsigned char *Block);
int RdcuMsBqFat(RDCUMS_BQ_READ Read, RDCUMS_BQ_BPB Report, void *Context,
                 unsigned char *Block, unsigned long BlockSize, unsigned long LastLba);

/* Controller-memory decisions (record 0049, section 13.8).
   Context: any; no host calls. Plan refuses invalid size, alignment or
   boundary; output pointers are supplied by the caller. MaxPhysPage is
   exclusive. DmaOk checks the returned physical block before it is kept. */
int RdcuMsBqDmaPlan(unsigned long Size, unsigned long Align,
                     unsigned long Boundary, unsigned long *Pages,
                     unsigned long *AlignMask, unsigned long *MaxPhysPage);
int RdcuMsBqDmaOk(unsigned long Phys, unsigned long Size,
                   unsigned long Align, unsigned long Boundary);

/* The contract's clock (record 0049, question 1146): the PIT's clocks
   sampled inside a span the host polls, and VMM's system time (whole
   milliseconds, 32 bits, wrapping) for the gaps between spans. Each tick
   adds the PIT's clocks since the last tick, then takes the system time's
   count since the start where it is ahead: Ms = max(Ms + PIT, System). The
   count never goes back; the PIT alone never loses time inside a span (the
   system time may stand still while interrupts are masked), the system
   time alone carries it over a gap (the PIT counts only its last period
   there); it runs ahead of real time by no more than the system time
   itself does, and never by an amount that grows. Context: any; no host
   calls. */
#define RDCUMS_BQ_PIT_HZ    1193182UL
typedef struct _RDCUMS_BQ_CLOCK {
    unsigned long Ms;           /* the contract's count, wrapping */
    unsigned long MsHigh;       /* wraps of Ms, for the retry clock */
    unsigned long Frac;         /* PIT clocks times 1000 not yet a millisecond */
    unsigned long Sys0;         /* the system time at the start */
    unsigned long Sys;          /* the system time's count since the start, last seen */
} RDCUMS_BQ_CLOCK;
void RdcuMsBqClockInit(RDCUMS_BQ_CLOCK *C, unsigned long SysNow);
/* One tick: Clocks the PIT clocks since the previous tick (at most one
   PIT period's worth is meaningful across a gap; any value is accepted),
   SysNow the system time read now. Returns the new count. */
unsigned long RdcuMsBqClockTick(RDCUMS_BQ_CLOCK *C, unsigned long Clocks, unsigned long SysNow);
/* Low 32 bits of the elapsed count in units of 2^20 times 100 ns.
   Any context, caller excludes clock updates; no lock or wait. */
unsigned long RdcuMsBqClockUnits(const RDCUMS_BQ_CLOCK *C);

/* The enumeration window's end (record 0049, plan step C): admission (a
   new presentation to the class) is open while Now is before Deadline (a
   Deadline of 0: no window); after it the drain goes on while a work entry
   is parked or a presentation runs, until DrainEnd. Neither touches the
   cancel word. Times are the contract's clock, wrapping. */
int RdcuMsBqAdmit(unsigned long Now, unsigned long Deadline);
int RdcuMsBqDrainMore(unsigned long Parked, int Presenting, unsigned long Now, unsigned long DrainEnd);

/* The host's interrupt-masking sections with saved flags (record 0049,
   section 13.4; plan step A): the outermost Enter keeps the caller's IF
   (EFLAGS bit 9) and masks; nested ones only count; the outermost Leave
   unmasks only when the outermost Enter found interrupts enabled. So an
   entry with IF clear (the hook may be entered so) never comes out with it
   set. Enter returns nothing (the host masks always); Leave returns 1 when
   the host is to unmask. A Leave with no section held does nothing. */
typedef struct _RDCUMS_BQ_LOCK {
    unsigned long Depth;
    unsigned long SavedIf;      /* 1: the outermost Enter found IF set */
} RDCUMS_BQ_LOCK;
void RdcuMsBqLockEnter(RDCUMS_BQ_LOCK *L, unsigned long Eflags);
int RdcuMsBqLockLeave(RDCUMS_BQ_LOCK *L);

/* The system time's step, measured over a polled span at Device_Init:
   Note each reading; Step the smallest positive change seen, 0 when it
   never changed. The resolution declared is the step, at least 1; a step
   of 0 or above 16 ms refuses the clock (the VxD then takes no
   controller). */
typedef struct _RDCUMS_BQ_STEP {
    int           Any;
    unsigned long Last;
    unsigned long Step;
} RDCUMS_BQ_STEP;
void RdcuMsBqStepInit(RDCUMS_BQ_STEP *S);
void RdcuMsBqStepNote(RDCUMS_BQ_STEP *S, unsigned long SysNow);
/* The resolution to declare, 1 to 16; 0 when the clock is refused. */
unsigned long RdcuMsBqStepResolution(const RDCUMS_BQ_STEP *S);

#endif
