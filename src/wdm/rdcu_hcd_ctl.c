/*
 * hcd_ctl.c - the controller FDO's start and stop, its interrupt, and its
 * PASSIVE-level thread (roadmap-hcd.md task 26-A.2; design record 13
 * sections 5.4 and 11).
 *
 * The controller sequence itself is the miniport's, kept in xhci_init.c,
 * xhci_cmd.c and xhci_evt.c. What this file replaces is what usbport did
 * around it: translate the PnP resources, map the BAR, connect the interrupt,
 * hand over a common buffer, and call the sequence in usbport's order -
 * StartController then EnableInterrupts at start, DisableInterrupts then
 * StopController at stop - and the 500 ms CheckController poll, which here is
 * the controller thread's.
 *
 * The thread (design record 13 section 5.4, layer 1) is the PASSIVE-level
 * context the HCD owns: a system thread rather than work items, because it
 * waits between steps. In this task it runs the health poll and the in-place
 * recovery; the enumeration machines of 26-A.4 joined it, and the log
 * flusher of 26-A.8 (hcd_log.c) runs at every wake.
 *
 * IRQL: each function carries its own.
 *
 * Lock statements: a lock here is a spin lock or a lock of the contract. The
 * power gate (the controller thread's work pass) and the door gate (start and
 * stop) are events: a caller may hold one across a call that says no lock is
 * held, and a function says where it must run under one or outside it.
 */

#include "rdcu_hcd.h"
#include "xhci_adapt.h"
#include "rdcu_s5hb.h"
#include "xhci_dbg.h"
#include "hcd_svc.h"
#include "xhci_hw.h"
#include "xhci_usbport.h"
#include "rdcu_cmiso.h"
#include "xhci_stage.h"
#include "rdcu_verpk.h"
#include "rdculvl.h"
#include "rdcumap.h"
/* The start-failure record's builder (design record 0261). */
#define RDCU_SFR_BUILDER
#include "rdcu_sfr.h"

/* The record names the core's InitStep values it tells steps by, restated
 * there so the USB Tree needs no core header; held to the core's here. */
XHCI_C_ASSERT(sfr_init_cap_sanity,
              RDCU_SFR_INIT_CAP_SANITY == XHCI_INIT_STEP_CAP_SANITY);
XHCI_C_ASSERT(sfr_init_cap_decode,
              RDCU_SFR_INIT_CAP_DECODE == XHCI_INIT_STEP_CAP_DECODE);
XHCI_C_ASSERT(sfr_init_handoff, RDCU_SFR_INIT_HANDOFF == XHCI_INIT_STEP_HANDOFF);
XHCI_C_ASSERT(sfr_init_halt, RDCU_SFR_INIT_HALT == XHCI_INIT_STEP_HALT);
XHCI_C_ASSERT(sfr_init_reset, RDCU_SFR_INIT_RESET == XHCI_INIT_STEP_RESET);
XHCI_C_ASSERT(sfr_init_port_map, RDCU_SFR_INIT_PORT_MAP == XHCI_INIT_STEP_PORT_MAP);
XHCI_C_ASSERT(sfr_init_port_map_recheck,
              RDCU_SFR_INIT_PORT_MAP_RECHECK == XHCI_INIT_STEP_PORT_MAP_RECHECK);
XHCI_C_ASSERT(sfr_map_max, RDCU_SFR_MAP_MAX == XHCI_MAP_EVIDENCE_MAX);
XHCI_C_ASSERT(sfr_map_pack,
              RDCU_SFR_MAP_PACK(0x123, 0x145, 0x167, 0x189) ==
              XHCI_MAP_EVIDENCE_PACK(0x123, 0x145, 0x167, 0x189));
XHCI_C_ASSERT(sfr_map_major,
              RDCU_SFR_MAP_MAJOR(0x23456789UL) == XHCI_MAP_EVIDENCE_MAJOR(0x23456789UL));
XHCI_C_ASSERT(sfr_map_minor,
              RDCU_SFR_MAP_MINOR(0x23456789UL) == XHCI_MAP_EVIDENCE_MINOR(0x23456789UL));
XHCI_C_ASSERT(sfr_map_offset,
              RDCU_SFR_MAP_OFFSET(0x23456789UL) == XHCI_MAP_EVIDENCE_OFFSET(0x23456789UL));
XHCI_C_ASSERT(sfr_map_count,
              RDCU_SFR_MAP_COUNT(0x23456789UL) == XHCI_MAP_EVIDENCE_COUNT(0x23456789UL));
XHCI_C_ASSERT(sfr_caps_no_list,
              RDCU_SFR_CAPS_NO_LIST == XHCI_CAPS_NO_LIST);
XHCI_C_ASSERT(sfr_caps_out_of_range,
              RDCU_SFR_CAPS_OUT_OF_RANGE == XHCI_CAPS_OUT_OF_RANGE);
XHCI_C_ASSERT(sfr_caps_loop,
              RDCU_SFR_CAPS_LOOP == XHCI_CAPS_LOOP);
XHCI_C_ASSERT(sfr_caps_too_many_protocols,
              RDCU_SFR_CAPS_TOO_MANY_PROTOCOLS == XHCI_CAPS_TOO_MANY_PROTOCOLS);
XHCI_C_ASSERT(sfr_caps_bad_port_range,
              RDCU_SFR_CAPS_BAD_PORT_RANGE == XHCI_CAPS_BAD_PORT_RANGE);
XHCI_C_ASSERT(sfr_caps_overlapping_port,
              RDCU_SFR_CAPS_OVERLAPPING_PORT == XHCI_CAPS_OVERLAPPING_PORT);
XHCI_C_ASSERT(sfr_caps_no_managed_ports,
              RDCU_SFR_CAPS_NO_MANAGED_PORTS == XHCI_CAPS_NO_MANAGED_PORTS);
XHCI_C_ASSERT(sfr_caps_legacy_moved,
              RDCU_SFR_CAPS_LEGACY_MOVED == XHCI_CAPS_LEGACY_MOVED);
XHCI_C_ASSERT(sfr_caps_topology_changed,
              RDCU_SFR_CAPS_TOPOLOGY_CHANGED == XHCI_CAPS_TOPOLOGY_CHANGED);
XHCI_C_ASSERT(sfr_caps_not_decoding,
              RDCU_SFR_CAPS_NOT_DECODING == XHCI_CAPS_NOT_DECODING);

/* Hold the wire decoder to the core snapshot and port detail encodings. */
#define HCD_SFR_MATCH(name, wire, core) XHCI_C_ASSERT(sfr_##name, (wire) == (core))
HCD_SFR_MATCH(init_resources, RDCU_SFR_INIT_RESOURCES,
              XHCI_INIT_STEP_RESOURCES);
HCD_SFR_MATCH(init_interrupt, RDCU_SFR_INIT_INTERRUPT,
              XHCI_INIT_STEP_INTERRUPT);
HCD_SFR_MATCH(init_bus_master, RDCU_SFR_INIT_BUS_MASTER,
              XHCI_INIT_STEP_BUS_MASTER);
HCD_SFR_MATCH(init_recheck, RDCU_SFR_INIT_RECHECK,
              XHCI_INIT_STEP_RECHECK);
HCD_SFR_MATCH(init_pagesize, RDCU_SFR_INIT_PAGESIZE,
              XHCI_INIT_STEP_PAGESIZE);
HCD_SFR_MATCH(init_layout, RDCU_SFR_INIT_LAYOUT,
              XHCI_INIT_STEP_LAYOUT);
HCD_SFR_MATCH(init_dcbaa, RDCU_SFR_INIT_DCBAA,
              XHCI_INIT_STEP_DCBAA);
HCD_SFR_MATCH(init_command_ring, RDCU_SFR_INIT_COMMAND_RING,
              XHCI_INIT_STEP_COMMAND_RING);
HCD_SFR_MATCH(init_event_ring, RDCU_SFR_INIT_EVENT_RING,
              XHCI_INIT_STEP_EVENT_RING);
HCD_SFR_MATCH(init_bus_master_restore, RDCU_SFR_INIT_BUS_MASTER_RESTORE,
              XHCI_INIT_STEP_BUS_MASTER_RESTORE);
HCD_SFR_MATCH(init_run, RDCU_SFR_INIT_RUN,
              XHCI_INIT_STEP_RUN);
HCD_SFR_MATCH(init_port_power, RDCU_SFR_INIT_PORT_POWER,
              XHCI_INIT_STEP_PORT_POWER);
HCD_SFR_MATCH(init_root_hub, RDCU_SFR_INIT_ROOT_HUB,
              XHCI_INIT_STEP_ROOT_HUB);
HCD_SFR_MATCH(init_noop, RDCU_SFR_INIT_NOOP,
              XHCI_INIT_STEP_NOOP);
HCD_SFR_MATCH(init_done, RDCU_SFR_INIT_DONE,
              XHCI_INIT_STEP_DONE);
HCD_SFR_MATCH(init_psw, RDCU_SFR_INIT_PSW,
              XHCI_INIT_STEP_PSW);
HCD_SFR_MATCH(init_fail_inject, RDCU_SFR_INIT_FAIL_INJECT,
              XHCI_INIT_STEP_FAIL_INJECT);
HCD_SFR_MATCH(valid_cap_dword0, RDCU_SFR_VALID_CAP_DWORD0,
              XHCI_INIT_VALID_CAP_DWORD0);
HCD_SFR_MATCH(valid_hcsparams1, RDCU_SFR_VALID_HCSPARAMS1,
              XHCI_INIT_VALID_HCSPARAMS1);
HCD_SFR_MATCH(valid_hcsparams2, RDCU_SFR_VALID_HCSPARAMS2,
              XHCI_INIT_VALID_HCSPARAMS2);
HCD_SFR_MATCH(valid_hcsparams3, RDCU_SFR_VALID_HCSPARAMS3,
              XHCI_INIT_VALID_HCSPARAMS3);
HCD_SFR_MATCH(valid_hccparams1, RDCU_SFR_VALID_HCCPARAMS1,
              XHCI_INIT_VALID_HCCPARAMS1);
HCD_SFR_MATCH(valid_hccparams2, RDCU_SFR_VALID_HCCPARAMS2,
              XHCI_INIT_VALID_HCCPARAMS2);
HCD_SFR_MATCH(valid_dboff, RDCU_SFR_VALID_DBOFF,
              XHCI_INIT_VALID_DBOFF);
HCD_SFR_MATCH(valid_rtsoff, RDCU_SFR_VALID_RTSOFF,
              XHCI_INIT_VALID_RTSOFF);
HCD_SFR_MATCH(valid_step_word_0, RDCU_SFR_VALID_STEP_WORD(0),
              XHCI_INIT_VALID_STEP_WORD(0));
HCD_SFR_MATCH(valid_step_word_1, RDCU_SFR_VALID_STEP_WORD(1),
              XHCI_INIT_VALID_STEP_WORD(1));
HCD_SFR_MATCH(valid_step_word_2, RDCU_SFR_VALID_STEP_WORD(2),
              XHCI_INIT_VALID_STEP_WORD(2));
HCD_SFR_MATCH(valid_step_word_3, RDCU_SFR_VALID_STEP_WORD(3),
              XHCI_INIT_VALID_STEP_WORD(3));
HCD_SFR_MATCH(valid_waited_us, RDCU_SFR_VALID_WAITED_US,
              XHCI_INIT_VALID_WAITED_US);
HCD_SFR_MATCH(handoff_legsup_before, RDCU_SFR_HANDOFF_LEGSUP_BEFORE,
              XHCI_INIT_HANDOFF_LEGSUP_BEFORE);
HCD_SFR_MATCH(handoff_legsup_after, RDCU_SFR_HANDOFF_LEGSUP_AFTER,
              XHCI_INIT_HANDOFF_LEGSUP_AFTER);
HCD_SFR_MATCH(handoff_legctl_before, RDCU_SFR_HANDOFF_LEGCTL_BEFORE,
              XHCI_INIT_HANDOFF_LEGCTL_BEFORE);
HCD_SFR_MATCH(handoff_legctl_after, RDCU_SFR_HANDOFF_LEGCTL_AFTER,
              XHCI_INIT_HANDOFF_LEGCTL_AFTER);
HCD_SFR_MATCH(wait_usbcmd, RDCU_SFR_WAIT_USBCMD,
              XHCI_INIT_WAIT_USBCMD);
HCD_SFR_MATCH(wait_usbsts, RDCU_SFR_WAIT_USBSTS,
              XHCI_INIT_WAIT_USBSTS);
HCD_SFR_MATCH(wait_condition, RDCU_SFR_WAIT_CONDITION,
              XHCI_INIT_WAIT_CONDITION);
HCD_SFR_MATCH(wait_hch_set, RDCU_SFR_WAIT_HCH_SET,
              XHCI_INIT_WAIT_HCH_SET);
HCD_SFR_MATCH(wait_hch_clear, RDCU_SFR_WAIT_HCH_CLEAR,
              XHCI_INIT_WAIT_HCH_CLEAR);
HCD_SFR_MATCH(wait_hcrst_clear, RDCU_SFR_WAIT_HCRST_CLEAR,
              XHCI_INIT_WAIT_HCRST_CLEAR);
HCD_SFR_MATCH(wait_cnr_clear, RDCU_SFR_WAIT_CNR_CLEAR,
              XHCI_INIT_WAIT_CNR_CLEAR);
HCD_SFR_MATCH(wait_fw_settle, RDCU_SFR_WAIT_FW_SETTLE,
              XHCI_INIT_WAIT_FW_SETTLE);
HCD_SFR_MATCH(dma_pagesize, RDCU_SFR_DMA_PAGESIZE,
              XHCI_INIT_DMA_PAGESIZE);
HCD_SFR_MATCH(dma_scratchpads, RDCU_SFR_DMA_SCRATCHPADS,
              XHCI_INIT_DMA_SCRATCHPADS);
HCD_SFR_MATCH(dma_flags, RDCU_SFR_DMA_FLAGS,
              XHCI_INIT_DMA_FLAGS);
HCD_SFR_MATCH(dma_common_bytes, RDCU_SFR_DMA_COMMON_BYTES,
              XHCI_INIT_DMA_COMMON_BYTES);
HCD_SFR_MATCH(dma_ac64, RDCU_SFR_DMA_AC64,
              XHCI_INIT_DMA_AC64);
HCD_SFR_MATCH(dma_scratch_high, RDCU_SFR_DMA_SCRATCH_HIGH,
              XHCI_INIT_DMA_SCRATCH_HIGH);
HCD_SFR_MATCH(dma_common_high, RDCU_SFR_DMA_COMMON_HIGH,
              XHCI_INIT_DMA_COMMON_HIGH);
HCD_SFR_MATCH(dma_size_refused, RDCU_SFR_DMA_SIZE_REFUSED,
              XHCI_INIT_DMA_SIZE_REFUSED);
HCD_SFR_MATCH(pci_command, RDCU_SFR_PCI_COMMAND,
              XHCI_INIT_PCI_COMMAND);
HCD_SFR_MATCH(pci_interrupt_pin, RDCU_SFR_PCI_INTERRUPT_PIN,
              XHCI_INIT_PCI_INTERRUPT_PIN);
HCD_SFR_MATCH(noop_status, RDCU_SFR_NOOP_STATUS,
              XHCI_INIT_NOOP_STATUS);
HCD_SFR_MATCH(noop_usbsts, RDCU_SFR_NOOP_USBSTS,
              XHCI_INIT_NOOP_USBSTS);
HCD_SFR_MATCH(noop_command_ring, RDCU_SFR_NOOP_COMMAND_RING,
              XHCI_INIT_NOOP_COMMAND_RING);
HCD_SFR_MATCH(noop_event_ring, RDCU_SFR_NOOP_EVENT_RING,
              XHCI_INIT_NOOP_EVENT_RING);
HCD_SFR_MATCH(ring_cycle_shift, RDCU_SFR_RING_CYCLE_SHIFT,
              XHCI_INIT_RING_CYCLE_SHIFT);
HCD_SFR_MATCH(map_status, RDCU_SFR_MAP_STATUS,
              XHCI_INIT_MAP_STATUS);
HCD_SFR_MATCH(map_protocols, RDCU_SFR_MAP_PROTOCOLS,
              XHCI_INIT_MAP_PROTOCOLS);
HCD_SFR_MATCH(map_skipped, RDCU_SFR_MAP_SKIPPED,
              XHCI_INIT_MAP_SKIPPED);
HCD_SFR_MATCH(map_trimmed, RDCU_SFR_MAP_TRIMMED,
              XHCI_INIT_MAP_TRIMMED);
HCD_SFR_MATCH(map_detail_pack, RDCU_SFR_MAP_DETAIL_PACK(0x1F, 0x3E, 0x1D),
              XHCI_MAP_DETAIL_PACK(0x1F, 0x3E, 0x1D));
HCD_SFR_MATCH(map_detail_psic, RDCU_SFR_MAP_DETAIL_PSIC(0x1BDAUL),
              XHCI_MAP_DETAIL_PSIC(0x1BDAUL));
HCD_SFR_MATCH(map_detail_slot_type, RDCU_SFR_MAP_DETAIL_SLOT_TYPE(0x1BDAUL),
              XHCI_MAP_DETAIL_SLOT_TYPE(0x1BDAUL));
HCD_SFR_MATCH(map_detail_outcome, RDCU_SFR_MAP_DETAIL_OUTCOME(0x1BDAUL),
              XHCI_MAP_DETAIL_OUTCOME(0x1BDAUL));
HCD_SFR_MATCH(map_detail_kept, RDCU_SFR_MAP_DETAIL_KEPT,
              XHCI_MAP_DETAIL_KEPT);
HCD_SFR_MATCH(map_detail_clamped, RDCU_SFR_MAP_DETAIL_CLAMPED,
              XHCI_MAP_DETAIL_CLAMPED);
HCD_SFR_MATCH(map_detail_trimmed, RDCU_SFR_MAP_DETAIL_TRIMMED,
              XHCI_MAP_DETAIL_TRIMMED);
HCD_SFR_MATCH(map_detail_psi_truncated, RDCU_SFR_MAP_DETAIL_PSI_TRUNCATED,
              XHCI_MAP_DETAIL_PSI_TRUNCATED);
HCD_SFR_MATCH(map_detail_past_limit, RDCU_SFR_MAP_DETAIL_PAST_LIMIT,
              XHCI_MAP_DETAIL_PAST_LIMIT);
HCD_SFR_MATCH(map_detail_skipped, RDCU_SFR_MAP_DETAIL_SKIPPED,
              XHCI_MAP_DETAIL_SKIPPED);
HCD_SFR_MATCH(map_detail_no_range, RDCU_SFR_MAP_DETAIL_NO_RANGE,
              XHCI_MAP_DETAIL_NO_RANGE);
HCD_SFR_MATCH(map_detail_refused, RDCU_SFR_MAP_DETAIL_REFUSED,
              XHCI_MAP_DETAIL_REFUSED);
HCD_SFR_MATCH(step_word_count, RDCU_SFR_STEP_WORDS,
              sizeof(((XHCI_INIT_EVIDENCE *)0)->StepWord) / sizeof(ULONG));
#undef HCD_SFR_MATCH

/* The resource mask XhciInitController holds the start to
 * (XhciResourcesRequired) is the adapter's, rdc-usb-core's xhci_adapt.c,
 * with the same NT 5.x bits (design record 0060, step W3): its start makes
 * the resource packet. */

/* The device-key values the HCD reads (design record 13 section 5.5).
 * XhciForceBulkOnly (31-A.3) is read at every enumeration rather than at
 * start: absent is 1 since 37.2, Bulk-Only where the device offers it, for
 * text-mode Setup (HcdCtlForceBulkOnly); the INFs' 0 keeps UAS.
 * XhciFastPollFsLs (33.8) is read at start: absent is 0, every interval by
 * Table 6-12. Since 34.1 the INFs write both, and the two below; the first
 * at 0, not at its absent value, since 37.2. Since 3.1.0.0 (task 42-A.17)
 * each is read from the machine-wide key first (hcdReadDword). */
#define HCD_VALUE_LOG_VERBOSITY L"RdcUsbLogVerbosity"
#define HCD_VALUE_LOG_DEBUGVIEW L"RdcUsbLogDebugView"
#define HCD_VALUE_IMOD          L"RdcUsbXhciImodInterval250ns"
/* Where the value is absent, as with the driver loaded from the F6 image:
 * 40 us, what every INF writes, and not the core's 1 ms (issue 0125). */
#define HCD_IMOD_ABSENT         160UL
#define HCD_VALUE_FORCE_BOT     L"RdcUsbForceBulkOnly"
/* UASBOT.1 (design record 13 section 10.7): the Bulk-Only form's own
 * instance id, read at every enumeration beside the force value; only a
 * DWORD 0 turns it off. The INFs write 1. */
#define HCD_VALUE_BOT_OWN_ID    L"RdcUsbBulkOnlyOwnId"
#define HCD_VALUE_FAST_POLL     L"RdcUsbFastPollFsLs"
/* Task 33.3: the first answer's settle, in ms (xhci_enum.h). The INFs write
 * the defaults (34.1); text-mode Setup's txtsetup.oem writes none, so there
 * they are absent and the same defaults stand. */
#define HCD_VALUE_SETTLE_TOTAL  L"RdcUsbFirstEnumWaitMs"
#define HCD_VALUE_SETTLE_PORT   L"RdcUsbFirstEnumPortMs"
/* Task 34.3: the Intel port switchover, on a listed controller when the
 * value is a nonzero DWORD; absent, another type or 0 is off (task 36.42;
 * txtsetup.oem writes none); an exact 2 also on an unlisted Intel one
 * (task 35.5). Read at start, on every Intel controller and no other. */
#define HCD_VALUE_PORT_SWITCH   L"RdcUsbIntelPortSwitch"
/* Task 50.34 (design record 16 section 21): the setting (0 automatic, 1
 * bypass, 2 always hold; absent, another type or another number is 0),
 * read as every value of the controller; the first-session guard's value
 * G, read from the controller's driver key only, only a REG_DWORD 1
 * armed; the volatile session key the guard creates under that key, and
 * its one value (the owner's exception, record 16 decision
 * 36); and the record, written at each Intel start and never read. */
#define HCD_VALUE_PORT_SWITCH_SETUP L"RdcUsbIntelPortSwitchSetup"
#define HCD_VALUE_PORT_SWITCH_READY L"RdcUsbIntelPortSwitchReady"
#define HCD_PSW_SESSION_KEY     L"RdcUsbIntelPortSwitchSession"
#define HCD_PSW_SESSION_VALUE   L"RdcUsbReadyAtStart"
#define HCD_PSW_SESSION_PROBE   L"V"
#define HCD_PSW_RESULT          L"RdcUsbIntelPortSwitchResult"
#if defined(XHCI_FLAVOUR_QEMU)
/* The qemu flavour's stand-in for a listed controller (hcdPswQemuRead). */
#define HCD_VALUE_QEMU_PSW_MODEL L"RdcUsbQemuPswModel"
#endif
/* Task 36.3: the Intel PCH interrupt routing quirk; absent, another type
 * or another number than 0 to 2 is 1, the verified E7250 only
 * (xhci_pirq.h). Read at start; a return to D0 runs on the start's. */
#define HCD_VALUE_IRQ_ROUTE     L"RdcUsbIntelIrqRoute"
#define HCD_VALUE_NOROUTE_IRQ   L"RdcUsbIntelNoRouteIrq"
#define HCD_VALUE_QEMU_NOROUTE  L"RdcUsbQemuNoRouteGsi"
#define HCD_VALUE_QEMU_LINE_CONN L"RdcUsbQemuLineConnectFail"
#define HCD_VALUE_QEMU_NR_LISTED L"RdcUsbQemuNoRouteListed"
#define HCD_VALUE_QEMU_STRIP_FAIL L"RdcUsbQemuStripFail"
/* 35-T (design record 17 sections 4.7 and 4.11): the tolerance off-switch,
 * the interrupt-interval cap and the Average TRB Length switch, read at
 * every start; absent, another type or another number takes the default. */
#define HCD_VALUE_TOLERANCE     L"RdcUsbTolerance"
#define HCD_VALUE_ISOLATION     L"RdcUsbDeviceIsolation"
#define HCD_VALUE_INTERVAL_CAP  L"RdcUsbIntervalCap"
#define HCD_VALUE_AVG_TRB_ESIT  L"RdcUsbXhciAvgTrbEsit"
/* Task 36.22: the command size xhciuas.sys advertises, in KiB, 64 to 2048
 * in steps of 4; anything else is 1024 (xhci_xstat.h, XhciXpolValue). Read
 * at every start; a change reaches the class driver at its next start, and
 * its storage stack at the next reboot. */
#define HCD_VALUE_MAX_TRANSFER  L"RdcUsbMaxTransferKB"
/* Task 47.30 (design record 13 section 11.10): the event ring's size, 256
 * the in-block ring, any other value the larger one; from 3.5.0.0 (task
 * 49.35, section 11.10.1) absent is 256 too, and a controller below xHCI
 * 1.0 always takes 256 (XhciEventRingPick). */
#define HCD_VALUE_EVENT_RING    L"RdcUsbXhciEventRingTrbs"
/* Task 36.33: selective suspend, stages A and B (design record 14 section
 * 7). Default 0; the INFs write the 0 (task 36.51). */
#define HCD_VALUE_SELECTIVE_SUSPEND L"RdcUsbSelectiveSuspend"
/* Task 36.24: stage 2's whole-URB mapping (design record 13 section 11.6,
 * point 2), written by the INFs at 0 (task 36.51): a DWORD, 0 off and
 * anything else on; absent or of another type is HCD_WIDE_MAP_DEFAULT.
 * Read at every start; on Windows 2000 and later only, and only past the
 * core's withdrawal of promotion (XhciXferWideWithdraw). */
#define HCD_VALUE_WIDE_MAP      L"RdcUsbWideMap"
/* Task 48.33 (design record 13 section 11.11.1; Q-STG.2, the owner's
 * answer (b)): the shared staging pool's budget in KiB, written by the
 * INFs at 2048: absent or of another type is 2048, a value outside 256 to
 * 16384 is held to the nearer end (xhci_stage.c, XhciStagePoolSlabs). Read
 * at every start. */
#define HCD_VALUE_STAGE_POOL    L"RdcUsbStagePoolKiB"
/* Every transfer staged through buffers the driver owns (task 48.33), or,
 * at 0, the clients' buffers mapped through the map pump as in 3.4.2.0
 * (owner: off by default, revisited after the bench speed
 * checks): written by the INFs at 0; absent, or a DWORD 0, is 0, any
 * other DWORD 1 (xhci_stage.c, XhciStagingOn). Read at every start. */
#define HCD_VALUE_DMA_STAGING   L"RdcUsbDmaStaging"
/* Issue 18: the default speed IDs for a Full- or Low-Speed device behind a
 * hub on a USB 2.0 root port whose speed table names no such speed
 * (XhciPortPsivForHubChild), written by the INFs at 1 (task 36.51): only a
 * DWORD 0 turns it off; absent, another number or another type is on.
 * Read at every start. */
#define HCD_VALUE_HUB_SPEED     L"RdcUsbUsb2HubSpeedFallback"
/* Task 38.11 (design record 17 section 4.14.4): the 0.96 floor, written by
 * the INFs at 1: only a DWORD 0 restores the 1.0 floor of 2.3.1.0; absent,
 * another number or another type is the 0.96 floor (XhciVersionFloor).
 * Read at every start and latched for its lifetime. */
#define HCD_VALUE_ACCEPT_096    L"RdcUsbXhciAccept096"
/* Task 43.27 (design record 13 section 8.4.1): the BOS read at High and
 * Full Speed, written by the INFs at 1 since task 45.50: only a DWORD 0
 * turns it off; absent, another number or another type is on. Read at
 * every start. */
#define HCD_VALUE_USB2_BOS      L"RdcUsbUsb2Bos"
#define HCD_VALUE_RESUME_KEEP   L"RdcUsbResumeKeep"
#define HCD_VALUE_RESUME_KEEP_BOT L"RdcUsbResumeKeepBot"
#define HCD_VALUE_LINK_KEEP     L"RdcUsbLinkKeep"
/* Issue 29 (design record 13 section 21, F8): a SuperSpeed link that keeps
 * failing is sent to USB 2.0 (1, the default, written by the INFs) or
 * given up after the same count (0); absent, or anything but a DWORD 0, is
 * 1. Read at every start. */
#define HCD_VALUE_SS_FLAP       L"RdcUsbSsFlapFallback"
#define HCD_VALUE_U2_FLAP_GUARD L"RdcUsbUsb2FlapGuard"
#define HCD_VALUE_U2_FLAP_COUNT L"RdcUsbUsb2FlapCount"
#define HCD_VALUE_U2_FLAP_WINDOW L"RdcUsbUsb2FlapWindowMs"
#define HCD_VALUE_U2_FLAP_BACKOFF L"RdcUsbUsb2FlapBackoffMs"
/* Task 45.45 (design record 08 section 14): the command-state checker
 * (hcd_strict.c), written by both INFs at 1: only a DWORD 0 turns it off;
 * absent, another number, another type or a failed read is on. Read at
 * every start and latched for its lifetime. */
#define HCD_VALUE_COMMAND_CHECK L"RdcUsbXhciCommandCheck"
/* rdc-usb-core record 0033: the xHCI command timeout in milliseconds,
 * written by both INFs at 5,000 (its question 62, built as option (b));
 * 1,000 to 60,000 is taken, anything else, absent, another type or a failed
 * read is the default. Read at every start and latched for it. */
#define HCD_VALUE_COMMAND_TIMEOUT L"RdcUsbXhciCommandTimeoutMs"
#define HCD_VALUE_EXTENDED_TBC L"RdcUsbXhciExtendedTbc"
#define HCD_VALUE_PACKET_ALIGN L"RdcUsbXhciPacketAlign"
#define HCD_VALUE_DOORBELL_READBACK L"RdcUsbXhciDoorbellReadback"
/* Task 49.39 (design record 17 section 4.12.8): a stream endpoint's
 * dequeues checked after a cancel, written by both INFs at 1: only a DWORD
 * 0 leaves the checks noting without acting; absent, another number,
 * another type or a failed read is 1. Read at every start. */
#define HCD_VALUE_STREAM_DEQ_REPAIR L"RdcUsbXhciStreamDequeueRepair"
/* Task 50.26 (design record 13 section 6.15.2): the status a cancelled
 * URB and its unanswered isochronous packets carry, written by both INFs
 * at 1: 1 the system's own stack's (0x00010000 on 98 SE and ME,
 * 0xC0010000 on 2000 and later), 0 0x00010000, 2 0xC0010000
 * (XhciPipeCancelPick); absent, another type or another number is 1, the
 * default (owner). Read at every start. */
#define HCD_VALUE_CANCEL_STATUS L"RdcUsbCancelStatus"
/* Task 50.28 (design record 13 section 10.5.3, point 13): a departed
 * device's requests, written by both INFs at 1: 1 completed DEVICE_GONE
 * once its PDO is reported on 2000 and later and held on 98 SE and ME, 0
 * held on every system as before 3.6.0.0 (XhciPipeUnplugPick); absent,
 * another type or another number is 1 (owner). Read at every
 * start. */
#define HCD_VALUE_UNPLUG_COMPLETE L"RdcUsbUnplugComplete"
/* Task 50.31 (design record 38 section 4): a controller stopped after
 * repeated failures tried again, written by both INFs at 5: 0 never, as
 * before 3.6.0.0; 2 to 600 the first wait in seconds; 1, above 600,
 * another type or absent is 5 (XhciTolRetryValue; owner).
 * Read at every start, latched for the lifetime. */
#define HCD_VALUE_FAILED_RETRY  L"RdcUsbFailedRetrySec"
#define HCD_VALUE_ACPI_TABLES   L"RdcUsbAcpiTables"
/* Task 38.2 (design record 13 section 6.11.3): the silent install's gate,
 * on Windows 98 SE and ME only. Only a DWORD of exactly 1 is on; absent,
 * 0, another number, another type or a failed read is off (O6). The INFs
 * write it at 0 on every path (owner; no INF wrote it before),
 * NOCLOBBER, so silent-on.bat's 1 survives an update. Read at every start.
 * The list it gates is a Services key, which no INF writes. */
#define HCD_VALUE_SILENT        L"RdcUsbSilentInstall"
#define HCD_SILENT_LIST         L"USB\\SilentClasses"
#if defined(XHCI_FLAVOUR_QEMU)
/* Task 36.22, qemu flavour only and written by no INF: the map grant a
 * chunk may use, held to this many registers (1 to the real grant), so a
 * leg can constrain it; absent, 0 or larger leaves the grant as given. */
#define HCD_VALUE_QEMU_MAP_GRANT L"RdcUsbQemuMapGrant"
#endif
/* Tasks 36.6 to 36.8 (design record 15 section 3): how events are
 * delivered - 0 automatic, 1 the line, 2 polling, 3 and above as 0 - and
 * the poll's idle and active periods, in ms. Read at every start, before
 * anything is connected; absent or of another type is the default. */
#define HCD_VALUE_INTR_MODE     L"RdcUsbInterruptMode"
#define HCD_VALUE_POLL_IDLE     L"RdcUsbPollIdleMs"
#define HCD_VALUE_POLL_ACTIVE   L"RdcUsbPollActiveMs"
/* XhciInterruptMode 4's values (design record 15 sections 4.5.2 and
 * 4.5.16, task 49.24): read at every mode-4 start on 2000, XP and XP x64;
 * the pool's four on the x86 image alone (not offered on XP x64). */
#define HCD_VALUE_MSI_STRATEGY  L"RdcUsbMsiStrategy"
#define HCD_VALUE_MSI_ISA_IRQ   L"RdcUsbMsiIsaIrq"
#define HCD_VALUE_MSI_SHARE     L"RdcUsbMsiShare"
#define HCD_VALUE_MSI_POOLS     L"RdcUsbMsiPools"
#define HCD_VALUE_MSI_IN_FIRST  L"RdcUsbMsiInputFirst"
#define HCD_VALUE_MSI_IN_LAST   L"RdcUsbMsiInputLast"
#define HCD_VALUE_MSI_IN_BUDGET L"RdcUsbMsiInputBudget"
/* Task 38.3 (design record 15 section 7.2.4): the finer system timer while
 * polling - 1 is on; 0, absent, unreadable or not a DWORD is off; any
 * other value runs as 1 (off by default since the owner's change). Read at
 * every start; both INFs write 0 under
 * FLG_ADDREG_NOCLOBBER. Windows 98 SE and ME read it and do nothing. */
#define HCD_VALUE_POLL_FINE_TIMER L"RdcUsbPollFineTimer"
#if defined(XHCI_FLAVOUR_QEMU)
/* Record 15 section 11's switches, qemu flavour only and written by no
 * INF, read at every start: no interrupt resource and pin 0; the pin's
 * read failing; and the dead line, N + 1 (0 off). */
#define HCD_VALUE_QEMU_NO_INTR  L"RdcUsbQemuNoInterrupt"
#define HCD_VALUE_QEMU_PIN_FAIL L"RdcUsbQemuPinUnreadable"
#define HCD_VALUE_QEMU_DEADLINE L"RdcUsbQemuDeadLine"
/* Record 15 section 7.2.12's switches for legs T3 and T4, qemu only and
 * written by no INF, read at every start: the timer thread sleeps this many
 * ms before each call (held to 10 s); and 1 keeps the selective-suspend
 * executor from claiming a child's pended Dx (hcd_susp.c). */
#define HCD_VALUE_QEMU_TMR_DELAY L"RdcUsbQemuTmrDelayMs"
#define HCD_VALUE_QEMU_SUSP_HOLD L"RdcUsbQemuSuspHoldDx"
#endif
#if defined(XHCI_FLAVOUR_QEMU)
/* Task 35.4, qemu flavour only and written by no INF: 1 makes the USB 3
 * protocol's PSI table read as the E460's (xhci_caps.c); absent, another
 * type or any other number is off. Read at every start. */
#define HCD_VALUE_QEMU_PSI_E460 L"RdcUsbQemuPsiE460"
/* Task 38.11, D7 (design record 17 section 4.14.10), qemu flavour only and
 * written by no INF: a DWORD 0x0001 to 0xFFFE is decoded as HCIVERSION in
 * place of the register's (xhci_init.c, xhciEffectiveCapDword0); absent, 0,
 * 0xFFFF and up, or another type applies nothing. Read at every start. */
#define HCD_VALUE_QEMU_HCIVERSION L"RdcUsbQemuHciVersion"
#endif

/* The health poll's period. usbport's CheckController was nominally 500 ms
 * and measured at 36-80 ms on the E460 (run-13e, Finding V); the poll's
 * thresholds run on the frame clock, not on this period, which only bounds
 * how late a verdict is acted on. */
#define HCD_POLL_MS 100UL

/* --------------------------------------------------------------------- */
/* Registry                                                               */
/* --------------------------------------------------------------------- */

/* The machine-wide key every value is read from first (task 42-A.17,
 * xhci_regsrc.h), relative to RTL_REGISTRY_SERVICES: on every target
 * HKLM\System\CurrentControlSet\Services\RdcUsb (design record 0001;
 * docs/using/settings.md, "One value for every controller"). */
#define HCD_MACHINE_KEY         L"RdcUsb"

/* What hcdTakeDword saw of one value in one key. */
typedef struct _HCD_REG_TAKE {
    ULONG Seen;                 /* called with a value of any type        */
    ULONG Taken;                /* four bytes of REG_DWORD or REG_BINARY   */
    ULONG Value;
} HCD_REG_TAKE, *PHCD_REG_TAKE;

/*
 * The query routine for hcdQueryDword: a value is taken only when it is a
 * REG_DWORD or REG_BINARY of four bytes, little-endian:
 * Windows 95's setup has no DWORD type, so the older systems' INF writes
 * each value there as four bytes of binary (rdcuxhcw.inf; design record
 * 0053, section 11). RTL_QUERY_REGISTRY_DIRECT would instead write a
 * value of another type in that type's own form - a REG_SZ as a
 * UNICODE_STRING - over the four-byte destination (task 26-A.2), and the
 * flag that makes DIRECT check the type is
 * newer than both primary targets. Seen is set for a value of any type, a
 * stored REG_NONE with data included (XhciRegCallSeen), so the caller
 * tells "there, of another type" from "not there" without relying on the
 * status each target's RtlQueryRegistryValues returns for the two (task
 * 42-A.17). IRQL: PASSIVE_LEVEL.
 * Called by RtlQueryRegistryValues inside hcdQueryDword's call or, as the
 * callback hcdPswQemuSetupValue installs, inside its own call, on that
 * thread; takes no lock of its own.
 */
static NTSTATUS NTAPI hcdTakeDword(PWSTR ValueName, ULONG ValueType,
                                   PVOID ValueData, ULONG ValueLength,
                                   PVOID Context, PVOID EntryContext)
{
    PHCD_REG_TAKE take;
    PUCHAR from;

    UNREFERENCED_PARAMETER(ValueName);
    UNREFERENCED_PARAMETER(Context);

    take = (PHCD_REG_TAKE)EntryContext;
    if (!XhciRegCallSeen(ValueType, ValueLength)) {
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    take->Seen = 1;
    if ((ValueType != REG_DWORD && ValueType != REG_BINARY) ||
        ValueLength != sizeof(ULONG) || ValueData == NULL) {
        return STATUS_OBJECT_TYPE_MISMATCH;
    }
    from = (PUCHAR)ValueData;
    take->Value = (ULONG)from[0] | ((ULONG)from[1] << 8) |
                  ((ULONG)from[2] << 16) | ((ULONG)from[3] << 24);
    take->Taken = 1;
    return STATUS_SUCCESS;
}

/* One value from one key: `relativeTo` and `path` as RtlQueryRegistryValues
 * takes them. The reading is XhciRegState's, from what hcdTakeDword saw;
 * the query's own status is not consulted. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own; no spin lock can be held at this level. */
static ULONG hcdQueryDword(ULONG relativeTo, PWSTR path, PCWSTR name,
                           PULONG value)
{
    RTL_QUERY_REGISTRY_TABLE table[2];
    HCD_REG_TAKE take;
    PUCHAR p;
    ULONG i;

    p = (PUCHAR)table;
    for (i = 0; i < sizeof(table); i++) {
        p[i] = 0;
    }
    take.Seen = 0;
    take.Taken = 0;
    take.Value = 0;
    table[0].QueryRoutine = hcdTakeDword;
    /* NOEXPAND: a value mistakenly stored as REG_EXPAND_SZ is not expanded
     * before hcdTakeDword refuses its type (task 26-A.2). */
    table[0].Flags = RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_NOEXPAND;
    table[0].Name = (PWSTR)name;
    table[0].EntryContext = &take;

    (VOID)RtlQueryRegistryValues(relativeTo, path, table, NULL, NULL);
    if (take.Taken) {
        *value = take.Value;
    }
    return XhciRegState(take.Seen, take.Taken);
}

/*
 * One REG_DWORD of the controller's: from the machine-wide key when it is
 * there in any type, else from the controller's driver (software) key, the
 * key the miniport's values lived in (task 42-A.17, xhci_regsrc.h).
 * Returns STATUS_SUCCESS with *value set for a REG_DWORD,
 * STATUS_OBJECT_TYPE_MISMATCH for a value of another type in the key that
 * stands, STATUS_OBJECT_NAME_NOT_FOUND for none - the caller's default
 * stands for both failures; *value is untouched on failure. A value taken
 * machine-wide is counted in RegMachineWon. IRQL: PASSIVE_LEVEL.
 */
static NTSTATUS hcdReadDwordFrom(PHCD_CONTROLLER hc, PCWSTR name,
                                 PULONG value, PULONG source);

/* hcdReadDword: hcdReadDwordFrom without the source. IRQL: PASSIVE_LEVEL
 * (it opens the device key); takes no lock of its own, and no spin lock can
 * be held here. */
static NTSTATUS hcdReadDword(PHCD_CONTROLLER hc, PCWSTR name, PULONG value)
{
    return hcdReadDwordFrom(hc, name, value, NULL);
}

/* hcdReadDword, and, when source is not NULL, the key whose reading stands
 * (XHCI_REG_FROM_*, NONE for none): the port switchover's record says
 * where the values in force were set (record 16 section 21.4). IRQL:
 * PASSIVE_LEVEL.
 * Takes no lock of its own; the RegMachineWon count it bumps is a plain
 * increment. */
static NTSTATUS hcdReadDwordFrom(PHCD_CONTROLLER hc, PCWSTR name,
                                 PULONG value, PULONG source)
{
    HANDLE key;
    ULONG machine;
    ULONG device;
    ULONG mValue;
    ULONG dValue;
    ULONG state;

    if (source != NULL) {
        *source = XHCI_REG_FROM_NONE;
    }
    mValue = 0;
    dValue = 0;
    device = XHCI_REG_ABSENT;
    machine = hcdQueryDword(RTL_REGISTRY_SERVICES, (PWSTR)HCD_MACHINE_KEY,
                            name, &mValue);
    if (machine == XHCI_REG_ABSENT &&
        NT_SUCCESS(IoOpenDeviceRegistryKey(hc->Pdo, PLUGPLAY_REGKEY_DRIVER,
                                           KEY_READ, &key))) {
        device = hcdQueryDword(RTL_REGISTRY_HANDLE, (PWSTR)key, name,
                               &dValue);
        ZwClose(key);
    }
    state = XhciRegPickedState(machine, device);
    if (state == XHCI_REG_ABSENT) {
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    if (source != NULL) {
        *source = XhciRegPick(machine, device);
    }
    if (XhciRegPick(machine, device) == XHCI_REG_FROM_MACHINE) {
        hc->RegMachineWon++;
    }
    if (state != XHCI_REG_TAKEN) {
        return STATUS_OBJECT_TYPE_MISMATCH;
    }
    *value = (machine == XHCI_REG_TAKEN) ? mValue : dValue;
    return STATUS_SUCCESS;
}

/* A value on the controller driver key. IRQL: PASSIVE_LEVEL; no spin lock. */
static NTSTATUS hcdPerfSetValue(HANDLE key, PCWSTR name, ULONG type,
                                PVOID data, ULONG bytes)
{
    UNICODE_STRING value;

    RtlInitUnicodeString(&value, name);
    return ZwSetValueKey(key, &value, 0, type, data, bytes);
}

/* Clear a previous start's publication on the controller driver key.
 * IRQL: PASSIVE_LEVEL; no spin lock. */
static VOID hcdPerfClearSeq(PHCD_CONTROLLER hc)
{
    HANDLE key;
    ULONG value;

    if (!NT_SUCCESS(IoOpenDeviceRegistryKey(hc->Pdo, PLUGPLAY_REGKEY_DRIVER,
                                            KEY_READ | KEY_SET_VALUE, &key))) {
        return;
    }
    if (hcdQueryDword(RTL_REGISTRY_HANDLE, (PWSTR)key, L"HcdPerfSeq",
                     &value) == XHCI_REG_TAKEN && value != 0) {
        value = 0;
        (VOID)hcdPerfSetValue(key, L"HcdPerfSeq", REG_DWORD, &value,
                              sizeof(value));
    }
    (VOID)ZwClose(key);
}

/* Read the map pump setting and write PerfEnabled once per start,
 * before transfer admission opens and
 * before launching the publisher. Stop drains transfers and joins the
 * publisher before another start. The door gate serializes snapshot reads
 * with start. IRQL: PASSIVE_LEVEL, the door gate held and no spin lock. */
static VOID hcdPerfStart(PHCD_CONTROLLER hc)
{
    ULONG value, i;
    NTSTATUS status;
    PUCHAR p;
    KIRQL oldIrql;
    XHCI_XSTAT_STAMP first, last;
    XHCI_XSTAT_TIME calibration = {0};

    value = 0;
    status = hcdReadDword(hc, L"RdcUsbUasPerf", &value);
    hc->PerfEnabled = HcdPerfEnabled(NT_SUCCESS(status), value);
    value = 0;
    status = hcdReadDword(hc, L"RdcUsbXhciUasMapPump", &value);
    hc->UasMapPump = NT_SUCCESS(status) && value != 0;
    p = (PUCHAR)&hc->Perf;
    for (i = 0; i < sizeof(hc->Perf); i++) {
        p[i] = 0;
    }
    hc->UxBounced = 0;
    hc->PerfActivity = 0;
    p = (PUCHAR)&hc->PerfCadence;
    for (i = 0; i < sizeof(hc->PerfCadence); i++) {
        p[i] = 0;
    }
    if (!hc->PerfEnabled) {
        hcdPerfClearSeq(hc);
        return;
    }
    hc->PerfCadence.LastWrite = RdcuSvcClockMs();
    if (hc->PerfSeq == 0) {
        hc->PerfSeq = hc->PerfCadence.LastWrite;
    }
    p = (PUCHAR)&hc->PerfStages;
    for (i = 0; i < sizeof(hc->PerfStages); i++) {
        p[i] = 0;
    }
    /* Keep the calibration on one CPU and the stamps back to back. */
    KeRaiseIrql(DISPATCH_LEVEL, &oldIrql);
    HcdTscStamp(&first);
    for (i = 0; i < HCD_PERF_STAMP_READS; i++) {
        HcdTscStamp(&last);
    }
    KeLowerIrql(oldIrql);
    HcdPerfMeasure(&calibration, &hc->PerfStages.Discarded,
                   &hc->PerfStages.Crossed, &first, &last);
    if (calibration.Count != 0) {
        hc->PerfStages.StampTicks = calibration.SumLo / HCD_PERF_STAMP_READS;
        hc->PerfStages.StampReads = HCD_PERF_STAMP_READS;
    }
}

/* Read the running counters. Takes the controller lock and then XferLock
 * for the host counters, and the staging lock alone for the staging bytes.
 * IRQL: PASSIVE_LEVEL, no spin lock on entry. The rate uses XSTAT's start. */
static VOID hcdPerfRead(PHCD_CONTROLLER hc, HCD_PERF_REPORT *r)
{
    const XHCIHC_COUNTERS *c;
    const XHCI_XPIPE_STATS *p;
    const XHCI_EXTENSION *ext;
    LARGE_INTEGER now;
    RDCU_TOKEN token;
    KIRQL oldIrql, xferIrql;

    c = &hc->Core->Counters;
    p = &hc->Core->Xpipe;
    ext = &hc->Core->Hc;
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    KeAcquireSpinLock(&hc->XferLock, &xferIrql);
    r->Perf = hc->Perf;
    r->Stages = hc->PerfStages;
    KeReleaseSpinLock(&hc->XferLock, xferIrql);
    r->Bounced = hc->UxBounced;
    r->Mode = c->IntrMode;
    r->Delivery = c->IntrDelivery;
    r->Reason = c->IntrReason;
    r->MsiMessages = c->MsiMessages;
    r->MsiCapability = c->MsiCapability;
    r->ImodRequested = HCD_IMOD_REQUESTED(hc);
    r->ImodInterval = ext->ImodInterval;
    r->ImodReadback = ext->ImodReadback;
    r->ImodStatus = HCD_IMOD_STATUS(hc);
    r->Xstat = hc->Core->Xstat;
    r->Promoted = p->Promoted;
    r->Pipelined = p->Pipelined;
    r->Tds = p->Tds;
    r->BigTds = p->BigTds;
    r->TdMaxTrbs = p->TdMaxTrbs;
    r->Td256 = p->Td256;
    r->Td257 = p->Td257;
    r->Td512 = p->Td512;
    r->Td513 = p->Td513;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
    token = RdcuSvcStageLock((RDCU_HOST *)hc);
    r->StageLo = hc->Core->StageCopyBytesLo;
    r->StageHi = hc->Core->StageCopyBytesHi;
    RdcuSvcStageUnlock((RDCU_HOST *)hc, token);
    KeQuerySystemTime(&now);
    HcdTscRead(&r->Xstat.TscNowLo, &r->Xstat.TscNowHi);
    r->Xstat.TimeNowLo = now.LowPart;
    r->Xstat.TimeNowHi = (ULONG)now.HighPart;
    r->PerMs = HcdPerfPerMs(&r->Xstat);
}

/* The controller thread is the only publisher until the stop joins it.
 * Once invalidated, Seq stays zero until a full write succeeds.
 * IRQL: PASSIVE_LEVEL; the caller
 * holds no spin lock and none is held across any registry call. */
static VOID hcdPerfPublish(PHCD_CONTROLLER hc, int stop)
{
    HCD_PERF_REPORT report;
    HANDLE key;
    NTSTATUS status;
    ULONG now, value, line, i;
    int idle;
    char suffix[7];
    char text[HCD_PERF_LINE_BYTES];
    WCHAR name[] = L"HcdPerfLine00";
    WCHAR wide[HCD_PERF_LINE_BYTES];

    now = RdcuSvcClockMs();
    idle = HcdPerfObserve(&hc->PerfCadence, now, (ULONG)hc->PerfActivity);
    if (!HcdPerfDue(&hc->PerfCadence, now, idle, stop)) {
        return;
    }
    status = IoOpenDeviceRegistryKey(hc->Pdo, PLUGPLAY_REGKEY_DRIVER,
                                     KEY_SET_VALUE, &key);
    if (!NT_SUCCESS(status)) {
        HcdPerfFailed(&hc->PerfCadence, RdcuSvcClockMs());
        return;
    }
    value = 0;
    status = hcdPerfSetValue(key, L"HcdPerfSeq", REG_DWORD, &value,
                             sizeof(value));
    if (NT_SUCCESS(status)) {
        value = HCD_PERF_VERSION;
        status = hcdPerfSetValue(key, L"HcdPerfVersion", REG_DWORD, &value,
                                 sizeof(value));
    }
    if (NT_SUCCESS(status)) {
        hcdPerfRead(hc, &report);
    }
    for (line = 1; NT_SUCCESS(status) && line <= HCD_PERF_LINES; line++) {
        (VOID)HcdPerfLineName(line, suffix, sizeof(suffix));
        name[11] = (WCHAR)suffix[4];
        name[12] = (WCHAR)suffix[5];
        HcdPerfLine(&report, line, text, sizeof(text));
        i = 0;
        while (text[i] != 0) {
            wide[i] = (WCHAR)(UCHAR)text[i];
            i++;
        }
        wide[i++] = 0;
        status = hcdPerfSetValue(key, name, REG_SZ, wide, i * sizeof(WCHAR));
    }
    if (NT_SUCCESS(status)) {
        if (++hc->PerfSeq == 0) {
            hc->PerfSeq = 1;
        }
        status = hcdPerfSetValue(key, L"HcdPerfSeq", REG_DWORD, &hc->PerfSeq,
                                 sizeof(hc->PerfSeq));
    }
    (VOID)ZwClose(key);
    now = RdcuSvcClockMs();
    if (NT_SUCCESS(status)) {
        HcdPerfCommitted(&hc->PerfCadence, now, idle, stop);
    } else {
        HcdPerfFailed(&hc->PerfCadence, now);
    }
}

/* The same read for hcd_msi86.c's mode cache, from AddDevice and the
 * start, both system-thread contexts as IoOpenDeviceRegistryKey needs.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
NTSTATUS HcdReadValueDword(PHCD_CONTROLLER hc, PCWSTR name, PULONG value)
{
    return hcdReadDword(hc, name, value);
}

/* The log's two switches, first of the start's values: a start the delivery
 * refuses reads these alone, to record its refusal (hcdLogRefused).
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static VOID hcdReadLogSwitches(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    ULONG verbosity;
    ULONG debugView;
    NTSTATUS status;
    static const ULONG rung[RDCU_LVL_LEVELS] = RDCU_LVL_TABLE_XHCI;

    ext = &hc->Core->Hc;
    verbosity = 0;
    debugView = 0;
    /* The read statuses travel in the snapshot's header, so a
     * reader tells a zero somebody set from a value never found. */
    ext->Log.SwitchRead = 1;
    status = hcdReadDword(hc, HCD_VALUE_LOG_VERBOSITY, &verbosity);
    ext->Log.SwitchStatusVerbosity = NT_SUCCESS(status) ? MP_STATUS_SUCCESS
                                                        : MP_STATUS_FAILURE;
    /* The value is a level of the one scale (rdculvl.h; design record
     * 0064, section 9.3), absent the default, above 2 read as 2; the core
     * takes its ladder's rung for it. */
    if (!NT_SUCCESS(status)) {
        verbosity = RDCU_LVL_DEFAULT;
    }
    verbosity = rung[RDCU_LVL_FROM_STORED(verbosity)];
    status = hcdReadDword(hc, HCD_VALUE_LOG_DEBUGVIEW, &debugView);
    ext->Log.SwitchStatusDebugView = NT_SUCCESS(status) ? MP_STATUS_SUCCESS
                                                        : MP_STATUS_FAILURE;
    (VOID)XhciLogApplySwitches(&ext->Log, verbosity, debugView);
    XhciLogNote(ext, "log.verbosity", ext->Log.Verbosity);
    XhciLogNote(ext, "log.verbosity.read", ext->Log.VerbosityRead);
    XhciLogNote(ext, "log.verbosity.refused", ext->Log.VerbosityRefused);
    XhciLogNote(ext, "log.debugview", ext->Log.DebugViewEnabled);
}

/*
 * Task 38.11's three counter words (design record 17 section 4.14.7) from
 * what the start latched and step 0c recorded in the extension: the value
 * and the policy at hcdReadValues, the versions once XhciInitController has
 * read them, whatever it then decided. The start's writes, before the
 * thread exists and under the door gate. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdVersionCounters(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;

    ext = &hc->Core->Hc;
    if (ext->HciVersionRead) {
        hc->Core->Counters.HciVersions =
            XhciVersionPairWord(ext->HciVersionRegister,
                                ext->HciVersionEffective);
    }
    hc->Core->Counters.HciAccept096Value = ext->HciAccept096Value;
    hc->Core->Counters.HciVersionPolicy =
        XhciVersionPolicyWord(ext->HciFloor, ext->HciTdSizeForm,
                              ext->HciOverrideApplied, ext->HciVersionRead);
}

/*
 * Task 47.30 (design record 13 section 11.10, point 9): what decides the
 * event ring is read before HcdDmaOpen allocates it, so here and not in
 * hcdReadValues, which runs after; hcdReadValues notes it once the log is
 * set up. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdReadEventRing(PHCD_CONTROLLER hc)
{
    ULONG value;
    ULONG read;
    ULONG cap;
    NTSTATUS status;

    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_EVENT_RING, &value);
    /* Absent and another type are told apart: 3.4.x took both as the
     * larger ring, and from 3.5.0.0 absent is the smaller one. */
    read = NT_SUCCESS(status) ? XHCI_EVT_READ_DWORD
           : (status == STATUS_OBJECT_TYPE_MISMATCH) ? XHCI_EVT_READ_OTHER
                                                     : XHCI_EVT_READ_ABSENT;
    hc->EvtValueRead = read;
    hc->EvtValueRaw = (read == XHCI_EVT_READ_DWORD) ? value : 0xFFFFFFFFUL;
    /*
     * Task 49.35 (design record 13 section 11.10.1; owner): a
     * controller below xHCI 1.0 always takes the smaller ring, whatever the
     * value says. Its version is read here, before the ring is allocated,
     * through the mapping the start has just made, and only when the window
     * holds the dword (the resource checks come later, in
     * XhciInitController). The qemu flavour's XhciQemuHciVersion is latched
     * here, once for the lifetime, so this choice and every capability
     * check after it decode the same version.
     */
    cap = 0xFFFFFFFFUL;
    if (hc->BarVa != NULL && hc->BarLength >= sizeof(ULONG)) {
        cap = READ_REGISTER_ULONG((PULONG)hc->BarVa);
    }
#if defined(XHCI_FLAVOUR_QEMU)
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_QEMU_HCIVERSION, &value);
    hc->Core->Hc.HciQemuVersion =
        (NT_SUCCESS(status) && value != 0 && value < 0xFFFFUL) ? value : 0;
    cap = XhciEffectiveCapDword0(cap, hc->Core->Hc.HciQemuVersion);
#endif
    hc->EvtHciVersion = (cap == 0xFFFFFFFFUL) ? 0xFFFFUL
                                              : ((cap >> 16) & 0xFFFFUL);
    hc->EvtPick = XhciEventRingPick(read, hc->EvtValueRaw, cap);
    hc->EvtWanted = (hc->EvtPick == XHCI_EVT_PICK_LARGE) ? 1UL : 0UL;
#if defined(XHCI_FLAVOUR_QEMU)
    hc->QemuEventRing = HCD_EVT_QEMU_NONE;
    value = 0;
    status = hcdReadDword(hc, L"RdcUsbQemuEventRing", &value);
    if (NT_SUCCESS(status) && value <= HCD_EVT_QEMU_REFUSE) {
        hc->QemuEventRing = value;
    }
#endif
}

/* IRQL: PASSIVE_LEVEL, as every registry read of it needs. The caller
 * (HcdCtlStartSettings, from the adapter's start, and hcdStartBody) holds
 * no spin lock. The function takes the controller lock for short updates and
 * lets it go before it logs or reads again. */
static VOID hcdReadValues(PHCD_CONTROLLER hc, ULONG readStage)
{
    PXHCI_EXTENSION ext;
    ULONG imod;
    ULONG fast;
    ULONG value;
    ULONG tolFound;
    ULONG timeoutTaken;
    ULONG tolValue;
    ULONG isoFound;
    ULONG isoValue;
    ULONG capFound;
    ULONG capValue;
    ULONG avgFound;
    ULONG avgValue;
    ULONG found;
    ULONG bytes;
    ULONG why;
    ULONG retryScale;
    KIRQL oldIrql;
    NTSTATUS status;

    ext = &hc->Core->Hc;

    hcdReadLogSwitches(hc);

    /* Task 47.30: what hcdReadEventRing and HcdDmaOpen decided. */
    XhciLogNote(ext, "evt.ring.value", hc->EvtValueRaw);
    /* Task 49.35: how it read (XHCI_EVT_READ_*: 0 absent, 1 a DWORD, 2
     * another type), so FFFFFFFF above is told apart. */
    XhciLogNote(ext, "evt.ring.read", hc->EvtValueRead);
    XhciLogNote(ext, "evt.ring.hciversion", hc->EvtHciVersion);
    /* Task 49.35: a controller below xHCI 1.0 held at the smaller ring
     * although the value asked for the larger one (the value read;
     * FFFFFFFF for a value of another type). */
    if (XhciEventRingHoldNoted(hc->EvtPick, hc->EvtValueRead,
                               hc->EvtValueRaw)) {
        XhciLogNote(ext, "evt.ring.held", hc->EvtValueRaw);
    }
    /* Bits 31:24 since task 49.35: the choice (XHCI_EVT_PICK_*). */
    XhciLogNote(ext, "evt.ring",
                (hc->EvtPick << 24) | (hc->EvtRoute << 16) |
                    (hc->EvtRingVa != NULL ? XHCI_EVENT_RING_BIG_TRBS
                                           : XHCI_EVENT_RING_TRBS));
    if (hc->EvtRingVa != NULL) {
        /* a physical DMA address, no kernel pointer: at level 1 (design
         * record 0064, section 9.3) */
        XhciLogNote(ext, "evt.ring.pa", hc->EvtRingPa);
    }
#if defined(XHCI_FLAVOUR_QEMU)
    XhciLogNote(ext, "qemu.evtring", hc->QemuEventRing);
#endif

    imod = 0;
    status = hcdReadDword(hc, HCD_VALUE_IMOD, &imod);
    /* Absent only: a value of another type or out of range takes the
     * core's default, as before. */
    hc->ImodAbsent = status == STATUS_OBJECT_NAME_NOT_FOUND;
    if (hc->ImodAbsent) {
        imod = HCD_IMOD_ABSENT;
        status = STATUS_SUCCESS;
    }
    ext->ImodStatus = NT_SUCCESS(status) ? MP_STATUS_SUCCESS
                                         : MP_STATUS_FAILURE;
    ext->ImodRequested = NT_SUCCESS(status) ? imod : 0;
    XhciLogNote(ext, "imod.status", HCD_IMOD_STATUS(hc));
    XhciLogNote(ext, "imod.requested", HCD_IMOD_REQUESTED(hc));

    /* Off unless a value of 1 to 4 is there (XhciPipeFastMode). */
    fast = 0;
    if (!NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_FAST_POLL, &fast))) {
        fast = 0;
    }
    hc->Core->FastPollMode = XhciPipeFastMode(fast);
    XhciLogNote(ext, "fastpoll.value", fast);
    XhciLogNote(ext, "fastpoll.mode", hc->Core->FastPollMode);

    /* Outside Hc, read at every start: a change takes effect at the next. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_SETTLE_TOTAL, &value);
    hc->Core->SettleCapMs = XhciEnumSettleCap(NT_SUCCESS(status), value);
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_SETTLE_PORT, &value);
    hc->Core->SettlePortMs = XhciEnumSettlePortCap(NT_SUCCESS(status), value,
                                             hc->Core->SettleCapMs);
    XhciLogNote(ext, "settle.total.ms", hc->Core->SettleCapMs);
    XhciLogNote(ext, "settle.port.ms", hc->Core->SettlePortMs);

    /* Latched here, before admission reopens, for the whole started
     * lifetime (record 17 section 4.11); the cap's controller test waits
     * for XhciInitController's PCI id (hcdTolApplies). */
    tolValue = 0;
    tolFound = NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_TOLERANCE, &tolValue));
    capValue = 0;
    capFound = NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_INTERVAL_CAP,
                                       &capValue));
    avgValue = 0;
    avgFound = NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_AVG_TRB_ESIT,
                                       &avgValue));
    XhciTolStart(&ext->Tol, 0, tolFound, tolValue, capFound, capValue,
                 avgFound, avgValue);
    XhciTolWhyInit(&ext->Why);
    /* Task 50.30 step 3 (design record 17 section 4.15.11): whether a
     * device that stops answering fails alone, read here and latched for
     * the lifetime; whether it applies waits for the PCI id
     * (hcdTolApplies). Until then, and wherever it does not apply, every
     * wait is today's. */
    hc->Core->IsolationApplies = 0;
    isoValue = 0;
    isoFound = NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_ISOLATION, &isoValue));
    ext->Why.IsolationValue = isoFound ? isoValue : XHCI_TOL_ISO_NONE;
    ext->Why.IsolationState = XhciTolIsolationMode(isoFound, isoValue)
                              << XHCI_TOL_ISO_MODE_SHIFT;
    XhciLogNote(ext, "tol.value", tolFound ? tolValue : 0xFFFFFFFFUL);
    XhciLogNote(ext, "tol.mode", ext->Tol.Stats.Tolerance);
    XhciLogNote(ext, "tol.cap.value", capFound ? capValue : 0xFFFFFFFFUL);
    XhciLogNote(ext, "tol.cap.mode", ext->Tol.Stats.CapMode);
    XhciLogNote(ext, "tol.avgtrb.value", avgFound ? avgValue : 0xFFFFFFFFUL);
    XhciLogNote(ext, "tol.avgtrb.mode", ext->Tol.Stats.AvgTrbMode);

    /* Task 50.31 (design record 38 section 4): latched with the tolerance
     * values, before the thread starts; the qemu flavour's scale (section
     * 17) divides the retry's own intervals, 1 in every other build. */
    retryScale = 1;
#if defined(XHCI_FLAVOUR_QEMU)
    value = 0;
    status = hcdReadDword(hc, L"RdcUsbQemuRetryScale", &value);
    retryScale = XhciTolRetryScale(NT_SUCCESS(status) ? 1UL : 0UL, value);
    if (retryScale != 1) {
        XhciLogNote(ext, "qemu.retry.scale", retryScale);
    }
#endif
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_FAILED_RETRY, &value);
    RdcuXhciRetrySetup(hc->Ctl,
                  NT_SUCCESS(status) ? XHCI_TOL_RETRY_DWORD
                  : (status == STATUS_OBJECT_TYPE_MISMATCH)
                      ? XHCI_TOL_RETRY_OTHER_TYPE
                      : XHCI_TOL_RETRY_ABSENT,
                  value, retryScale);

    /* 36.33: selective suspend's switch (design record 14 section 7),
     * read here, before XhciInitController, so stage B's DNCTRL follows
     * it too. Only a DWORD 1 turns stages A and B on; absent, 0, another
     * value or another type is off - today's behaviour bit for bit. The
     * INFs write the 0 (task 36.51). */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_SELECTIVE_SUSPEND, &value);
    hc->SuspFound = NT_SUCCESS(status) ? RDCU_XHCI_SUSP_DWORD
        : (status == STATUS_OBJECT_TYPE_MISMATCH) ? RDCU_XHCI_SUSP_OTHER
                                                 : RDCU_XHCI_SUSP_ABSENT;
    hc->SuspValue = value;
    XhciLogNote(ext, "susp.switch.value",
                NT_SUCCESS(status) ? value : 0xFFFFFFFFUL);
    XhciLogNote(ext, "susp.switch",
                hc->SuspFound == RDCU_XHCI_SUSP_DWORD && value == 1);

    /* 36.22: absent, another type, out of range or off a step is the
     * default, each noted apart (the type refusal is hcdTakeDword's). */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_MAX_TRANSFER, &value);
    found = NT_SUCCESS(status) ? XHCI_XPOL_FOUND_DWORD
            : (status == STATUS_OBJECT_TYPE_MISMATCH) ? XHCI_XPOL_FOUND_OTHER
                                                     : XHCI_XPOL_FOUND_NONE;
    bytes = XhciXpolValue(found, value, &why);
    XhciControllerLockAcquire(ext, &oldIrql);
    hc->Core->Xstat.ValueWhy = why;
    hc->Core->Xstat.ValueRaw = NT_SUCCESS(status) ? value : 0;
    hc->Core->Xstat.CommandBytes = bytes;
    XhciControllerLockRelease(ext, oldIrql);
    XhciLogNote(ext, "xfer.max.value",
                NT_SUCCESS(status) ? value : 0xFFFFFFFFUL);
    XhciLogNote(ext, "xfer.max.why", why);
    XhciLogNote(ext, "xfer.max.bytes", bytes);

    /* The core start reuses the options the host provisioned at the
     * first read, including the actual window capacity. */
    if (readStage) {
        hc->StageOptions.Size = sizeof(hc->StageOptions);
        value = 0;
        status = hcdReadDword(hc, HCD_VALUE_WIDE_MAP, &value);
        hc->StageOptions.WideFound = NT_SUCCESS(status) ? 1UL : 0UL;
        hc->StageOptions.WideValue = NT_SUCCESS(status) ? value : 0;
        hc->WideSwitch = NT_SUCCESS(status) ? (value != 0 ? 1UL : 0UL)
                                            : HCD_WIDE_MAP_DEFAULT;
        value = 0;
        status = hcdReadDword(hc, HCD_VALUE_STAGE_POOL, &value);
        hc->StageOptions.StagePoolFound = NT_SUCCESS(status) ? 1UL : 0UL;
        hc->StageOptions.StagePoolValue = NT_SUCCESS(status) ? value : 0;
        value = 0;
        status = hcdReadDword(hc, HCD_VALUE_DMA_STAGING, &value);
        hc->StageOptions.StagingFound = NT_SUCCESS(status) ? 1UL : 0UL;
        hc->StageOptions.StagingValue = NT_SUCCESS(status) ? value : 0;
    }
    XhciLogNote(ext, "xfer.wide.value", hc->StageOptions.WideFound
                       ? hc->StageOptions.WideValue : 0xFFFFFFFFUL);
    XhciLogNote(ext, "xfer.wide.switch", hc->WideSwitch);

    /* Issue 18. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_HUB_SPEED, &value);
    hc->Core->Counters.Usb2HubSpeedSwitchRead =
        NT_SUCCESS(status) ? 1UL
        : (status == STATUS_OBJECT_TYPE_MISMATCH) ? 2UL
                                                 : 0UL;
    hc->Core->HubSpeedFallback = (NT_SUCCESS(status) && value == 0) ? 0UL : 1UL;
    hc->Core->Counters.Usb2HubSpeedFallbackOn = hc->Core->HubSpeedFallback;
    hc->Core->HubSpeedNotes = 0;
    XhciLogNote(ext, "hub.speed.value",
                NT_SUCCESS(status) ? value : 0xFFFFFFFFUL);
    XhciLogNote(ext, "hub.speed.fallback", hc->Core->HubSpeedFallback);

    /* Task 43.27. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_USB2_BOS, &value);
    hc->Core->Usb2Bos = (NT_SUCCESS(status) && value == 0) ? 0UL : 1UL;
    XhciLogNote(ext, "enum.bos.usb2.on", hc->Core->Usb2Bos);

    /* Task 46.21 (design record 13 section 8.13): the firmware tables
     * request, on unless 0. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_ACPI_TABLES, &value);
    hc->AcpiTablesOn = (NT_SUCCESS(status) && value == 0) ? 0UL : 1UL;
    HcdAcpiOpen(hc);

    /* Task 45.45: the command-state checker. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_COMMAND_CHECK, &value);
    hc->Core->Counters.StrictSwitchRead =
        NT_SUCCESS(status) ? 1UL
        : (status == STATUS_OBJECT_TYPE_MISMATCH) ? 2UL
                                                 : 0UL;
    hc->Core->StrictOn = (NT_SUCCESS(status) && value == 0) ? 0UL : 1UL;
    hc->Core->Counters.StrictOn = hc->Core->StrictOn;
    HcdStrictStart(&hc->Core->Strict, &hc->Core->Hc, &hc->Core->Counters);
    XhciLogNote(ext, "strict.value",
                NT_SUCCESS(status) ? value : 0xFFFFFFFFUL);
    XhciLogNote(ext, "strict.on", hc->Core->StrictOn);

    /* rdc-usb-core record 0033: the command timeout, before the controller
     * and its command ring start; the core holds its range. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_COMMAND_TIMEOUT, &value);
    timeoutTaken = XhciCommandTimeoutSet(ext, NT_SUCCESS(status) ? value : 0UL);
    XhciLogNote(ext, "cmd.timeout", XhciCommandTimeoutMs(ext));
    XhciLogNote(ext, "cmd.timeout.read",
                !NT_SUCCESS(status) ? 0UL : timeoutTaken ? 1UL : 2UL);

    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_STREAM_DEQ_REPAIR, &value);
    hc->Core->StreamDeqRepair = (NT_SUCCESS(status) && value == 0) ? 0UL : 1UL;
    XhciLogNote(ext, "cfg.deq.repair.value",
                NT_SUCCESS(status) ? value : 0xFFFFFFFFUL);
    XhciLogNote(ext, "cfg.deq.repair", hc->Core->StreamDeqRepair);

    /* Task 50.26 (record 13 section 6.15.2): the status a cancelled URB
     * leaves with, before any device PDO of this start exists; 98 SE and
     * ME told from NT as everywhere in the driver. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_CANCEL_STATUS, &value);
    hc->CancelOut = (LONG)XhciPipeCancelPick(
        NT_SUCCESS(status) ? 1UL : 0UL, value,
        RdcuPlatIsNt() ? 1UL : 0UL);
    XhciLogNote(ext, "urb.cancel.value",
                NT_SUCCESS(status) ? value : 0xFFFFFFFFUL);
    XhciLogNote(ext, "urb.cancel.out", (ULONG)hc->CancelOut);

    /* Task 50.28 (record 13 section 10.5.3, point 6): a departed device's
     * requests, before any device PDO of this start exists, each of which
     * takes a copy; 98 SE and ME told from NT as above. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_UNPLUG_COMPLETE, &value);
    hc->UnplugAtOnce = XhciPipeUnplugPick(
        NT_SUCCESS(status) ? 1UL : 0UL, value,
        RdcuPlatIsNt() ? 1UL : 0UL);
    XhciLogNote(ext, "urb.gone.value",
                NT_SUCCESS(status) ? value : 0xFFFFFFFFUL);
    XhciLogNote(ext, "urb.gone.policy", hc->UnplugAtOnce);
    /* The kernel's facts, as read at DriverEntry (rdcuplat.h). */
    XhciLogNote(ext, "plat.facts", RdcuPlatFacts());
    /* The levels the system answers: bit 0 for (1, 0x10), bit 1 for
     * (1, 0x20), bit 2 for (6, 0) (design record 0025, section 6). */
    XhciLogNote(ext, "plat.wdm",
                (IoIsWdmVersionAvailable(1, 0x10) ? 1UL : 0UL) |
                    (IoIsWdmVersionAvailable(1, 0x20) ? 2UL : 0UL) |
                    (IoIsWdmVersionAvailable(6, 0) ? 4UL : 0UL));
#if defined(XHCI_FLAVOUR_QEMU)
    /* What the shared page says of the version, where WDM 6.0 is
     * answered and the page was read (HcdPoolInit: the NT kernel by fact,
     * not NT 3.1 to 4.0; design record 0025, section 5). */
    {
        ULONG pageMajor;
        ULONG pageMinor;

        if (IoIsWdmVersionAvailable(6, 0) &&
            HcdPoolPageVersion(&pageMajor, &pageMinor)) {
            XhciLogNote(ext, "plat.page",
                        (pageMajor << 16) | (pageMinor & 0xFFFFUL));
        }
    }
#endif

    /* Task 45.23 (design record 20 section 4.3.2): devices kept across a
     * resume's re-initialization. Written at 1 by the INFs since task
     * 45.50: absent, or anything but a DWORD 0, is on. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_RESUME_KEEP, &value);
    hc->Core->ResumeKeepOn = (NT_SUCCESS(status) && value == 0) ? 0UL : 1UL;
    XhciLogNote(ext, "resume.keep.on", hc->Core->ResumeKeepOn);

    /* NT hosts below WDM 1.20 take the Windows 2000 policy
     * (Windows record 0128 and core record 0094). */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_RESUME_KEEP_BOT, &value);
    if (NT_SUCCESS(status)) {
        hc->Core->ResumeKeepBot = value & XHCI_BOT_KEEP_MASK;
    } else {
        ULONG policy = XHCI_BOT_POLICY_OFF;

        if (RdcuPlatIsNt()) {
            policy = IoIsWdmVersionAvailable(1, 0x20)
                         ? XHCI_BOT_POLICY_XP_TO_10 : XHCI_BOT_POLICY_2000;
        }
        hc->Core->ResumeKeepBot = XhciBotKeepDefault(policy);
    }
    XhciLogNote(ext, "resume.keepbot.on", hc->Core->ResumeKeepBot);
#if defined(XHCI_FLAVOUR_QEMU)
    /* Task 49.34's leg aid, qemu flavour only and written by no INF: the
     * Bulk-Only reopening delayed this many ms (held to 30 s), so a leg
     * can let the controller's D0 complete at its bound and the class
     * driver send in the window the latch closes (record 20 section
     * 4.3.4, M13). */
    value = 0;
    status = hcdReadDword(hc, L"RdcUsbQemuBotDelayMs", &value);
    hc->Core->QemuBotDelayMs = (NT_SUCCESS(status) && value <= 30000UL) ? value
                                                                  : 0UL;
#endif

    /* Task 45.41 (design record 13 section 15, L7): a device kept across
     * its SuperSpeed link's recovery. Written at 1 by the INFs since task
     * 45.50: absent, or anything but a DWORD 0, is on. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_LINK_KEEP, &value);
    hc->Core->LinkKeepOn = (NT_SUCCESS(status) && value == 0) ? 0UL : 1UL;
    XhciLogNote(ext, "link.keep.on", hc->Core->LinkKeepOn);

    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_SS_FLAP, &value);
    hc->Core->SsFlapFallback = (NT_SUCCESS(status) && value == 0) ? 0UL : 1UL;
    XhciLogNote(ext, "link.flap.fallback", hc->Core->SsFlapFallback);

    status = hcdReadDword(hc, HCD_VALUE_U2_FLAP_GUARD, &value);
    hc->Core->Usb2FlapGuard = (NT_SUCCESS(status) && value == 0)
                             ? 0UL : XHCI_USB2_FLAP_GUARD_DEFAULT;
    status = hcdReadDword(hc, HCD_VALUE_U2_FLAP_COUNT, &value);
    hc->Core->Usb2FlapCount = NT_SUCCESS(status)
                             ? XhciUsb2FlapClampCount(value)
                             : XHCI_USB2_FLAP_COUNT_DEFAULT;
    status = hcdReadDword(hc, HCD_VALUE_U2_FLAP_WINDOW, &value);
    hc->Core->Usb2FlapWindowMs = NT_SUCCESS(status)
                                ? XhciUsb2FlapClampWindowMs(value)
                                : XHCI_USB2_FLAP_WINDOW_MS_DEFAULT;
    status = hcdReadDword(hc, HCD_VALUE_U2_FLAP_BACKOFF, &value);
    hc->Core->Usb2FlapBackoffMs = NT_SUCCESS(status)
                                 ? XhciUsb2FlapClampBackoffMs(value)
                                 : XHCI_USB2_FLAP_BACKOFF_MS_DEFAULT;
    XhciLogNote(ext, "usb2.flap.enabled", hc->Core->Usb2FlapGuard);

    /* Task 38.11: latched in the extension, which this start has zeroed
     * and which no in-place reinitialization zeroes again, so every version
     * check of the started lifetime uses this floor. */
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_ACCEPT_096, &value);
    ext->HciAccept096Value = NT_SUCCESS(status) ? value : 0xFFFFFFFFUL;
    ext->HciFloor = XhciVersionFloor(NT_SUCCESS(status) ? 1UL : 0UL, value);
    XhciLogNote(ext, "hc.accept096", ext->HciAccept096Value);
    XhciLogNote(ext, "hc.floor", ext->HciFloor);
#if defined(XHCI_FLAVOUR_QEMU)
    /* Latched by hcdReadEventRing, before the event ring was chosen
     * (task 49.35); noted here, once the log is set up. */
    XhciLogNote(ext, "qemu.hciversion.value", ext->HciQemuVersion);
#endif
    hcdVersionCounters(hc);

#if defined(XHCI_FLAVOUR_QEMU)
    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_QEMU_MAP_GRANT, &value);
    hc->QemuMapGrant = NT_SUCCESS(status) ? value : 0;
    XhciLogNote(ext, "qemu.mapgrant", hc->QemuMapGrant);

    /* Task 48.33 (design record 13 section 11.11.9), qemu only and written
     * by no INF: the staging pool's slabs at most, and the fault switch
     * (hcd.h, HCD_STAGE_QEMU_*). */
    if (readStage) {
        value = 0;
        status = hcdReadDword(hc, L"RdcUsbQemuStagePool", &value);
        hc->StageOptions.QemuPool = NT_SUCCESS(status)
                                      ? value : HCD_STAGE_QEMU_POOL_NONE;
        value = 0;
        status = hcdReadDword(hc, L"RdcUsbQemuStageFault", &value);
        hc->StageOptions.QemuFault = NT_SUCCESS(status) ? value : 0;
        /* Bit 3 turns the image's per-request log on until Windows restarts. */
        if ((hc->StageOptions.QemuFault & HCD_STAGE_QEMU_URBLOG) != 0 &&
            InterlockedExchange((PLONG)&HcdQemuUrbLog, 1) == 0) {
            XHCI_DBG_TEXT("urb: log on");
        }
        value = 0;
        status = hcdReadDword(hc, L"RdcUsbQemuStageMapProbe", &value);
        hc->QemuMapProbe = NT_SUCCESS(status) ? value : 0;
        if (hc->QemuMapProbe > HCD_STAGE_QEMU_PROBE_MAX) {
            hc->QemuMapProbe = HCD_STAGE_QEMU_PROBE_MAX;
        }
    }

    value = 0;
    status = hcdReadDword(hc, L"RdcUsbQemuBigRefuse", &value);
    hc->Core->QemuBigRefuse = (NT_SUCCESS(status) && value == 1) ? 1UL : 0UL;
    XhciLogNote(ext, "qemu.bigrefuse", hc->Core->QemuBigRefuse);

    /* Record 13 section 11.8, point 2. */
    value = 0;
    status = hcdReadDword(hc, L"RdcUsbQemuIsoRing", &value);
    hc->Core->QemuIsoRing = (NT_SUCCESS(status) && value == 1) ? 1UL : 0UL;
    XhciLogNote(ext, "qemu.isoring", hc->Core->QemuIsoRing);

    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_QEMU_PSI_E460, &value);
    hc->QemuPsiE460 = (NT_SUCCESS(status) && value == 1) ? 1UL : 0UL;
    XhciLogNote(ext, "qemu.psi.e460", hc->QemuPsiE460);
#endif
}

/* xhci_silent.h keeps REG_BINARY's number for the pure core; this is where
 * the two must agree. */
typedef char hcdSilentRegBinaryAgrees[(REG_BINARY == XHCI_SILENT_REG_BINARY)
                                          ? 1
                                          : -1];

/*
 * The query routine for hcdReadSilent: called once for every value of
 * USB\SilentClasses (the table's Name is NULL), each handed to the pure
 * admission, which keeps, ignores or drops it and counts it. Always
 * STATUS_SUCCESS, so one bad value ends nothing (design record 13 section
 * 6.11.3). IRQL: PASSIVE_LEVEL.
 * Called by RtlQueryRegistryValues inside hcdReadSilent's call, on that
 * thread; takes no lock of its own (the table it fills is the start's alone).
 */
static NTSTATUS NTAPI hcdTakeSilent(PWSTR ValueName, ULONG ValueType,
                                    PVOID ValueData, ULONG ValueLength,
                                    PVOID Context, PVOID EntryContext)
{
    PHCD_CONTROLLER hc;

    UNREFERENCED_PARAMETER(ValueName);
    UNREFERENCED_PARAMETER(EntryContext);

    hc = (PHCD_CONTROLLER)Context;
    (VOID)XhciSilentAdd(&hc->Silent, ValueType, (const UCHAR *)ValueData,
                        ValueLength);
    return STATUS_SUCCESS;
}

/*
 * The silent install's gate and list (task 38.2; design record 13 section
 * 6.11.3), once per start, after hcdReadValues and before the controller
 * thread exists, so every PDO of this start is decided against them
 * (hcd_pdo.c, hcdSilentDecide). On every target the table is emptied and
 * the gate cleared first; on Windows 98 SE and ME alone the gate is read,
 * and only with it on the list. The list's query names no value: NTKERN's
 * enumeration of every value for a NULL Name is O1, unread, and the four
 * counts noted here are how the first 98 SE leg reads it - kept, ignored
 * and dropped are every call the routine received. A query that does not
 * succeed leaves the table empty: a list read in part is not the list.
 * No lock: the previous start's thread has exited and this start's does
 * not exist yet. IRQL: PASSIVE_LEVEL.
 */
static VOID hcdReadSilent(PHCD_CONTROLLER hc)
{
    RTL_QUERY_REGISTRY_TABLE table[2];
    PXHCI_EXTENSION ext;
    NTSTATUS status;
    ULONG value;
    PUCHAR p;
    ULONG i;

    ext = &hc->Core->Hc;
    XhciSilentReset(&hc->Silent);
    hc->SilentGate = 0;
    hc->SilentStatus = STATUS_SUCCESS;
    if (!RdcuPlatIsVmm()) {
        return;
    }

    value = 0;
    status = hcdReadDword(hc, HCD_VALUE_SILENT, &value);
    hc->SilentGate = XhciSilentGate(NT_SUCCESS(status) ? 1UL : 0UL, value);
    XhciLogNote(ext, "silent.gate.value",
                NT_SUCCESS(status) ? value : 0xFFFFFFFFUL);
    XhciLogNote(ext, "silent.gate", hc->SilentGate);
    if (!hc->SilentGate) {
        return;
    }

    p = (PUCHAR)table;
    for (i = 0; i < sizeof(table); i++) {
        p[i] = 0;
    }
    table[0].QueryRoutine = hcdTakeSilent;
    table[0].Flags = RTL_QUERY_REGISTRY_NOEXPAND;
    table[0].Name = NULL;
    status = RtlQueryRegistryValues(RTL_REGISTRY_SERVICES, HCD_SILENT_LIST,
                                    table, hc, NULL);
    hc->SilentStatus = status;
    XhciSilentEnd(&hc->Silent, (status == STATUS_SUCCESS) ? 1UL : 0UL);
    XhciLogNote(ext, "silent.status", (ULONG)status);
    XhciLogNote(ext, "silent.entries", hc->Silent.Count);
    XhciLogNote(ext, "silent.ignored", hc->Silent.Ignored);
    XhciLogNote(ext, "silent.dropped", hc->Silent.Dropped);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* Task 35.4's switch as the start latched it, for xhciBuildPortMap.
 * IRQL: any.
 * Takes no lock of its own; reads a word the start latched. */
ULONG HcdSvcQemuPsiE460(PXHCI_EXTENSION ext)
{
    return HcdControllerFromExt(ext)->QemuPsiE460;
}

/* hcdReadDword for the injection layer's trigger (hcd_inj.c).
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
NTSTATUS HcdCtlQemuReadDword(PHCD_CONTROLLER hc, PCWSTR name, PULONG value)
{
    return hcdReadDword(hc, name, value);
}

/* The machine-wide key alone, for the injection layer's periodic trigger
 * read on 2000 to 10 (task 49.24): hcdReadDword's driver key goes through
 * IoOpenDeviceRegistryKey, which waits behind the PnP manager, and the
 * controller thread made that call once a second; under a lost message
 * with a stick's I/O in flight it waited for ever there, before the loss
 * could be reported (2000). IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
NTSTATUS HcdCtlQemuReadMachineDword(PCWSTR name, PULONG value)
{
    ULONG v;

    v = 0;
    if (hcdQueryDword(RTL_REGISTRY_SERVICES, (PWSTR)HCD_MACHINE_KEY, name,
                      &v) != XHCI_REG_TAKEN) {
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    *value = v;
    return STATUS_SUCCESS;
}
#endif

/* The interval cap's controller test, and QEMU's stream-context quirk's,
 * once XhciInitController has read the PCI id. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own; called from HcdCtlStartValues, at
 * PASSIVE_LEVEL, so no spin lock is held. */
static VOID hcdTolApplies(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    ULONG mode;
    ULONG listed;
    ULONG applies;

    ext = &hc->Core->Hc;
    ext->Tol.Stats.CapApplied = XhciTolCapApplies(ext->Tol.Stats.CapMode,
                                                  ext->PciVendorDevice);
    XhciLogNote(ext, "tol.cap.applied", ext->Tol.Stats.CapApplied);
    /* 36.54: QEMU's stream-context quirk, on its PCI id alone (record 17
     * section 4.12.4); no setting reaches it. */
    hc->Core->QemuStreamQuirk = XhciTolQemuStreamQuirk(ext->PciVendorDevice);
    hc->Core->Counters.QemuStreamQuirk = hc->Core->QemuStreamQuirk;
    hc->Core->EndpointDeqRefused = NULL;        /* Core record 0118 */
    hc->Core->EndpointDeqCycled = 0;
    /* Task 50.30 step 3 (design record 17 section 4.15.11): the table of
     * controllers on which the default 1 applies the handling (8086:1E31
     * alone, by the owner's decision, section 4.15.10); the
     * qemu flavour also lists the emulated controller (section 4.15.9). */
    mode = (ext->Why.IsolationState >> XHCI_TOL_ISO_MODE_SHIFT) & 0xFFUL;
    listed = XhciIsolationListed(ext->PciVendorDevice);
#if defined(XHCI_FLAVOUR_QEMU)
    if (XhciQemuIsolationListed(ext->PciVendorDevice)) {
        listed = 1;
    }
#endif
    applies = XhciTolIsolationApplies(mode, listed);
    ext->Why.IsolationState = XhciTolIsolationState(mode, listed, applies);
    hc->Core->IsolationApplies = applies;
    XhciLogNote(ext, "tol.isolate",
                XhciTolIsolationNote(ext->Why.IsolationValue, listed,
                                     applies));
}

/* The stream milestone follows the portable consumer and its mirror.
 * IRQL: PASSIVE_LEVEL; start work, door and power gates held, no spin
 * lock held on entry or taken here. The test hook may re-mirror. */
VOID HcdCtlStartStreamHook(PHCD_CONTROLLER hc)
{
#if defined(XHCI_FLAVOUR_QEMU)
    HcdInjStreamStart(hc);
    hc->Core->Counters.StreamDeqUntrusted = hc->Core->StreamSetDeqUntrusted;
#else
    (VOID)hc;
#endif
}

/* Issue 18: a controller's own firmware version where its configuration
 * space has one this driver knows of (XhciPciFirmwareOffset) - the VIA
 * VL805's, which decides a downstream TT quirk other drivers carry - read
 * once and noted, so a start's dump answers it. A read, never a write.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own; called from HcdCtlStartValues, as
 * hcdTolApplies. */
static VOID hcdFirmwareNote(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    ULONG offset;
    ULONG value;

    ext = &hc->Core->Hc;
    offset = XhciPciFirmwareOffset(ext->PciVendorDevice);
    if (offset == 0) {
        return;
    }
    value = 0xFFFFFFFFUL;
    if (XhciReadPciConfig(ext, offset, &value, sizeof(value)) !=
        MP_STATUS_SUCCESS) {
        value = 0xFFFFFFFFUL;
    }
    XhciLogNote(ext, "pci.vl805.fw", value);
}
/*
 * The force-Bulk-Only value (roadmap-hcd.md 31-A.3): 1 when XhciForceBulkOnly
 * is a nonzero REG_DWORD, read as every other value of this driver is - the
 * machine-wide key first, then the controller's driver key (hcdReadDword,
 * task 42-A.17); 0 when it is zero. When it cannot be read - absent, of
 * another type, or in neither key - it is 1 (roadmap-hcd
 * 37.2; issue 15). Every INF install path writes 0, so on an installed
 * system the value is unread only when it was deleted or mistyped by hand,
 * or a binary was copied over an install older than 34.1 - the conservative
 * transport is the right answer there too - and in text-mode Setup, before
 * any INF has run, it is always unread: there only usbstor's Bulk-Only ids
 * have a driver and xhciuas.sys is not loaded, so a PDO given UAS's ids is no
 * disk, and a boot stick behind it is STOP 0x7B. One value for every device
 * on this controller, read per enumeration so a change takes effect at the
 * next one (a devnode already installed on NT keeps its service until it is
 * uninstalled and re-plugged). IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
ULONG HcdCtlForceBulkOnly(PHCD_CONTROLLER hc)
{
    ULONG value;

    value = 0;
    if (!NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_FORCE_BOT, &value))) {
        return 1;
    }
    return value != 0;
}

/*
 * XhciBulkOnlyOwnId (roadmap-usb4 UASBOT.1; design record 13 section
 * 10.7): 1 unless the value is a REG_DWORD 0, read as the force value is
 * (hcdReadDword: the machine-wide key first) and as often - at each PDO's
 * creation (hcdXportFlags) - so a change takes effect at the next plug.
 * On, the Bulk-Only form of a device that offers UAS too answers its
 * instance id with &BOT (XhciXportChoose's OwnId): a devnode of its own,
 * which Windows matches by its Prot_50 ids, apart from the devnode the UAS
 * form installed. 0 is the single devnode of the releases before. Absent
 * is on, the value every INF writes. One value for every device on this
 * controller. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
ULONG HcdCtlBulkOnlyOwnId(PHCD_CONTROLLER hc)
{
    ULONG value;

    value = 1;
    if (!NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_BOT_OWN_ID, &value))) {
        return 1;
    }
    return value != 0;
}

/* --------------------------------------------------------------------- */
/* The Intel port switchover (task 34.3)                                  */
/* --------------------------------------------------------------------- */

/*
 * The second writer of configuration space beside the quiesce path's Bus
 * Master Enable (xhci_hw.h): four Intel-specific registers above the PCI
 * header, on the controllers xhci_psw.h gates, through the same IRP
 * the reads take. IRQL: PASSIVE_LEVEL, as HcdSvcConfigSpace.
 * Takes no lock of its own.
 */
static ULONG hcdPswRead(PVOID context, ULONG offset, PULONG value)
{
    return HcdSvcConfigSpace(&((PHCD_CONTROLLER)context)->Core->Hc, TRUE, value,
                             offset, sizeof(ULONG)) == MP_STATUS_SUCCESS;
}

/* IRQL: PASSIVE_LEVEL, as HcdSvcConfigSpace.
 * Takes no lock of its own. */
static ULONG hcdPswWrite(PVOID context, ULONG offset, ULONG value)
{
    ULONG data;

    data = value;
    return HcdSvcConfigSpace(&((PHCD_CONTROLLER)context)->Core->Hc, FALSE, &data,
                             offset, sizeof(ULONG)) == MP_STATUS_SUCCESS;
}

/* XhciIntelPortSwitch or XhciIntelPortSwitchSetup, as hcdReadDword reads
 * every value of the controller, with the key that supplied it. IRQL:
 * PASSIVE_LEVEL, under no spin lock, as hcdReadDword.
 * Takes no lock of its own. */
static ULONG hcdPswValue(PVOID context, ULONG which, PULONG value,
                         PULONG source)
{
    NTSTATUS status;

#if defined(XHCI_FLAVOUR_QEMU)
    /* The setting is the step's first reading: the injection is read
     * here, past the identity, mode and board gates, and nowhere else. */
    if (which == XHCI_PSW_WHICH_SETUP) {
        ((PHCD_CONTROLLER)context)->QemuPswInject =
            HcdInjPswStep((PHCD_CONTROLLER)context);
    }
#endif
    status = hcdReadDwordFrom((PHCD_CONTROLLER)context,
                              (which == XHCI_PSW_WHICH_SETUP)
                                  ? HCD_VALUE_PORT_SWITCH_SETUP
                                  : HCD_VALUE_PORT_SWITCH,
                              value, source);
    if (NT_SUCCESS(status)) {
        return XHCI_REG_TAKEN;
    }
    return (status == STATUS_OBJECT_TYPE_MISMATCH) ? XHCI_REG_OTHER
                                                   : XHCI_REG_ABSENT;
}

/* ---- section 21's readings and the guard (task 50.34) ---------------- */

typedef struct _HCD_PSW_TAKE {
    PXHCI_PSW_RAW Raw;
    PUSHORT Text;
    ULONG Cap;
} HCD_PSW_TAKE, *PHCD_PSW_TAKE;

/*
 * The step's query routine: it records every call - the first one's type
 * and length as given, its first four bytes, and for a string up to the
 * buffer's characters - and refuses nothing, so the query's own status is
 * the query's (record 16 section 21.3; xhci_psw.c classifies). IRQL:
 * PASSIVE_LEVEL.
 * Called by RtlQueryRegistryValues inside hcdPswAsk's call, on that thread;
 * takes no lock of its own.
 */
static NTSTATUS NTAPI hcdPswTake(PWSTR ValueName, ULONG ValueType,
                                 PVOID ValueData, ULONG ValueLength,
                                 PVOID Context, PVOID EntryContext)
{
    PHCD_PSW_TAKE t;
    PUCHAR from;
    ULONG n;
    ULONG i;

    UNREFERENCED_PARAMETER(ValueName);
    UNREFERENCED_PARAMETER(Context);

    t = (PHCD_PSW_TAKE)EntryContext;
    t->Raw->Calls++;
    if (t->Raw->Calls != 1) {
        return STATUS_SUCCESS;
    }
    t->Raw->Type = ValueType;
    t->Raw->Length = ValueLength;
    from = (PUCHAR)ValueData;
    if (from == NULL) {
        return STATUS_SUCCESS;
    }
    if (ValueLength >= 4) {
        t->Raw->Dword = (ULONG)from[0] | ((ULONG)from[1] << 8) |
                        ((ULONG)from[2] << 16) | ((ULONG)from[3] << 24);
    }
    if (t->Text != NULL) {
        n = ValueLength / 2;
        if (n > t->Cap) {
            n = t->Cap;
        }
        for (i = 0; i < n; i++) {
            t->Text[i] = (USHORT)((ULONG)from[2 * i] |
                                  ((ULONG)from[2 * i + 1] << 8));
        }
    }
    return STATUS_SUCCESS;
}

/* One reading: a value (REQUIRED, NOEXPAND, a zeroed default) or, with no
 * name, a key's existence (NOVALUE). IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static VOID hcdPswAsk(ULONG relativeTo, PCWSTR path, PCWSTR name,
                      PXHCI_PSW_RAW raw, PUSHORT text, ULONG cap)
{
    RTL_QUERY_REGISTRY_TABLE table[2];
    HCD_PSW_TAKE take;
    PUCHAR p;
    ULONG i;

    p = (PUCHAR)table;
    for (i = 0; i < sizeof(table); i++) {
        p[i] = 0;
    }
    take.Raw = raw;
    take.Text = text;
    take.Cap = cap;
    table[0].QueryRoutine = hcdPswTake;
    table[0].EntryContext = &take;
    if (name == NULL) {
        table[0].Flags = RTL_QUERY_REGISTRY_NOVALUE;
    } else {
        table[0].Flags =
            RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_NOEXPAND;
        table[0].Name = (PWSTR)name;
    }
    raw->Status = (ULONG)RtlQueryRegistryValues(relativeTo, (PWSTR)path,
                                                table, NULL, NULL);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* The qemu flavour's injection layer, fault 2C (xhci_inj.h,
 * XHCI_INJ_PSW_STEP; build-and-test.md, XhciQemuInject): read by the
 * step's first callback, so only by a start that reaches the step (the
 * mode on and the board passing). Each refusal is STATUS_ACCESS_DENIED,
 * made in place of the call. */
#define HCD_PSW_INJ_HIVE        XHCI_INJ_PSW_HIVE
#define HCD_PSW_INJ_ROUTINE     XHCI_INJ_PSW_ROUTINE
#define HCD_PSW_INJ_OPEN        XHCI_INJ_PSW_OPEN
#define HCD_PSW_INJ_READ_S      XHCI_INJ_PSW_READ_S
#define HCD_PSW_INJ_WRITE_S     XHCI_INJ_PSW_WRITE_S
#define HCD_PSW_INJ_WRITE_G     XHCI_INJ_PSW_WRITE_G
#define HCD_PSW_INJECT(hc, bit) (((hc)->QemuPswInject & (bit)) != 0)
#else
#define HCD_PSW_INJECT(hc, bit) 0
#endif

#define HCD_PSW_SETUP_KEY   L"\\Registry\\Machine\\SYSTEM\\Setup"
#define HCD_PSW_CONTROL_KEY \
    L"\\Registry\\Machine\\SYSTEM\\CurrentControlSet\\Control"

/*
 * io->Query: section 21.3's readings by absolute path, as the probe of
 * section 21.2 made them, and the guard's two values by handle. A key
 * that will not open reads as no call with the open's status, which the
 * classifications take as unread. IRQL: PASSIVE_LEVEL, under no spin
 * lock, at the start's decision.
 * Takes no lock of its own.
 */
static VOID hcdPswQuery(PVOID context, ULONG which, PXHCI_PSW_RAW raw,
                        PUSHORT text, ULONG capChars)
{
    static const PCWSTR setupNames[XHCI_PSW_SETUP_VALUES] = {
        L"SystemSetupInProgress", L"SetupType", L"OOBEInProgress",
        L"MiniSetupInProgress"
    };
    PHCD_CONTROLLER hc;
    HANDLE key;
    NTSTATUS status;

    hc = (PHCD_CONTROLLER)context;
    raw->Calls = 0;
    raw->Type = 0;
    raw->Length = 0;
    raw->Status = XHCI_PSW_ST_NOT_RUN;
    raw->Dword = 0;
    switch (which) {
    case XHCI_PSW_Q_SSIP:
    case XHCI_PSW_Q_TYPE:
    case XHCI_PSW_Q_OOBE:
    case XHCI_PSW_Q_MINI:
        hcdPswAsk(RTL_REGISTRY_ABSOLUTE, HCD_PSW_SETUP_KEY,
                  setupNames[which], raw, NULL, 0);
        break;
    case XHCI_PSW_Q_MININT:
        hcdPswAsk(RTL_REGISTRY_ABSOLUTE, HCD_PSW_CONTROL_KEY L"\\MiniNT", NULL,
                  raw, NULL, 0);
        break;
    case XHCI_PSW_Q_OPTIONS:
        hcdPswAsk(RTL_REGISTRY_ABSOLUTE, HCD_PSW_CONTROL_KEY,
                  L"SystemStartOptions", raw, text, capChars);
        break;
    case XHCI_PSW_Q_HIVE:
        if (HCD_PSW_INJECT(hc, HCD_PSW_INJ_HIVE)) {
            raw->Status = XHCI_PSW_ST_NAME_NOT_FOUND;
            break;
        }
        hcdPswAsk(RTL_REGISTRY_ABSOLUTE, L"\\Registry\\Machine\\SOFTWARE",
                  NULL, raw, NULL, 0);
        break;
    case XHCI_PSW_Q_IMAGE:
        hcdPswAsk(RTL_REGISTRY_ABSOLUTE,
                  L"\\Registry\\Machine\\SOFTWARE\\Microsoft\\Windows\\"
                  L"CurrentVersion\\Setup\\State",
                  L"ImageState", raw, text, capChars);
        break;
    case XHCI_PSW_Q_READY:
        status = IoOpenDeviceRegistryKey(hc->Pdo, PLUGPLAY_REGKEY_DRIVER,
                                         KEY_READ, &key);
        if (!NT_SUCCESS(status)) {
            raw->Status = (ULONG)status;
            break;
        }
        hcdPswAsk(RTL_REGISTRY_HANDLE, (PCWSTR)key,
                  HCD_VALUE_PORT_SWITCH_READY, raw, NULL, 0);
        (VOID)ZwClose(key);
        break;
    case XHCI_PSW_Q_SESSION:
        if (HCD_PSW_INJECT(hc, HCD_PSW_INJ_READ_S)) {
            raw->Status = (ULONG)STATUS_ACCESS_DENIED;
            break;
        }
        if (hc->PswSession != NULL) {
            hcdPswAsk(RTL_REGISTRY_HANDLE, (PCWSTR)hc->PswSession,
                      HCD_PSW_SESSION_VALUE, raw, NULL, 0);
        }
        break;
    default:
        break;
    }
}

typedef NTSTATUS (NTAPI *HCD_ZW_CREATE_KEY)(PHANDLE KeyHandle,
                                            ACCESS_MASK DesiredAccess,
                                            POBJECT_ATTRIBUTES Attributes,
                                            ULONG TitleIndex,
                                            PUNICODE_STRING Class,
                                            ULONG CreateOptions,
                                            PULONG Disposition);

#ifndef OBJ_KERNEL_HANDLE
#define OBJ_KERNEL_HANDLE 0x00000200L
#endif

#define HCD_PSW_KEY_RIGHTS (KEY_CREATE_SUB_KEY | KEY_QUERY_VALUE | \
                            KEY_SET_VALUE)

/* One key under `parent`, by ZwCreateKey with `options`. IRQL:
 * PASSIVE_LEVEL, under no spin lock, at the start's decision.
 * Takes no lock of its own. */
static NTSTATUS hcdPswCreate(PHCD_CONTROLLER hc, HANDLE parent, PCWSTR name,
                             ACCESS_MASK access, ULONG options,
                             PHANDLE key, PULONG disposition)
{
    OBJECT_ATTRIBUTES oa;
    UNICODE_STRING s;

    RtlInitUnicodeString(&s, name);
    InitializeObjectAttributes(&oa, &s, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE,
                               parent, NULL);
    *key = NULL;
    return ((HCD_ZW_CREATE_KEY)hc->PswCreateKey)(key, access, &oa, 0, NULL,
                                                  options, disposition);
}

/*
 * io->Guard: record 16 section 21.5.1's steps 2 to 6. ZwCreateKey is
 * imported by the amd64 image; the x86 image, which must load on 98 SE
 * and ME, takes its address from the helper's routine service at run time
 * (record 18 section 15.3, hcd_msgnt.c), and where the helper does not
 * answer the guard holds with no arming. Never reached on 98 SE or ME.
 * IRQL: PASSIVE_LEVEL, under no spin lock, at the start's decision.
 * Takes no lock of its own.
 */
static ULONG hcdPswGuardOp(PVOID context, ULONG op, ULONG arg, PULONG out)
{
    PHCD_CONTROLLER hc;
    HANDLE parent;
    HANDLE child;
    UNICODE_STRING name;
    NTSTATUS status;
    ULONG disposition;
    ULONG data;

    hc = (PHCD_CONTROLLER)context;
    switch (op) {
    case XHCI_PSW_OP_ROUTINE:
        if (HCD_PSW_INJECT(hc, HCD_PSW_INJ_ROUTINE)) {
            return 0;
        }
        if (hc->PswCreateKey == NULL) {
#if defined(_WIN64)
            hc->PswCreateKey = (PVOID)ZwCreateKey;
#else
            hc->PswCreateKey = HcdMsgNtFindRoutine(hc, L"ZwCreateKey");
#endif
        }
        return hc->PswCreateKey != NULL;
    case XHCI_PSW_OP_OPEN:
        if (HCD_PSW_INJECT(hc, HCD_PSW_INJ_OPEN)) {
            return (ULONG)STATUS_ACCESS_DENIED;
        }
        status = IoOpenDeviceRegistryKey(hc->Pdo, PLUGPLAY_REGKEY_DRIVER,
                                         HCD_PSW_KEY_RIGHTS, &parent);
        if (!NT_SUCCESS(status)) {
            return (ULONG)status;
        }
        disposition = 0;
        status = hcdPswCreate(hc, parent, HCD_PSW_SESSION_KEY,
                              HCD_PSW_KEY_RIGHTS, REG_OPTION_VOLATILE,
                              &hc->PswSession, &disposition);
        (VOID)ZwClose(parent);
        if (!NT_SUCCESS(status)) {
            hc->PswSession = NULL;
        }
        *out = disposition;
        return (ULONG)status;
    case XHCI_PSW_OP_PROBE:
        /* A stable child under a volatile key is refused with
         * STATUS_CHILD_MUST_BE_VOLATILE; one made is closed and left, no
         * delete routine being imported. */
        disposition = 0;
        status = hcdPswCreate(hc, hc->PswSession, HCD_PSW_SESSION_PROBE,
                              KEY_QUERY_VALUE, REG_OPTION_NON_VOLATILE,
                              &child, &disposition);
        if (NT_SUCCESS(status) && child != NULL) {
            (VOID)ZwClose(child);
        }
        return (ULONG)status;
    case XHCI_PSW_OP_WRITE_S:
        if (HCD_PSW_INJECT(hc, HCD_PSW_INJ_WRITE_S)) {
            return (ULONG)STATUS_ACCESS_DENIED;
        }
        data = arg;
        RtlInitUnicodeString(&name, HCD_PSW_SESSION_VALUE);
        return (ULONG)ZwSetValueKey(hc->PswSession, &name, 0, REG_DWORD,
                                    &data, sizeof(data));
    case XHCI_PSW_OP_WRITE_G:
        if (HCD_PSW_INJECT(hc, HCD_PSW_INJ_WRITE_G)) {
            return (ULONG)STATUS_ACCESS_DENIED;
        }
        status = IoOpenDeviceRegistryKey(hc->Pdo, PLUGPLAY_REGKEY_DRIVER,
                                         KEY_SET_VALUE, &parent);
        if (!NT_SUCCESS(status)) {
            return (ULONG)status;
        }
        data = 1;
        RtlInitUnicodeString(&name, HCD_VALUE_PORT_SWITCH_READY);
        status = ZwSetValueKey(parent, &name, 0, REG_DWORD, &data,
                               sizeof(data));
        (VOID)ZwClose(parent);
        return (ULONG)status;
    case XHCI_PSW_OP_CLOSE:
        if (hc->PswSession != NULL) {
            (VOID)ZwClose(hc->PswSession);
            hc->PswSession = NULL;
        }
        return 0;
    default:
        return (ULONG)STATUS_INVALID_PARAMETER;
    }
}

#if defined(XHCI_FLAVOUR_QEMU)
/*
 * The qemu flavour's XhciQemuPswModel (a test aid; never in release): with
 * a DWORD 1 read by hcdReadDword - from Services\RdcUsb when the value is
 * there in any type, else from the controller's driver key - and QEMU's
 * own controller (1B36:000D) at PCI offset 0, the switchover's own
 * accesses, and no other reader's,
 * see a listed Intel 7-series xHCI: offset 0 reads 8086:1E31, and D0h to
 * DCh are four dwords of this extension (both masks 0xF, both routing
 * registers 0 at the device object's first start), so the route and the
 * release run their whole sequence and print their trace lines without a
 * write reaching QEMU's configuration space. Any other offset is the real
 * read; any other write is refused. QEMU's ports do not move: a harness
 * reading the trace moves the devices. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static ULONG hcdPswQemuRead(PVOID context, ULONG offset, PULONG value)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)context;
    if (offset == XHCI_PSW_PCI_ID) {
        *value = 0x1E318086UL;
        return 1;
    }
    if (offset >= XHCI_PSW_XUSB2PR && offset <= XHCI_PSW_USB3PRM &&
        (offset & 3UL) == 0) {
        *value = hc->QemuPswReg[(offset - XHCI_PSW_XUSB2PR) >> 2];
        HcdPswQemuAccess(hc, HCD_PSW_ACC_READ, offset, *value);
        return 1;
    }
    return hcdPswRead(context, offset, value);
}

/*
 * One trace line for every access to the routing registers (D0h to DCh),
 * where it happens: the operation (HCD_PSW_ACC_*), the offset, the value
 * read or written, and the moment (HCD_PSW_AT_*), so a harness can hold
 * every access to the verdict and the route's summary lines. Called for
 * the model's accesses here, its seed (hcdPswQemuStart), the shutdown
 * hand-back's model (hcd_quirk.c), and every configuration-space access
 * that covers those offsets, whoever makes it (hcd_svc.c). The trace only;
 * the registry is not touched. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
VOID HcdPswQemuAccess(PHCD_CONTROLLER hc, ULONG op, ULONG offset,
                      ULONG value)
{
    ULONG words[4];

    words[0] = op;
    words[1] = offset;
    words[2] = value;
    words[3] = hc->QemuPswMoment;
    XHCI_DBG_WORDS("hcd: psw acc op off val at", words, 4);
}

/* IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static ULONG hcdPswQemuWrite(PVOID context, ULONG offset, ULONG value)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)context;
    if (offset != XHCI_PSW_XUSB2PR && offset != XHCI_PSW_USB3_PSSEN) {
        HcdPswQemuAccess(hc, HCD_PSW_ACC_REFUSED, offset, value);
        return 0;
    }
    hc->QemuPswReg[(offset - XHCI_PSW_XUSB2PR) >> 2] = value;
    HcdPswQemuAccess(hc, HCD_PSW_ACC_WRITE, offset, value);
    return 1;
}

/*
 * One value under HKLM\SYSTEM\Setup for the model's trace: words[0] the
 * registry state (XHCI_REG_*), words[1] the query's own NTSTATUS, words[2]
 * the whole DWORD (0 unless taken). hcdQueryDword's table and query routine,
 * with the status kept: hcdQueryDword discards it on purpose (the targets
 * differ in what they return for a missing value), but the trace must tell
 * a missing value from a query that failed. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdPswQemuSetupValue(PCWSTR name, PULONG words)
{
    RTL_QUERY_REGISTRY_TABLE table[2];
    HCD_REG_TAKE take;
    NTSTATUS status;
    PUCHAR p;
    ULONG i;

    p = (PUCHAR)table;
    for (i = 0; i < sizeof(table); i++) {
        p[i] = 0;
    }
    take.Seen = 0;
    take.Taken = 0;
    take.Value = 0;
    table[0].QueryRoutine = hcdTakeDword;
    table[0].Flags = RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_NOEXPAND;
    table[0].Name = (PWSTR)name;
    table[0].EntryContext = &take;
    status = RtlQueryRegistryValues(
        RTL_REGISTRY_ABSOLUTE, (PWSTR)L"\\Registry\\Machine\\SYSTEM\\Setup",
        table, NULL, NULL);
    words[0] = XhciRegState(take.Seen, take.Taken);
    words[1] = (ULONG)status;
    words[2] = take.Taken ? take.Value : 0;
}

/* The start's latch of the model, and what Setup's documented values say
 * at this start, for the harness. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static VOID hcdPswQemuStart(PHCD_CONTROLLER hc)
{
    static const PCWSTR setupNames[] = {
        L"SystemSetupInProgress", L"SetupType", L"OOBEInProgress",
        L"MiniSetupInProgress"
    };
    static const char *setupText[] = {
        "hcd: qemu psw model, Setup SystemSetupInProgress state status value",
        "hcd: qemu psw model, Setup SetupType state status value",
        "hcd: qemu psw model, Setup OOBEInProgress state status value",
        "hcd: qemu psw model, Setup MiniSetupInProgress state status value"
    };
    ULONG words[3];
    ULONG value;
    ULONG id;
    ULONG i;

    value = 0;
    id = 0;
    hc->QemuPswModel = 0;
    if (!NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_PSW_MODEL, &value)) ||
        value != 1 || !hcdPswRead(hc, XHCI_PSW_PCI_ID, &id) ||
        id != 0x000D1B36UL) {
        return;
    }
    hc->QemuPswModel = 1;
    if (!hc->QemuPswInit) {
        hc->QemuPswReg[0] = 0;          /* XUSB2PR    */
        hc->QemuPswReg[1] = 0xFUL;      /* XUSB2PRM   */
        hc->QemuPswReg[2] = 0;          /* USB3_PSSEN */
        hc->QemuPswReg[3] = 0xFUL;      /* USB3PRM    */
        hc->QemuPswInit = 1;
        /* The seed is no routing access, but a harness holding every
         * write of these registers to a verdict must see it as such. */
        hc->QemuPswMoment = HCD_PSW_AT_SEED;
        for (i = 0; i < 4; i++) {
            HcdPswQemuAccess(hc, HCD_PSW_ACC_SEED,
                             XHCI_PSW_XUSB2PR + (i << 2), hc->QemuPswReg[i]);
        }
        hc->QemuPswMoment = HCD_PSW_AT_NONE;
    }
    XHCI_DBG_TEXT("hcd: qemu psw model on: 1B36:000D seen as 8086:1E31");
    for (i = 0; i < sizeof(setupNames) / sizeof(setupNames[0]); i++) {
        hcdPswQemuSetupValue(setupNames[i], words);
        XHCI_DBG_WORDS(setupText[i], words, 3);
    }
}
#endif

/* IRQL: PASSIVE_LEVEL (IoIsWdmVersionAvailable); the callbacks it installs
 * are PASSIVE_LEVEL only. Takes no lock of its own; it only fills the
 * caller's table. */
static VOID hcdPswIo(PHCD_CONTROLLER hc, PXHCI_PSW_IO io)
{
    io->Read = hcdPswRead;
    io->Write = hcdPswWrite;
    io->Value = hcdPswValue;
    io->Query = hcdPswQuery;
    io->Guard = hcdPswGuardOp;
    io->Text = hc->PswText;
    io->Context = hc;
    io->System = RdcuPlatIsVmm()                   ? XHCI_PSW_SYS_9X
                 : IoIsWdmVersionAvailable(6, 0)   ? XHCI_PSW_SYS_NT6
                                                   : XHCI_PSW_SYS_NT5;
#if defined(XHCI_FLAVOUR_QEMU)
    if (hc->QemuPswModel) {
        io->Read = hcdPswQemuRead;
        io->Write = hcdPswQemuWrite;
    }
#endif
}

/* Only a route that ran is counted: the decision's own reads on a
 * controller that is off are not a route (record 16 section 7a).
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static VOID hcdPswRouted(PHCD_CONTROLLER hc, const XHCI_PSW_STATE *st)
{
    PXHCI_EXTENSION ext;

    ext = &hc->Core->Hc;
    hc->PswRoutes++;
    if (st->Step != XHCI_PSW_DONE) {
        hc->PswFailures++;
    }
    XhciLogNote(ext, "psw.usb3prm", st->Usb3Mask);
    XhciLogNote(ext, "psw.usb3pssen", st->Usb3Now);
    XhciLogNote(ext, "psw.xusb2prm", st->Usb2Mask);
    XhciLogNote(ext, "psw.xusb2pr", st->Usb2Now);
    XhciLogNote(ext, "psw.route.step", st->Step);
    XhciLogNote(ext, "psw.route.written", st->Written);
    XHCI_DBG_VALUE("hcd: port switchover, USB3_PSSEN now", st->Usb3Now);
    XHCI_DBG_VALUE("hcd: port switchover, XUSB2PR now", st->Usb2Now);
}

/* Only a release with a nonempty set is counted: one with nothing to hand
 * back made no access (record 16 section 6). IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static VOID hcdPswReleased(PHCD_CONTROLLER hc, const XHCI_PSW_STATE *st)
{
    PXHCI_EXTENSION ext;

    ext = &hc->Core->Hc;
    hc->PswReleases++;
    if (st->Step != XHCI_PSW_DONE) {
        hc->PswFailures++;
    }
    XhciLogNote(ext, "psw.release.usb3pssen", st->Usb3Now);
    XhciLogNote(ext, "psw.release.xusb2pr", st->Usb2Now);
    XhciLogNote(ext, "psw.release.step", st->Step);
    XHCI_DBG_VALUE("hcd: port switchover released, step", st->Step);
}

/*
 * Every switchable connector to xHCI again, when this start decided to
 * route (PswLife.On): at each return to D0 before the resume, since
 * firmware reprograms the routing across standby. What it writes joins
 * the lifetime's set, and a failed route takes nothing out of it.
 * IRQL: PASSIVE_LEVEL.
 * Called at each return to D0 (hcd_power.c) with the power gate held; no
 * spin lock can be held at this level; takes no lock of its own.
 */
VOID HcdPswRoute(PHCD_CONTROLLER hc)
{
    XHCI_PSW_IO io;
    XHCI_PSW_STATE st;

    hcdPswIo(hc, &io);
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_RESUME);
    if (XhciPswLifeResume(&io, &hc->PswLife, &st)) {
        hcdPswRouted(hc, &st);
    }
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_NONE);
}

/*
 * The registers this lifetime's routes wrote, and no other, back to
 * EHCI, as Linux's usb_disable_xhci_ports: at the D3 of a system shutdown,
 * where Linux does it against a Panther Point, Lynx Point-LP or Wildcat
 * Point-LP machine powering itself back on. The set is kept, so a stop
 * that follows releases it again. IRQL: PASSIVE_LEVEL.
 * Called from hcd_power.c; no spin lock can be held at this level; takes no
 * lock of its own.
 */
VOID HcdPswRelease(PHCD_CONTROLLER hc)
{
    XHCI_PSW_IO io;
    XHCI_PSW_STATE st;

    if (!hc->PswLife.On) {
        return;
    }
    XhciLogNote(&hc->Core->Hc, "psw.release.written", hc->PswLife.Written);
    hcdPswIo(hc, &io);
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_RELEASE);
    if (XhciPswLifeRelease(&io, &hc->PswLife, &st)) {
        hcdPswReleased(hc, &st);
    }
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_NONE);
}

/*
 * The same release at the stop once the controller has halted, and at a
 * refused start, then the lifetime ends: so a stopped or removed driver
 * never leaves the connectors on an xHCI nothing drives, and the next
 * start inherits nothing. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdPswEnd(PHCD_CONTROLLER hc)
{
    XHCI_PSW_IO io;
    XHCI_PSW_STATE st;

    if (hc->PswLife.On) {
        XhciLogNote(&hc->Core->Hc, "psw.release.written", hc->PswLife.Written);
    }
    hcdPswIo(hc, &io);
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_END);
    if (XhciPswLifeEnd(&io, &hc->PswLife, &st)) {
        hcdPswReleased(hc, &st);
    }
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_NONE);
}

/*
 * The start's decision, then its route, before XhciInitController as
 * Linux routes before the controller's reset. The decision reads PCI
 * offset 0 itself because XhciInitController, which records it, runs
 * after; on another vendor's controller (QEMU's 1B36:000D among them) no
 * register past the header is read or written and the value is not read,
 * and psw.gate 0 says so. psw.mode is the value in effect: 2 on an
 * unlisted Intel part is the bypass, at the user's own risk (record 16
 * section 4a). IRQL: PASSIVE_LEVEL.
 */
/*
 * XhciIntelPortSwitchResult (record 16 section 21.7): this start's
 * decision, built from the latched lifetime into hc->PswRec, which the
 * snapshot carries whatever happens to the write, and written to the
 * controller's driver key by a start that reached the step. Output only:
 * the driver never reads it back. A key that will not open or a write
 * refused is noted and changes nothing of the start. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdPswRecord(PHCD_CONTROLLER hc)
{
    XHCI_PSW_REC_IN in;
    LARGE_INTEGER now;
    UNICODE_STRING name;
    HANDLE key;
    NTSTATUS status;

    KeQuerySystemTime(&now);
    in.TimeLo = now.LowPart;
    in.TimeHi = (ULONG)now.HighPart;
    in.DriverVersion = XHCI_VER_PACKED;
#if defined(XHCI_FLAVOUR_QEMU)
    in.Flavour = XHCI_SNAPSHOT_FLAVOUR_QEMU;
#elif defined(XHCI_FLAVOUR_RELEASE)
    in.Flavour = XHCI_SNAPSHOT_FLAVOUR_RELEASE;
#else
    in.Flavour = XHCI_SNAPSHOT_FLAVOUR_UNKNOWN;
#endif
    XhciPswRecordBuild(&hc->PswLife, &in, hc->PswRec);
    hc->PswRecWrite = XHCI_SNAPSHOT_HCD_NOT_READ;
    /* Only where the switchover applies (record 16 section 21.3): a
     * controller not Intel, an unlisted Intel one without 2, the excluded
     * board and the switchover off have the in-memory words alone, which
     * the snapshot gives, and nothing new in the registry. */
    if (!XhciPswRecordApplies(&hc->PswLife)) {
        return;
    }
    status = IoOpenDeviceRegistryKey(hc->Pdo, PLUGPLAY_REGKEY_DRIVER,
                                     KEY_SET_VALUE, &key);
    if (NT_SUCCESS(status)) {
        RtlInitUnicodeString(&name, HCD_PSW_RESULT);
        status = ZwSetValueKey(key, &name, 0, REG_BINARY, (PVOID)hc->PswRec,
                               XHCI_PSW_REC_BYTES);
        (VOID)ZwClose(key);
    }
    hc->PswRecWrite = (ULONG)status;
    if (!NT_SUCCESS(status)) {
        XhciLogNote(&hc->Core->Hc, "psw.record.write", (ULONG)status);
    }
}

#if defined(XHCI_FLAVOUR_QEMU)
/* Words 0 to 3 of one reading: its state, call count, status and value.
 * IRQL: PASSIVE_LEVEL, as its caller; takes no lock of its own. */
static VOID hcdPswQemuObs(const char *label, const XHCI_PSW_OBS *o)
{
    ULONG words[4];

    words[0] = o->State;
    words[1] = o->Calls;
    words[2] = o->Status;
    words[3] = o->Value;
    XHCI_DBG_WORDS(label, words, 4);
}

/*
 * The qemu flavour's per-start readings (build-and-test.md, "The qemu
 * flavour's test aids"): every reading of the step at every start that
 * reaches it, beside the verdict line, so a leg reads each start whole
 * and not only the last one's registry record. Each line four words or
 * fewer under a label short enough for XHCI_DBG_LINE_MAX. The trace only.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdPswQemuReadings(PHCD_CONTROLLER hc)
{
    const XHCI_PSW_LIFE *life;
    const XHCI_PSW_GUARD *g;
    ULONG words[4];

    life = &hc->PswLife;
    g = &life->Guard;
    words[0] = life->SettingState;
    words[1] = life->SettingValue;
    words[2] = life->SettingSource;
    words[3] = life->Setting;
    XHCI_DBG_WORDS("hcd: psw rd set st val src use", words, 4);
    hcdPswQemuObs("hcd: psw rd ssip st n sta val",
                  &life->Setup[XHCI_PSW_Q_SSIP]);
    hcdPswQemuObs("hcd: psw rd type st n sta val",
                  &life->Setup[XHCI_PSW_Q_TYPE]);
    hcdPswQemuObs("hcd: psw rd oobe st n sta val",
                  &life->Setup[XHCI_PSW_Q_OOBE]);
    hcdPswQemuObs("hcd: psw rd mini st n sta val",
                  &life->Setup[XHCI_PSW_Q_MINI]);
    words[0] = life->PeKey.Value;
    words[1] = life->PeKey.Status;
    words[2] = life->PeOptions.Value;
    words[3] = life->PeOptions.Status;
    XHCI_DBG_WORDS("hcd: psw rd pe key sta opt sta", words, 4);
    words[0] = life->Hive.Value;
    words[1] = life->Hive.Status;
    words[2] = life->Image.Value;
    words[3] = life->Image.Status;
    XHCI_DBG_WORDS("hcd: psw rd img hive sta img sta", words, 4);
    words[0] = g->G;
    words[1] = g->Routine;
    words[2] = g->OpenStatus;
    words[3] = g->Disposition;
    XHCI_DBG_WORDS("hcd: psw rd grd g rtn open disp", words, 4);
    words[0] = g->ProbeStatus;
    words[1] = g->S;
    words[2] = g->WriteS;
    words[3] = g->WriteG;
    XHCI_DBG_WORDS("hcd: psw rd grd probe s wrs wrg", words, 4);
    words[0] = g->Outcome;
    words[1] = hc->PswRecWrite;
    words[2] = life->Verdict;
    words[3] = life->VerdictValue;
    XHCI_DBG_WORDS("hcd: psw rd out rec verdict val", words, 4);
}
#endif

/* Section 21.7's log notes, after psw.mode, at a start that reached the
 * step; and the qemu flavour's verdict line. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static VOID hcdPswStepNotes(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    const XHCI_PSW_LIFE *life;
    const XHCI_PSW_GUARD *g;
    ULONG packed;
    ULONG status;
    ULONG i;
    ULONG words[6];

    ext = &hc->Core->Hc;
    life = &hc->PswLife;
    g = &life->Guard;
    XhciLogNote(ext, "psw.setup.override", life->Setting);
    XhciLogNote(ext, "psw.setup.override.src", life->SettingSource);
    packed = 0;
    status = 0;
    for (i = 0; i < XHCI_PSW_SETUP_VALUES; i++) {
        packed |= (life->Setup[i].State & 0xFFUL) << (i * 8);
        if (status == 0 && life->Setup[i].State != XHCI_PSW_RD_TAKEN &&
            life->Setup[i].State != XHCI_PSW_RD_ABSENT) {
            status = life->Setup[i].Status;
        }
    }
    XhciLogNote(ext, "psw.setup.state", packed);
    XhciLogNote(ext, "psw.setup.ssip", life->Setup[XHCI_PSW_Q_SSIP].Value);
    XhciLogNote(ext, "psw.setup.type", life->Setup[XHCI_PSW_Q_TYPE].Value);
    XhciLogNote(ext, "psw.setup.oobe", life->Setup[XHCI_PSW_Q_OOBE].Value);
    XhciLogNote(ext, "psw.setup.mini", life->Setup[XHCI_PSW_Q_MINI].Value);
    if (status != 0) {
        XhciLogNote(ext, "psw.setup.status", status);
    }
    packed = 0;
    if (life->PeKey.Value == XHCI_PSW_PE_YES) {
        packed |= 0x01UL;
    } else if (life->PeKey.Value != XHCI_PSW_PE_NOT) {
        packed |= 0x10UL;
    }
    if (life->PeOptions.Value == XHCI_PSW_PE_YES) {
        packed |= 0x02UL;
    } else if (life->PeOptions.Value != XHCI_PSW_PE_NOT) {
        packed |= 0x20UL;
    }
    XhciLogNote(ext, "psw.pe", packed);
    XhciLogNote(ext, "psw.image", life->Image.Value);
    packed = (g->G & 0xFFUL) | ((g->Outcome & 0xFFUL) << 8) |
             ((g->S & 0xFFUL) << 16) | ((g->Disposition & 0xFFUL) << 24);
    XhciLogNote(ext, "psw.guard", packed);
    if (g->ProbeStatus != XHCI_PSW_ST_NOT_RUN) {
        XhciLogNote(ext, "psw.guard.probe", g->ProbeStatus);
    }
    if (g->OpenStatus != XHCI_PSW_ST_NOT_RUN &&
        g->OpenStatus != XHCI_PSW_ST_SUCCESS) {
        XhciLogNote(ext, "psw.guard.open", g->OpenStatus);
    }
    if (g->WriteS != XHCI_PSW_ST_NOT_RUN && g->WriteS != XHCI_PSW_ST_SUCCESS) {
        XhciLogNote(ext, "psw.guard.write", g->WriteS);
    }
    if (g->WriteG != XHCI_PSW_ST_NOT_RUN && g->WriteG != XHCI_PSW_ST_SUCCESS) {
        XhciLogNote(ext, "psw.guard.write", g->WriteG);
    }
    XhciLogNote(ext, "psw.setup.verdict",
                life->Verdict | (life->VerdictValue << 8));
    words[0] = life->Verdict;
    words[1] = life->VerdictValue;
    words[2] = life->Setting | (life->SettingSource << 8);
    words[3] = packed;
    words[4] = life->Image.Value;
    words[5] = life->System;
    /* A short label: XhciDbgWords prints four words after it on one
     * line of XHCI_DBG_LINE_MAX characters. */
    XHCI_DBG_WORDS("hcd: psw verdict val set guard / image sys", words, 6);
#if defined(XHCI_FLAVOUR_QEMU)
    hcdPswQemuReadings(hc);
#endif
}

/* The start's decision and its record, its log notes and, when it
 * routes, its route; before XhciInitController. IRQL: PASSIVE_LEVEL,
 * under no spin lock, from hcdStartBody. */
static VOID hcdPswStart(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    PXHCI_PSW_LIFE life;
    XHCI_PSW_IO io;
    XHCI_PSW_STATE st;
    ULONG routed;

    ext = &hc->Core->Hc;
    life = &hc->PswLife;
#if defined(XHCI_FLAVOUR_QEMU)
    hcdPswQemuStart(hc);
    hc->QemuPswInject = 0;
#endif
    hc->PswSession = NULL;
    hcdPswIo(hc, &io);
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_START);
    routed = XhciPswLifeStart(&io, life, &st);
    HCD_PSW_MOMENT(hc, HCD_PSW_AT_NONE);
    hcdPswRecord(hc);

    if (life->Decision == XHCI_PSW_DECIDE_ID_UNREAD) {
        XhciLogNote(ext, "psw.pci.unread", 1);
        return;
    }
    XhciLogNote(ext, "psw.gate", XhciPswGate(life->Id));
    if (life->Decision == XHCI_PSW_DECIDE_NOT_INTEL) {
        XHCI_DBG_TEXT("hcd: port switchover: not an Intel xHCI, no config "
                      "write");
        return;
    }
    XhciLogNote(ext, "psw.value.found", life->Found);
    XhciLogNote(ext, "psw.value", life->Value);
    XhciLogNote(ext, "psw.mode", life->Mode);
    XhciLogNote(ext, "psw.value.src", life->SwitchSource);
    XHCI_DBG_VALUE("hcd: port switchover, RdcUsbIntelPortSwitch found",
                   life->Found);
    XHCI_DBG_VALUE("hcd: port switchover, RdcUsbIntelPortSwitch", life->Value);
    if (life->Decision == XHCI_PSW_DECIDE_OFF) {
        XHCI_DBG_TEXT("hcd: port switchover: off for this controller, "
                      "routing left as firmware set it");
        return;
    }
    if (life->Decision == XHCI_PSW_DECIDE_BOARD_UNREAD) {
        XhciLogNote(ext, "psw.board.unread", 1);
        return;
    }
    if (life->Decision == XHCI_PSW_DECIDE_BOARD_REFUSED) {
        XhciLogNote(ext, "psw.board.refused", life->Subsystem);
        return;
    }
    if (life->Mode == XHCI_PSW_MODE_BYPASS) {
        XHCI_DBG_TEXT("hcd: port switchover: RdcUsbIntelPortSwitch 2, the "
                      "device-id gate bypassed");
    }
    hcdPswStepNotes(hc);
    if (life->Decision == XHCI_PSW_DECIDE_SETUP_HELD) {
        XHCI_DBG_TEXT("hcd: port switchover held at this start, no routing "
                      "access for this lifetime");
    }
    if (routed) {
        hcdPswRouted(hc, &st);
    }
}

/* --------------------------------------------------------------------- */
/* The Intel PCH interrupt routing quirk (task 36.3)                      */
/* --------------------------------------------------------------------- */

/* The Windows 2000 DDK predates message-signalled interrupts; the bit is
 * WDK 7.1 wdm.h's. */
#ifndef CM_RESOURCE_INTERRUPT_MESSAGE
#define CM_RESOURCE_INTERRUPT_MESSAGE 2
#endif

/* WDK 7.1's wdm.h defines NO_LEGACY_DRIVERS under _WIN64, which hides
 * ntddk.h's HalGetBusData prototype; XP x64's hal.dll still exports it
 * and WDK 7.1's amd64 hal.lib lists it, so the declaration is restated
 * here as ntddk.h has it. */
#if defined(_WIN64) && defined(NO_LEGACY_DRIVERS)
NTHALAPI ULONG HalGetBusData(BUS_DATA_TYPE BusDataType, ULONG BusNumber,
                             ULONG SlotNumber, PVOID Buffer, ULONG Length);
#endif

/*
 * PCI configuration space of a function on bus 0 that is not this one's:
 * the PCH's 00:14.0 and 00:1F.0. HcdSvcConfigSpace reaches only this
 * device's own PDO, and the LPC bridge's PDO is not this driver's to
 * address, so the read goes through the HAL, the one route every target
 * offers: HalGetBusData is in every Windows 2000 SP4 HAL's export table,
 * in Vista's and 7's x86 HAL, in XP x64's, in WDK 7.1's Vista and 7
 * amd64 hal.lib, and in Windows 98 SE ntkern.vxd's hal.dll name block
 * beside KfAcquireSpinLock. The ...ByOffset form has no Windows 98
 * evidence, so the header is read from offset 0. Reads only: nothing is
 * written through this route. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static ULONG hcdPirqSlot(PVOID context, ULONG device, ULONG function,
                         PUCHAR buffer, ULONG length)
{
    UNREFERENCED_PARAMETER(context);

    /* PCI_SLOT_NUMBER: device 4:0, function 7:5. */
    return HalGetBusData(PCIConfiguration, 0,
                         (device & 0x1FUL) | ((function & 0x7UL) << 5),
                         buffer, length);
}

/* One noncached page of the chipset's RCBA space, for the run only.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static ULONG hcdPirqMap(PVOID context, ULONG physical)
{
    PHCD_CONTROLLER hc;
    PHYSICAL_ADDRESS pa;

    hc = (PHCD_CONTROLLER)context;
    pa.LowPart = physical;
    pa.HighPart = 0;
    hc->PirqVa = MmMapIoSpace(pa, XHCI_PIRQ_WINDOW_BYTES, MmNonCached);
    return hc->PirqVa != NULL ? 1UL : 0UL;
}

/* IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static VOID hcdPirqUnmap(PVOID context)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)context;
    if (hc->PirqVa != NULL) {
        MmUnmapIoSpace(hc->PirqVa, XHCI_PIRQ_WINDOW_BYTES);
        hc->PirqVa = NULL;
    }
}

/* IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static ULONG hcdPirqRead32(PVOID context, ULONG offset, PULONG value)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)context;
    if (hc->PirqVa == NULL || offset > XHCI_PIRQ_WINDOW_BYTES - 4) {
        return 0;
    }
    *value = READ_REGISTER_ULONG((PULONG)((PUCHAR)hc->PirqVa + offset));
    return 1;
}

/* D20IR is a 16-bit register, accessed at its own width. IRQL:
 * PASSIVE_LEVEL.
 * Takes no lock of its own. */
static ULONG hcdPirqRead16(PVOID context, ULONG offset, PUSHORT value)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)context;
    if (hc->PirqVa == NULL || offset > XHCI_PIRQ_WINDOW_BYTES - 2) {
        return 0;
    }
    *value = READ_REGISTER_USHORT((PUSHORT)((PUCHAR)hc->PirqVa + offset));
    return 1;
}

/* IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static ULONG hcdPirqWrite16(PVOID context, ULONG offset, USHORT value)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)context;
    if (hc->PirqVa == NULL || offset > XHCI_PIRQ_WINDOW_BYTES - 2) {
        return 0;
    }
    WRITE_REGISTER_USHORT((PUSHORT)((PUCHAR)hc->PirqVa + offset), value);
    return 1;
}

/* IRQL: any; the callbacks it installs are PASSIVE_LEVEL only. The own
 * reads are the port switchover's.
 * Takes no lock of its own; it only fills the caller's table. */
static VOID hcdPirqIo(PHCD_CONTROLLER hc, PXHCI_PIRQ_IO io)
{
    io->Own = hcdPswRead;
    io->Slot = hcdPirqSlot;
    io->Map = hcdPirqMap;
    io->Read32 = hcdPirqRead32;
    io->Read16 = hcdPirqRead16;
    io->Write16 = hcdPirqWrite16;
    io->Unmap = hcdPirqUnmap;
    io->Context = hc;
    /* Under VMM, 98 and ME, an IRQ below 16 is the 8259 path
     * (XHCI_PIRQ_IO.Steerable; the platform answer, rdcuplat.h). */
    io->Steerable = RdcuPlatIsVmm() ? 1UL : 0UL;
}

/*
 * One run and its record: the whole state is in the snapshot's HCD region
 * at every verbosity (hcd_door.c), and the note ring carries the decision
 * and what it turned on. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdPirqRun(PHCD_CONTROLLER hc, ULONG when)
{
    PXHCI_EXTENSION ext;
    PXHCI_PIRQ_STATE st;
    XHCI_PIRQ_IO io;

    ext = &hc->Core->Hc;
    st = &hc->Pirq;
    hcdPirqIo(hc, &io);
    (VOID)XhciPirqRun(&io, when, hc->IntDelivery, &hc->IntRaw, st);
    hcdPirqUnmap(hc);

    XhciLogNote(ext, "pirq.decision", st->Decision);
    XhciLogNote(ext, "pirq.when", st->When);
    XhciLogNote(ext, "pirq.delivery", st->Delivery);
    XhciLogNote(ext, "pirq.irq", st->IrqLevel);
    XHCI_DBG_VALUE("hcd: interrupt routing, decision", st->Decision);
    if (st->Decision == XHCI_PIRQ_D_NOT_REVIEWED ||
        st->Decision == XHCI_PIRQ_D_OWN_UNREAD) {
        return;
    }
    XhciLogNote(ext, "pirq.slot.id", st->SlotId);
    XhciLogNote(ext, "pirq.lpc.id", st->LpcId);
    /* A physical hardware address: at level 1, with the log (design
     * record 0064, section 9.3; level 2 holds kernel memory pointers). */
    XhciLogNote(ext, "pirq.rcba", st->Rcba);
    XhciLogNote(ext, "pirq.d20ip", st->D20ip);
    XhciLogNote(ext, "pirq.d20ir", st->D20ir);
    XhciLogNote(ext, "pirq.target", st->Target);
    XhciLogNote(ext, "pirq.d20ir.after", st->D20irAfter);
    XHCI_DBG_VALUE("hcd: interrupt routing, D20IR found", st->D20ir);
    XHCI_DBG_VALUE("hcd: interrupt routing, D20IR now", st->D20irAfter);
}

#if defined(XHCI_FLAVOUR_QEMU)
/* IRQL: any (a pure read of the caller's bytes).
 * Takes no lock of its own; a pure read of the caller's bytes. */
static ULONG hcdPirqLe32(const UCHAR *b, ULONG offset)
{
    return (ULONG)b[offset] | ((ULONG)b[offset + 1] << 8) |
           ((ULONG)b[offset + 2] << 16) | ((ULONG)b[offset + 3] << 24);
}

/*
 * No guest offers a reviewed PCH, so every guest's run stops at
 * NOT_REVIEWED before any bus-data read. This takes the run's own
 * HalGetBusData route over bus 0, finding this function by the dwords the
 * run identifies 00:14.0 by, and reads 00:1F.0 (absent on QEMU's pc
 * machine), so a guest shows that route answering on its OS, with the raw
 * interrupt resource the run would name the IRQ from. Reads only. IRQL:
 * PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdPirqQemuProbe(PHCD_CONTROLLER hc)
{
    static const ULONG same[4] = {
        XHCI_PIRQ_CFG_ID, XHCI_PIRQ_CFG_BAR0, XHCI_PIRQ_CFG_BAR1,
        XHCI_PIRQ_CFG_SUBSYSTEM
    };
    UCHAR cfg[XHCI_PIRQ_SLOT_BYTES];
    ULONG own[4];
    ULONG bytes;
    ULONG found;
    ULONG device;
    ULONG i;

    for (i = 0; i < 4; i++) {
        if (!hcdPswRead(hc, same[i], &own[i])) {
            return;
        }
    }
    found = 0xFFFFFFFFUL;
    for (device = 0; device < 32 && found == 0xFFFFFFFFUL; device++) {
        bytes = hcdPirqSlot(hc, device, 0, cfg, XHCI_PIRQ_SLOT_BYTES);
        if (bytes < XHCI_PIRQ_SLOT_BYTES) {
            continue;
        }
        found = device;
        for (i = 0; i < 4; i++) {
            if (hcdPirqLe32(cfg, same[i]) != own[i]) {
                found = 0xFFFFFFFFUL;
            }
        }
    }
    bytes = hcdPirqSlot(hc, XHCI_PIRQ_LPC_DEVICE, 0, cfg,
                        XHCI_PIRQ_SLOT_BYTES);
    XhciLogNote(&hc->Core->Hc, "pirq.qemu.device", found);
    XhciLogNote(&hc->Core->Hc, "pirq.qemu.lpc.bytes", bytes);
    XHCI_DBG_VALUE("hcd: interrupt routing probe, this function at device",
                   found);
    XHCI_DBG_VALUE("hcd: interrupt routing probe, 00:1F.0 bytes", bytes);
    XHCI_DBG_VALUE("hcd: interrupt routing probe, raw count",
                   hc->IntRaw.Count);
    XHCI_DBG_VALUE("hcd: interrupt routing probe, raw level",
                   hc->IntRaw.Level);
    XHCI_DBG_VALUE("hcd: interrupt routing probe, raw vector",
                   hc->IntRaw.Vector);
}
#endif

static VOID hcdNoRouteStart(PHCD_CONTROLLER hc);
static VOID hcdNoRouteStripDecide(PHCD_CONTROLLER hc);

/*
 * The start's value and run: after the interrupt is connected and
 * XhciInitController has run, before XhciEnableInterrupts, so the start's
 * No Op completes on a repaired line. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdPirqStart(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    ULONG value;
    ULONG found;

    ext = &hc->Core->Hc;
    value = 0;
    found = NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_IRQ_ROUTE, &value)) ? 1UL
                                                                        : 0UL;
    XhciPirqLatch(&hc->Pirq, found, value);
    XhciLogNote(ext, "pirq.value", found ? value : 0xFFFFFFFFUL);
    XhciLogNote(ext, "pirq.mode", hc->Pirq.Mode);
    if (!found || value > XHCI_PIRQ_MODE_REVIEWED) {
        XhciLogNote(ext, "pirq.value.defaulted", 1);
    }
    hcdPirqRun(hc, XHCI_PIRQ_WHEN_START);
#if defined(XHCI_FLAVOUR_QEMU)
    if (hc->Pirq.Decision == XHCI_PIRQ_D_NOT_REVIEWED) {
        hcdPirqQemuProbe(hc);
    }
#endif
    hcdNoRouteStart(hc);
}

/*
 * A return to D0, before the controller resumes: firmware may have put
 * its route back across the sleep. Decided again on the start's value and
 * delivery. IRQL: PASSIVE_LEVEL, the power gate held.
 */
VOID HcdPirqResume(PHCD_CONTROLLER hc)
{
    hcdPirqRun(hc, XHCI_PIRQ_WHEN_RESUME);
}

/*
 * Every START_DEVICE, before it goes down the stack: a start the lower
 * driver refuses, or one refused before the routing step, then shows no
 * earlier start's run through a door handle still open. The counts are
 * kept. Under the door gate, which the
 * snapshot's copy holds; released before the IRP is forwarded.
 * IRQL: PASSIVE_LEVEL.
 */
VOID HcdPirqStartAttempt(PHCD_CONTROLLER hc)
{
    HcdDoorGateEnter(hc);
    XhciPirqReset(&hc->Pirq);
    HcdDoorGateLeave(hc);
}

/*
 * Task 47.33, part 2 (design record 18 sections 16.1 and 16.2): the
 * chipset-routed GSI offer, run once per FDO in AddDevice's system thread,
 * after the stack is attached, so the filter (which reads no registry and
 * maps nothing) finds it made. Every NT kernel below 6.0, 32-bit 2000 and
 * XP as well as XP x64: under an ACPI APIC HAL 16 + IAR is the PCH's own
 * I/O APIC input; under the ACPI PC and Standard PC HALs no input is above
 * 15, so the offer is refused or, granted, fails to connect or stays
 * silent, each a polled start under mode 0. The driver cannot tell the
 * HALs apart (section 16.2; the MPS HALs are left unresolved there). The
 * location is the PDO's own (DevicePropertyBusNumber and
 * DevicePropertyAddress), and 00:14.0's identity is compared with the
 * controller's own configuration space before anything past it is read.
 * Read-only. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own; no spin lock can be held at this level.
 */
VOID HcdNoRouteAddDevice(PHCD_CONTROLLER hc)
{
    XHCI_PIRQ_IO io;
    ULONG value;
    ULONG bus;
    ULONG address;
    ULONG length;
    ULONG own[2];
    NTSTATUS status;

    XhciPirqOfferClear(&hc->NoRoute);
    hc->NoRouteFound = 0;
    hc->NoRouteValue = XHCI_PIRQ_UNREAD;
    hc->NoRouteOffered = 0;
    hc->NoRouteGrant = HCD_NOROUTE_GRANT_NONE;
    hc->QemuNoRouteGsi = XHCI_PIRQ_NO_GSI;
    hc->QemuLineConnFail = 0;
    hc->NoRouteStrip = 0;
    hc->QemuNoRouteListed = 0;
    hc->QemuStripFail = 0;
    if (!RdcuPlatIsNt() || IoIsWdmVersionAvailable(6, 0)) {
        return;
    }
    value = 0;
    if (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_NOROUTE_IRQ, &value))) {
        hc->NoRouteFound = 1;
        hc->NoRouteValue = value;
    }
#if defined(XHCI_FLAVOUR_QEMU)
    value = 0;
    if (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_LINE_CONN, &value)) &&
        value == 1) {
        hc->QemuLineConnFail = 1;
    }
    value = 0;
    if (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_NR_LISTED, &value)) &&
        (value == 1 || value == 2)) {
        hc->QemuNoRouteListed = value;
    }
    value = 0;
    if (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_STRIP_FAIL, &value)) &&
        value >= 1 && value <= 3) {
        hc->QemuStripFail = value;
    }
#endif
#if defined(XHCI_FLAVOUR_QEMU)
    value = 0;
    if (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_NOROUTE, &value))) {
        /* No guest has a reviewed PCH: the qemu flavour's offer is the
         * value itself (design record 18 section 16). */
        hc->QemuNoRouteGsi = value;
        hc->NoRoute.Mode = XhciPirqNoRouteMode(hc->NoRouteFound,
                                               hc->NoRouteValue);
        if (hc->NoRoute.Mode != XHCI_PIRQ_NR_OFF) {
            hc->NoRoute.Decision = XHCI_PIRQ_O_QEMU;
            hc->NoRoute.Gsi = value;
        } else {
            hc->NoRoute.Decision = XHCI_PIRQ_O_OFF;
        }
        hcdNoRouteStripDecide(hc);
        return;
    }
#endif
    bus = 0xFFFFFFFFUL;
    address = 0xFFFFFFFFUL;
    status = IoGetDeviceProperty(hc->Pdo, DevicePropertyBusNumber,
                                 sizeof(bus), &bus, &length);
    if (NT_SUCCESS(status)) {
        status = IoGetDeviceProperty(hc->Pdo, DevicePropertyAddress,
                                     sizeof(address), &address, &length);
    }
    if (!NT_SUCCESS(status)) {
        bus = 0xFFFFFFFFUL;
        address = 0xFFFFFFFFUL;
    }
    own[0] = XHCI_PIRQ_UNREAD;
    own[1] = XHCI_PIRQ_UNREAD;
    if (!hcdPswRead(hc, XHCI_PIRQ_CFG_ID, &own[0]) ||
        !hcdPswRead(hc, XHCI_PIRQ_CFG_SUBSYSTEM, &own[1])) {
        own[0] = XHCI_PIRQ_UNREAD;
        own[1] = XHCI_PIRQ_UNREAD;
    }
    hcdPirqIo(hc, &io);
    (VOID)XhciPirqOffer(&io, bus, address, own[0], own[1],
                        XhciPirqNoRouteMode(hc->NoRouteFound,
                                            hc->NoRouteValue),
                        &hc->NoRoute);
    hcdPirqUnmap(hc);
    hcdNoRouteStripDecide(hc);
}

/*
 * Task 47.33, design record 18 section 16.4: whether Windows 2000's filter
 * takes the interrupt out of this controller's list - Windows 2000 itself
 * (WDM 1.10 and not 1.20, XP's), the offer's run having passed its
 * identity guards (XhciPirqW2kStrip) and the board on value 1's list, whatever the value's 1 or 2 (0 ends the
 * run before it). The qemu flavour's XhciQemuNoRouteListed takes QEMU's
 * controller, whose run XhciQemuNoRouteGsi stands in for, as listed.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdNoRouteStripDecide(PHCD_CONTROLLER hc)
{
    ULONG decision;
    ULONG listed;
    ULONG isW2k;

    decision = hc->NoRoute.Decision;
    listed = XhciPirqNoRouteListed(hc->NoRoute.XhciId, hc->NoRoute.Subsystem);
#if defined(XHCI_FLAVOUR_QEMU)
    /* 1: a listed board whose run passed every check; 2: one whose run
     * ended at the chipset window's mapping (XHCI_PIRQ_O_MAP_FAILED), the
     * record showing that decision and no GSI. */
    if (decision == XHCI_PIRQ_O_QEMU && hc->QemuNoRouteListed == 2) {
        hc->NoRoute.Decision = XHCI_PIRQ_O_MAP_FAILED;
        hc->NoRoute.Gsi = XHCI_PIRQ_NO_GSI;
        decision = XHCI_PIRQ_O_MAP_FAILED;
        listed = 1;
    } else if (decision == XHCI_PIRQ_O_QEMU && hc->QemuNoRouteListed) {
        decision = XHCI_PIRQ_O_OFFERED;
        listed = 1;
    }
#endif
    isW2k = (RdcuPlatIsNt() &&
             !IoIsWdmVersionAvailable(1, 0x20)) ? 1UL : 0UL;
    hc->NoRouteStrip = XhciPirqW2kStrip(isW2k, decision, listed);
}

/*
 * The start's record of the offer (task 47.33, part 2): the value, the
 * run's findings and how this start's grant compares with what the filter
 * offered, as notes in the snapshot. Whether the line delivers is the
 * snapshot's own reading: InterruptsClaimed rising (ISR claims, which no
 * backstop or poll drain counts) and no dead-line move (LineMoves). RCBA is an address: verbosity 4
 * alone (design record 25 revision 12). IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdNoRouteStart(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    PXHCI_PIRQ_OFFER st;

    ext = &hc->Core->Hc;
    st = &hc->NoRoute;
    if (!RdcuPlatIsNt() || IoIsWdmVersionAvailable(6, 0)) {
        return;
    }
    /* What was granted, whatever the filter added: memory alone, the
     * offered GSI (only when the filter wrote the clone in), or another
     * line. */
    if (!hc->HaveInterrupt || hc->IntRaw.Count == 0) {
        hc->NoRouteGrant = HCD_NOROUTE_GRANT_NONE;
    } else if (hc->NoRouteOffered && hc->IntRaw.Count == 1 &&
               hc->IntRaw.Level == st->Gsi && hc->IntRaw.Vector == st->Gsi) {
        hc->NoRouteGrant = HCD_NOROUTE_GRANT_OFFERED;
    } else {
        hc->NoRouteGrant = HCD_NOROUTE_GRANT_OTHER;
    }
    XhciLogNote(ext, "noroute.value",
                hc->NoRouteFound ? hc->NoRouteValue : 0xFFFFFFFFUL);
    XhciLogNote(ext, "noroute.mode", st->Mode);
    XhciLogNote(ext, "noroute.decision", st->Decision);
    XhciLogNote(ext, "noroute.xhci", st->XhciId);
    XhciLogNote(ext, "noroute.subsystem", st->Subsystem);
    XhciLogNote(ext, "noroute.lpc", st->LpcId);
    XhciLogNote(ext, "noroute.rcba", st->Rcba);
    XhciLogNote(ext, "noroute.d20ip", st->D20ip);
    XhciLogNote(ext, "noroute.d20ir", st->D20ir);
    XhciLogNote(ext, "noroute.pirq", st->Pirq);
    XhciLogNote(ext, "noroute.gsi", st->Gsi);
    XhciLogNote(ext, "noroute.offered", hc->NoRouteOffered);
    XhciLogNote(ext, "noroute.grant", hc->NoRouteGrant);
    XhciLogNote(ext, "noroute.strip", hc->NoRouteStrip);
    XHCI_DBG_VALUE("hcd: no-route offer, decision", st->Decision);
    XHCI_DBG_VALUE("hcd: no-route offer, GSI", st->Gsi);
    XHCI_DBG_VALUE("hcd: no-route offer, grant", hc->NoRouteGrant);
}

/* --------------------------------------------------------------------- */
/* Resources                                                              */
/* --------------------------------------------------------------------- */

/* The first memory window and the first interrupt of the translated list,
 * the raw memory window's bus address, and the raw interrupt resource with
 * how many the raw list holds (task 36.3). IRQL: PASSIVE_LEVEL (the start).
 * Takes no lock of its own; the caller (hcdStartBody) holds the door gate and
 * no spin lock. */
static NTSTATUS hcdParseResources(PHCD_CONTROLLER hc, PIRP irp)
{
    PIO_STACK_LOCATION stack;
    PCM_RESOURCE_LIST translated;
    PCM_RESOURCE_LIST raw;
    PCM_PARTIAL_RESOURCE_LIST list;
    PCM_PARTIAL_RESOURCE_LIST rawList;
    PCM_PARTIAL_RESOURCE_DESCRIPTOR d;
    ULONG rawMemory;
    ULONG i;

    hc->HaveMemory = 0;
    hc->BarRaw.QuadPart = 0;
    hc->HaveInterrupt = 0;
    /* A start granted no line (task 47.33's NT 5 copy) keeps nothing of
     * an earlier start's. */
    hc->IntVector = 0;
    hc->IntIrql = 0;
    hc->IntAffinity = 0;
    hc->IntMode = LevelSensitive;
    hc->IntShared = FALSE;
    hc->IntShare = 0;
    hc->IntRaw.Count = 0;
    hc->IntRaw.Level = 0;
    hc->IntRaw.Vector = 0;
    hc->IntRaw.Flags = 0;
    hc->IntRaw.Share = 0;
    hc->IntDelivery = XHCI_PIRQ_DELIVERY_NONE;
    hc->MsgDescriptors = 0;
    hc->MsgRawCount = 0;
    rawMemory = 0;

    stack = IoGetCurrentIrpStackLocation(irp);
    translated = stack->Parameters.StartDevice.AllocatedResourcesTranslated;
    raw = stack->Parameters.StartDevice.AllocatedResources;
    if (translated == NULL || raw == NULL || translated->Count == 0 ||
        raw->Count == 0) {
        hc->SfrStep = RDCU_SFR_STEP_RES_NONE;
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    list = &translated->List[0].PartialResourceList;
    rawList = &raw->List[0].PartialResourceList;

    for (i = 0; i < list->Count; i++) {
        d = &list->PartialDescriptors[i];
        if (d->Type == CmResourceTypeMemory && !hc->HaveMemory) {
            hc->BarTranslated = d->u.Memory.Start;
            hc->BarLength = d->u.Memory.Length;
            hc->HaveMemory = 1;
        } else if (d->Type == CmResourceTypeInterrupt && !hc->HaveInterrupt) {
            hc->IntVector = d->u.Interrupt.Vector;
            hc->IntIrql = (KIRQL)d->u.Interrupt.Level;
            hc->IntAffinity = d->u.Interrupt.Affinity;
            hc->IntMode = (d->Flags & CM_RESOURCE_INTERRUPT_LATCHED) != 0
                              ? Latched
                              : LevelSensitive;
            hc->IntShared = (d->ShareDisposition == CmResourceShareShared)
                                ? TRUE
                                : FALSE;
            /* Mode 4's strategy 1 hands msi4nt the disposition itself
             * (record 15 section 4.5.3). */
            hc->IntShare = d->ShareDisposition;
            hc->HaveInterrupt = 1;
        }
    }
    for (i = 0; i < rawList->Count; i++) {
        d = &rawList->PartialDescriptors[i];
        if (d->Type == CmResourceTypeMemory && !rawMemory) {
            hc->BarRaw = d->u.Memory.Start;
            rawMemory = 1;
        } else if (d->Type == CmResourceTypeInterrupt) {
            if (hc->IntRaw.Count == 0) {
                /* Kept as given. Under CM_RESOURCE_INTERRUPT_MESSAGE the
                 * first word is WDK 7.1's u.MessageInterrupt.Raw, a
                 * reserved USHORT then MessageCount, so Level carries the
                 * count in 31:16; the run reports a message grant before
                 * it reads Level, and XHCITR's snapshot reader decodes it
                 * so. */
                hc->IntRaw.Level = d->u.Interrupt.Level;
                hc->IntRaw.Vector = d->u.Interrupt.Vector;
                hc->IntRaw.Flags = d->Flags;
                hc->IntRaw.Share = d->ShareDisposition;
            }
            /* Record 15 section 4.3: the message descriptors, and the
             * MessageCount the first one carries (WDK 7.1's
             * u.MessageInterrupt.Raw: a reserved USHORT, then the count). */
            if ((d->Flags & CM_RESOURCE_INTERRUPT_MESSAGE) != 0) {
                if (hc->MsgDescriptors == 0) {
                    hc->MsgRawCount = (d->u.Interrupt.Level >> 16) & 0xFFFFUL;
                }
                hc->MsgDescriptors++;
            }
            hc->IntRaw.Count++;
        }
    }
    if (hc->IntRaw.Count != 0) {
        hc->IntDelivery = (hc->IntRaw.Flags & CM_RESOURCE_INTERRUPT_MESSAGE)
                              ? XHCI_PIRQ_DELIVERY_MESSAGE
                              : XHCI_PIRQ_DELIVERY_LINE;
    }

    /* An interrupt is no longer required here: the delivery's decision
     * says what its absence means (hcdSettleDelivery). */
    if (!hc->HaveMemory) {
        hc->SfrStep = RDCU_SFR_STEP_RES_NO_MEMORY;
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    return STATUS_SUCCESS;
}

/* A value as read, XHCI_POLL_NOT_FOUND when absent, noted. IRQL:
 * PASSIVE_LEVEL.
 * Takes no lock of its own. */
static ULONG hcdMsg4Read(PHCD_CONTROLLER hc, PCWSTR name, const char *note)
{
    ULONG value;

    value = 0;
    if (!NT_SUCCESS(hcdReadDword(hc, name, &value))) {
        value = XHCI_POLL_NOT_FOUND;
    }
    XhciLogNote(&hc->Core->Hc, note, value);
    return value;
}

/*
 * Mode 4's decision (design record 15 sections 4.5.2 and 4.5.16): the
 * values read - on 2000, XP and XP x64 only, the pool's on the x86 image
 * only - and XhciMsg4Decide. The values and the claim are kept for the
 * connection and the counter block. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static ULONG hcdMsg4Decide(PHCD_CONTROLLER hc, ULONG haveInterrupt,
                           ULONG message, ULONG msiAvoid, PULONG reason)
{
    XHCI_MSG4_IN in;
    ULONG delivery;

    hc->Msg4StrategyRead = XHCI_POLL_NOT_FOUND;
    hc->Msg4IsaIrqRead = XHCI_POLL_NOT_FOUND;
    hc->Msg4ShareRead = XHCI_POLL_NOT_FOUND;
    hc->Msg4PoolsRead = XHCI_POLL_NOT_FOUND;
    hc->Msg4InputFirstRead = XHCI_POLL_NOT_FOUND;
    hc->Msg4InputLastRead = XHCI_POLL_NOT_FOUND;
    hc->Msg4BudgetRead = XHCI_POLL_NOT_FOUND;
    if (hc->Msg4System == XHCI_MSG4_SYS_NT5) {
        hc->Msg4StrategyRead = hcdMsg4Read(hc, HCD_VALUE_MSI_STRATEGY,
                                           "msg4.strategy.read");
        /* The NT 5 filter's cache for a later requirements IRP. */
        hc->Msg4StrategyCache = (hc->Msg4StrategyRead == XHCI_POLL_NOT_FOUND)
                                    ? 0UL
                                    : hc->Msg4StrategyRead;
        if (hc->Msg4StrategyRead == XHCI_POLL_NOT_FOUND ||
            hc->Msg4StrategyRead == XHCI_MSG4_STRATEGY_CLAIM) {
            hc->Msg4IsaIrqRead = hcdMsg4Read(hc, HCD_VALUE_MSI_ISA_IRQ,
                                             "msg4.isairq.read");
            hc->Msg4ShareRead = hcdMsg4Read(hc, HCD_VALUE_MSI_SHARE,
                                            "msg4.share.read");
#if !defined(_WIN64)
            hc->Msg4PoolsRead = hcdMsg4Read(hc, HCD_VALUE_MSI_POOLS,
                                            "msg4.pools.read");
            if (hc->Msg4PoolsRead == XHCI_MSG4_POOLS_HIGH ||
                hc->Msg4PoolsRead == XHCI_MSG4_POOLS_BOTH) {
                hc->Msg4InputFirstRead = hcdMsg4Read(
                    hc, HCD_VALUE_MSI_IN_FIRST, "msg4.input.first.read");
                hc->Msg4InputLastRead = hcdMsg4Read(
                    hc, HCD_VALUE_MSI_IN_LAST, "msg4.input.last.read");
                hc->Msg4BudgetRead = hcdMsg4Read(hc, HCD_VALUE_MSI_IN_BUDGET,
                                                 "msg4.budget.read");
            }
#endif
        }
    }
    hc->Msg4Share = XhciMsg4ShareValue(hc->Msg4ShareRead);
    hc->Core->Counters.Msg4Strategy = hc->Msg4StrategyRead;
    hc->Core->Counters.Msg4IsaIrq = hc->Msg4IsaIrqRead;
    hc->Core->Counters.Msg4Share = hc->Msg4ShareRead;
    hc->Core->Counters.Msg4Pools = hc->Msg4PoolsRead;
    hc->Core->Counters.Msg4InputFirst = hc->Msg4InputFirstRead;
    hc->Core->Counters.Msg4InputLast = hc->Msg4InputLastRead;
    hc->Core->Counters.Msg4Budget = hc->Msg4BudgetRead;

    in.System = hc->Msg4System;
    in.Quarantined = 0;
    in.Avoided = msiAvoid;
    in.Strategy = hc->Msg4StrategyRead;
    in.IsaIrq = hc->Msg4IsaIrqRead;
#if defined(_WIN64)
    in.PoolsOffered = 0;
#else
    in.PoolsOffered = 1;
#endif
    in.Pools = hc->Msg4PoolsRead;
    in.InputFirst = hc->Msg4InputFirstRead;
    in.InputLast = hc->Msg4InputLastRead;
    in.Budget = hc->Msg4BudgetRead;
    in.HaveInterrupt = haveInterrupt;
    in.Message = message;
    in.PinStatus = hc->PollPinStatus;
    in.Pin = hc->PollPin;
    delivery = XhciMsg4Decide(&in, &hc->Msg4Claim, reason);
    XhciLogNote(&hc->Core->Hc, "msg4.decide", (delivery << 8) | *reason);
    return delivery;
}

/*
 * The delivery and its reason (design record 15 section 4), settled once
 * per start before anything is connected: the three values, the resource,
 * the message flag and the pin, read here from configuration space with
 * its status kept apart from its value. Returns a failure where the
 * delivery the mode names cannot be had (XhciPollDecide's NONE): mode 1
 * with no line - no interrupt resource, pin 0, or a message granted - and
 * mode 3 with no message to connect (record 15 revision 7). Logged later,
 * once the log's switches are read (hcdLogDelivery), or by hcdLogRefused
 * for a refusal. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static NTSTATUS hcdSettleDelivery(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    ULONG modeValue;
    ULONG idleValue;
    ULONG activeValue;
    ULONG modeFound;
    ULONG idleFound;
    ULONG activeFound;
    XHCI_POLL_VALUES values;
    ULONG haveInterrupt;
    ULONG message;
    UCHAR pin;
    ULONG delivery;
    ULONG reason;
    ULONG noLine;
    ULONG value2;
    ULONG msiAvoid;
    NTSTATUS status;
#if defined(XHCI_FLAVOUR_QEMU)
    ULONG value;
#endif

    ext = &hc->Core->Hc;
    modeValue = 0;
    idleValue = 0;
    activeValue = 0;
    modeFound = NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_INTR_MODE, &modeValue))
                    ? 1UL
                    : 0UL;
    idleFound = NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_POLL_IDLE, &idleValue))
                    ? 1UL
                    : 0UL;
    activeFound = NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_POLL_ACTIVE,
                                          &activeValue))
                      ? 1UL
                      : 0UL;
    XhciPollValues(&values, modeFound, modeValue, idleFound,
                   idleValue, activeFound, activeValue);
    /* XhciInterruptMode 4 is 2000 to XP x64's alone: on 98 SE and ME it
     * runs as 0, as a reserved value does (record 15 section 4.5). */
    hc->Msg4System = HcdMsg4SystemClass();
    if (values.Mode == XHCI_POLL_MODE_MSG4 &&
        hc->Msg4System == XHCI_MSG4_SYS_9X) {
        values.Mode = XHCI_POLL_MODE_AUTO;
    }
    hc->PollInput.ModeFound = modeFound;
    hc->PollInput.Mode = modeValue;
    hc->PollInput.IdleFound = idleFound;
    hc->PollInput.IdleMs = idleValue;
    hc->PollInput.ActiveFound = activeFound;
    hc->PollInput.ActiveMs = activeValue;
    hc->PollInput.EffectiveMode = values.Mode;
    /* Record 15 section 7.2.4: the finer timer's switch and the value it
     * asks, the active period in effect in 100 ns. Off unless a non-zero
     * value is read (opt-in, the owner's change). */
    value2 = 0;
    hc->PollInput.FineFound =
        NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_POLL_FINE_TIMER,
                                &value2)) ? 1UL : 0UL;
    hc->PollInput.Fine = value2;
    hc->Tmr.Switch = (hc->PollInput.FineFound && value2) ? 1UL : 0UL;
    hc->Tmr.Desired = values.ActiveMs * XHCI_POLL_TICKS_PER_MS;
    hc->Tmr.DelayMs = 0;
#if defined(XHCI_FLAVOUR_QEMU)
    value2 = 0;
    if (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_TMR_DELAY, &value2))) {
        hc->Tmr.DelayMs = (value2 > 10000UL) ? 10000UL : value2;
    }
    value2 = 0;
    hc->Core->QemuSuspHoldDx =
        (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_SUSP_HOLD, &value2)) &&
         value2 == 1) ? 1UL : 0UL;
#endif
    /* Record 18 section 4.2: the start's reading kept for a later filter
     * on this FDO; and on x86 a look for the helper while not bound
     * (section 4.1). Both NT 6 only. */
    HcdMsiStartValues(hc, modeFound, modeValue);
    HcdMsiStartLook(hc);

    haveInterrupt = hc->HaveInterrupt;
    message = (hc->IntDelivery == XHCI_PIRQ_DELIVERY_MESSAGE) ? 1UL : 0UL;
    hc->MsgRoutines = HCD_MSI_ROUTINES_NONE;
    hc->MsgConnectEx = NULL;
    hc->MsgDisconnectEx = NULL;
    hc->MsgConnected = 0;
    hc->MsgCapability = 0;
    hc->MsgConnectStatus = STATUS_SUCCESS;
    hc->QemuMsgFail = 0;
#if defined(XHCI_FLAVOUR_QEMU)
    value = 0;
    hc->QemuNoInterrupt =
        (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_NO_INTR, &value)) &&
         value == 1) ? 1UL : 0UL;
    value = 0;
    hc->QemuPinUnreadable =
        (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_PIN_FAIL, &value)) &&
         value == 1) ? 1UL : 0UL;
    value = 0;
    hc->Core->QemuDeadLine =
        NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_DEADLINE, &value)) ? value
                                                                      : 0UL;
    /* Held to 100 s: the latch's deadline is compared by signed
     * difference of the system time's low word (record 15 section 6.2). */
    if (hc->Core->QemuDeadLine > 100001UL) {
        hc->Core->QemuDeadLine = 100001UL;
    }
    hc->Core->QemuDeadLatched = (hc->Core->QemuDeadLine == 1) ? 1UL : 0UL;
    hc->Core->QemuDeadAt = 0;
    hc->Core->QemuDeadClaims = 0;
    if (hc->QemuNoInterrupt) {
        haveInterrupt = 0;
        message = 0;
        hc->HaveInterrupt = 0;
    }
    value = 0;
    hc->QemuMsgFail =
        (NT_SUCCESS(hcdReadDword(hc, HCD_VALUE_QEMU_MSG_FAIL, &value)) &&
         value == 1) ? 1UL : 0UL;
#endif
    /* Record 15 section 4.3: the IoConnectInterruptEx pair for a message
     * grant - amd64's from MmGetSystemRoutineAddress, x86's from the
     * helper - and, for the routines' record alone, whether no line was
     * offered to an unbound x86 (record 18 section 4.3). */
    noLine = 0;
    if (message) {
        hc->MsgRoutines = HcdMsiRoutines(hc, &hc->MsgConnectEx,
                                         &hc->MsgDisconnectEx);
        noLine = HcdMsiNoLineOffered(hc);
        HcdMsiTraceLife(hc, HCD_MSI_LIFE_ROUTINES, hc->MsgRoutines, noLine);
    }

    pin = 0;
    hc->PollPin = 0xFFFFFFFFUL;
    hc->PollPinStatus = XHCI_POLL_PIN_UNREADABLE;
#if defined(XHCI_FLAVOUR_QEMU)
    if (hc->QemuNoInterrupt) {
        hc->PollPin = 0;
        hc->PollPinStatus = XHCI_POLL_PIN_READ;
    } else if (!hc->QemuPinUnreadable &&
               XhciReadPciConfig(ext, XHCI_PCI_INTERRUPT_PIN, &pin,
                                 sizeof(UCHAR)) == MP_STATUS_SUCCESS) {
#else
    if (XhciReadPciConfig(ext, XHCI_PCI_INTERRUPT_PIN, &pin, sizeof(UCHAR)) ==
        MP_STATUS_SUCCESS) {
#endif
        hc->PollPin = (ULONG)pin;
        hc->PollPinStatus = XHCI_POLL_PIN_READ;
    }

    reason = XHCI_POLL_R_NONE;
    /* Task 38.10, XhciMsiAvoid (design record 20 section 4.1): its value
     * and this controller's identity, read before anything is mapped. */
    msiAvoid = HcdQuirkMsiAvoid(hc, values.Mode);
    if (hc->Msg4System != XHCI_MSG4_SYS_NT6 && HcdMsg4StartRefused(hc)) {
        /* Task 49.24 (record 15 section 4.5.4): a function whose message
         * mode 4 could not prove off this boot starts under no mode. */
        delivery = XHCI_POLL_DELIVERY_NONE;
        reason = XHCI_POLL_R_MSG4_QUARANTINED;
    } else if (values.Mode == XHCI_POLL_MODE_MSG4) {
        delivery = hcdMsg4Decide(hc, haveInterrupt, message, msiAvoid,
                                 &reason);
    } else {
        /* A message whose routines were found is decided as connected; a
         * connection that then fails turns it to a poll, or under mode 3
         * fails the start (hcdConnect). */
        delivery = XhciPollDecideEx(values.Mode, haveInterrupt,
                                    message,
                                    (hc->MsgConnectEx != NULL) ? 1UL : 0UL,
                                    hc->PollPinStatus, hc->PollPin,
                                    HcdMsiSystem(), msiAvoid, &reason);
    }
    if (reason == XHCI_POLL_R_MSI_AVOIDED ||
        reason == XHCI_POLL_R_MSG4_AVOIDED) {
        HcdQuirkMsiRefused(&hc->Core->Hc);
    }
    hc->PollDelivery = delivery;
    hc->PollReason = reason;
    hc->Core->Counters.IntrModeRead = values.ModeRead;
    hc->Core->Counters.IntrMode = values.Mode;
    hc->Core->Counters.IntrDelivery = delivery;
    hc->Core->Counters.IntrReason = reason;
    hc->Core->Counters.IntrPinStatus = hc->PollPinStatus;
    hc->Core->Counters.IntrPin = hc->PollPin;
    hc->Core->Counters.PollIdleMsRead = values.IdleRead;
    hc->Core->Counters.PollIdleMs = values.IdleMs;
    hc->Core->Counters.PollActiveMsRead = values.ActiveRead;
    hc->Core->Counters.PollActiveMs = values.ActiveMs;
    hc->Core->Counters.PollIntervalMinMs = XHCI_POLL_NOT_FOUND;
    hc->Core->Counters.IntrValuesFound = values.Found;
    HcdMsiCountersStart(hc);
    /* Mode 1 with no usable line, and mode 3 with no message to connect,
     * fail here, before anything is connected, with the status a forced
     * line with no line always gave: no resource, the resources refused; a
     * resource (on pin 0, a message under mode 1, a line under mode 3, or
     * on a system with no message interrupts), the controller's
     * configuration refused (record 15 section 4). hcdStartBody records the
     * refusal; the start-decision event follows (record 18 section 9). */
    if (delivery == XHCI_POLL_DELIVERY_NONE) {
        status = (haveInterrupt || values.Mode == XHCI_POLL_MODE_MSG4 ||
                  reason == XHCI_POLL_R_MSG4_QUARANTINED)
                     ? STATUS_DEVICE_CONFIGURATION_ERROR
                     : STATUS_INSUFFICIENT_RESOURCES;
        return status;
    }
    return STATUS_SUCCESS;
}

/* The start's notes (record 15 section 8), once the log's switches are
 * read. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static VOID hcdLogDelivery(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    XHCI_POLL_VALUES values;

    ext = &hc->Core->Hc;
    XhciPollValues(&values, hc->PollInput.ModeFound, hc->PollInput.Mode,
                   hc->PollInput.IdleFound, hc->PollInput.IdleMs,
                   hc->PollInput.ActiveFound, hc->PollInput.ActiveMs);
    values.Mode = hc->PollInput.EffectiveMode;
    XhciLogNote(ext, "intr.mode.read", values.ModeRead);
    XhciLogNote(ext, "intr.mode", values.Mode);
    XhciLogNote(ext, "intr.delivery", hc->PollDelivery);
    XhciLogNote(ext, "intr.reason", hc->PollReason);
    XhciLogNote(ext, "intr.pin", hc->PollPin);
    XhciLogNote(ext, "poll.idle.ms", values.IdleMs);
    XhciLogNote(ext, "poll.active.ms", values.ActiveMs);
    /* Record 15 section 4.3 and record 18 section 9. */
    XhciLogNote(ext, "msi.descriptors", hc->MsgDescriptors);
    XhciLogNote(ext, "msi.raw.count", hc->MsgRawCount);
    XhciLogNote(ext, "msi.routines", hc->MsgRoutines);
    XhciLogNote(ext, "msi86.state", hc->HlprBind.State);
    XhciLogNote(ext, "msi86.status", (ULONG)hc->HlprStatus);
    XhciLogNote(ext, "msi86.refusal", hc->HlprRefusal);
    XhciLogNote(ext, "msi86.helper.version", hc->HlprHelperVersion);
    XhciLogNote(ext, "hlpr.msi.verdict", hc->HlprMsiVerdict);
    XhciLogNote(ext, "hlpr.timer.verdict", hc->HlprTimerVerdict);
    /* Record 15 section 7.2.9. */
    XhciLogNote(ext, "poll.timer.switch.read", hc->Core->Counters.TmrSwitchRead);
    XhciLogNote(ext, "poll.timer.switch", hc->Tmr.Switch);
    XhciLogNote(ext, "poll.timer.desired", hc->Tmr.Desired);
#if defined(XHCI_FLAVOUR_QEMU)
    XhciLogNote(ext, "qemu.tmr.delay", hc->Tmr.DelayMs);
    XhciLogNote(ext, "qemu.susp.holddx", hc->Core->QemuSuspHoldDx);
#endif
    XhciLogNote(ext, "msi.filter.seq", hc->MsiFilter.Sequence);
    XhciLogNote(ext, "msi.filter.class", hc->MsiFilter.Class);
    XhciLogNote(ext, "msi.filter.outcome", hc->MsiFilter.Outcome);
    XhciLogNote(ext, "msi.filter.mode.raw", hc->FilterModeRaw);
    XhciLogNote(ext, "msi.filter.mode.from", hc->FilterModeFrom);
    XhciLogNote(ext, "msi.filter.lists", hc->FilterWalk.Lists);
    XhciLogNote(ext, "msi.filter.messages",
                hc->FilterClassify.MessageMembers);
    XhciLogNote(ext, "msi.filter.lines", hc->FilterClassify.LineMembers);
#if defined(XHCI_FLAVOUR_QEMU)
    XhciLogNote(ext, "qemu.inj.nointerrupt", hc->QemuNoInterrupt);
    XhciLogNote(ext, "qemu.inj.pinunreadable", hc->QemuPinUnreadable);
    XhciLogNote(ext, "qemu.inj.deadline.value", hc->Core->QemuDeadLine);
    /* N = 0 latches before the connection (record 15 section 11): its
     * latch note here, as hcdPollQemuLatch notes a delayed one. */
    if (hc->Core->QemuDeadLatched) {
        XhciLogNote(ext, "qemu.inj.deadline", 1);
    }
#endif
}

/*
 * A start the delivery refuses (record 15 section 8, revision 7): never
 * stopped, and its FDO removed next, so it records itself - the log's
 * switches and the start's notes where the start had not reached them, the
 * refusal's reason, and the ring flushed with the counter dump through the
 * stop's own flush (HcdLogFlush, no new DbgPrint site). From hcdStartBody,
 * on the PnP manager's start thread. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdLogRefused(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;

    ext = &hc->Core->Hc;
    if (ext->Signature != XHCI_EXTENSION_SIGNATURE) {
        ext->Signature = XHCI_EXTENSION_SIGNATURE;
        ext->TrailingSignature = XHCI_EXTENSION_TRAILING;
        hcdReadLogSwitches(hc);
        hcdLogDelivery(hc);
    }
    XhciLogNote(ext, "start.refused.delivery", hc->PollReason);
    HcdLogFlush(hc, XHCI_LOG_REASON_FAILURE, 1);
}


/*
 * A leftover PCI Interrupt Disable (record 15 section 4.2, set by an
 * earlier start's containment) cleared before a line's interrupts are
 * enabled, after XhciInitController's HCRST, and read back.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static VOID hcdIntxEnable(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    USHORT command;

    ext = &hc->Core->Hc;
    command = 0;
    if (XhciReadPciConfig(ext, XHCI_PCI_COMMAND, &command, sizeof(USHORT)) !=
            MP_STATUS_SUCCESS ||
        command == 0xFFFFU || (command & XHCI_PCI_COMMAND_INTX_DISABLE) == 0) {
        return;
    }
    command = (USHORT)(command & ~XHCI_PCI_COMMAND_INTX_DISABLE);
    (VOID)XhciWritePciConfig(ext, XHCI_PCI_COMMAND, &command,
                             sizeof(USHORT));
    command = 0xFFFFU;
    (VOID)XhciReadPciConfig(ext, XHCI_PCI_COMMAND, &command, sizeof(USHORT));
    if (command != 0xFFFFU && (command & XHCI_PCI_COMMAND_INTX_DISABLE) == 0) {
        hc->Core->Counters.IntxDisableCleared++;
        XhciLogNote(ext, "intr.intxdisable.cleared", 1);
    } else {
        XhciLogNote(ext, "intr.intxdisable.stuck", command);
    }
}

/* --------------------------------------------------------------------- */
/* Interrupt                                                              */
/* --------------------------------------------------------------------- */

#if defined(XHCI_FLAVOUR_QEMU)
/* One record is enough to identify the dead-register decline on a held line.
 * The model can present that line repeatedly within its bounded interval. */
static LONG g3DeadDeclineLogged;
#endif

static ULONG hcdQueueDrain(PHCD_CONTROLLER hc, PVOID Arg1, PVOID Arg2);

/* IRQL: DIRQL. XhciIsr is the miniport's one-shot ISR, unchanged: it claims
 * on USBSTS.EINT, acknowledges and returns, and the DPC drains.
 * Lock: runs with the interrupt object's own spin lock held by the kernel
 * (hcdConnect gives IoConnectInterrupt no lock of this driver's, and a
 * message connection's SpinLock is NULL); takes none of this driver's: the
 * core's claim reads and writes registers and counters, and hcdQueueDrain
 * only counts and queues the DPC. */
static BOOLEAN NTAPI hcdIsr(PKINTERRUPT Interrupt, PVOID Context)
{
    PHCD_CONTROLLER hc;
    XHCI_XSTAT_STAMP isr;
    PVOID arg1, arg2;

    UNREFERENCED_PARAMETER(Interrupt);

    hc = (PHCD_CONTROLLER)Context;
    if (!XhciIsr(&hc->Core->Hc)) {
#if defined(XHCI_FLAVOUR_QEMU)
        if (hc->Core->Hc.LastIsrStatus == 0xFFFFFFFFUL &&
            InterlockedExchange(&g3DeadDeclineLogged, 1) == 0) {
            XHCI_DBG_VALUE("g3.isr.declined-all-ones", hc->Core->Hc.LastIsrStatus);
        }
#endif
        return FALSE;
    }
#if defined(XHCI_FLAVOUR_QEMU)
    /* Delivery faults can suppress the drain after acknowledgement. */
    if (hc->Core->QemuDeadLatched) {
        (VOID)InterlockedIncrement((PLONG)&hc->Core->QemuDeadClaims);
        return TRUE;
    }
    if (RdcuXhciTestDropDelivery(hc->Ctl) || RdcuXhciTestStartHeld(hc->Ctl)) {
        return TRUE;
    }
#else
    /* Match xhciAdaptCtlInterrupt (xhci_adapt.c): even a line moved to
     * polling may need acknowledgement. Set the debt after the claim:
     * a DPC already queued on another CPU could take an early debt
     * before XhciIsr clears IMAN.IE. */
    if (((PXHCI_ADAPT_CTL)(PVOID)hc->Ctl)->HostPolled) {
        return FALSE;
    }
#endif
    arg1 = arg2 = NULL;
    if (hc->PerfEnabled) {
        HcdTscStamp(&isr);
        arg1 = (PVOID)(ULONG_PTR)isr.Lo;
        arg2 = (PVOID)(ULONG_PTR)HcdPerfPackIsr(&isr);
    }
    /* An existing kick's insertion arguments survive coalescing. */
    (VOID)InterlockedExchange((PLONG)&hc->InterruptOwed, 1);
    (VOID)hcdQueueDrain(hc, arg1, arg2);
    return TRUE;
}

/* IRQL: DIRQL. The message ISR (record 15 section 4.3). Only Interrupter 0
 * is enabled, so only message 0 is ever written by this controller; any
 * other message ID a grant of several connects is declined before the
 * controller is touched, so it can neither claim another device's shared
 * message nor run the ISR body beside message 0's under another message's
 * lock (each message has its own, SpinLock being NULL; task 36.15).
 * Message 0 runs the line ISR's body and returns
 * XhciIsr's answer - FALSE for an interrupt this controller did not raise,
 * since Windows permits shared message interrupts. */
static BOOLEAN NTAPI hcdMsgIsr(PKINTERRUPT Interrupt, PVOID Context,
                               ULONG MessageId)
{
    if (MessageId != 0) {
        return FALSE;
    }
    return hcdIsr(Interrupt, Context);
}

/*
 * The seam (record 15 section 4.3): one function, handed the
 * IoConnectInterruptEx pair by either architecture's caller - amd64's
 * MmGetSystemRoutineAddress, the x86 helper's answer - connects the message
 * grant and keeps the disconnect for the release. CONNECT_MESSAGE_BASED
 * with the line ISR as FallBackServiceRoutine; SpinLock NULL, so each
 * message's interrupt object has its own lock, and SynchronizeIrql 0, so
 * each runs at its own message's IRQL - which is safe because only message
 * 0 runs the ISR body
 * (hcdMsgIsr) and nothing synchronizes with a message's ISR (the line's
 * KeSynchronizeExecution users run under a line delivery only). On success
 * MsgVersion says what was connected: a message, its table kept; a line
 * Windows fell back to, its interrupt object kept as the line's.
 * IRQL: PASSIVE_LEVEL. Takes no lock of its own; its caller, the start's
 * hcdConnect under the door gate, holds no spin lock, and the ISR may run
 * as soon as IoConnectInterruptEx returns.
 */
static NTSTATUS hcdMsgConnect(PHCD_CONTROLLER hc, PVOID connect,
                              PVOID disconnect)
{
    HCD_IO_CONNECT_PARAMETERS params;
    PHCD_IO_MESSAGE_INFO table;
    NTSTATUS status;
    PUCHAR p;
    ULONG i;

    if (connect == NULL || disconnect == NULL) {
        return STATUS_PROCEDURE_NOT_FOUND;
    }
    p = (PUCHAR)&params;
    for (i = 0; i < sizeof(params); i++) {
        p[i] = 0;
    }
    hc->MsgContext = NULL;
    params.Version = HCD_CONNECT_MESSAGE_BASED;
    params.u.MessageBased.PhysicalDeviceObject = hc->Pdo;
    params.u.MessageBased.ConnectionContext = &hc->MsgContext;
    params.u.MessageBased.MessageServiceRoutine = hcdMsgIsr;
    params.u.MessageBased.ServiceContext = hc;
    params.u.MessageBased.SpinLock = NULL;
    params.u.MessageBased.SynchronizeIrql = 0;
    params.u.MessageBased.FloatingSave = FALSE;
    params.u.MessageBased.FallBackServiceRoutine = hcdIsr;
    status = ((HCD_CONNECT_EX)connect)(&params);
    if (!NT_SUCCESS(status)) {
        hc->MsgContext = NULL;
        return status;
    }
    hc->MsgVersion = params.Version;
    hc->MsgDisconnectEx = disconnect;
    if (params.Version == HCD_CONNECT_MESSAGE_BASED) {
        table = (PHCD_IO_MESSAGE_INFO)hc->MsgContext;
        hc->MsgConnected = (table != NULL) ? table->MessageCount : 0UL;
    } else {
        /* A line Windows fell back to: its object serves the line's
         * KeSynchronizeExecution (record 15 section 4.2), and the release
         * disconnects it through IoDisconnectInterruptEx all the same. */
        hc->Interrupt = (PKINTERRUPT)hc->MsgContext;
        hc->MsgConnected = 0;
    }
    return STATUS_SUCCESS;
}

/* In the qemu flavour the read below covers D0h to DCh, so its lines in
 * the routing registers' trace (hcd_svc.c) carry their own operation code:
 * a read of the whole space, not the switchover's. */
#if defined(XHCI_FLAVOUR_QEMU)
#define HCD_MSG_CAP_READ(hc, config, length)                                \
    HcdSvcConfigReadAs(&(hc)->Core->Hc, (config), 0, (length), HCD_PSW_ACC_SCAN)
#else
#define HCD_MSG_CAP_READ(hc, config, length)                                \
    XhciReadPciConfig(&(hc)->Core->Hc, 0, (config), (length))
#endif

/* Which message capability is enabled, from the first 256 bytes of
 * configuration space (record 15 section 4.3). IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
static ULONG hcdMsgCapability(PHCD_CONTROLLER hc)
{
    UCHAR config[256];
    ULONG i;

    for (i = 0; i < sizeof(config); i++) {
        config[i] = 0;
    }
    if (HCD_MSG_CAP_READ(hc, config, sizeof(config)) != MP_STATUS_SUCCESS) {
        return XHCI_POLL_DELIVERY_MESSAGE;
    }
    return XhciMsiCapRead(config);
}

/* The same for mode 4 (hcd_msg4.c). IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own. */
ULONG HcdCtlMsgCapability(PHCD_CONTROLLER hc)
{
    return hcdMsgCapability(hc);
}

/*
 * Mode 4's routine (design record 15 section 4.5.5), which the seam's
 * trampoline calls: message 0 only; the readiness flag clear - another
 * client's or another member's message, a controller not reachable now -
 * nothing touched; USBSTS all ones (a controller that vanished before
 * any notice) nothing claimed; otherwise the line ISR's body, which
 * claims on USBSTS.EINT. IRQL: the connection's DIRQL.
 * Lock: runs under the connection's own lock, which its caller (the mode 4
 * trampoline) holds; takes no lock of its own.
 */
BOOLEAN HcdCtlMsg4Isr(PHCD_CONTROLLER hc, ULONG messageId)
{
    if (messageId != 0 || !hc->Msg4Ready) {
        return FALSE;
    }
    if (XhciReadOp(&hc->Core->Hc, XHCI_OP_USBSTS) == 0xFFFFFFFFUL) {
        return FALSE;
    }
    return hcdIsr(NULL, hc);
}

/* --------------------------------------------------------------------- */
/* A line another device holds asserted (design record 15 section 4.4)    */
/* --------------------------------------------------------------------- */

/*
 * Any function's configuration header, through the HAL as hcdPirqSlot
 * reads bus 0's: 0 bytes for a bus that does not exist. Reads only.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
static ULONG hcdHeldRead(PVOID context, ULONG bus, ULONG device,
                         ULONG function, PUCHAR buffer, ULONG length)
{
    UNREFERENCED_PARAMETER(context);

    return HalGetBusData(PCIConfiguration, bus,
                         (device & 0x1FUL) | ((function & 0x7UL) << 5),
                         buffer, length);
}

#define HCD_HELD_CONFIRM        4UL
#define HCD_HELD_CONFIRM_MS     10UL

/*
 * Whether the candidate the walk named still holds the line at each of
 * HCD_HELD_CONFIRM reads HCD_HELD_CONFIRM_MS apart: a device some driver
 * services drops its Interrupt Status at once. IRQL: PASSIVE_LEVEL (it
 * sleeps between its reads). Takes no lock of its own and holds no spin lock.
 */
static ULONG hcdHeldConfirm(ULONG irq, ULONG bdf)
{
    UCHAR cfg[XHCI_POLL_HELD_BYTES];
    LARGE_INTEGER due;
    ULONG i;

    for (i = 0; i < HCD_HELD_CONFIRM; i++) {
        HcdRelativeMs(&due, HCD_HELD_CONFIRM_MS);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
        if (hcdHeldRead(NULL, bdf >> 8, (bdf >> 3) & 0x1FUL, bdf & 0x7UL,
                        cfg, XHCI_POLL_HELD_BYTES) < XHCI_POLL_HELD_BYTES ||
            !XhciPollHeldStill(cfg, irq)) {
            return 0;
        }
    }
    return 1;
}

/*
 * Section 4.4 (task 46.6): on 98 SE and ME, a start given an interrupt
 * line names a function seen asserting that line at every read, before
 * anything is connected; diagnostic only - the delivery and the
 * connection are decided without it. The line checked (1 to 15, the IRQ
 * given), the walk, the confirmation of each candidate it names (at most
 * XHCI_POLL_HELD_CANDIDATES), the walk resumed past one not confirmed.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own, and holds no spin lock while it sleeps in
 * hcdHeldConfirm.
 */
static VOID hcdHeldLine(PHCD_CONTROLLER hc)
{
    static const ULONG own[4] = {
        XHCI_PIRQ_CFG_ID, XHCI_PIRQ_CFG_BAR0, XHCI_PIRQ_CFG_BAR1,
        XHCI_PIRQ_CFG_SUBSYSTEM
    };
    XHCI_POLL_HELD_IN in;
    XHCI_POLL_HELD_OUT out;
    PXHCI_EXTENSION ext;
    LARGE_INTEGER began;
    LARGE_INTEGER ended;
    ULONG line;
    ULONG functions;
    ULONG tried;
    ULONG i;

    ext = &hc->Core->Hc;
    if (!RdcuPlatIsVmm() || !hc->HaveInterrupt) {
        return;
    }
    hc->Core->Counters.HeldScan = XHCI_POLL_HELD_FAILED;
    if (!hcdPswRead(hc, 0x3CUL, &line)) {
        XhciLogNote(ext, "intr.held", 0xFFFFFFFFUL);
        return;
    }
    for (i = 0; i < 4; i++) {
        if (!hcdPswRead(hc, own[i], &in.Own[i])) {
            XhciLogNote(ext, "intr.held", 0xFFFFFFFFUL);
            return;
        }
    }
    in.Context = NULL;
    in.Read = hcdHeldRead;
    in.Irq = line & 0xFFUL;
    in.From = 0;
    in.Kind = XHCI_POLL_WALK_HELD;
    in.Irq2 = 0;
    in.OwnClass = 0;
    hc->Core->Counters.HeldIrq = in.Irq;
    if (in.Irq < 1 || in.Irq > 15 ||
        (hc->IntRaw.Count != 0 && hc->IntRaw.Level != in.Irq)) {
        /* No IRQ of the PC's interrupt controllers, or not the one this
         * start was given: no sharing can be read from it. */
        XhciLogNote(ext, "intr.held.line",
                    (hc->IntRaw.Level << 8) | in.Irq);
        return;
    }
    functions = 0;
    tried = 0;
    KeQuerySystemTime(&began);
    for (;;) {
        XhciPollHeldScan(&in, &out);
        functions += out.Functions;
        if (out.Result != XHCI_POLL_HELD_FOUND) {
            break;
        }
        if (hcdHeldConfirm(in.Irq, out.Bdf)) {
            break;
        }
        hc->Core->Counters.HeldCandidates++;
        tried++;
        if (tried >= XHCI_POLL_HELD_CANDIDATES) {
            out.Result = XHCI_POLL_HELD_INCONCLUSIVE;
            break;
        }
        if (out.Bdf >= 0xFFFFUL) {
            out.Result = XHCI_POLL_HELD_NONE;
            break;
        }
        in.From = out.Bdf + 1;
    }
    KeQuerySystemTime(&ended);
    /* The walk's cost in ms, for the legs (section 4.4): the low words'
     * difference, good for spans under seven minutes. */
    XhciLogNote(ext, "intr.held.ms",
                (ended.LowPart - began.LowPart) / 10000UL);
    hc->Core->Counters.HeldScan = out.Result;
    hc->Core->Counters.HeldFunctions = functions;
    if (out.Result != XHCI_POLL_HELD_FOUND) {
        XhciLogNote(ext, "intr.held", out.Result);
        return;
    }
    hc->Core->Counters.HeldBdf = out.Bdf;
    hc->Core->Counters.HeldId = out.Id;
    XhciLogNote(ext, "intr.held", (out.Bdf << 8) | out.Result);
    XhciLogNote(ext, "intr.held.id", out.Id);
}

/*
 * Mode 4's veto of strategy 1, its PCI half (design record 15 section
 * 4.5.3): the walk's SHARING kind - any function but this controller whose
 * Interrupt Pin is 1 to 4, Interrupt Disable clear and Interrupt Line this
 * controller's (its own register, and the raw level of the interrupt this
 * start was given when that differs), through the HAL's reads alone.
 * XHCI_POLL_HELD_NONE when clear; FOUND with *bdf and *id; FAILED when this
 * controller's own words or line could not be read, its line is 0 or 255,
 * or the walk could not run. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
ULONG HcdCtlLineShared(PHCD_CONTROLLER hc, PULONG bdf, PULONG id,
                       PULONG functions)
{
    static const ULONG own[4] = {
        XHCI_PIRQ_CFG_ID, XHCI_PIRQ_CFG_BAR0, XHCI_PIRQ_CFG_BAR1,
        XHCI_PIRQ_CFG_SUBSYSTEM
    };
    XHCI_POLL_HELD_IN in;
    XHCI_POLL_HELD_OUT out;
    ULONG line;
    ULONG i;

    *bdf = 0;
    *id = 0;
    *functions = 0;
    if (!hcdPswRead(hc, 0x3CUL, &line)) {
        return XHCI_POLL_HELD_FAILED;
    }
    for (i = 0; i < 4; i++) {
        if (!hcdPswRead(hc, own[i], &in.Own[i])) {
            return XHCI_POLL_HELD_FAILED;
        }
    }
    in.Context = NULL;
    in.Read = hcdHeldRead;
    in.Irq = line & 0xFFUL;
    in.Irq2 = (hc->IntRaw.Count != 0 && hc->IntRaw.Level != in.Irq &&
               hc->IntRaw.Level < 0xFFUL)
                  ? hc->IntRaw.Level
                  : 0UL;
    in.From = 0;
    in.Kind = XHCI_POLL_WALK_SHARING;
    in.OwnClass = 0;
    XhciLogNote(&hc->Core->Hc, "msg4.line.irq", (in.Irq2 << 8) | in.Irq);
    if (in.Irq == 0 || in.Irq == 0xFFUL) {
        return XHCI_POLL_HELD_FAILED;
    }
    XhciPollHeldScan(&in, &out);
    *functions = out.Functions;
    *bdf = out.Bdf;
    *id = out.Id;
    return out.Result;
}

/*
 * Mode 4's location of the function (design record 15 sections 4.5.3 and
 * 4.5.7, step 3): bus 15:8, device 7:3, function 2:0, 1 when established.
 * On NT the PDO's bus number and address. On 98 SE and ME, where the
 * address is not answered, the match walk: this controller's own first 64
 * bytes through its own configuration route, BAR0 the memory this start
 * was given, then every function through the HAL, exactly one matching
 * (*matches the count), and a bus number the PDO answers agreeing.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
ULONG HcdCtlMsg4Location(PHCD_CONTROLLER hc, PULONG bdf, PULONG matches)
{
    static const ULONG own[4] = {
        XHCI_PIRQ_CFG_ID, XHCI_PIRQ_CFG_BAR0, XHCI_PIRQ_CFG_BAR1,
        XHCI_PIRQ_CFG_SUBSYSTEM
    };
    XHCI_POLL_HELD_IN in;
    XHCI_POLL_HELD_OUT out;
    ULONG bus;
    ULONG address;
    ULONG length;
    ULONG busKnown;
    ULONG i;

    *bdf = 0;
    *matches = 0;
    bus = 0;
    busKnown = NT_SUCCESS(IoGetDeviceProperty(hc->Pdo,
                                              DevicePropertyBusNumber,
                                              sizeof(ULONG), &bus, &length))
                   ? 1UL
                   : 0UL;
    if (RdcuPlatIsNt()) {
        address = 0;
        if (!busKnown ||
            !NT_SUCCESS(IoGetDeviceProperty(hc->Pdo, DevicePropertyAddress,
                                            sizeof(ULONG), &address,
                                            &length))) {
            return 0;
        }
        *bdf = XhciMsg4Bdf(bus, (address >> 16) & 0x1FUL, address & 0x7UL);
        *matches = 1;
        return 1;
    }
    for (i = 0; i < 4; i++) {
        if (!hcdPswRead(hc, own[i], &in.Own[i])) {
            return 0;
        }
    }
    if (!hcdPswRead(hc, 0x08UL, &in.OwnClass) ||
        (in.Own[1] & 0xFFFFFFF0UL) != hc->BarRaw.LowPart) {
        return 0;
    }
    in.Context = NULL;
    in.Read = hcdHeldRead;
    in.Irq = 0;
    in.Irq2 = 0;
    in.From = 0;
    in.Kind = XHCI_POLL_WALK_MATCH;
    XhciPollHeldScan(&in, &out);
    *matches = out.Matches;
    XhciLogNote(&hc->Core->Hc, "msg4.match", (out.Functions << 16) |
                                            (out.Matches << 8) | out.Result);
    if (out.Result != XHCI_POLL_HELD_FOUND ||
        (busKnown && bus != ((out.Bdf >> 8) & 0xFFUL))) {
        return 0;
    }
    *bdf = out.Bdf;
    return 1;
}

/* HOSTCTL can report a newer WDM version. Use the NT version/host
 * detection from DriverEntry to identify the platforms that own PCI
 * Command here. IRQL: any. No lock required or taken. */
static ULONG hcdBmeHost(VOID)
{
#if defined(_M_IX86)
    return RdcuPlatIsVmm() || HcdPoolLegacyNt();
#else
    return 0;
#endif
}

#if defined(_M_IX86)
/* IRQL: any. No lock taken. Save the interrupted user's flags. */
static ULONG hcdPciMask(VOID)
{
    ULONG flags;

    __asm {
        pushfd
        pop eax
        mov flags, eax
        cli
    }
    return flags;
}

/* IRQL: any, interrupts off on entry. No lock taken. */
static VOID hcdPciUnmask(ULONG flags)
{
    __asm {
        mov eax, flags
        push eax
        popfd
    }
}

/* IRQL: any, interrupts held off on one processor. No lock taken. */
static ULONG hcdPciIn32(USHORT port)
{
    ULONG value;

    __asm {
        mov dx, port
        in eax, dx
        mov value, eax
    }
    return value;
}

/* IRQL: any, interrupts held off on one processor. No lock taken. */
static VOID hcdPciOut32(USHORT port, ULONG value)
{
    __asm {
        mov dx, port
        mov eax, value
        out dx, eax
    }
}

/* IRQL: any, interrupts held off on one processor. No lock taken. */
static VOID hcdPciOut16(USHORT port, USHORT value)
{
    __asm {
        mov dx, port
        mov ax, value
        out dx, ax
    }
}

/* A rejected address leaves CFCh pointing at the previous dword.
 * IRQL: PASSIVE_LEVEL, interrupts held off on one processor. No lock. */
static ULONG hcdPciSelect(ULONG address)
{
    hcdPciOut32(0xCF8, address);
    return hcdPciIn32(0xCF8) == address;
}

/* PCI Local Bus 3.0, sections 6.2.1 and 6.2.4, and PCI-to-PCI
 * Bridge Architecture 1.2, section 3.2. The bus numbers distinguish
 * otherwise identical ports. Revision and secondary latency can differ.
 * IRQL: PASSIVE_LEVEL, interrupts held off on one processor. No lock. */
static ULONG hcdBridgeIdentity(ULONG address, const UCHAR *cfg)
{
    ULONG value;

    if (!hcdPciSelect(address)) {
        return 2;
    }
    value = (ULONG)cfg[0] | ((ULONG)cfg[1] << 8) |
            ((ULONG)cfg[2] << 16) | ((ULONG)cfg[3] << 24);
    if (hcdPciIn32(0xCFC) != value) {
        return 3;
    }
    if (!hcdPciSelect(address | 0x08)) {
        return 2;
    }
    value = ((ULONG)cfg[9] << 8) | ((ULONG)cfg[10] << 16) |
            ((ULONG)cfg[11] << 24);
    if ((hcdPciIn32(0xCFC) & 0xFFFFFF00UL) != value) {
        return 3;
    }
    if (!hcdPciSelect(address | 0x0C)) {
        return 2;
    }
    if (((hcdPciIn32(0xCFC) >> 16) & 0xFF) != cfg[0x0E]) {
        return 3;
    }
    if (!hcdPciSelect(address | 0x18)) {
        return 2;
    }
    value = (ULONG)cfg[0x18] | ((ULONG)cfg[0x19] << 8) |
            ((ULONG)cfg[0x1A] << 16);
    return (hcdPciIn32(0xCFC) & 0xFFFFFFUL) == value ? 0 : 3;
}
#endif

/* Design record 0271, section 4.1: configuration mechanism 1. Keep the
 * address and data cycles together so an interrupted HAL access can
 * finish with its own address. IRQL: PASSIVE_LEVEL on one processor.
 * No spin lock held or taken. */
static ULONG hcdBridgeMaster(ULONG bdf, const UCHAR *cfg, PULONG command)
{
#if defined(_M_IX86)
    ULONG flags;
    ULONG saved;
    ULONG address;
    ULONG after;
    ULONG reason;

    address = 0x80000000UL | (bdf << 8);
    flags = hcdPciMask();
    saved = hcdPciIn32(0xCF8);
    reason = hcdBridgeIdentity(address, cfg);
    if (reason != 0) {
        goto restore;
    }
    if (!hcdPciSelect(address | XHCI_PCI_COMMAND)) {
        reason = 2;
        goto restore;
    }
    *command = hcdPciIn32(0xCFC) & 0xFFFF;
    if (*command == 0xFFFF || (*command & XHCI_PCI_COMMAND_MSE) == 0) {
        reason = 4;
        goto restore;
    }
    if ((*command & XHCI_PCI_COMMAND_BME) == 0) {
        if (!hcdPciSelect(address | XHCI_PCI_COMMAND)) {
            reason = 2;
            goto restore;
        }
        /* PCI Local Bus 3.0, sections 6.2.2 and 6.2.3: Status is
         * adjacent to Command and has write-one-to-clear bits. */
        hcdPciOut16(0xCFC, (USHORT)(*command | XHCI_PCI_COMMAND_BME));
        if (!hcdPciSelect(address | XHCI_PCI_COMMAND)) {
            reason = 2;
            goto restore;
        }
        after = hcdPciIn32(0xCFC) & 0xFFFF;
        reason = hcdBridgeIdentity(address, cfg);
        if (reason != 2) {
            if (after == 0xFFFF || (after & XHCI_PCI_COMMAND_MSE) == 0) {
                reason = 4;
            } else if (reason == 0 && (after & XHCI_PCI_COMMAND_BME) == 0) {
                reason = 5;
            }
        }
        if (reason != 0) {
            *command = after;
        }
    }

restore:
    hcdPciOut32(0xCF8, saved);
    hcdPciUnmask(flags);
    return reason;
#else
    (VOID)bdf;
    (VOID)cfg;
    (VOID)command;
    return 2;
#endif
}

/* Another processor could be between the HAL's address and data accesses.
 * IRQL: PASSIVE_LEVEL. The caller holds the door or power gate and no
 * spin lock. Takes no spin lock itself. */
static ULONG hcdOneProcessor(PHCD_CONTROLLER hc)
{
    typedef ULONG (NTAPI *HCD_QUERY_ACTIVE_PROCESSORS)(VOID);
    HCD_QUERY_ACTIVE_PROCESSORS query;

    if (RdcuPlatIsVmm()) {
        return 1;
    }
    query = (HCD_QUERY_ACTIVE_PROCESSORS)HcdMsgNtFindRoutine(
        hc, L"KeQueryActiveProcessors");
    return query != NULL && query() == 1;
}

/* PCI Local Bus 3.0, section 6.2.2. IRQL: any. No lock taken. */
static ULONG hcdBridgeCommand(const UCHAR *cfg)
{
    return (ULONG)cfg[XHCI_PCI_COMMAND] |
           ((ULONG)cfg[XHCI_PCI_COMMAND + 1] << 8);
}

/* Walk from bus 0 so unrelated bridges cannot veto this controller.
 * Verify the whole route before any bridge is opened.
 * IRQL: PASSIVE_LEVEL. The door or power gate is held, no spin lock. */
static NTSTATUS hcdBmeBridges(PHCD_CONTROLLER hc, ULONG target, ULONG verify,
                              PULONG refused)
{
    UCHAR cfg[0x1B];
    UCHAR match[0x1B];
    HCD_BME_HOP *hop;
    ULONG bus;
    ULONG limit;
    ULONG slot;
    ULONG advance;
    ULONG count;
    ULONG index;
    ULONG length;
    ULONG command;
    ULONG expectedCommand;
    ULONG bdf;
    ULONG matchBdf;

    bus = index = 0;
    limit = 0xFF;
    while (bus != target) {
        hop = index < sizeof(hc->BmeRoute) / sizeof(hc->BmeRoute[0]) ?
              &hc->BmeRoute[index] : NULL;
        count = matchBdf = 0;
        expectedCommand = verify ? hcdBridgeCommand(hop->Header) : 0;
        for (slot = 0; slot < 256; slot += advance) {
            advance = 1;
            /* PCI-to-PCI Bridge Architecture 1.2, section 3.2: class
             * 0604 and type 1, with the three bus numbers at 18h. */
            length = hcdHeldRead(NULL, bus, slot >> 3, slot & 7, cfg,
                                 sizeof(cfg));
            bdf = (bus << 8) | slot;
            if (length < XHCI_PCI_COMMAND + 2 ||
                (cfg[0] == 0xFF && cfg[1] == 0xFF)) {
                if ((slot & 7) == 0) {
                    advance = 8;
                }
                continue;
            }
            if (verify && bdf == hop->Bdf) {
                expectedCommand = hcdBridgeCommand(cfg);
            }
            if (length < sizeof(cfg)) {
                if ((slot & 7) == 0) {
                    advance = 8;
                }
                continue;
            }
            /* PCI Local Bus 3.0, section 6.2.4: do not treat an alias of
             * function 0 as another bridge on a single-function slot. */
            if ((slot & 7) == 0 && (cfg[0x0E] & 0x80) == 0) {
                advance = 8;
            }
            if (cfg[0x0B] != 6 || cfg[0x0A] != 4 ||
                (cfg[0x0E] & 0x7F) != 1 || cfg[0x18] != bus ||
                cfg[0x19] <= bus || cfg[0x19] > target ||
                cfg[0x1A] < target || cfg[0x1A] > limit) {
                continue;
            }
            count++;
            matchBdf = bdf;
            RtlCopyMemory(match, cfg, sizeof(match));
        }
        if (verify && (count != 1 || matchBdf != hop->Bdf ||
            match[0] != hop->Header[0] || match[1] != hop->Header[1] ||
            match[2] != hop->Header[2] || match[3] != hop->Header[3] ||
            match[9] != hop->Header[9] || match[10] != hop->Header[10] ||
            match[11] != hop->Header[11] || match[0x0E] != hop->Header[0x0E] ||
            match[0x18] != hop->Header[0x18] || match[0x19] != hop->Header[0x19] ||
            match[0x1A] != hop->Header[0x1A])) {
            *refused = (hop->Bdf << 16) | expectedCommand;
            hc->BmeFailed = (hop->Bdf << 16) | 3;
            return STATUS_DEVICE_CONFIGURATION_ERROR;
        }
        if (count != 1) {
            return *refused != 0 ? STATUS_DEVICE_CONFIGURATION_ERROR
                                 : STATUS_NOT_FOUND;
        }
        command = hcdBridgeCommand(match);
        if (command == 0xFFFF || (command & XHCI_PCI_COMMAND_MSE) == 0) {
            *refused = (matchBdf << 16) | command;
            if (verify) {
                hc->BmeFailed = (matchBdf << 16) | 4;
            }
            return STATUS_DEVICE_CONFIGURATION_ERROR;
        }
        if (!verify && *refused == 0 && (command & XHCI_PCI_COMMAND_BME) == 0) {
            *refused = (matchBdf << 16) | command;
        }
        if (hop != NULL) {
            if (verify) {
                /* Keep the first identity and the latest usable Command. */
                hop->Header[XHCI_PCI_COMMAND] = match[XHCI_PCI_COMMAND];
                hop->Header[XHCI_PCI_COMMAND + 1] = match[XHCI_PCI_COMMAND + 1];
            } else {
                hop->Bdf = matchBdf;
                RtlCopyMemory(hop->Header, match, sizeof(hop->Header));
            }
        }
        index++;
        bus = match[0x19];
        limit = match[0x1A];
    }
    if (!verify) {
        hc->BmeHopCount = index;
    }
    return STATUS_SUCCESS;
}

/* Each port access must still prove the saved identity because the link
 * can change after the second walk. IRQL: PASSIVE_LEVEL. The door or
 * power gate is held, no spin lock. Briefly disables interrupts. */
static NTSTATUS hcdBmeRepair(PHCD_CONTROLLER hc, PULONG refused)
{
    const HCD_BME_HOP *hop;
    ULONG i;
    ULONG command;
    ULONG reason;
    ULONG note;

    for (i = 0; i < hc->BmeHopCount; ++i) {
        hop = &hc->BmeRoute[i];
        command = hcdBridgeCommand(hop->Header);
        if ((command & XHCI_PCI_COMMAND_BME) != 0) {
            continue;
        }
        reason = hcdBridgeMaster(hop->Bdf, hop->Header, &command);
        note = (hop->Bdf << 16) | command;
        if (reason != 0) {
            *refused = note;
            hc->BmeFailed = (hop->Bdf << 16) | reason;
            return STATUS_DEVICE_CONFIGURATION_ERROR;
        }
        if ((command & XHCI_PCI_COMMAND_BME) == 0) {
            if (hc->BmeSetCount < sizeof(hc->BmeSet) / sizeof(hc->BmeSet[0])) {
                hc->BmeSet[hc->BmeSetCount++] = note;
            }
            XHCI_DBG_VALUE("pci.bridge.master.set", note);
        }
    }
    *refused = 0;
    return STATUS_SUCCESS;
}

/* Opening an upstream bridge must leave any stale endpoint DMA fenced
 * until the core's halt proof. PCI Local Bus 3.0, section 6.2.2.
 * IRQL: PASSIVE_LEVEL. Door or power gate held, no spin lock. */
static ULONG hcdBmeFence(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    USHORT command;
    USHORT clear;

    ext = &hc->Core->Hc;
    if (XhciReadPciConfig(ext, XHCI_PCI_COMMAND, &command, sizeof(command)) !=
        MP_STATUS_SUCCESS || command == 0xFFFF) {
        return 0;
    }
    hc->BmeFence = command;
    hc->BmeFenceValid = 1;
    XHCI_DBG_VALUE("pci.bridge.master.fence", command);
    if ((command & XHCI_PCI_COMMAND_BME) == 0) {
        return 1;
    }
    clear = (USHORT)(command & ~XHCI_PCI_COMMAND_BME);
    return XhciWritePciConfig(ext, XHCI_PCI_COMMAND, &clear, sizeof(clear)) ==
               MP_STATUS_SUCCESS &&
           XhciReadPciConfig(ext, XHCI_PCI_COMMAND, &command, sizeof(command)) ==
               MP_STATUS_SUCCESS &&
           command != 0xFFFF && (command & XHCI_PCI_COMMAND_BME) == 0;
}

/* Re-read the route on D0 since firmware can change it across sleep.
 * With no proven location or route, let the core prove the controller's
 * own Command. IRQL: PASSIVE_LEVEL. Start holds the door gate, resume
 * holds the power gate. Neither caller holds a spin lock. */
NTSTATUS HcdBmeCheck(PHCD_CONTROLLER hc, PULONG refused, HCD_BME_MODE mode)
{
    ULONG bdf;
    ULONG matches;
    NTSTATUS status;

    *refused = 0;
    hc->BmeNote = NULL;
    hc->BmeNoteValue = 0;
    hc->BmeFence = 0;
    hc->BmeFenceValid = 0;
    hc->BmeSetCount = 0;
    hc->BmeFailed = 0;
    hc->BmeBlocked = 0;
    hc->BmeHopCount = 0;
    if (!hc->RestoreBme) {
        return STATUS_SUCCESS;
    }
    if (!HcdCtlMsg4Location(hc, &bdf, &matches)) {
        hc->BmeNote = "pci.bridge.location.unknown";
        hc->BmeNoteValue = matches;
        XHCI_DBG_VALUE("pci.bridge.location.unknown", matches);
        return STATUS_SUCCESS;
    }
    status = hcdBmeBridges(hc, bdf >> 8, 0, refused);
    if (status == STATUS_NOT_FOUND) {
        hc->BmeNote = "pci.bridge.route.unknown";
        hc->BmeNoteValue = bdf;
        XHCI_DBG_VALUE("pci.bridge.route.unknown", bdf);
        return STATUS_SUCCESS;
    }
    if (NT_SUCCESS(status) && *refused != 0) {
        status = STATUS_DEVICE_CONFIGURATION_ERROR;
        if (mode != HcdBmeRefuse) {
            if (hc->BmeHopCount > sizeof(hc->BmeRoute) / sizeof(hc->BmeRoute[0])) {
                hc->BmeFailed = (*refused & 0xFFFF0000UL) | 7;
            } else if (!hcdOneProcessor(hc)) {
                hc->BmeFailed = (*refused & 0xFFFF0000UL) | 1;
                if (mode == HcdBmeRepairOrContinue) {
                    /* A start may try a known route without risking
                     * another processor's configuration port access. */
                    hc->BmeBlocked = *refused;
                    *refused = 0;
                    status = STATUS_SUCCESS;
                }
            } else if (!hcdBmeFence(hc)) {
                hc->BmeFailed = (*refused & 0xFFFF0000UL) | 6;
            } else {
                status = hcdBmeBridges(hc, bdf >> 8, 1, refused);
                if (NT_SUCCESS(status)) {
                    status = hcdBmeRepair(hc, refused);
                }
            }
        }
    }
    if (hc->BmeFailed != 0) {
        XHCI_DBG_VALUE("pci.bridge.master.failed", hc->BmeFailed);
    }
    if (!NT_SUCCESS(status)) {
        hc->BmeNote = "pci.bridge.command.refused";
        hc->BmeNoteValue = *refused;
        XHCI_DBG_VALUE("pci.bridge.command.refused", *refused);
    }
    return status;
}

/* IRQL: any with the door or power gate held. Reads host state only. */
static ULONG hcdBmeNotesPending(PHCD_CONTROLLER hc)
{
    return hc->BmeSetCount || hc->BmeFenceValid || hc->BmeFailed ||
           hc->BmeNote != NULL;
}

/* Start can replay these after the core resets its log. IRQL:
 * PASSIVE_LEVEL. Door or power gate held, no spin lock on entry. The
 * log briefly takes the controller lock. */
VOID HcdBmeNotes(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    ULONG i;

    ext = &hc->Core->Hc;
    if (hc->BmeFenceValid) {
        XhciLogNote(ext, "pci.bridge.master.fence", hc->BmeFence);
    }
    for (i = 0; i < hc->BmeSetCount; ++i) {
        XhciLogNote(ext, "pci.bridge.master.set", hc->BmeSet[i]);
    }
    if (hc->BmeFailed != 0) {
        XhciLogNote(ext, "pci.bridge.master.failed", hc->BmeFailed);
    }
    if (hc->BmeNote != NULL) {
        XhciLogNote(ext, hc->BmeNote, hc->BmeNoteValue);
    }
}

/* IRQL: PASSIVE_LEVEL. The start holds the door gate and no spin lock.
 * Takes no lock. */
static NTSTATUS hcdBmeStart(PHCD_CONTROLLER hc)
{
    USHORT command;
    NTSTATUS status;

    /* MSI needs BME. Native MSI uses the Windows PCI stack, and mode 4
     * can also use msi4nt on NT 3.x/4.0 under HOSTCTL. Give the grant
     * only for line or poll delivery. The core alone may set BME, after
     * halt and reset and before programming the event ring. */
    hc->RestoreBme = hcdBmeHost() &&
        (hc->PollDelivery == XHCI_POLL_DELIVERY_LINE ||
         hc->PollDelivery == XHCI_POLL_DELIVERY_POLL);
    status = HcdBmeCheck(hc, &hc->SfrDetail2, HcdBmeRepairOrContinue);
    if (hc->RestoreBme) {
        return status;
    }
    /* On Windows 2000 and later the PCI bus driver owns BME. The core's
     * normal gate still decides what a clear bit means there. */
    command = 0xFFFF;
    if (!hcdBmeHost() &&
        XhciReadPciConfig(&hc->Core->Hc, XHCI_PCI_COMMAND, &command,
                          sizeof(command)) == MP_STATUS_SUCCESS &&
        command != 0xFFFF && (command & XHCI_PCI_COMMAND_BME) == 0) {
        hc->BmeNote = "pci.command.bme.clear";
        hc->BmeNoteValue = command;
        XHCI_DBG_VALUE("pci.command.bme.clear", command);
    }
    return STATUS_SUCCESS;
}

/* The connect changes the delivery before the core clears the first log
 * ring. Repeat the cause in the ring the contract leaves for the Tree.
 * IRQL: PASSIVE_LEVEL. Start holds the door gate, no spin lock. The
 * log briefly takes the controller lock. */
static VOID hcdLogLineFallback(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;

    ext = &hc->Core->Hc;
    XhciLogNote(ext, "intr.line.connect.status", (ULONG)hc->LineConnectStatus);
    XhciLogNote(ext, "intr.delivery", hc->PollDelivery);
    XhciLogNote(ext, "intr.reason", hc->PollReason);
}

/*
 * The connection for the delivery settled at start (design record 15
 * section 4): the line through IoConnectInterrupt, nothing for a poll, and
 * a message through the seam, hcdMsgConnect. A message connection's
 * failure turns the delivery to a poll ("message not connected") before
 * anything else reads it; a line Windows fell back to is a line delivery
 * with the reason "automatic". Under mode 3 either is a refusal (record 15
 * revision 7): the delivery none, "forced message, not connected", and
 * STATUS_DEVICE_CONFIGURATION_ERROR, whatever was connected left for the
 * caller's release to disconnect. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own; the ISR may run as soon as IoConnectInterrupt
 * returns.
 */
static NTSTATUS hcdConnect(PHCD_CONTROLLER hc)
{
    NTSTATUS status;

    /* Task 49.24: mode 4's message is msi4nt's (hcd_msg4.c, record 15
     * section 4.5); its refusal leaves the delivery none. */
    if (hc->PollInput.EffectiveMode == XHCI_POLL_MODE_MSG4 &&
        hc->PollDelivery == XHCI_POLL_DELIVERY_MESSAGE) {
        return HcdMsg4Connect(hc);
    }
    if (hc->PollDelivery == XHCI_POLL_DELIVERY_LINE) {
#if defined(XHCI_FLAVOUR_QEMU)
        status = hc->QemuLineConnFail
                     ? STATUS_UNSUCCESSFUL
                     : IoConnectInterrupt(&hc->Interrupt, hcdIsr, hc, NULL,
                                          hc->IntVector, hc->IntIrql,
                                          hc->IntIrql, hc->IntMode,
                                          hc->IntShared, hc->IntAffinity,
                                          FALSE);
#else
        status = IoConnectInterrupt(&hc->Interrupt, hcdIsr, hc, NULL,
                                    hc->IntVector, hc->IntIrql, hc->IntIrql,
                                    hc->IntMode, hc->IntShared,
                                    hc->IntAffinity, FALSE);
#endif
        /* Automatic delivery polls before the core opens its poller so
         * nothing watches a line that never connected. Forced line
         * delivery keeps the connection failure. */
        if (!NT_SUCCESS(status) &&
            hc->PollInput.EffectiveMode == XHCI_POLL_MODE_AUTO) {
            hc->LineConnectStatus = status;
            hc->Interrupt = NULL;
            hc->PollDelivery = XHCI_POLL_DELIVERY_POLL;
            hc->PollReason = XHCI_POLL_R_AUTO_LINE_NOT_CONNECTED;
            hc->Core->Counters.IntrDelivery = hc->PollDelivery;
            hc->Core->Counters.IntrReason = hc->PollReason;
            hcdLogLineFallback(hc);
            return STATUS_SUCCESS;
        }
        return status;
    }
    if (hc->PollDelivery != XHCI_POLL_DELIVERY_MESSAGE) {
        return STATUS_SUCCESS;
    }
#if defined(XHCI_FLAVOUR_QEMU)
    status = hc->QemuMsgFail
                 ? STATUS_UNSUCCESSFUL
                 : hcdMsgConnect(hc, hc->MsgConnectEx, hc->MsgDisconnectEx);
#else
    status = hcdMsgConnect(hc, hc->MsgConnectEx, hc->MsgDisconnectEx);
#endif
    hc->MsgConnectStatus = status;
    hc->PollDelivery = XhciPollConnected(
        hc->PollInput.EffectiveMode, NT_SUCCESS(status) ? 1UL : 0UL,
        (NT_SUCCESS(status) && hc->MsgVersion != HCD_CONNECT_MESSAGE_BASED)
            ? 1UL
            : 0UL,
        &hc->PollReason);
    if (hc->PollDelivery == XHCI_POLL_DELIVERY_MESSAGE) {
        hc->MsgCapability = hcdMsgCapability(hc);
        hc->PollDelivery = hc->MsgCapability;
    }
    hc->Core->Counters.IntrDelivery = hc->PollDelivery;
    hc->Core->Counters.IntrReason = hc->PollReason;
    HcdMsiCountersStart(hc);
    HcdMsiTraceLife(hc, HCD_MSI_LIFE_CONNECT, hc->MsgVersion, (ULONG)status);
    XhciLogNote(&hc->Core->Hc, "msi.connect.status", (ULONG)status);
    XhciLogNote(&hc->Core->Hc, "msi.connect.version", hc->MsgVersion);
    XhciLogNote(&hc->Core->Hc, "msi.connected", hc->MsgConnected);
    XhciLogNote(&hc->Core->Hc, "intr.delivery", hc->PollDelivery);
    XhciLogNote(&hc->Core->Hc, "intr.reason", hc->PollReason);
    if (hc->PollDelivery == XHCI_POLL_DELIVERY_NONE) {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }
    return STATUS_SUCCESS;
}

/* IsrDpc's arguments identify a re-arm peek when argument 1 is this
 * marker and argument 2 is NULL. A measured ISR can pass both words. */
#define HCD_DRAIN_FROM_PEEK ((PVOID)(ULONG_PTR)1)

#define HCD_DEFER_RUN   1UL
#define HCD_DEFER_JUDGE 2UL
#define HCD_DEFER_PEEK  4UL

static VOID hcdRearmPeek(PHCD_CONTROLLER hc);
static VOID hcdCtlDeferredRun(PHCD_CONTROLLER hc, ULONG Work, PULONG Events);

/* IRQL: DISPATCH_LEVEL. The event drain, with the interrupter re-armed as
 * usbport's InterruptDpc(ext, TRUE) asked. A port change wakes the thread,
 * which owns the ports from task 26-A.3.
 * Lock: no spin lock held on entry; the controller lock is taken
 * inside the brake and the deferred gate's post-drain work. DeferLock is
 * taken inside HcdCtlDeferredRun and the cancel signalling. Neither lock
 * is held across the contract's deferred entry. */
static VOID NTAPI hcdIsrDpc(PKDPC Dpc, PVOID Context, PVOID Arg1, PVOID Arg2)
{
    PHCD_CONTROLLER hc;
    ULONG work;
    LONG interruptOwed;
    KIRQL oldIrql;
    ULONG events;
    PULONG measuredEvents;
    XHCI_XSTAT_STAMP isr, dpc;

    UNREFERENCED_PARAMETER(Dpc);

    hc = (PHCD_CONTROLLER)Context;
    measuredEvents = NULL;
    if (hc->PerfEnabled && Arg2 != NULL) {
        HcdTscStamp(&dpc);
        events = 0;
        measuredEvents = &events;
    }
    interruptOwed = InterlockedExchange((PLONG)&hc->InterruptOwed, 0);
    /* Mode 4's brake of strategy 1, latched before the drain (record 15
     * section 4.5.6); nothing unless the routine tripped it. */
    HcdMsg4DpcBrake(hc);
    /* A work wake asked above DISPATCH_LEVEL (HcdThreadWakeRaised): the
     * word was set before this DPC was queued, so a wake asked while it was
     * already queued is seen here, and one asked after this exchange queues
     * it again. Setting the event once the core is closed only wakes a
     * thread that has ended or is leaving. */
    if (InterlockedExchange((PLONG)&hc->WakeOwed, 0) != 0) {
        HcdThreadWake(hc);
    }
    /* The cancel word's events owed by a set above DISPATCH_LEVEL
     * (HcdCancelRaised), the same way: before the closed test, so that a
     * DPC this count holds signals them whatever it finds. */
    if (InterlockedExchange((PLONG)&hc->CancelOwed, 0) != 0) {
        HcdCancelSignal(hc);
    }
    /* Nothing once the core is closed (rdc-usb-core record 0039, section
     * 3.3: the deferred entry returns at once from its close). */
    if (!hc->DpcClosed && !hc->Core->CtlClosed) {
        /* The contract's deferred entry through this driver's gate (design
         * record 0060, section 4; question 1408): the event drain, the
         * staging pass, completion pass and, only while the core holds a
         * transfer, its kept notice, then the logical timers (the adapter;
         * its record 0067 runs a pass a work path asks at once there, this
         * host stating RDCU_CAP_PASS_AT_ONCE). A port's change wakes the
         * thread from inside it (RdcuSvcWakeWork). Mode 4's bar on the
         * interrupter's re-enable is not the adapter's: the drain re-arms
         * under a message as under a line (step W6, rdcu_hcd_msg4.c). */
        work = HCD_DEFER_JUDGE;
        /* The poller peeks in the deferred entry. For interrupt delivery,
         * only an interrupt can ask for the re-arm peek. */
        if (interruptOwed != 0 && (Arg1 != HCD_DRAIN_FROM_PEEK || Arg2 != NULL)) {
            work |= HCD_DEFER_PEEK;
        }
        hcdCtlDeferredRun(hc, work, measuredEvents);
    }
    if (measuredEvents != NULL) {
        KeAcquireSpinLock(&hc->XferLock, &oldIrql);
        HcdPerfSample(&hc->PerfStages.Events, events);
        HcdPerfUnpackIsr(&isr, (ULONG)(ULONG_PTR)Arg1, (ULONG)(ULONG_PTR)Arg2,
                         &dpc);
        HcdPerfMeasure(&hc->PerfStages.IsrDpc, &hc->PerfStages.Discarded,
                       &hc->PerfStages.Crossed, &isr, &dpc);
        KeReleaseSpinLock(&hc->XferLock, oldIrql);
    }
    (VOID)InterlockedDecrement((PLONG)&hc->DpcsInFlight);
}

/*
 * The deferred gate (design record 0060, section 4; question 1408): every
 * DPC that runs the contract's deferred entry comes through here, so that
 * RdcuCtlDeferred is never nested in itself for the controller
 * (rdcuhost.h, the contexts) although the ISR's DPC and the timers' DPC may
 * run at once on two processors. Under DeferLock a running word and a
 * mask of work asked meanwhile. A caller that finds a run in progress
 * hands its work to the owner and returns. The owner drains before it
 * judges mode 4 or peeks and keeps the gate through both. A timer caller
 * passes zero for Work. IRQL: DISPATCH_LEVEL; no spin lock held on entry.
 * Takes DeferLock to pass work and the controller lock for post-drain
 * work, never either lock across the deferred entry.
 */
static VOID hcdCtlDeferredRun(PHCD_CONTROLLER hc, ULONG Work, PULONG Events)
{
    KIRQL oldIrql;
    ULONG lost, before;
    ULONG *transferEvents;

    Work |= HCD_DEFER_RUN;
    KeAcquireSpinLock(&hc->DeferLock, &oldIrql);
    if (hc->DeferRunning) {
        hc->DeferOwed |= Work;
        KeReleaseSpinLock(&hc->DeferLock, oldIrql);
        return;
    }
    hc->DeferRunning = 1;
    KeReleaseSpinLock(&hc->DeferLock, oldIrql);
    if (Events != NULL) {
        transferEvents = &hc->Core->Hc.EventCounts[
            XHCI_EVENT_TYPE_INDEX(XHCI_TRB_TYPE_TRANSFER_EVENT)];
        before = *transferEvents;
    }
    for (;;) {
        RdcuCtlDeferred(hc->Ctl);
        /* Mode 4's judge counts ISR-DPC drains that took events with no
         * claimed interrupt (section 4.5.6). */
        if ((Work & HCD_DEFER_JUDGE) != 0 && HcdMsg4Live(hc)) {
            XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
            HcdMsg4DrainLocked(hc->Core, &lost);
            XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
        }
        if ((Work & HCD_DEFER_PEEK) != 0 &&
            hc->Core->Hc.EventDelivery != XHCI_POLL_DELIVERY_POLL) {
            hcdRearmPeek(hc);
        }
        KeAcquireSpinLock(&hc->DeferLock, &oldIrql);
        Work = hc->DeferOwed;
        if (Work == 0) {
            if (Events != NULL) {
                *Events = *transferEvents - before;
            }
            hc->DeferRunning = 0;
            KeReleaseSpinLock(&hc->DeferLock, oldIrql);
            return;
        }
        hc->DeferOwed = 0;
        KeReleaseSpinLock(&hc->DeferLock, oldIrql);
    }
}

/* IRQL: DISPATCH_LEVEL; no spin lock held. Takes the deferred gate's locks. */
VOID HcdCtlDeferredRun(PHCD_CONTROLLER hc, ULONG Work)
{
    hcdCtlDeferredRun(hc, Work, NULL);
}

/* --------------------------------------------------------------------- */
/* The controller thread                                                  */
/* --------------------------------------------------------------------- */

/* The objects start and stop reuse, initialised once so a start that fails
 * early can run the same release as a stop. IRQL: PASSIVE_LEVEL (AddDevice).
 * No spin lock held on entry. It initializes the spin locks (ControllerLock,
 * PdoListLock, the injection layer's) and the events, before any other path
 * can reach the controller; callees briefly take TimerTableLock (the initial
 * timer table's close) and DeferLock (the event set of EnumDetachDone). */
VOID HcdControllerInitObjects(PHCD_CONTROLLER hc)
{
    KeInitializeSpinLock(&hc->ControllerLock);
    KeInitializeSpinLock(&hc->PdoListLock);
    /* Design record 0060, step W3: the deferred gate and the cancel word,
     * clear until a stop's or a removal's (RdcuSvcWaitCancel); DeferLock
     * itself made at AddDevice before the contract's create. */
    hc->DeferRunning = 0;
    hc->DeferOwed = 0;
    HcdCancelInit(hc);
    HcdAcpiInit(hc);
    HcdTimersInit(hc);
    HcdDmaInitObjects(hc);
    KeInitializeDpc(&hc->IsrDpc, hcdIsrDpc, hc);
    HcdPollInitObjects(hc);
    HcdTmrInitObjects(hc);
    hc->DpcsInFlight = 0;
    hc->DpcClosed = 1;
    KeInitializeEvent(&hc->WorkEvent, SynchronizationEvent, FALSE);
    RdcuSvcEventInit((RDCU_HOST *)hc, &hc->Core->CmdDoneEvent, RDCU_EVENT_SYNCHRONIZATION);
    KeInitializeEvent(&hc->PowerGate, SynchronizationEvent, TRUE);
    hc->PowerGateLeaves = 0;
    RdcuSvcEventInit((RDCU_HOST *)hc, &hc->Core->XferDoneEvent, RDCU_EVENT_NOTIFICATION);
    RdcuSvcEventInit((RDCU_HOST *)hc, &hc->Core->EnumDetachDone, RDCU_EVENT_NOTIFICATION);
    RdcuSvcEventSet((RDCU_HOST *)hc, &hc->Core->EnumDetachDone);
    KeInitializeEvent(&hc->DoorGate, SynchronizationEvent, TRUE);
    hc->DoorBusyKnown = 0;
    hc->DoorBusyLeaves = 0;
    HcdDoorQueueInit(hc);
    /* Task 38.10: the shutdown's log flush (hcd_quirk.c). */
    KeInitializeEvent(&hc->ShutFlushDone, NotificationEvent, FALSE);
    hc->ShutFlushWanted = 0;
    hc->ShutFlushAcked = 0;
    hc->ShutFlushSink = 0;
    /* Task 36.3: the routing record's unread marks, not zeros, before
     * any start (a zero Mode would read as value 0). */
    XhciPirqReset(&hc->Pirq);
    XhciDeadlineInit(&hc->Core->LinkRecoverTimer);
#if defined(XHCI_FLAVOUR_QEMU)
    KeInitializeSpinLock(&hc->InjLock);
    /* Record 17 section 4.15.16 E: the exercise IDLE from the first. */
    XhciInjQsStart(&hc->InjQs);
    hc->InjQs.Busy = 0;
    KeInitializeEvent(&hc->InjQsIdle, NotificationEvent, TRUE);
#endif
}

/*
 * The power gate: a synchronization event used as a mutex - KeInitializeMutex
 * has no allowlist row - held by the in-place recovery and by every path that
 * suspends or resumes the controller, so the two never interleave on two
 * processors. Entry past a bounded run of unsatisfied waits is recorded,
 * not refused (HcdWaitEvent). IRQL: PASSIVE_LEVEL to enter.
 */
VOID HcdPowerGateEnter(PHCD_CONTROLLER hc)
{
    ULONG missed;

    missed = HcdWaitEvent(&hc->PowerGate, HCD_GATE_WAIT_BOUND);
    if (missed != 0) {
        XhciLogNote(&hc->Core->Hc, "gate.power.missed", missed);
    }
}

/* IRQL: PASSIVE_LEVEL; no spin lock or gate held on entry. The worker
 * can retry admission on its next pass, so it never works unowned.
 * The timeout trace can take the controller lock. */
ULONG HcdPowerGateWorkerEnter(PHCD_CONTROLLER hc)
{
    if (!HcdWaitEventBounded(&hc->PowerGate, 5000UL, "gate.power.poll.cap")) {
        XhciLogNote(&hc->Core->Hc, "gate.power.timeout", 0);
        return 0;
    }
    if (hc->Core->ThreadStop) {
        HcdPowerGateLeave(hc);
        return 0;
    }
    return 1;
}

/* The release is counted first, while this caller still holds the gate
 * (50.32 (eject wait): the door tells one hold from the next by the count).
 * IRQL: <= DISPATCH_LEVEL. */
VOID HcdPowerGateLeave(PHCD_CONTROLLER hc)
{
    hc->PowerGateLeaves++;
    (VOID)KeSetEvent(&hc->PowerGate, IO_NO_INCREMENT, FALSE);
}

/*
 * 50.32 (eject wait), design record 13 section 8.8.1: one wait on the gate,
 * with a relative time-out (0: none). Only STATUS_SUCCESS owns it; the
 * time-out, or Windows 98's unsatisfied 0xFFFFFFFF, is "not held", with
 * nothing to release and no retry. IRQL: PASSIVE_LEVEL. Takes the power
 * gate when the wait is satisfied, for the caller to let go with
 * HcdPowerGateLeave; the caller holds no spin lock (it waits) and, at its
 * one caller, hcdDoorSnapshot, holds the door gate.
 */
ULONG HcdPowerGateTry(PHCD_CONTROLLER hc, ULONG milliseconds)
{
    LARGE_INTEGER due;

    HcdRelativeMs(&due, milliseconds);
    return (KeWaitForSingleObject(&hc->PowerGate, Executive, KernelMode,
                                  FALSE, &due) == STATUS_SUCCESS)
               ? 1UL
               : 0UL;
}

/* IRQL: <= DISPATCH_LEVEL.
 * Takes no lock of its own; the caller may hold any lock of the contract. */
VOID HcdThreadWake(PHCD_CONTROLLER hc)
{
    (VOID)KeSetEvent(&hc->WorkEvent, IO_NO_INCREMENT, FALSE);
}

/*
 * The drain's admission, the backstop's and the bus command path's: a good,
 * initialized, unfailed controller in D0 with the DPC open - what the health
 * poll's own admission does not check. Called with the controller lock
 * held. IRQL: DISPATCH_LEVEL.
 */
static ULONG hcdDrainAdmitted(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;

    ext = &hc->Core->Hc;
    return (ext->HcInfoStatus == XHCI_HC_OK &&
            (ext->Flags & XHCI_EXT_FLAG_INITIALIZED) != 0 &&
            (ext->Flags & XHCI_EXT_FLAG_SUSPENDED) == 0 &&
            !ext->ControllerFailed &&
            hc->Common.DevicePower == PowerDeviceD0 &&
            !hc->SuspendedInD0 && !hc->DpcClosed &&
            ext->EventRing.Base != NULL) ? 1UL : 0UL;
}

/* hcdIsr's admission: counted before the insertion, rolled back on a
 * refusal, nothing once the DPC is closed (the stop ends the thread before
 * hcdRelease closes it). A drain already running on another processor
 * serializes on the lock and finds the ring empty. Returns whether it was
 * queued. IRQL: any, up to the interrupt's: the interlocked operations and
 * KeInsertQueueDpc are the ones hcdIsr makes at DIRQL (HcdThreadWakeRaised
 * calls it there). Takes no lock of its own; the caller may hold the
 * interrupt object's lock, a lock of the contract or none (RdcuSvcKick's
 * rule). */
static ULONG hcdQueueDrain(PHCD_CONTROLLER hc, PVOID Arg1, PVOID Arg2)
{
    (VOID)InterlockedIncrement((PLONG)&hc->DpcsInFlight);
    if (hc->DpcClosed || !KeInsertQueueDpc(&hc->IsrDpc, Arg1, Arg2)) {
        (VOID)InterlockedDecrement((PLONG)&hc->DpcsInFlight);
        return 0;
    }
    return 1;
}

/*
 * The contract's RdcuSvcKick (rdcuhost.h): a deferred run asked, which on
 * this host is the ISR's DPC, the core's deferred part in the interim
 * (rdc-usb-core record 0039, section 5: the kept transfers told by it
 * after its completions). Through the ISR's own admission, so nothing is
 * queued once the DPC is closed; the core asks none after its close.
 * IRQL: any, up to the interrupt's. The caller may hold a lock of the
 * contract or none. Takes no lock of its own and never waits (interlocked
 * words and a DPC insertion). The ISR queues through hcdQueueDrain directly.
 */
void RdcuSvcKick(RDCU_HOST *host)
{
    (VOID)hcdQueueDrain((PHCD_CONTROLLER)host, NULL, NULL);
}

/*
 * A work wake asked above DISPATCH_LEVEL (RdcuSvcWakeWork's "Context: any",
 * rdcuhost.h), where a kernel event may not be set: the owed word set, then
 * the ISR's DPC queued through its own admission (hcdQueueDrain), which
 * sets the work event at DISPATCH_LEVEL (hcdIsrDpc). The exchange orders
 * the word before the insertion. An insertion refused because the DPC is
 * already queued leaves that DPC to see the word; one refused because the
 * DPC is closed comes after the thread has ended (the stop ends the thread
 * before hcdRelease closes the DPC), so no wake is owed then. The DPC's
 * count keeps the controller's extension until it has run. IRQL: any, up
 * to the interrupt's; any lock of the contract held or none; never waits.
 */
VOID HcdThreadWakeRaised(PHCD_CONTROLLER hc)
{
    (VOID)InterlockedExchange((PLONG)&hc->WakeOwed, 1);
    (VOID)hcdQueueDrain(hc, NULL, NULL);
}

/*
 * The cancel word set above DISPATCH_LEVEL (RdcuSvcWaitCancel's "Context:
 * any"; design record 0060, step W3): its events owed to the ISR's DPC as
 * a work wake is (HcdThreadWakeRaised), through the DPC's own admission,
 * so that the DPC is counted in DpcsInFlight, which the release drains
 * before the word is cleared (HcdCancelClear) and before the controller's
 * extension can be deleted. An insertion refused because the DPC is
 * closed comes after the core's close, when no wait of the contract is
 * made but the release's own, which reads the word at each slice; the
 * flags are set already. IRQL: any, up to the interrupt's; never waits.
 * Takes no lock of its own: the interlocked word and the DPC's insertion
 * (hcdQueueDrain) are the kernel's.
 */
VOID HcdCancelRaised(PHCD_CONTROLLER hc)
{
    (VOID)InterlockedExchange((PLONG)&hc->CancelOwed, 1);
    (VOID)hcdQueueDrain(hc, NULL, NULL);
}

/*
 * The event ring check after the re-arm (roadmap-hcd 37.4, design record 17
 * section 4.1, "Amended for 37.4"): HcdCtlDeferredRun's gate owner
 * peeks after the drain requested by the interrupt, which releases EHB
 * and sets IMAN.IE. The owner may be the timer DPC. An event the controller
 * wrote while IE was clear raised IP, which a compliant interrupter delivers
 * once IE is back; QEMU's MSI-X instead drops that message, since it raises
 * it while the vector is unused across the IE toggle, and the event waited
 * for the backstop. One peek under the controller lock, with the backstop's
 * admission and the re-arm's own condition (XHCI_EXT_FLAG_INTERRUPTS, the
 * flag the drain re-armed on), and at most one insertion through the ISR's
 * admission (hcdQueueDrain's, with HCD_DRAIN_FROM_PEEK) - never a drain
 * inline and never a chain: the drain this queues does not peek, so each
 * further drain waits for a moderated interrupt and no run of DPCs can hold
 * a processor at DISPATCH_LEVEL under sustained completions (task 37.4).
 * An event the second drain's own window strands waits for the
 * backstop, as before. An insertion while IsrDpc is still queued is
 * refused and counted as pending only. No register is written, so the
 * ISR's IE=0 (record 05, "The DIRQL exception") is untouched. IRQL:
 * DISPATCH_LEVEL, no spin lock held.
 */
static VOID hcdRearmPeek(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    KIRQL oldIrql;
    ULONG pending;

    ext = &hc->Core->Hc;
#if defined(XHCI_FLAVOUR_QEMU)
    /* Task 36.4's start hold keeps the start's No Op undrained. */
    if (RdcuXhciTestStartHeld(hc->Ctl)) {
        return;
    }
#endif
    XhciControllerLockAcquire(ext, &oldIrql);
    pending = (hcdDrainAdmitted(hc) &&
               (ext->Flags & XHCI_EXT_FLAG_INTERRUPTS) != 0 &&
               XhciEventRingPending(&ext->EventRing)) ? 1UL : 0UL;
    if (pending) {
        ext->RearmPeekPending++;
    }
    XhciControllerLockRelease(ext, oldIrql);
    if (!pending) {
        return;
    }
    (VOID)InterlockedIncrement((PLONG)&hc->DpcsInFlight);
    if (hc->DpcClosed ||
        !KeInsertQueueDpc(&hc->IsrDpc, HCD_DRAIN_FROM_PEEK, NULL)) {
        (VOID)InterlockedDecrement((PLONG)&hc->DpcsInFlight);
        return;
    }
    XhciControllerLockAcquire(ext, &oldIrql);
    ext->RearmPeekDrains++;
    XhciControllerLockRelease(ext, oldIrql);
}

/*
 * Record 17 section 4.13.6: IRP_MN_QUERY_INTERFACE for xhcicm.sys's
 * isolation statement, sent to the object this FDO is attached to (the
 * kernel chain's child filter sits on the PDO below it), at the start
 * before the thread runs. NT only; a refusal leaves no interface and the
 * proof as before. IRQL: PASSIVE_LEVEL.
 */
static const GUID hcdIsoGuid = XHCI_CM_ISO_GUID_INIT;

/* The query's completion routine. IRQL: <= DISPATCH_LEVEL.
 * Takes no lock of its own; it only sets the caller's event. */
static NTSTATUS NTAPI hcdIsoDone(PDEVICE_OBJECT DeviceObject, PIRP Irp,
                                 PVOID Context)
{
    UNREFERENCED_PARAMETER(DeviceObject);
    UNREFERENCED_PARAMETER(Irp);

    (VOID)KeSetEvent((PKEVENT)Context, IO_NO_INCREMENT, FALSE);
    return STATUS_MORE_PROCESSING_REQUIRED;
}

/* Sends an IRP down and may wait for it, so IRQL: PASSIVE_LEVEL, the
 * start's; takes no lock of its own (its log notes briefly take the
 * controller lock), the caller holding the door gate and no spin lock while
 * it waits. */
static VOID hcdIsoAcquire(PHCD_CONTROLLER hc)
{
    XHCI_CM_ISO_INTERFACE iface;
    PIO_STACK_LOCATION next;
    KEVENT done;
    PIRP irp;
    PUCHAR p;
    ULONG i;
    NTSTATUS status;

    HcdCtlIsoRelease(hc);
    if (!RdcuPlatIsNt() || hc->LowerDevice == NULL) {
        return;
    }
    p = (PUCHAR)&iface;
    for (i = 0; i < sizeof(iface); i++) {
        p[i] = 0;
    }
    irp = IoAllocateIrp(hc->LowerDevice->StackSize, FALSE);
    if (irp == NULL) {
        return;
    }
    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;
    irp->IoStatus.Information = 0;
    next = IoGetNextIrpStackLocation(irp);
    next->MajorFunction = IRP_MJ_PNP;
    next->MinorFunction = IRP_MN_QUERY_INTERFACE;
    next->Parameters.QueryInterface.InterfaceType = &hcdIsoGuid;
    next->Parameters.QueryInterface.Size = (USHORT)sizeof(iface);
    next->Parameters.QueryInterface.Version = XHCI_CM_ISO_VERSION;
    next->Parameters.QueryInterface.Interface = (PINTERFACE)&iface;
    next->Parameters.QueryInterface.InterfaceSpecificData = NULL;
    KeInitializeEvent(&done, NotificationEvent, FALSE);
    HCD_SET_COMPLETION_ALWAYS(irp, hcdIsoDone, &done);
    status = IoCallDriver(hc->LowerDevice, irp);
    if (status == STATUS_PENDING) {
        (VOID)HcdWaitEvent(&done, 0);
    }
    status = irp->IoStatus.Status;
    IoFreeIrp(irp);
    if (!NT_SUCCESS(status) || iface.Isolated == NULL ||
        iface.Header.Version != XHCI_CM_ISO_VERSION) {
        if (NT_SUCCESS(status) && iface.Header.InterfaceDereference != NULL) {
            iface.Header.InterfaceDereference(iface.Header.Context);
        }
        XhciLogNote(&hc->Core->Hc, "iso.none", (ULONG)status);
        return;
    }
    hc->IsoContext = iface.Header.Context;
    hc->IsoDeref = iface.Header.InterfaceDereference;
    hc->IsoIsolated = iface.Isolated;
    hc->IsoHeldStarts++;
    XhciLogNote(&hc->Core->Hc, "iso.held", hc->IsoHeldStarts);
}

/* The statement's interface given back, once; idempotent. IRQL:
 * PASSIVE_LEVEL (the start, the stop once the thread is joined, the
 * remove).
 * Takes no lock of its own; the interface it gives back is touched by one
 * caller at a time (the start, the stop once the thread is joined, the
 * remove). */
VOID HcdCtlIsoRelease(PHCD_CONTROLLER hc)
{
    PINTERFACE_DEREFERENCE deref;
    PVOID context;

    deref = hc->IsoDeref;
    context = hc->IsoContext;
    hc->IsoIsolated = NULL;
    hc->IsoDeref = NULL;
    hc->IsoContext = NULL;
    if (deref != NULL) {
        deref(context);
    }
}

/* --------------------------------------------------------------------- */
/* The core's pre-pass and backstop: the host's words and steps          */
/* --------------------------------------------------------------------- */

/*
 * The calls rdc-usb-core's pre-pass, recovery, containment and backstop
 * make to this host (its xhci_ctl.h; record 0039, section 8), each until
 * the work entry's guarantees or what it reaches moves.
 *
 * HcdCtlPowered and HcdCtlPresent are the adapter's (rdc-usb-core's
 * xhci_adapt.c, design record 0060, step W3): powered from a start to a
 * suspend (RdcuCtlSuspend), present until the stop's gone or the cancel
 * word's RDCU_CANCEL_GONE. Mode 4's bar and loss. IRQL: <= DISPATCH_LEVEL;
 * the controller lock held or not.
 */
ULONG HcdCtlMsg4Barred(PHCD_CONTROLLER hc)
{
    return (hc->Msg4Barred || hc->Msg4Lost != HCD_MSG4_LOST_NONE) ? 1UL : 0UL;
}

/* IRQL: <= DISPATCH_LEVEL; reads one word and takes no lock of its own, so the
 * controller lock may be held or not. */
ULONG HcdCtlMsg4Lost(PHCD_CONTROLLER hc)
{
    return (hc->Msg4Lost != HCD_MSG4_LOST_NONE) ? 1UL : 0UL;
}

/* IRQL: <= DISPATCH_LEVEL; the caller holds no spin lock (rdc-usb-core's
 * xhci_ctl.h), and it takes the controller lock itself inside
 * HcdMsg4LostLatch. */
VOID HcdCtlMsg4LostStranded(PHCD_CONTROLLER hc)
{
    HcdMsg4LostLatch(hc, HCD_MSG4_LOST_STRANDED);
}

/*
 * Record 17 section 4.13.6 (task 45.35): where Bus Master Enable gives no
 * proof, xhcicm.sys's statement that the USB4 tunnel this controller
 * started behind has its path read back closed (record 22 section 10.5).
 * Asked on the controller thread alone, with the interface taken before
 * the thread started and released after it was joined. *asked set when
 * it was asked. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own.
 */
ULONG HcdCtlIsoProof(PHCD_CONTROLLER hc, PULONG asked)
{
    ULONG isolated;

    *asked = 0;
    if (hc->IsoIsolated == NULL) {
        return 0;
    }
    *asked = 1;
    isolated = hc->IsoIsolated(hc->IsoContext) ? 1UL : 0UL;
    hc->IsoAsks++;
    if (isolated) {
        hc->IsoProofs++;
    }
    return isolated;
}

#if defined(XHCI_FLAVOUR_QEMU)

/* Task 48.33 (design record 13 section 11.11.9): RdcUsbQemuStageFault bit
 * 0 reports every stop's quiesce not proven. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own; a plain read. */
ULONG HcdCtlQemuStopUnproven(PHCD_CONTROLLER hc)
{
    return (hc->StageOptions.QemuFault & HCD_STAGE_QEMU_UNPROVEN) != 0 ? 1UL
                                                                      : 0UL;
}
#endif

/* The values this host reads once the controller's identity is known,
 * from the core's start after its initialization: the tolerance, the
 * firmware's note, the quirks (task 38.10: the lists matched against the
 * id just read, and the ASMedia write before anything is enumerated), the
 * stream dequeue repair. IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own; no spin lock can be held at this level. */
VOID HcdCtlStartValues(PHCD_CONTROLLER hc)
{
    hcdTolApplies(hc);
    hcdFirmwareNote(hc);
    HcdQuirkStart(hc);
}

/*
 * The start's settings (rdc-usb-core's rdcuxhc.h, HcdCtlStartSettings;
 * its design record 0067), asked by the adapter's start after the core's
 * first step zeroed the extension again (XhciCtlStartReset) and before the
 * core's start: the values this host read from its device key before the
 * contract's start (hcdStartBody) read again, so that they stand where the
 * adapter's defaults would, with the extension's words of this start that
 * the zeroing cleared (the interrupt's resource, the Function Wake
 * enables, RdcUsbXhciMsiAvoid's slot of the quirk state as the delivery
 * decided it, HcdQuirkMsiAvoidPutBack) and the delivery's notes written
 * again into the new log ring.
 * Staging's saved options and capacity apply after this hook. The count
 * of values taken from the machine-wide key keeps its first reading. Context: work, the
 * power gate held by the start (hcdStartBody). IRQL: PASSIVE_LEVEL; takes
 * no lock of its own (hcdReadValues and the log notes briefly take the
 * controller lock and let it go). RdcuXhciPollInput briefly takes the
 * controller lock then the poll lock, releasing both before returning.
 */
void HcdCtlStartSettings(struct _HCD_CONTROLLER *host, const RDCU_START *start)
{
    PHCD_CONTROLLER hc;
    PXHCI_EXTENSION ext;
    ULONG won;

    UNREFERENCED_PARAMETER(start);
    hc = (PHCD_CONTROLLER)host;
    ext = &hc->Core->Hc;
    won = hc->RegMachineWon;
    hcdReadValues(hc, 0);
#if defined(XHCI_FLAVOUR_QEMU)
    if (hc->Core->Staging) {
        XhciLogNote(ext, "qemu.stage.probe", hc->StageProbeMdls);
    }
#endif
    RdcuXhciBotValues(hc->Ctl, hc->Core->ResumeKeepOn,
                       hc->Core->ResumeKeepBot,
#if defined(XHCI_FLAVOUR_QEMU)
                       hc->Core->QemuBotDelayMs
#else
                       0
#endif
                       );
    hcdReadSilent(hc);
    (VOID)RdcuXhciPollInput(hc->Ctl, &hc->PollInput);
    hc->RegMachineWon = won;
    /* The second settings read uses the first provisioning result. */
    RdcuXhciSuspConfigure(hc->Ctl, hc->SuspFound, hc->SuspValue,
                          hc->SuspHostReady != 0);
    ext->InterruptVector = hc->IntVector;
    ext->InterruptLevel = (ULONG)hc->IntIrql;
    ext->InterruptMode = (ULONG)hc->IntMode;
    ext->DnctrlEnables = hc->Core->SuspOn ? XHCI_DNCTRL_FUNCTION_WAKE : 0UL;
    hcdLogDelivery(hc);
    if (hc->PollInput.EffectiveMode == XHCI_POLL_MODE_MSG4 &&
        hc->Msg4System == XHCI_MSG4_SYS_NT5) {
        HcdMsg4NoteStart(hc);
    }
}

#if defined(_M_IX86)
/* ----------------------------------------------------------------------- */
/* A thread's end on 98 SE and ME (design record 15 section 4.5.22)          */
/* ----------------------------------------------------------------------- */

#if defined(XHCI_FLAVOUR_QEMU)
/* The qemu flavour's view of the window: XhciQemuThreadExitSleep, the
 * milliseconds each end sleeps between its signal and its end (at most
 * 10000), and XhciQemuThreadExitOld, the controller thread's control (1).
 * Machine-wide, read at each start into the image and never through a
 * controller at a thread's end: a callback context the stop abandoned may
 * outlive its controller. */
static ULONG hcdEndSleepMs;
static ULONG hcdEndOld;

/* IRQL: PASSIVE_LEVEL, the start.
 * Takes no lock of its own. */
static VOID hcdEndQemuRead(VOID)
{
    ULONG v;

    v = 0;
    (VOID)HcdCtlQemuReadMachineDword(L"RdcUsbQemuThreadExitSleep", &v);
    hcdEndSleepMs = (v > 10000UL) ? 10000UL : v;
    v = 0;
    (VOID)HcdCtlQemuReadMachineDword(L"RdcUsbQemuThreadExitOld", &v);
    hcdEndOld = (v == 1UL) ? 1UL : 0UL;
}

/*
 * The control: the controller thread's end as it was before section
 * 4.5.22, with the sleep made by an ordinary call inside the image between
 * the signal and the end, so that a removal is expected to fault in the
 * old copy's range. Never returns. IRQL: PASSIVE_LEVEL, the thread.
 * Takes no lock of its own, and no spin lock is held.
 */
static VOID hcdThreadEndOld(PHCD_CONTROLLER hc)
{
    LARGE_INTEGER due;
    ULONG w[7];

    HcdRelativeMs(&due, hcdEndSleepMs);
    w[0] = (HCD_END9X_CONTROLLER << 8) | 3UL;
    w[1] = (ULONG)KeSetEvent;
    w[2] = (ULONG)KeDelayExecutionThread;
    w[3] = (ULONG)PsTerminateSystemThread;
    w[4] = (ULONG)hcdThreadEndOld;
    w[5] = hcdEndSleepMs;
    w[6] = 0;
    XHCI_DBG_WORDS("hcd: thread end 9x", w, 7);
    (VOID)KeSetEvent(&hc->ThreadExited, IO_NO_INCREMENT, FALSE);
    if (hcdEndSleepMs != 0) {
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
}
#endif

/*
 * The end of a thread of this driver on 98 SE and ME, whose joins know the
 * thread by an event or a flag it sets last, not by its object (a wait on
 * that faults there, 26-A.2), while the removal of the controller lets the
 * image go once its last device object is deleted: the signal must be the
 * thread's last contact with the image. So the thread builds on its own
 * stack the frames of its two last calls and jumps to the first: the signal
 * routine - KeSetEvent(event, IO_NO_INCREMENT, FALSE), or the __fastcall
 * InterlockedExchange(flag, 1), ECX and EDX, nothing on the stack - returns
 * straight into PsTerminateSystemThread(STATUS_SUCCESS), whose return slot
 * holds 0 (it does not return; were it to, the thread would fault at 0
 * rather than run on). Both entries are read from the import table before
 * the jump, which is this image's last instruction and comes before the
 * signal. ESP is set back to its value at the routine's first statement
 * before the frames are built, so the qemu flavour's trace names their
 * place exactly. In the qemu flavour the sleep is chained between the two
 * calls (KeDelayExecutionThread, its interval in this frame, above every
 * chained frame), so that while it lasts the stack holds, upward from the
 * traced address: PsTerminateSystemThread's entry, KernelMode, FALSE, the
 * interval's address, 0, STATUS_SUCCESS. Exactly one of `event` and `flag`
 * is given; `who` names the thread in the trace. Never returns. IRQL:
 * PASSIVE_LEVEL, the ending thread. Takes no lock; its callers, each a
 * thread's last act, hold no spin lock.
 */
VOID HcdThreadEnd9x(ULONG who, PKEVENT kEvent, PLONG kFlag)
{
    ULONG aSignal;
    ULONG aEnd;
    ULONG aBase;
#if defined(XHCI_FLAVOUR_QEMU)
    ULONG aDelay;
    ULONG sleepMs;
    LARGE_INTEGER interval;
    ULONG w[7];
#endif

    if (kEvent != NULL) {
        aSignal = (ULONG)KeSetEvent;
    } else {
        aSignal = (ULONG)InterlockedExchange;
    }
    aEnd = (ULONG)PsTerminateSystemThread;
    __asm mov aBase, esp
#if defined(XHCI_FLAVOUR_QEMU)
    sleepMs = hcdEndSleepMs;
    aDelay = (ULONG)KeDelayExecutionThread;
    HcdRelativeMs(&interval, sleepMs);
    w[0] = (who << 8) | ((kEvent != NULL) ? 1UL : 2UL);
    w[1] = aSignal;
    w[2] = (sleepMs != 0) ? aDelay : 0UL;
    w[3] = aEnd;
    w[4] = (ULONG)HcdThreadEnd9x;
    w[5] = sleepMs;
    w[6] = (sleepMs != 0) ? aBase - 24UL : 0UL;
    XHCI_DBG_WORDS("hcd: thread end 9x", w, 7);
    if (sleepMs != 0) {
        if (kEvent != NULL) {
            __asm {
                mov esp, aBase
                lea eax, interval
                push 0              /* the end: STATUS_SUCCESS */
                push 0              /* the end: its return slot */
                push eax            /* the sleep: Interval */
                push 0              /* the sleep: Alertable, FALSE */
                push 0              /* the sleep: WaitMode, KernelMode */
                push aEnd           /* the sleep returns into the end */
                push 0              /* KeSetEvent: Wait, FALSE */
                push 0              /* KeSetEvent: Increment */
                push kEvent         /* KeSetEvent: Event */
                push aDelay         /* KeSetEvent returns into the sleep */
                mov eax, aSignal
                jmp eax
            }
        }
        __asm {
            mov esp, aBase
            lea eax, interval
            push 0                  /* the end: STATUS_SUCCESS */
            push 0                  /* the end: its return slot */
            push eax                /* the sleep: Interval */
            push 0                  /* the sleep: Alertable, FALSE */
            push 0                  /* the sleep: WaitMode, KernelMode */
            push aEnd               /* the sleep returns into the end */
            push aDelay             /* the exchange returns into the sleep */
            mov ecx, kFlag
            mov edx, 1
            mov eax, aSignal
            jmp eax
        }
    }
#else
    UNREFERENCED_PARAMETER(who);
#endif
    if (kEvent != NULL) {
        __asm {
            mov esp, aBase
            push 0                  /* the end: STATUS_SUCCESS */
            push 0                  /* the end: its return slot */
            push 0                  /* KeSetEvent: Wait, FALSE */
            push 0                  /* KeSetEvent: Increment */
            push kEvent             /* KeSetEvent: Event */
            push aEnd               /* KeSetEvent returns into the end */
            mov eax, aSignal
            jmp eax
        }
    }
    __asm {
        mov esp, aBase
        push 0                      /* the end: STATUS_SUCCESS */
        push 0                      /* the end: its return slot */
        push aEnd                   /* the exchange returns into the end */
        mov ecx, kFlag
        mov edx, 1
        mov eax, aSignal
        jmp eax
    }
}
#endif

#if defined(XHCI_FLAVOUR_QEMU)
#include "rdcu_hcd_injgate.h"
#endif

/* IRQL: PASSIVE_LEVEL (a system thread).
 * The power gate (an event, not a spin lock) is entered and left around the
 * contract's work entry, and no other lock is held across a wait or the
 * log's flush; takes no spin lock of its own. */
static VOID NTAPI hcdThread(PVOID Context)
{
    PHCD_CONTROLLER hc;
    LARGE_INTEGER due;
    LONG ticket;
    ULONG sunk;

    hc = (PHCD_CONTROLLER)Context;
    for (;;) {
        HcdRelativeMs(&due, HCD_POLL_MS);
        (VOID)KeWaitForSingleObject(&hc->WorkEvent, Executive, KernelMode,
                                    FALSE, &due);
        if (hc->Core->ThreadStop) {
            break;
        }
#if defined(XHCI_FLAVOUR_QEMU)
        hcdInjWorkPass(hc);
#else
        /* The power gate held across the core's pre-pass and the pass
         * (rdc-usb-core record 0039, question 140): none of the pre-pass's
         * bodies takes it, and every powered state they and the pass read
         * is read under it, so none can pass and then lose to a power-down
         * (batch (b)). */
        /* The contract's work entry (design record 0060, section 4): the
         * request cancels' hardware parts, the core's pre-pass and the
         * enumeration's service, inside the power gate as before, on every
         * pass, in D0 or out of it, as the pre-pass and the service ran
         * before: the adapter serves the controller unpowered from its
         * suspend (RdcuCtlSuspend) to its resume (RdcuCtlResume), both made
         * inside this gate (rdcu_hcd_power.c), so no work entry runs during
         * either (rdcuhost.h, the contexts). Its not-before time is this
         * thread's period. */
        if (HcdPowerGateWorkerEnter(hc)) {
            RDCU_U32 notBefore;

            notBefore = 0;
            (VOID)RdcuCtlWork(hc->Ctl, &notBefore);
            HcdPowerGateLeave(hc);
        }
#endif
        HcdCountersHostTrace(hc);
        if (hc->PerfEnabled) {
            hcdPerfPublish(hc, 0);
        }
        /* The continuous sink (26-A.8): whatever the producers recorded
         * since the last wake, emitted here at PASSIVE_LEVEL and nowhere
         * nearer a DPC. The shutdown's flush ticket is captured before it
         * and acknowledged after it (task 38.10, hcd_quirk.c). */
        ticket = hc->ShutFlushWanted;
        sunk = HcdLogFlush(hc, XHCI_LOG_REASON_PERIODIC, 0);
        HcdQuirkFlushAck(hc, ticket, sunk);
    }
    XHCI_DBG_TEXT("hcd: controller thread leaving its loop");
    /* No door request waits for a thread that is gone (task 36.45). */
    HcdDoorQueueClose(hc);
    /* The only arming party leaves: the root links' deadline is stopped
     * with it (task 33.3), as its kernel timer was cancelled. */
    XhciDeadlineStop(&hc->Core->LinkRecoverTimer);
#if defined(_M_IX86)
    /* 98 SE and ME, where the stop joins ThreadExited alone: nothing of the
     * image runs after its signal (record 15 section 4.5.22). Wherever the
     * start took no reference of the thread's object, an answer not NT,
     * unsure as well (design record 0025, section 9.3). */
    if (!RdcuPlatIsNt()) {
#if defined(XHCI_FLAVOUR_QEMU)
        if (hcdEndOld) {
            hcdThreadEndOld(hc);
        }
#endif
        HcdThreadEnd9x(HCD_END9X_CONTROLLER, &hc->ThreadExited, NULL);
    }
#endif
    (VOID)KeSetEvent(&hc->ThreadExited, IO_NO_INCREMENT, FALSE);
    (VOID)PsTerminateSystemThread(STATUS_SUCCESS);
}

/*
 * Task 50.27 (record 15 section 4.5.21, "The thread starts' join"): on NT
 * the new thread's object from its handle, the reference retried at 10 ms
 * until had and the handle closed only then, so every stop of a thread
 * this driver made joins on the object - no event, which the thread sets
 * before its call into PsTerminateSystemThread, stands in for it. A NULL
 * object type: PsThreadType is a data import, and the handle came from
 * PsCreateSystemThread in this thread. Fail-closed: a reference that never
 * succeeds keeps the start here for good rather than unwind on the event,
 * and `label` is logged at the first failed attempt so that the hang is
 * seen; each attempt counts in ThreadReferenceFailures. Returns the failed
 * attempts. The qemu flavour's value `inject` (machine-wide:
 * XhciQemuThreadRefCtl for the controller thread, XhciQemuThreadRefCb for
 * the idle callback thread) makes that many attempts count as failed, each
 * object given back. IRQL: PASSIVE_LEVEL, the creator.
 * Takes no lock of its own; the caller holds no spin lock.
 */
ULONG HcdThreadReference(PHCD_CONTROLLER hc, HANDLE handle, PVOID *object,
                         const char *label, PCWSTR inject)
{
    LARGE_INTEGER due;
    NTSTATUS status;
    ULONG failed;
#if defined(XHCI_FLAVOUR_QEMU)
    ULONG forced;

    forced = 0;
    (VOID)HcdCtlQemuReadMachineDword(inject, &forced);
    if (forced > 1000) {
        forced = 1000;
    }
#else
    UNREFERENCED_PARAMETER(inject);
#endif
    failed = 0;
    for (;;) {
        *object = NULL;
        status = ObReferenceObjectByHandle(handle, THREAD_ALL_ACCESS, NULL,
                                           KernelMode, object, NULL);
#if defined(XHCI_FLAVOUR_QEMU)
        if (NT_SUCCESS(status) && forced != 0) {
            forced--;
            ObDereferenceObject(*object);
            *object = NULL;
            status = STATUS_UNSUCCESSFUL;
        }
#endif
        if (NT_SUCCESS(status)) {
            break;
        }
        failed++;
        hc->ThreadReferenceFailures++;
        if (failed == 1) {
            XhciLogNote(&hc->Core->Hc, label, (ULONG)status);
            XHCI_DBG_VALUE("hcd: thread reference refused, status",
                           (ULONG)status);
        }
        HcdRelativeMs(&due, 10);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    (VOID)ZwClose(handle);
    return failed;
}

/* IRQL: PASSIVE_LEVEL (it creates a system thread and may sleep); takes no
 * lock of its own (HcdEnumLeaveClear and HcdDoorQueueOpen briefly take the
 * controller lock), the caller (hcdStartBody) holding the door gate and no
 * spin lock. */
static NTSTATUS hcdThreadStart(PHCD_CONTROLLER hc)
{
    HANDLE handle;
    NTSTATUS status;
    ULONG failed;

    hc->Core->ThreadStop = 0;
    hc->Core->ThreadRunning = 0;
    hc->ThreadObject = NULL;
    /* Task 50.30 step 3: the previous lifetime's stop ended with it. */
    HcdEnumLeaveClear(hc->Core, HCD_LEAVE_STOP);
    /* WorkEvent is not initialized again here: it was at AddDevice
     * (HcdControllerInitObjects), and its producers - the interrupt's DPC
     * among them - are live by now; a wake left set from before only
     * costs the new thread one pass. */
    KeInitializeEvent(&hc->ThreadExited, NotificationEvent, FALSE);
    status = PsCreateSystemThread(&handle, THREAD_ALL_ACCESS, NULL, NULL, NULL,
                                  hcdThread, hc);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    if (RdcuPlatIsNt()) {
        /* Until task 50.27 a failed reference ended the start with the
         * thread told to leave and only its event waited for, which left
         * its call into PsTerminateSystemThread unjoined; it is retried
         * until had now, and counted. */
        failed = HcdThreadReference(hc, handle, &hc->ThreadObject,
                                    "thread.ref.fail",
                                    L"RdcUsbQemuThreadRefCtl");
        if (failed != 0) {
            XhciLogNote(&hc->Core->Hc, "thread.ref.retry", failed);
        }
    } else {
        (VOID)ZwClose(handle);
    }
    hc->Core->ThreadRunning = 1;
    HcdDoorQueueOpen(hc);
#if defined(XHCI_FLAVOUR_QEMU)
    /* Task 50.38: the trigger reader, after the thread that takes its
     * readings (hcd_inj.c). */
    HcdInjReaderStart(hc);
#endif
    return STATUS_SUCCESS;
}

/*
 * How the stop waits for the thread differs by target, and each half is the
 * one measured to work there (26-A.2, QEMU; runs/run-26.md):
 *
 *   - NT (the platform answer, rdcuplat.h; told before by WDM 1.10, where
 *     Windows 98 reports 1.00 and ME 1.05, win98-wdm.md, and the hosts of
 *     rdc-winwdm what they choose: design record 0025): on the thread's
 *     object, referenced from the
 *     handle, the reference retried until had (HcdThreadReference, task
 *     50.27), so the stop always has the object to wait on. A disable on
 *     Windows 2000 is QUERY_REMOVE then REMOVE, and the
 *     remove unloads the image; only the thread object's signal says the
 *     thread has left it. With the event wait instead, the trace ran through
 *     the whole teardown and the guest then rebooted, twice - read as the
 *     thread still executing its last instructions here when the image went
 *     (inferred; no dump was taken). With the thread-object wait the same
 *     disable passed two cycles.
 *   - Windows 98 and ME (the platform answer VMM): on that event. An
 *     answer that is not NT, VMM or unsure, takes no reference, and the
 *     thread then ends by HcdThreadEnd9x, so the event's wait always has
 *     the chained end behind it (design record 0025, section 9.3). A
 *     KeWaitForSingleObject on the
 *     thread's object faulted Windows 98 SE ("A fatal exception 0E has
 *     occurred at 0028:C00312EE"), between the traces either side of the
 *     wait. A removal of the controller unloads the image there (the USB
 *     Tree's restart, Device Manager's Remove), and a thread that set the
 *     event with an ordinary call was seen returning from it into the
 *     unloaded copy (task 50.37, 98 SE); so the thread sets it from outside
 *     the image, its last call chained into PsTerminateSystemThread
 *     (HcdThreadEnd9x, record 15 section 4.5.22).
 */
/* IRQL: PASSIVE_LEVEL; no spin lock held on entry or across the join.
 * The power gate must be free for the thread's pass. Takes the controller
 * lock to publish that the thread has joined. */
static VOID hcdThreadStop(PHCD_CONTROLLER hc)
{
    XHCI_LOCK_WORD oldIrql;

    if (!hc->Core->ThreadRunning) {
        return;
    }
    XHCI_DBG_TEXT("hcd: stopping the controller thread");
    hc->Core->ThreadStop = 1;
    HcdThreadWake(hc);
    if (hc->ThreadObject != NULL) {
        (VOID)KeWaitForSingleObject(hc->ThreadObject, Executive, KernelMode,
                                    FALSE, NULL);
        ObDereferenceObject(hc->ThreadObject);
        hc->ThreadObject = NULL;
    } else {
        /* Windows 98 and ME: satisfied, not merely returned (HcdWaitEvent),
         * since the stop frees what the thread is still using; the thread
         * sets it as its last contact with the image (HcdThreadEnd9x). */
        (VOID)HcdWaitEvent(&hc->ThreadExited, 0);
    }
    XHCI_DBG_TEXT("hcd: controller thread has exited");
#if defined(XHCI_FLAVOUR_QEMU)
    /* Task 50.38: the trigger reader, once nothing takes its readings. */
    HcdInjReaderStop(hc);
#endif
    /* Publish the join. RdcuCtlStop acknowledges detach after its drop. */
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->Core->ThreadRunning = 0;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/* --------------------------------------------------------------------- */
/* The host's steps inside the core's start and stop                      */
/* --------------------------------------------------------------------- */

/*
 * The contract's RdcuSvcCtlStep (rdcuhost.h; rdc-usb-core record 0039,
 * section 7): the steps of this host's own that the core's start and stop
 * hand it, in the order hcdStartBody and hcdStopBody make them.
 *
 *   RDCU_STEP_BEFORE_RESET   the port switchover's route, so the
 *                            connectors are the xHCI's when its reset
 *                            powers the ports (task 34.3)
 *   RDCU_STEP_BEFORE_ENABLE  the line's route repaired (task 36.3);
 *                            Interrupt Disable cleared for line delivery
 *                            (PCI Local Bus 3.0, section 6.2.2);
 *                            mode 4 made ready and its bar lifted;
 *                            refusal recorded in CtlStepStatus
 *   RDCU_STEP_HALTED         the lifetime marked not started inside the
 *                            power gate, the connectors handed back once
 *                            the controller has halted, then the gate the
 *                            stop entered let go
 *
 * IRQL: PASSIVE_LEVEL, from inside the core's entry, no contract lock
 * held; at RDCU_STEP_HALTED the power gate held on entry and released on
 * return.
 */
RDCU_STATUS RdcuSvcCtlStep(RDCU_HOST *host, RDCU_U32 step)
{
    PHCD_CONTROLLER hc;

    hc = (PHCD_CONTROLLER)host;
    switch (step) {
    case RDCU_STEP_BEFORE_RESET:
        hcdPswStart(hc);
        return RDCU_OK;
    case RDCU_STEP_BEFORE_ENABLE:
        hcdPirqStart(hc);
        XhciLogNote(&hc->Core->Hc, "reg.machine", hc->RegMachineWon);
        if (hc->PollDelivery == XHCI_POLL_DELIVERY_POLL) {
            return RDCU_OK;
        }
        if (hc->PollDelivery == XHCI_POLL_DELIVERY_LINE) {
            hcdIntxEnable(hc);
        }
        if (HcdMsg4Live(hc) && !HcdMsg4Open(hc)) {
            hc->CtlStepStatus = HcdMsg4RefuseStart(hc, XHCI_POLL_R_MSG4_REFUSED,
                                                   HCD_MSG4_ST_READY);
            hcdLogRefused(hc);
            return RDCU_E_REFUSED;
        }
        return RDCU_OK;
    case RDCU_STEP_HALTED:
        hc->ControllerStarted = 0;
        hcdPswEnd(hc);
        HcdPowerGateLeave(hc);
        return RDCU_OK;
    default:
        return RDCU_E_PARAM;
    }
}

/* --------------------------------------------------------------------- */
/* Start and stop                                                         */
/* --------------------------------------------------------------------- */

/*
 * The hand-back to the firmware (rdcuhost.h, RdcuCtlBiosReturn; rdc-usb-
 * core's record 0043; design record 0060, step W3, question 1585): the
 * controller reset and the OS Owned semaphore given up where the core's
 * start took it, through the window of this lifetime's start, which the
 * caller keeps mapped until this returns. Owed (HandBackOwed) after a
 * failed contract start other than RDCU_E_GONE, and at the shutdown's
 * stop where the platform is VMM (HcdCtlShutHandBack; design
 * record 0060, section 18, question 1750): the places of this driver the
 * contract allows it (rdcuhost.h: where the controller goes back to the
 * firmware, a shutdown among them; never at a stop or rebalance, a
 * removal, or between a stop and the host's own fresh start). On NT the
 * shutdown suspends and does not release (question 1584), so owes none.
 * The PCI Command register is not given (RDCU_START.PciCommandValid
 * false), so nothing puts it back; a reset that does not complete turns
 * bus mastering off through RdcuSvcBusMasterOff, which this host does not
 * supply. Whatever it answers, the caller goes on; its outcome is logged.
 * A gone controller is refused by the core with nothing written. IRQL:
 * PASSIVE_LEVEL (work context); no spin lock held.
 */
static VOID hcdHandBack(PHCD_CONTROLLER hc)
{
    RDCU_STATUS status;
    RDCU_U32 outcome;

    if (hc->BarVa == NULL) {
        return;
    }
    outcome = 0;
    status = RdcuCtlBiosReturn(hc->Ctl, &outcome);
    hc->HandBackOutcome = (ULONG)outcome;
    XhciLogNote(&hc->Core->Hc, "bios.return",
                (((ULONG)status & 0xFFFFUL) << 16) | ((ULONG)outcome & 0xFFFFUL));
}

/*
 * Undo whatever hcdStartController got as far as: after the core's stop
 * and this host's joins, the stop order's steps 4 to 6 (rdc-usb-core
 * record 0039, sections 3.3 and 3.4): the interrupt disconnected, the
 * core closed (XhciCtlClose), the ISR's DPC and the delivery closed and
 * drained, the maps drained, the core released (XhciCtlRelease: the
 * completions and the kept notices for a start that opened admission,
 * staging's close, the memory freed or kept, the adapter given back with
 * it), the BAR unmapped. A start that failed before the core's stop ran
 * comes here directly. The core joins staging before it returns from
 * a failed start and on the normal stop, while deferred delivery is
 * still open. A failure before the core start has no staging work.
 * IRQL: PASSIVE_LEVEL.
 * Takes no lock of its own; the callers (hcdStartBody, hcdStopBody) hold
 * the door gate and no spin lock, and not the power gate (a failed start
 * has let it go, a stop's is let go at the contract's halted step).
 */
static VOID hcdRelease(PHCD_CONTROLLER hc)
{
    LARGE_INTEGER due;

    XHCI_DBG_TEXT("hcd: release: timers");
    HcdTimersDrain(hc);
    /* Before the disconnect (design record 15 section 5.2): the move's
     * KeSynchronizeExecution never meets a disconnected interrupt. */
    XHCI_DBG_TEXT("hcd: release: poller");
    HcdPollClose(hc->Core);
    XHCI_DBG_TEXT("hcd: release: interrupt");
    if (HcdMsg4Live(hc)) {
        /* Task 49.24 (record 15 section 4.5.4): msi4nt's connection,
         * disconnected or kept from the controller, never
         * IoDisconnectInterrupt'd. */
        HcdMsg4Release(hc);
        hc->Interrupt = NULL;
    } else if (hc->MsgVersion != 0) {
        /* Whatever IoConnectInterruptEx connected - a message or the line
         * it fell back to - goes through IoDisconnectInterruptEx with the
         * Version and context it returned (record 15 section 4.3). */
        HCD_IO_DISCONNECT_PARAMETERS disconnect;

        disconnect.Version = hc->MsgVersion;
        disconnect.ConnectionContext = hc->MsgContext;
        ((HCD_DISCONNECT_EX)hc->MsgDisconnectEx)(&disconnect);
        HcdMsiTraceLife(hc, HCD_MSI_LIFE_DISCONNECT, hc->MsgVersion, 0);
        hc->MsgVersion = 0;
        hc->MsgContext = NULL;
        hc->Interrupt = NULL;
    } else if (hc->Interrupt != NULL) {
        IoDisconnectInterrupt(hc->Interrupt);
        hc->Interrupt = NULL;
    }
    /* The core closed (step 4's end): its deferred part returns at once from
     * here, and it asks no kick, wake or deadline and makes no hold. The
     * contract's close (design record 0060, section 4). */
    RdcuCtlClose(hc->Ctl);
    /* No ISR can queue it now. A DPC already queued is let run - closed, it
     * does nothing but retire its count - rather than dequeued:
     * KeRemoveQueueDpc's TRUE does not promise, before Vista SP1, that the
     * DPC will not run, and retiring its count here as well would retire it
     * twice (task 26-A.2).
     *
     * A kick (RdcuSvcKick) counts DpcsInFlight with an interlocked increment
     * and then reads DpcClosed (hcdQueueDrain), so the close is an
     * interlocked exchange before DpcsInFlight is read. Each side orders
     * its write before its read; either the producer sees the close and
     * rolls back, or this wait sees its count. */
    XHCI_DBG_TEXT("hcd: release: DPC");
    (VOID)InterlockedExchange((PLONG)&hc->DpcClosed, 1);
    while (hc->DpcsInFlight != 0) {
        HcdRelativeMs(&due, 1);
        (VOID)KeDelayExecutionThread(KernelMode, FALSE, &due);
    }
    /* Step 5: the one delivery closed and its routine waited out. */
    HcdTimersEnd(hc);
    XHCI_DBG_TEXT("hcd: release: DMA");
    /* No pump DPC or channel request live before the core's release gives
     * the adapter back with the controller block (HcdDmaClose). */
    HcdDmaMapDrain(hc);
    /* Step 6: the core's release (task 48.33: staging's pool freed - or
     * kept, with the rest of this driver's DMA memory, when the controller
     * may still be mastering - before the adapter goes). */
    /* The contract's release (design record 0060, section 4): the
     * completions still queued and the kept queue's end in the stop's own
     * work context, then the adapter's blocks given back (its HcdDmaClose);
     * then this driver's DMA adapter and ledger (HcdDmaAdapterClose), and
     * the cancel word cleared for the next start (rdcuhost.h: cleared only
     * when the controller is released). */
    RdcuCtlRelease(hc->Ctl);
    HcdDoorReadRelease(hc);
#if defined(_M_AMD64)
    HcdIoUxReleaseKeptWork(hc);
#endif
    HcdDmaWideAccount(hc);
    HcdStageNotes(hc);
    HcdStageClose(hc);
    HcdDmaAdapterClose(hc);
    HcdCancelClear(hc);
    /* The hand-back to the firmware where one is owed (question 1585: a
     * failed start), after the release, the interrupt disconnected, the BAR
     * still mapped. */
    if (hc->HandBackOwed) {
        hc->HandBackOwed = 0;
        /* At the shutdown, begun only within RDCU_S5HB_LATE_MS of its
         * system IRP (design record 0060, section 18.5): past it,
         * rdc-winwdm may have marked this stack for its fence. */
        if (hc->HandBackBySet &&
            RdcuS5HandBackLate(RdcuSvcClockMs(), hc->ShutSystemMs,
                               hc->ShutSystemSeen)) {
            XhciLogNote(&hc->Core->Hc, "shut.handback.late",
                        RdcuSvcClockMs() - hc->ShutSystemMs);
        } else {
            hcdHandBack(hc);
        }
        hc->HandBackBySet = 0;
    }
    XHCI_DBG_TEXT("hcd: release: BAR");
    if (hc->BarVa != NULL) {
        MmUnmapIoSpace(hc->BarVa, hc->BarLength);
        hc->BarVa = NULL;
    }
}

static VOID hcdStopBody(PHCD_CONTROLLER hc);

/*
 * 36.21's readings start again with each start, the clocks' pair taken
 * now; the class drivers' records are kept (each says when it came). Under
 * the controller lock, which the door reads them under. IRQL:
 * PASSIVE_LEVEL.
 */
static VOID hcdXstatStart(PHCD_CONTROLLER hc)
{
    PXHCI_XSTAT s;
    LARGE_INTEGER now;
    KIRQL oldIrql;
    PUCHAR p;
    ULONG i;

    s = &hc->Core->Xstat;
    KeQuerySystemTime(&now);
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    p = (PUCHAR)s;
    for (i = 0; i < sizeof(*s); i++) {
        p[i] = 0;
    }
    /* 36.24's counters start again with it. */
    p = (PUCHAR)&hc->Core->Xpipe;
    for (i = 0; i < sizeof(hc->Core->Xpipe); i++) {
        p[i] = 0;
    }
    HcdTscRead(&s->TscStartLo, &s->TscStartHi);
    s->TimeStartLo = now.LowPart;
    s->TimeStartHi = (ULONG)now.HighPart;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/* The grant IoGetDmaAdapter gave, and what one chunk may span of it
 * (rdc-usb-core's xhci_xferio.c, hcdPlanChunk): the core's MapGrant, which
 * its chunk plan and wide claim read, written beside the statistics' copy
 * (its record 0058, step 2, question 893), and its MapGrantRaw, the
 * adapter's own grant before the test build's cut, which its promotion's
 * decision reads (XhciXferPromoteDecide; its record 0058, step 3). IRQL:
 * PASSIVE_LEVEL, after HcdDmaOpen.
 * Takes the controller lock (XhciControllerLockAcquire) around the writes
 * of the two grant words and the statistics' copy, and lets it go before it
 * returns; the caller (hcdStartBody) holds no spin lock. */
static VOID hcdXstatGrant(PHCD_CONTROLLER hc)
{
    KIRQL oldIrql;

#if defined(XHCI_FLAVOUR_QEMU)
    /* 36.22's constrained grant: fewer registers than the adapter gave,
     * so every chunk is planned from it (the core's hcdPlanChunk). */
    if (hc->QemuMapGrant != 0 && hc->QemuMapGrant < hc->MapRegisters) {
        hc->MapRegisters = hc->QemuMapGrant;
        XhciLogNote(&hc->Core->Hc, "qemu.mapgrant.applied", hc->MapRegisters);
    }
#endif
    XhciControllerLockAcquire(&hc->Core->Hc, &oldIrql);
    hc->Core->Xstat.MapGrant = hc->MapRegisters;
    hc->Core->MapGrant = hc->MapRegisters;
    hc->Core->MapGrantRaw = hc->MapGrantRaw;
    hc->Core->Xstat.ChunkPages = hc->MapRegisters < HCD_SG_ELEMENTS
                               ? hc->MapRegisters
                               : HCD_SG_ELEMENTS;
    XhciControllerLockRelease(&hc->Core->Hc, oldIrql);
}

/*
 * The contract's start (design record 0060, section 4; rdcuhost.h,
 * RdcuCtlStart): the first window the BAR this driver mapped; the
 * interrupt's mode the delivery the start settled (a poll RDCU_IRQ_NONE, a
 * line RDCU_IRQ_LINE, a message, mode 4's among them, RDCU_IRQ_MESSAGE);
 * the settings table carries the ETE opt-in; the remaining host values
 * are read through HcdCtlStartSettings, which the adapter's start asks (rdc-usb-
 * core's record 0067); the clock's step and the tick 16 ms; no fine rate
 * stated; a thread for the work entry; each completion pass at once in the
 * context that asks it (RDCU_CAP_PASS_AT_ONCE, record 0067), as xHCI98 ran
 * it; the PCI Command register not read for the hand-back. The adapter
 * allocates the controller block and the scratch (RdcuSvcDmaAlloc), makes
 * the core's resource packet and runs the core's start, its step points
 * this host's (RdcuSvcCtlStep). The periods it states back are the thread's
 * and the poller's own here (HCD_POLL_MS). IRQL: PASSIVE_LEVEL. The
 * caller holds the door and power gates and no spin lock.
 */
static RDCU_STATUS hcdStartContract(PHCD_CONTROLLER hc)
{
    RDCU_SETTING set[RDCU_SET_COUNT];
    RDCU_START start;
    RDCU_STARTED started;
    PXHCI_EXTENSION ext;
    USHORT found;
#if defined(XHCI_FLAVOUR_QEMU)
    USHORT after, clear;
    ULONG inject;
#endif
    PUCHAR p;
    ULONG i;

    p = (PUCHAR)&start;
    for (i = 0; i < sizeof(start); i++) {
        p[i] = 0;
    }
    for (i = 0; i < RDCU_SET_COUNT; i++) {
        set[i].Id = (RDCU_U32)i;
        set[i].Value = 0;
        set[i].State = RDCU_SET_ABSENT;
    }
    start.Version = RDCU_CONTRACT_VERSION;
    start.Size = (RDCU_U32)sizeof(start);
    start.Id.Class = RDCU_PCI_CLASS_XHCI;
    start.Windows[0].Base = (volatile void *)hc->BarVa;
    start.Windows[0].Length = (RDCU_SIZE)hc->BarLength;
    start.Windows[0].Kind = RDCU_WINDOW_MEMORY;
    /* The contract validates the table before entering the host's
     * HcdCtlStartSettings callback, and the core selects ETE from this row. */
    {
        NTSTATUS readStatus;
        ULONG value;

        value = 0;
        readStatus = hcdReadDword(hc, HCD_VALUE_EXTENDED_TBC, &value);
        if (NT_SUCCESS(readStatus)) {
            set[RDCU_SET_XHCI_EXTENDED_TBC].Value = value;
            set[RDCU_SET_XHCI_EXTENDED_TBC].State = RDCU_SET_FOUND;
        } else if (readStatus == STATUS_OBJECT_TYPE_MISMATCH) {
            set[RDCU_SET_XHCI_EXTENDED_TBC].State = RDCU_SET_INVALID;
        }

        /* Core task 4.18, record 0121: 0 off, 1 on the listed uPD
         * controllers only, 2 on every controller. A found DWORD of any
         * value goes to the core, which interprets it; absent or another
         * type is the default 1. The core logs each disabled rule. */
        readStatus = hcdReadDword(hc, HCD_VALUE_PACKET_ALIGN, &value);
        if (NT_SUCCESS(readStatus)) {
            set[RDCU_SET_XHCI_PACKET_ALIGN].Value = value;
            set[RDCU_SET_XHCI_PACKET_ALIGN].State = RDCU_SET_FOUND;
        } else if (readStatus == STATUS_OBJECT_TYPE_MISMATCH) {
            set[RDCU_SET_XHCI_PACKET_ALIGN].State = RDCU_SET_INVALID;
        }
        readStatus = hcdReadDword(hc, HCD_VALUE_DOORBELL_READBACK, &value);
        if (NT_SUCCESS(readStatus)) {
            set[RDCU_SET_XHCI_DOORBELL_READBACK].Value = value;
            set[RDCU_SET_XHCI_DOORBELL_READBACK].State = RDCU_SET_FOUND;
        } else if (readStatus == STATUS_OBJECT_TYPE_MISMATCH) {
            set[RDCU_SET_XHCI_DOORBELL_READBACK].State = RDCU_SET_INVALID;
        }
    }
    start.Settings = set;
    start.SettingCount = RDCU_SET_COUNT;
    start.SettingsVersion = RDCU_SET_TABLE_VERSION;
    start.IrqMode = (hc->PollDelivery == XHCI_POLL_DELIVERY_POLL)
                        ? RDCU_IRQ_NONE
                    : (hc->PollDelivery == XHCI_POLL_DELIVERY_LINE)
                        ? RDCU_IRQ_LINE
                        : RDCU_IRQ_MESSAGE;
    start.ClockResolutionMs = 16;
    start.TickMs = 16;
    start.FineRate = 0;
    /* RDCU_CAP_SELECTS_CONFIG (design record 0060, section 17.1; question
     * 1628): each device is presented unconfigured, as before, and its
     * client's SELECT_CONFIGURATION selects it (RdcuDevSelectConfig). */
    /* This allocator gives no zeroing guarantee. Without qualified
     * segments the adapter sets the stall budget at contract start,
     * after the mode 4 quiet handoff. */
    start.Caps = RDCU_CAP_WORK_THREAD | RDCU_CAP_PASS_AT_ONCE |
                 RDCU_CAP_SELECTS_CONFIG;
    if (hc->RestoreBme && start.IrqMode != RDCU_IRQ_MESSAGE) {
        start.Caps |= RDCU_CAP_XHCI_RESTORE_BME;
    }
    /* The log read is not a saved firmware Command for hand-back
     * (core design record 0057, step 4b). */
    start.PciCommand = 0;
    start.PciCommandValid = RDCU_FALSE;
    {
        RDCU_STATUS status;
        ext = &hc->Core->Hc;
        found = 0xFFFFU;
        if (hcdBmeHost()) {
            if (XhciReadPciConfig(ext, XHCI_PCI_COMMAND, &found,
                                  sizeof(found)) != MP_STATUS_SUCCESS) {
                found = 0xFFFFU;
            }
            XHCI_DBG_VALUE("bme.found", found);
        }
#if defined(XHCI_FLAVOUR_QEMU)
        hc->QemuBmeTrace = 0;
        inject = 0;
        after = 0xFFFFU;
        if (found != 0xFFFFU && (start.Caps & RDCU_CAP_XHCI_RESTORE_BME) != 0) {
            (VOID)HcdCtlQemuReadMachineDword(L"RdcUsbQemuClearBme", &inject);
            if (inject != 0) {
                /* Clearing Command bit 2 only stops mastering (PCI Local
                 * Bus 3.0, section 6.2.2). The core can restore it after reset. */
                clear = (USHORT)(found & ~XHCI_PCI_COMMAND_BME);
                if (XhciWritePciConfig(ext, XHCI_PCI_COMMAND, &clear,
                                       sizeof(clear)) == MP_STATUS_SUCCESS &&
                    XhciReadPciConfig(ext, XHCI_PCI_COMMAND, &after,
                                      sizeof(after)) == MP_STATUS_SUCCESS &&
                    after == clear) {
                    hc->QemuBmeTrace = 1;
                } else {
                    XHCI_DBG_VALUE("qemu.bme.readback.failed", after);
                }
            }
        }
#endif
        status = RdcuCtlStart(hc->Ctl, &start, &started);
        /* The adapter resets the initial ring during its start. */
        if (hcdBmeHost()) {
            XhciLogNote(ext, "bme.found", found);
        }
#if defined(XHCI_FLAVOUR_QEMU)
        if (hc->QemuBmeTrace) {
            XhciLogNote(ext, "qemu.bme.cleared", ((ULONG)found << 16) | after);
            if (RdcuPlatIsVmm()) {
                /* The rig enables the sink so E9h gets the core's own note. */
                HcdLogFlush(hc, XHCI_LOG_REASON_PERIODIC, 0);
            }
            hc->QemuBmeTrace = 0;
            if (status == RDCU_OK) {
                XHCI_DBG_VALUE("qemu.bme.started.ports", ext->HcInfo.MaxPorts);
            }
        }
#endif
        HcdBmeNotes(hc);
        if (!NT_SUCCESS(hc->LineConnectStatus)) {
            hcdLogLineFallback(hc);
        }
        if (status == RDCU_OK) {
            /* The contract reports all messages as one delivery. The
             * gates serialize startup, and the line watcher can only
             * replace a line delivery. */
            if (hc->PollDelivery == XHCI_POLL_DELIVERY_MSI ||
                hc->PollDelivery == XHCI_POLL_DELIVERY_MSIX) {
                hc->Core->Counters.IntrDelivery = hc->PollDelivery;
            }
            HcdQuirkPowerAccess(hc->Core, 1);
        }
        return status;
    }
}

/* A failed start never reaches the core's log reset and note replay.
 * IRQL: PASSIVE_LEVEL. Door gate held, no spin lock on entry. Logging
 * briefly takes the controller lock. */
static VOID hcdBmeEarlyNotes(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;

    if (!hcdBmeNotesPending(hc)) {
        return;
    }
    ext = &hc->Core->Hc;
    ext->Signature = XHCI_EXTENSION_SIGNATURE;
    ext->TrailingSignature = XHCI_EXTENSION_TRAILING;
    hcdReadLogSwitches(hc);
    HcdBmeNotes(hc);
    HcdLogFlush(hc, XHCI_LOG_REASON_FAILURE, 1);
}

/* Core c343f888, xhci_init.c:1499,5921-5926: EVENT_RING (16) fails
 * before ERSTBA takes effect. The first fetch's HCE (0x1000) or HSE
 * (0x0004), and an error at Run, are reflected in RUN (18)'s USBSTS
 * sample (1597-1608,1687-1705), also returned as InitStatus (5991).
 * The already-running refusal (1610-1642) precedes the HCH-clear wait.
 * xhciWriteUsbCmd records an all-ones USBCMD on operand refusal (1657);
 * that refusal and an all-ones USBSTS indicate a register access failure.
 * NOOP (21) records the submit result (6067-6089). Its completion is
 * asynchronous (6054-6058) and a timeout cannot fail this pinned start.
 * IRQL: any while the door gate holds the start state. Takes no lock. */
static ULONG hcdStartLostDma(PXHCI_EXTENSION ext)
{
    const XHCI_INIT_EVIDENCE *evidence = &ext->InitEvidence;
    ULONG status = ext->InitStatus;

    return ext->InitStep == XHCI_INIT_STEP_RUN &&
           evidence->Step == XHCI_INIT_STEP_RUN &&
           (evidence->Valid &
            XHCI_INIT_VALID_STEP_WORD(XHCI_INIT_WAIT_CONDITION)) != 0 &&
           evidence->StepWord[XHCI_INIT_WAIT_CONDITION] ==
               XHCI_INIT_WAIT_HCH_CLEAR &&
           (evidence->Valid &
            XHCI_INIT_VALID_STEP_WORD(XHCI_INIT_WAIT_USBSTS)) != 0 &&
           evidence->StepWord[XHCI_INIT_WAIT_USBSTS] == status &&
           status != 0xFFFFFFFFUL &&
           (status & (XHCI_USBSTS_HCE | XHCI_USBSTS_HSE)) != 0 &&
           ((evidence->Valid &
             XHCI_INIT_VALID_STEP_WORD(XHCI_INIT_WAIT_USBCMD)) == 0 ||
            evidence->StepWord[XHCI_INIT_WAIT_USBCMD] != 0xFFFFFFFFUL);
}

/* Design records 0261 and 0271: name the blocked bridge when the core
 * reports a failed DMA start.
 * IRQL: PASSIVE_LEVEL. Door gate held, no spin lock on entry. The log
 * briefly takes the controller lock. */
static VOID hcdRecordContractFailure(PHCD_CONTROLLER hc, RDCU_STATUS started)
{
    PXHCI_EXTENSION ext;
    ULONG step;

    ext = &hc->Core->Hc;
    step = ext->InitStep;
    if (started == RDCU_E_FAILED && hc->BmeBlocked != 0 &&
        hcdStartLostDma(ext)) {
        hc->SfrStep = RDCU_SFR_STEP_OTHER;
        hc->SfrDetail = RDCU_SFR_AT_BRIDGE;
        hc->SfrDetail2 = hc->BmeBlocked;
        XhciLogNote(ext, "pci.bridge.blocked.start",
                    (step << 16) | (ext->InitStatus & 0xFFFFUL));
    } else {
        hc->SfrStep = RDCU_SFR_STEP_OF_INIT(step);
        hc->SfrDetail = step;
        hc->SfrDetail2 = ext->InitStatus;
    }
}

/*
 * Bring the controller up: resources, BAR, adapter and common buffer, the
 * interrupt, XhciInitController, the interrupt enables, the thread. Called
 * after the PCI stack has started (hcd_pnp.c). IRQL: PASSIVE_LEVEL.
 * The door gate is held by the caller (HcdStartController) and no spin
 * lock; it enters the power gate (an event) around the core's first step
 * and around the contract's start, and takes no spin lock itself.
 */
static NTSTATUS hcdStartBody(PHCD_CONTROLLER hc, PIRP irp)
{
    PXHCI_EXTENSION ext;
    RDCU_STATUS started;
    NTSTATUS status;

    ext = &hc->Core->Hc;

    /* The core's start, its first step at the top in the interim
     * (rdc-usb-core record 0039, question 243): the extension zeroed as
     * usbport zeroed it before every StartController, the quirks at their
     * defaults before the delivery reads XhciMsiAvoid, the shutdown latch
     * cleared, the kept queue reset and the core's words of the last start
     * and stop cleared; before this host reads its settings into the
     * extension. */
    HcdPowerGateEnter(hc);
    XhciCtlStartReset(hc->Core);
    HcdPowerGateLeave(hc);
    /* Task 42-A.17: the start's values taken from the machine-wide key,
     * counted from the delivery's first read to the note after the
     * quirks and the route below. */
    hc->RegMachineWon = 0;
    /* The power fallback's marker describes the controller this start
     * rebuilds, so it is reset with it (task 26-A.2). */
    hc->SuspendedInD0 = 0;
    /* No hand-back owed until this start fails after the contract's
     * start (question 1585), and the relations notice asked again
     * (question 1752). */
    hc->HandBackOwed = 0;
    hc->ShutQuiet = 0;
    (VOID)InterlockedExchange((PLONG)&hc->ShutQuietHeld, 0);
    /* Task 48.33: a new lifetime holds a departed device's requests again
     * (hcd_io.c, HcdIoParkReleaseAll). */
    (VOID)InterlockedExchange((PLONG)&hc->ParkClosed, 0);
    hc->SuspendHaltProven = 0;
    /* Task 45.63: and the resume state, which a D0 the bus failed may have
     * left FAILED on this FDO: a start's controller runs. */
    hc->Core->ResumePhase = RDCU_RESUME_RUNNING;
    /* Task 36.3's record was reset when the START_DEVICE arrived, before
     * the lower driver saw it (HcdPirqStartAttempt, hcd_pnp.c). */
    HcdCountersStart(hc);
    /* This start's kept notices, and the status of a refusal at its step
     * points (RdcuSvcCtlStep). */
    hc->KeptTold = 0;
    hc->CtlStepStatus = STATUS_SUCCESS;
    /* The finer timer's block (design record 15 section 7.2.5), before the
     * poller is opened and so before any of its producers can run. */
    HcdTmrStartReset(hc);
    HcdEnumInit(hc->Core);
    hcdXstatStart(hc);
    hcdPerfStart(hc);
    /* This attempt's decision starts unknown, so a start refused before
     * hcdSettleDelivery reports none rather than the previous start's in
     * its start-decision record (task 36.15). */
    hc->PollInput.EffectiveMode = XHCI_POLL_NOT_FOUND;
    hc->PollDelivery = XHCI_POLL_DELIVERY_NONE;
    hc->PollReason = XHCI_POLL_R_NONE;
    hc->BmeNote = NULL;
    hc->LineConnectStatus = STATUS_SUCCESS;
    /* Task 49.24: mode 4's lifetime state, whatever this start's mode, so
     * nothing of an earlier lifetime bars or fails this one. */
    HcdMsg4StartReset(hc);

    /* Design record 0261: the step a failure below is recorded as, each
     * failure naming its own; a failure that names none is "other". */
    hc->SfrStep = RDCU_SFR_STEP_OTHER;
    hc->SfrDetail = RDCU_SFR_AT_UNKNOWN;
    hc->SfrDetail2 = 0;
    status = hcdParseResources(hc, irp);
    if (!NT_SUCCESS(status)) {
        return status;
    }
    /* VMM may truncate a physical address above 4 GB. A raw high BAR
     * is unusable there even when its translated address looks low. */
    if (RdcuPlatIsVmm() &&
        (hc->BarTranslated.HighPart != 0 || hc->BarRaw.HighPart != 0)) {
        hc->SfrStep = RDCU_SFR_STEP_MAP;
        hc->SfrDetail = RDCU_SFR_AT_BAR_HIGH;
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }
    /* Design record 15 section 4: the delivery, before anything is mapped
     * or connected. */
    status = hcdSettleDelivery(hc);
    if (!NT_SUCCESS(status)) {
        hc->SfrStep = hc->HaveInterrupt ? RDCU_SFR_STEP_DELIVERY
                                        : RDCU_SFR_STEP_RES_NO_INT;
        hcdLogRefused(hc);
        return status;
    }
    status = hcdBmeStart(hc);
    if (!NT_SUCCESS(status)) {
        hc->SfrStep = RDCU_SFR_STEP_OTHER;
        hc->SfrDetail = RDCU_SFR_AT_BRIDGE;
        ext->Signature = XHCI_EXTENSION_SIGNATURE;
        ext->TrailingSignature = XHCI_EXTENSION_TRAILING;
        hcdReadLogSwitches(hc);
        HcdBmeNotes(hc);
        HcdLogFlush(hc, XHCI_LOG_REASON_FAILURE, 1);
        return status;
    }

    status = RdcuMapWindow(hc->BarTranslated, hc->BarLength, &hc->BarVa);
    if (!NT_SUCCESS(status)) {
        hc->SfrStep = RDCU_SFR_STEP_MAP;
        /* Not at the address asked for, which nothing has touched yet. */
        if (status == STATUS_DEVICE_CONFIGURATION_ERROR) {
            hc->SfrDetail = RDCU_SFR_AT_BAR_HIGH;
        }
        if (RdcuPlatIsNt()) {
            ext->Signature = XHCI_EXTENSION_SIGNATURE;
            ext->TrailingSignature = XHCI_EXTENSION_TRAILING;
            hcdReadLogSwitches(hc);
            XhciLogNote(ext, "start.map.bar.low", hc->BarTranslated.LowPart);
            XhciLogNote(ext, "start.map.bar.high", (ULONG)hc->BarTranslated.HighPart);
            if (!hc->BmeSetCount && !hc->BmeFenceValid && !hc->BmeFailed &&
                hc->BmeNote == NULL) {
                HcdLogFlush(hc, XHCI_LOG_REASON_FAILURE, 1);
            }
        }
        hcdBmeEarlyNotes(hc);
        hcdRelease(hc);
        return status;
    }

    hcdReadEventRing(hc);
    status = HcdDmaOpen(hc);
    if (!NT_SUCCESS(status)) {
        hc->SfrStep = RDCU_SFR_STEP_DMA;
        hcdBmeEarlyNotes(hc);
        hcdRelease(hc);
        return status;
    }

    ext->DeliverUnderUsbportLockOnly = 0;
    ext->DeliverPerEndpointOnly = 0;
    ext->ArmThroughExOnly = 0;
    ext->RootHubReportThroughDpc = 0;
    ext->Signature = XHCI_EXTENSION_SIGNATURE;
    ext->TrailingSignature = XHCI_EXTENSION_TRAILING;
    hcdReadValues(hc, 1);
    hcdReadSilent(hc);
    hcdLogDelivery(hc);
    XhciLogNote(&hc->Core->Hc, "dma.map.own-uas-pump", hc->UasMapPump);
#if defined(XHCI_FLAVOUR_QEMU)
    HcdInjStart(hc);
#if defined(_M_IX86)
    /* Before any thread of this start is made (record 15 section 4.5.22). */
    hcdEndQemuRead();
#endif
#endif

    /* The resource packet, the window and the controller block are the
     * contract's start's now (the adapter's RdcuCtlStart, from RDCU_START
     * below; design record 0060, step W3); the interrupt's resource is
     * written again by this host's settings (HcdCtlStartSettings). */
    ext->InterruptVector = hc->IntVector;
    ext->InterruptLevel = (ULONG)hc->IntIrql;
    ext->InterruptMode = (ULONG)hc->IntMode;
    /* The BAR, a physical hardware address: at level 1, with the log
     * (design record 0064, section 9.3). */
    XhciLogNote(ext, "start.bar", hc->BarRaw.LowPart);
    XhciLogNote(ext, "start.mapregs", hc->MapRegisters);
    hcdXstatGrant(hc);
    /* The core opens its pool after reset, using these mapping resources. */
    status = HcdStageOpen(hc);
    if (!NT_SUCCESS(status)) {
        hc->SfrStep = RDCU_SFR_STEP_DMA;
        hcdBmeEarlyNotes(hc);
        hcdRelease(hc);
        return status;
    }
    /* The design record 13 section 11.4 reading, on the debug channel
     * too: the log ring has no reader until 26-A.8. */
    XHCI_DBG_VALUE("hcd: start, map registers granted", hc->MapRegisters);

    /* Record 15 section 4.4 (task 46.6): a holder of the line named
     * before anything is connected; diagnostic only. */
    if (hc->PollInput.EffectiveMode != XHCI_POLL_MODE_MSG4) {
        hcdHeldLine(hc);
    }
    HcdTimersOpen(hc);
    (VOID)InterlockedExchange((PLONG)&hc->InterruptOwed, 0);
    hc->DpcClosed = 0;

    /* Connected before the sequence, as usbport connected it before
     * StartController: XhciIsr claims nothing until the controller is
     * initialized, and the No Op self-test's completion needs the DPC.
     * Under a poll delivery nothing is connected (record 15 section 4); a
     * message's connection may still turn the delivery to a poll or a line
     * (hcdConnect), so what reads the delivery follows it. */
    status = hcdConnect(hc);
    if (!NT_SUCCESS(status)) {
        hc->SfrStep = RDCU_SFR_STEP_CONNECT;
        /* Mode 3's message not connected (record 15 revision 7) is
         * recorded first; a line connection's own failure is as before. */
        if (hc->PollDelivery == XHCI_POLL_DELIVERY_NONE) {
            HcdBmeNotes(hc);
            hcdLogRefused(hc);
        } else {
            hcdBmeEarlyNotes(hc);
        }
        if (hc->MsgVersion == 0) {
            hc->Interrupt = NULL;
        }
        hcdRelease(hc);
        return status;
    }

    /* The delivery, after the start's zeroing (record 15 section 4); a
     * poll leaves the routing quirk nothing to repair (36.3), nor does a
     * message (the IntDelivery the resource gave). */
    ext->EventDelivery = hc->PollDelivery;
    if (hc->PollDelivery == XHCI_POLL_DELIVERY_POLL) {
        hc->IntDelivery = XHCI_PIRQ_DELIVERY_POLL;
    }

    /* 36.38: stage B's Function Wake notifications (design record 14
     * section 8.7), enabled only with XhciSelectiveSuspend 1, read above;
     * at 0 DNCTRL keeps its reset value and is never written. The in-place
     * reinitializations (a resume's, a recovery's HCRST) keep it: only this
     * start zeroes the extension. */
    /* Selective suspend's completion workers provisioned first (design
     * record 14 section 3.12): one not had turns the switch off here. */
    hc->SuspHostReady = HcdSuspDoneStart(hc);
    RdcuXhciSuspConfigure(hc->Ctl, hc->SuspFound, hc->SuspValue,
                          hc->SuspHostReady != 0);
    ext->DnctrlEnables = hc->Core->SuspOn ? XHCI_DNCTRL_FUNCTION_WAKE : 0UL;

    /*
     * The core's start (rdc-usb-core record 0039, section 3.1): the poller
     * opened in its role (HcdCtlPollOpen), the connectors routed before the
     * reset (RDCU_STEP_BEFORE_RESET, task 34.3), XhciInitController, the
     * tolerance, firmware, quirk and stream values (HcdCtlStartValues), the
     * start generation and STARTED, the route repaired, INTx or mode 4's
     * readiness before the first interrupt is enabled
     * (RDCU_STEP_BEFORE_ENABLE, task 36.3; record 15 section 4.5.5), the
     * enables unless polled, the frame sampler and the tolerance clock,
     * admission last.
     */
    /* Inside the power gate, a power entry for the contract (G4): no
     * suspend or resume runs beside the core's start; none of its steps,
     * this host's step points included, takes the gate. */
    /* The adapter preserves the final delivery quirk at its reset. */
    HcdPowerGateEnter(hc);
    started = hcdStartContract(hc);
    HcdPowerGateLeave(hc);
    /* The adapter can return after zeroing the extension and before
     * restoring its signatures (xhci_adapt.c:1758,1830,1871,1892).
     * The log discarded the bridge notes in that case. */
    if (started != RDCU_OK && hcdBmeNotesPending(hc) &&
        ext->Signature != XHCI_EXTENSION_SIGNATURE) {
        ext->Signature = XHCI_EXTENSION_SIGNATURE;
        ext->TrailingSignature = XHCI_EXTENSION_TRAILING;
        hcdReadLogSwitches(hc);
        HcdBmeNotes(hc);
    }
    XhciLogNote(ext, "pci.cfg.status", hc->ConfigLastStatus);
    XhciLogNote(ext, "pci.cfg.info", hc->ConfigLastInformation);
    hcdVersionCounters(hc);
    if (started != RDCU_OK) {
        /*
         * The failed start's handshake (record 0039, section 3.5): the core
         * has stopped the controller (its memory kept when the halt was
         * not proven), closed the poller and shut the controller's timers,
         * and freed nothing. A refused controller drives nothing: the
         * connectors go back before any release; then the interrupt
         * disconnected and drained, the core closed, the delivery drained
         * and the core released (no completion, no kept notice), as
         * hcdRelease makes them; never the stop.
         */
        status = (started == RDCU_E_FAILED)
                     ? STATUS_DEVICE_CONFIGURATION_ERROR
                     : (started == RDCU_E_NOMEM)
                     ? STATUS_INSUFFICIENT_RESOURCES
                     : (!NT_SUCCESS(hc->CtlStepStatus) ? hc->CtlStepStatus
                                                       : STATUS_UNSUCCESSFUL);
        hcdRecordContractFailure(hc, started);
        hcdPswEnd(hc);
        /* Release clears the cancel word. A GONE start may still have
         * firmware debt in the core, so skip hand-back to avoid resetting
         * a controller being removed. Other failures still owe it
         * (question 1585). */
        hc->HandBackOwed = (started != RDCU_E_GONE);
        hcdRelease(hc);
        /* The pool HcdSuspDoneStart provisioned (hcd_susp.c). */
        HcdSuspDoneDrain(hc);
        /* No thread ever ran to poll, and the half-built start's fatal
         * status or its stop's mask failure is the reading a refused start
         * leaves; the mirrors are embedded scalars, so the poll is safe
         * after the release. */
        XhciCountersPoll(hc->Core);
        HcdCountersHostTrace(hc);
        /*
         * Task 38.11, D5 (design record 17 section 4.14.7): every refusal of
         * the initial start at the controller's sequence flushes the ring
         * with the counter dump as a refused delivery does (hcdLogRefused,
         * which mode 4's refusal made at its step), so with
         * XhciLogDebugView 1 DebugView shows why there was a Code 10 - the
         * version words included - at XhciLogVerbosity 0.
         */
        if (started == RDCU_E_FAILED || hcdBmeNotesPending(hc)) {
            HcdLogFlush(hc, XHCI_LOG_REASON_FAILURE, 1);
        }
        return status;
    }

    /* After the core's start, this host's own steps; a failure here is
     * undone by the whole stop order (record 0039, section 3.1). Selective
     * suspend's callback thread (design record 14 section 6.1, task
     * 36.32), while the switch is on, before the enum thread that queues
     * to it; without it no idle callback is called and stage A otherwise
     * runs. */
    if (!NT_SUCCESS(HcdSuspCbStart(hc))) {
        XhciLogNote(ext, "susp.cbthread.failed", 1);
    }
    /* Record 17 section 4.13.6: before the thread that asks it runs. */
    hcdIsoAcquire(hc);
    /* The leg below runs at IRQL PASSIVE_LEVEL inside hcdStartBody, holding
     * the door gate and no spin lock. */
#if defined(XHCI_FLAVOUR_QEMU)
    /* Task 50.27's leg (record 15 section 4.5.21): XhciQemuStartFailLate
     * (machine-wide) fails the start here, after the idle callback thread
     * exists, so the failed start's stop joins it. */
    {
        ULONG late;

        late = 0;
        (VOID)HcdCtlQemuReadMachineDword(L"RdcUsbQemuStartFailLate", &late);
        if (late != 0) {
            XhciLogNote(ext, "qemu.start.faillate",
                        (hc->SuspCb != NULL) ? 1UL : 0UL);
            hc->SfrDetail = RDCU_SFR_AT_TEST;
            hc->HandBackOwed = 1;
            hcdStopBody(hc);
            return STATUS_UNSUCCESSFUL;
        }
    }
#endif
    /* Mode 4 (record 15 section 4.5.6): the start's No Op must have come by
     * the message before the start succeeds; the controller thread, whose
     * pass could drain it, is not running yet. Refused as a failed thread
     * start is stopped. */
    status = HcdMsg4NoOpSeen(hc);
    if (!NT_SUCCESS(status)) {
        hc->SfrDetail = RDCU_SFR_AT_NOOP;
        hcdLogRefused(hc);
        hc->HandBackOwed = 1;
        hcdStopBody(hc);
        return status;
    }
    status = hcdThreadStart(hc);
    if (!NT_SUCCESS(status)) {
        hc->SfrDetail = RDCU_SFR_AT_THREAD;
        hc->HandBackOwed = 1;
        hcdStopBody(hc);
        return status;
    }
    hc->ControllerStarted = 1;
    /* Design record 0060, section 18.2: on VMM the shutdown's thread,
     * parked until the shutdown or the next stop. */
    HcdPowerShutPark(hc);
    return STATUS_SUCCESS;
}

/*
 * The stop (rdc-usb-core record 0039, sections 3.2 and 6): this host's
 * steps around the core's XhciCtlStop, in usbport's order kept by the
 * core (the interrupts disabled, the controller stopped with its proof or
 * its memory kept, then the resources). Safe to call on a controller that
 * is not started. IRQL: PASSIVE_LEVEL.
 * The door gate is held by the caller (HcdStopController, or hcdStartBody's
 * failure paths) and no spin lock; it takes the controller lock once,
 * around XhciSuspControllerDownLocked, and enters the power gate before the
 * contract's stop, which lets it go at the halted step (RdcuSvcCtlStep).
 */
static VOID hcdStopBody(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext;
    KIRQL oldIrql;
    ULONG proven;
    ULONG publish;

    XHCI_DBG_TEXT("hcd: stop controller");
    ext = &hc->Core->Hc;
#if defined(XHCI_FLAVOUR_QEMU)
    /* Leg T3's reading (record 15 section 7.2.12): each child Dx still
     * pended at the stop's entry, before the bar. */
    HcdSuspQemuStopNote(hc);
#endif
    /* The finer timer first of all (record 15 section 7.2.5): stopped and
     * barred, so its thread gives a held request back at once; joined
     * late, below. */
    HcdTmrStopEarly(hc);
    XhciControllerLockAcquire(ext, &oldIrql);
    /* Selective suspend's epoch and admission (design record 14 section
     * 4.4): the stop's device teardown settles every slot at its unlink. */
    XhciSuspControllerDownLocked(hc->Core);
    XhciControllerLockRelease(ext, oldIrql);
    /* Task 50.30 step 3 (design record 17 section 4.15.3): the thread's
     * command wait ends at its next slice before the join below, which
     * would otherwise wait out its second phase; a query-stop's bit is
     * this one's from here. The stop's cancel word, in the contract's
     * terms. */
    HcdEnumLeaveRaise(hc->Core, HCD_LEAVE_STOP);
    HcdEnumLeaveClear(hc->Core, HCD_LEAVE_QSTOP);
    /* The contract's cancel word before the thread is joined (design
     * record 0060, section 4; question 1527): its waits end at once; a
     * surprise removal has set "gone" already, which this leaves. */
    RdcuSvcWaitCancel((RDCU_HOST *)hc, RDCU_CANCEL_STOPPING);
    publish = hc->PerfEnabled && hc->Core->ThreadRunning;
    hcdThreadStop(hc);
    /* From here the stop's and the release's own waits (the core's waits
     * for the controller's halt among them) end for "gone" alone, as the
     * contract has them (StopWaits, rdcu_hcd_svc.c). */
    hc->StopWaits = 1;
    /* Record 17 section 4.13.6: the thread, the statement's one caller,
     * is joined. */
    HcdCtlIsoRelease(hc);
    /*
     * The power gate only now, the thread joined (rdc-usb-core record
     * 0039, section 3.2): the thread holds the gate across each pass, so
     * a stop that held it while waiting for the thread would wait for
     * ever. It is held from here through the halt and the connectors'
     * hand-back, which the core's RDCU_STEP_HALTED hands this host
     * (RdcuSvcCtlStep): there the lifetime stops being started inside it,
     * after the poller's containment, which reads ControllerStarted, so a
     * power IRP that waited for the gate finds nothing started and touches
     * no hardware (hcd_power.c), and one that took it first finished its
     * suspend or resume before the halt; and it is let go before the
     * devices go and the threads and workers are joined, which a power
     * path may be holding up.
     */
    HcdPowerGateEnter(hc);
    /* The contract's stop (design record 0060, section 4), the gate held
     * as its adapter expects; the controller told gone when the cancel
     * word says so (a surprise removal), else stopped. HcdEnumDrop
     * publishes the root-hub teardown acknowledgement after dropping
     * devices, so the hub can release its PDOs. */
    proven = RdcuCtlStop(hc->Ctl,
                         (hc->CancelGone != 0) ? RDCU_TRUE : RDCU_FALSE)
                 ? 1UL
                 : 0UL;
    if (proven && hc->BarVa != NULL && ext->ResourceBase != 0) {
        /* Mode 4's proof of silence for its release (record 15 section
         * 4.5.4): the stop read back halted. */
        hc->Msg4Halted = 1;
    }
    /* Task 48.33 (design record 13 section 11.11.6, step 4): an unproven
     * stop with staging releases every child PDO's held requests once the
     * devices have gone, as the core's stop did through HcdIoParkCloseAll,
     * which the adapter answers 0 for a host of the contract (design record
     * 0060, step W4): this host's own (hcd_io.c), its count noted after
     * the core's. */
    if (hc->Core->CommonBufferPinned && hc->Core->Staging) {
        XhciLogNote(ext, "stage.parked.released", HcdIoParkReleaseAll(hc));
    }
    /* An unproven stop without staging keeps its devices (the core's
     * HcdIoDeviceDrain), which then reach the adapter's HcdCfgFailDevice,
     * which has no word of this host's slow IRPs: the ones queued and
     * deferred, which hold no DMA and no failed controller serves, are
     * completed DEVICE_NOT_RESPONDING here, as this driver's own
     * HcdCfgFailDevice completed them before design record 0060, step W4.
     * The thread is joined; the power gate was let go at the contract's
     * halted step (HcdCfgShutFlush). */
    if (hc->Core->CommonBufferPinned && !hc->Core->Staging &&
        !hc->Core->StopFenced) {
        XhciLogNote(ext, "cfg.held.failed", HcdCfgShutFlush(hc));
    }
    /* The idle callback thread's handoff, once the enum thread has exited
     * and the devices' slots are settled at their unlink (design record 14
     * section 4.4). */
    HcdSuspCbStop(hc);
    /* The thread's deferred completions done before anything of the
     * controller goes (hcd_susp.c). */
    HcdSuspDoneDrain(hc);
    /* The finer timer's thread joined (record 15 section 7.2.5): every
     * child D-IRP this controller held is completed and every completion
     * worker has left, and no power path takes the door gate held here,
     * so the join waits behind no power IRP; before the release, outside
     * the power gate. */
    HcdTmrJoin(hc);
    if (hc->BarVa != NULL || hc->Dma != NULL || hc->Interrupt != NULL ||
        hc->MsgVersion != 0 || HcdMsg4Live(hc)) {
        hcdRelease(hc);
    } else {
        /* Nothing of the controller to give back (a stop again, or one
         * after a start that failed before its resources): the cancel word
         * cleared all the same, so the next start begins with none. */
        HcdCancelClear(hc);
    }
    /* The thread's last poll ran before the disable above. */
    XhciCountersPoll(hc->Core);
    HcdCountersHostTrace(hc);
    if (publish) {
        hcdPerfPublish(hc, 1);
    }
    hc->ControllerStarted = 0;
}

/*
 * The start and the stop, each under the door gate (hcd_door.c), so a
 * snapshot window or a controller-information request never reads an
 * extension the start is zeroing or a BAR the stop is unmapping. The
 * controller thread never takes the gate, so the stop may wait for it
 * there. IRQL: PASSIVE_LEVEL.
 * Takes the door gate (an event, not a spin lock) for the whole start and
 * lets it go before the mode 4 record; no spin lock is held by the caller
 * or taken here.
 */
NTSTATUS HcdStartController(PHCD_CONTROLLER hc, PIRP irp)
{
    NTSTATUS status;

    HcdDoorGateEnter(hc);
    status = hcdStartBody(hc, irp);
    /* The start-decision event on every outcome (design record 18 section
     * 9): the grant as the resources gave it (0 none, 1 line, 2 message),
     * the final delivery and reason, and the status. */
    HcdMsiTraceStart(hc,
                     (hc->MsgDescriptors != 0) ? 2UL
                                               : (hc->HaveInterrupt ? 1UL : 0UL),
                     status);
    HcdDoorGateLeave(hc);
    /* Task 50.4 (record 15 section 4.5.20): a refusal by mode 4 recorded
     * where the USB Tree reads it without a started controller. */
    HcdMsg4RecordStart(hc, status);
    /* Design record 0058, section 4: a successful start counted once. */
    if (NT_SUCCESS(status)) {
        HcdUstorControllerStart(hc);
    }
    return status;
}

/* ------------------------------------------------------------------ */
/* The start-failure record (design record 0261)                       */
/* ------------------------------------------------------------------ */

#define HCD_SFR_VALUE           L"RdcUsbStartFailure"

typedef struct _HCD_SFR_READ {
    ULONG Present;
    ULONG Binary;               /* a REG_BINARY                            */
    ULONG Total;                /* the value's whole length                */
    ULONG Length;               /* the bytes copied into Data              */
    UCHAR Data[RDCU_SFR_O_STEP + 4];
} HCD_SFR_READ, *PHCD_SFR_READ;

/* The value's first bytes (RdcuSfrNeedsClear judges them). IRQL:
 * PASSIVE_LEVEL. Takes no lock; the caller holds no spin
 * lock (RtlQueryRegistryValues calls it). */
static NTSTATUS NTAPI hcdSfrTake(PWSTR ValueName, ULONG ValueType,
                                 PVOID ValueData, ULONG ValueLength,
                                 PVOID Context, PVOID EntryContext)
{
    PHCD_SFR_READ r;
    PUCHAR from;
    ULONG n;
    ULONG i;

    UNREFERENCED_PARAMETER(ValueName);
    UNREFERENCED_PARAMETER(Context);

    r = (PHCD_SFR_READ)EntryContext;
    if (!XhciRegCallSeen(ValueType, ValueLength)) {
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }
    r->Present = 1;
    n = (ValueData != NULL) ? ValueLength : 0;
    if (n > sizeof(r->Data)) {
        n = sizeof(r->Data);
    }
    from = (PUCHAR)ValueData;
    for (i = 0; i < n; i++) {
        r->Data[i] = from[i];
    }
    r->Length = n;
    r->Total = (ValueData != NULL) ? ValueLength : 0;
    r->Binary = (ValueType == REG_BINARY) ? 1UL : 0UL;
    return STATUS_SUCCESS;
}

/*
 * rdcu_hcd.h: the record of this start's outcome. A failure writes the
 * step the start recorded (hc->SfrStep, set where it failed), its status
 * and codes, the resources the start was given where it read them (none
 * for a refusal before the resources), the driver's version and the
 * count of this device object's failed starts in a row. A success reads the value
 * first and writes the cleared record only over a failure record (or a
 * value it does not recognise), so a machine whose controllers never
 * failed sees no write. A key that will not open, or a write that fails,
 * changes nothing of the start; the outcome is noted in the log. IRQL:
 * PASSIVE_LEVEL, the PnP start's thread, before the start IRP completes,
 * so no removal can delete the extension under it. Takes no lock of its
 * own (XhciLogNote takes the controller lock and lets it go); the caller
 * holds no spin lock (registry calls).
 */
VOID HcdCtlSfrRecord(PHCD_CONTROLLER hc, NTSTATUS status)
{
    RTL_QUERY_REGISTRY_TABLE table[2];
    HCD_SFR_READ read;
    RDCU_SFR_IN in;
    UCHAR rec[RDCU_SFR_BYTES];
    UNICODE_STRING name;
    HANDLE key;
    NTSTATUS written;
    PUCHAR p;
    ULONG failed;
    ULONG res;
    ULONG i;
    const XHCI_EXTENSION *ext;
    const XHCI_INIT_EVIDENCE *evidence;
    const XHCI_PORT_MAP *map;

    failed = NT_SUCCESS(status) ? 0UL : 1UL;
    /* The count is of failed starts in a row, counted before any registry
     * call, so a failure whose record was not written still counts. */
    if (failed) {
        hc->SfrAttempts++;
    } else {
        hc->SfrAttempts = 0;
    }
    if (!NT_SUCCESS(IoOpenDeviceRegistryKey(hc->Pdo, PLUGPLAY_REGKEY_DRIVER,
                                            KEY_READ | KEY_WRITE, &key))) {
        XhciLogNote(&hc->Core->Hc, "start.sfr.key", failed);
        return;
    }
    if (!failed) {
        p = (PUCHAR)table;
        for (i = 0; i < sizeof(table); i++) {
            p[i] = 0;
        }
        read.Present = 0;
        read.Binary = 0;
        read.Total = 0;
        read.Length = 0;
        table[0].QueryRoutine = hcdSfrTake;
        table[0].Flags =
            RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_NOEXPAND;
        table[0].Name = (PWSTR)HCD_SFR_VALUE;
        table[0].EntryContext = &read;
        (VOID)RtlQueryRegistryValues(RTL_REGISTRY_HANDLE, (PWSTR)key, table,
                                     NULL, NULL);
        if (!read.Present ||
            !RdcuSfrNeedsClear(read.Data, read.Length, read.Total,
                               (int)read.Binary)) {
            (VOID)ZwClose(key);
            return;
        }
    }
    p = (PUCHAR)&in;
    for (i = 0; i < sizeof(in); i++) {
        p[i] = 0;
    }
    in.Driver = RDCU_SFR_DRV_XHCI;
    in.DriverVersion = XHCI_VER_PACKED;
    in.Step = failed ? hc->SfrStep : RDCU_SFR_STEP_NONE;
    in.Status = (ULONG)status;
    in.Attempt = hc->SfrAttempts;
#if defined(XHCI_FLAVOUR_QEMU)
    in.Flags = RDCU_SFR_F_TEST;
#endif
    if (failed) {
        in.Detail = hc->SfrDetail;
        in.Detail2 = hc->SfrDetail2;
        ext = &hc->Core->Hc;
        if (in.Step == RDCU_SFR_STEP_OF_INIT(in.Detail)) {
            evidence = &ext->InitEvidence;
            in.Flags |= RDCU_SFR_F_INIT;
            in.InitIdentity[RDCU_SFR_ID_CAP_DWORD0] = evidence->CapDword0;
            in.InitIdentity[RDCU_SFR_ID_HCSPARAMS1] = evidence->HcsParams1;
            in.InitIdentity[RDCU_SFR_ID_HCSPARAMS2] = evidence->HcsParams2;
            in.InitIdentity[RDCU_SFR_ID_HCSPARAMS3] = evidence->HcsParams3;
            in.InitIdentity[RDCU_SFR_ID_HCCPARAMS1] = evidence->HccParams1;
            in.InitIdentity[RDCU_SFR_ID_HCCPARAMS2] = evidence->HccParams2;
            in.InitIdentity[RDCU_SFR_ID_DBOFF] = evidence->DbOff;
            in.InitIdentity[RDCU_SFR_ID_RTSOFF] = evidence->RtsOff;
            for (i = 0; i < RDCU_SFR_STEP_WORDS; i++) {
                in.InitWord[i] = evidence->StepWord[i];
            }
            in.WaitedUs = evidence->WaitedUs;
            in.InitValid = evidence->Valid;
            in.InitStep = evidence->Step;
        }
        /* The layout has an early check before preflight. Private
         * routing (PSW) runs before the reset despite its step number. */
        if (in.Detail >= XHCI_INIT_STEP_PORT_MAP &&
            in.Step == RDCU_SFR_STEP_OF_INIT(in.Detail) &&
            (in.Detail != XHCI_INIT_STEP_LAYOUT ||
             ext->PortMapStatus != XHCI_CAPS_BAD_PARAM)) {
            map = in.Detail < XHCI_INIT_STEP_PORT_MAP_RECHECK ||
                  in.Detail == XHCI_INIT_STEP_PSW
                      ? &ext->PreflightPortMap : &ext->PortMap;
            in.Flags |= RDCU_SFR_F_PORTMAP;
            in.UsbCapabilityCount = map->UsbCapabilityCount;
            in.SkippedProtocolCount = map->SkippedProtocolCount;
            in.TrimmedProtocolCount = map->TrimmedProtocolCount;
            for (i = 0; i < RDCU_SFR_MAP_MAX && i < in.UsbCapabilityCount; i++) {
                in.UsbCapabilityEvidence[i] = map->UsbCapabilityEvidence[i];
                in.UsbCapabilityDetail[i] = map->UsbCapabilityDetail[i];
            }
        }
    }
    /* The resources this start read (hcdParseResources): none for a
     * refusal before them, whose fields still hold an earlier start's. */
    res = failed && hc->SfrStep != RDCU_SFR_STEP_LOWER &&
          hc->SfrStep != RDCU_SFR_STEP_REFUSED &&
          hc->SfrStep != RDCU_SFR_STEP_RES_NONE;
    if (res && hc->HaveMemory) {
        in.BarLow = hc->BarRaw.LowPart;
        in.BarHigh = (ULONG)hc->BarRaw.HighPart;
        /* The address refused: on NT the translated one, which is mapped;
         * under VMM the high one. */
        if (in.Step == RDCU_SFR_STEP_MAP && in.Detail == RDCU_SFR_AT_BAR_HIGH &&
            (hc->BarTranslated.HighPart != 0 || !RdcuPlatIsVmm())) {
            in.BarLow = hc->BarTranslated.LowPart;
            in.BarHigh = (ULONG)hc->BarTranslated.HighPart;
        }
        in.BarLength = hc->BarLength;
        in.Flags |= RDCU_SFR_F_MEMORY;
    }
    /* The grant as the raw descriptor gave it, not the delivery chosen
     * from it (a message grant may have fallen back to polling): a
     * message grant's Level packs its count (hcdParseResources), so the
     * count is recorded in its place. */
    if (res && hc->IntRaw.Count != 0) {
        in.IntVector = hc->IntVector;
        in.Flags |= RDCU_SFR_F_INTERRUPT;
        if ((hc->IntRaw.Flags & CM_RESOURCE_INTERRUPT_MESSAGE) != 0) {
            in.Flags |= RDCU_SFR_F_MESSAGE;
            in.IntLevel = hc->MsgRawCount;
        } else {
            in.IntLevel = hc->IntRaw.Level;
        }
    }
    RdcuSfrBuild(rec, &in);
    RtlInitUnicodeString(&name, HCD_SFR_VALUE);
    written = ZwSetValueKey(key, &name, 0, REG_BINARY, (PVOID)rec,
                            RDCU_SFR_BYTES);
    (VOID)ZwClose(key);
    XhciLogNote(&hc->Core->Hc, "start.sfr",
                in.Step | (NT_SUCCESS(written) ? 0UL : 0x80000000UL));
}

/* The stop's flush carries the counter block, and it is the last: the
 * thread has gone and the next start zeroes the ring. A shutdown's thread
 * still running (design record 0060, section 18.2) is joined first,
 * before the door gate it takes. IRQL: PASSIVE_LEVEL.
 * Takes the door gate (an event, not a spin lock) for the whole stop and
 * the flush; no spin lock is held by the caller or taken here. */
VOID HcdStopController(PHCD_CONTROLLER hc)
{
    /* Design record 0060, section 18.2: the shutdown's thread told to leave
     * and joined, before the door gate it takes. */
    HcdPowerShutJoin(hc);
    HcdDoorGateEnter(hc);
    hcdStopBody(hc);
    HcdLogFlush(hc, XHCI_LOG_REASON_STOP, 1);
    HcdDoorGateLeave(hc);
}

/*
 * The shutdown's hand-back where the platform is VMM (design record 0060,
 * section 18; questions 1750 to 1752): called on the shutdown's thread
 * (hcd_power.c, hcdShutThread) for the shutdown's D3 or the direct
 * transition, once RdcuS5HandBackWhy has answered RDCU_S5HB_YES inside the
 * power gate, after the suspend, the latch and flush, the switchover's
 * release and the shutdown's quirks, the gate let go, and before the D3
 * goes down or the system IRP completes. The relations notice held
 * (ShutQuiet, which the next start clears), the hand-back marked owed,
 * then the stop in today's order (hcdStopBody): the controller thread
 * joined, the contract's stop on the suspended controller, the devices
 * dropped, the release, and RdcuCtlBiosReturn with the BAR still mapped
 * (hcdRelease, hcdHandBack), its outcome logged; the shutdown goes on
 * whatever it answers. Then at once `finish`, which sends the D3 down or
 * completes the system IRP: between the hand-back's last write and that,
 * only the BAR's unmap, the counters' read and two notes, none of which
 * waits (design record 0060, section 18.5). What the held notice kept
 * from Plug and Play is noted after it, then the stop's flush. IRQL:
 * PASSIVE_LEVEL (the shutdown's thread). Takes the door gate (an event, not a spin lock) for the whole
 * stop, as HcdStopController; the caller holds no spin lock and not the
 * power gate, which hcdStopBody takes.
 */
VOID HcdCtlShutHandBack(PHCD_CONTROLLER hc, HCD_SHUT_FINISH finish)
{
    HcdDoorGateEnter(hc);
    hc->ShutQuiet = 1;
    hc->HandBackOwed = 1;
    hc->HandBackBySet = 1;
    hcdStopBody(hc);
    finish(hc);
    /* A stop that reached no release (nothing of the controller left to
     * give back) leaves none owed. */
    hc->HandBackOwed = 0;
    hc->HandBackBySet = 0;
    XhciLogNote(&hc->Core->Hc, "shut.quiet", (ULONG)hc->ShutQuietHeld);
    HcdLogFlush(hc, XHCI_LOG_REASON_STOP, 1);
    HcdDoorGateLeave(hc);
}
