# NDIS 5 miniport: a reset while asleep can stay pending, and 98 first edition can announce a link before the wake is done

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open. Found by reading the code only; no reading in a guest or on a computer has shown either part.

Both concern `src/wdm/net/ndis5/rdcu_n5_data.c`, the x86 `rdcunet.sys` of the USB4 network adapter. Design record 0267, section 4.2.2, names them.

## A reset while the upcall queue is stopped (98 first edition, 98 SE and Me)

On these systems the driver completes sends and resets from its timer routine, through one queue. Going to sleep (D3) stops that queue; on 98 SE and Me it also cancels both timers. If NDIS asks for a `MiniportReset` in that window, the driver answers NDIS_STATUS_PENDING and queues the completion, and a stopped queue sets no timer. The reset then stays pending until the queue is started again: by the wake, the halt, or a further sleep request if one reaches the worker. The XP DDK's MiniportReset page says further requests wait for the reset, so the wake could wait for it in turn. Whether NDIS dispatches a reset there is not known.

Fix to consider: complete a reset from a path that runs while receive delivery is stopped, with a host test of a reset between the stop and the completion of the power request.

## The link announced before the wake is complete (98 first edition)

On first edition the link status is indicated from the timer routine. At a wake (D0) the worker opens the connection manager before it queues the completion of the power request. If the link comes up in between, the routine can indicate the connection while the adapter still counts as asleep, and what a protocol sends at once is refused as link down.

Fix to consider: hold the link indication from the start of the wake until NdisMSetInformationComplete, with a host test that runs the timer between the two.
