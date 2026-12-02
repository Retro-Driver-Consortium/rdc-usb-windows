# 0139. Pair the Windows xHCI hosts with failed-abort reporting

## Scope and decision

Return the failed hardware abort without a drain promise, and retain the
existing pipe close and explicit cycle waits (maintainers). This pairs
Windows with rdc-usb-core record 0095 and host contract 0.38, as stated
at RdcuXferCancel in src/include/rdcuhost.h. The core can return RDCU_E_IO
after a failed Stop Endpoint, another quiesce failure, or a refused Set
TR Dequeue. Recovery, departure, or stop and release can still complete or
keep the marked transfers. Their core-facing storage must survive.

xHCI98: ABORT_PIPE completed at once with hcdCfgAbort's INTERNAL_HC_ERROR
(hcd_cfg.c 5186-5193, 7738-7758).

## Windows pairing

1. In the Own VxD class adapter, AdDrain handles RDCU_E_IO as a no-drain
   result, using the same settlement as RDCU_E_CANCELLED. An outstanding
   owner is orphaned and its class transfer completes once as cancelled.
   Its slot, transfer descriptor, and bounce storage stay with the core,
   and the slot is never reused. A late callback does not complete the
   class transfer again. Hold the pipe against new submissions.
2. RdcuClPipeCancel and RdcuClPipeReset return RDCUCL_E_FAILED for
   RDCU_E_IO. The class header (rdc-usb-function-drivers
   src/include/rdcuclle.h) supplies this general operation failure.
   RDCUCL_E_IO describes a transfer error on the bus. A failed abort
   does not establish device departure or a kept
   disposition, so GONE and KEPT would misstate its result. A failed
   drain sends no pipe reset. The cancel-word result still maps to GONE.
3. The EP0 timeout keeps its timeout answer for an unfinished transfer.
   It drops the adapter's reference to the unfinished control block and
   leaves the block, event and bounce buffer valid for the core's late
   completion or kept notice. The other settlement sites take their
   results from RdcuPipeClose, RdcuDevSelectAlt, RdcuDevReset or the
   device-reset end upcall. Their contracts are unchanged.
4. WDM ABORT_PIPE already uses the configuration result's ExactStatus
   in RdcuSvcXhciCfgDone. The core now supplies
   HCD_USBD_INTERNAL_HC_ERROR, which reaches the URB as
   USBD_STATUS_INTERNAL_HC_ERROR. This completes the abort request.
   Transfer IRPs retain their existing completion and parking paths.
   The three work-form cancel calls in the EHCI USB interface still
   use the EHCI core, whose result is unchanged.

## Known limit and follow-up

The Own VxD image ([record 0085](0085-msbv-own-body.md)) can still reach
the close wait through AdClose on a class pipe close or live-device
unbind, and the explicit cycle wait through RDCU_RESET_CYCLE. If a
failed abort leaves marked transfers needing the same work sequence
for recovery, either entry can still wait for that work. This is the
limit retained by rdc-usb-core record 0095 (maintainers). The
rdc-usb-dos copy of the adapter owes the same AdDrain pairing for
release 3. The Windows core pins are left to the integration step.

## Checks

Build the Own VxD against contract 0.38 with the adapter compiled under
the normal warning-as-error flags. There is no existing Windows host
suite for the class adapter. Add a host regression that runs the real
adapter with a fake core cancel returning RDCU_E_IO while a transfer is
outstanding. Exercise class cancel and reset, check the failed answer,
held pipe and retained orphan, and deliver a late callback to check
single completion. Record the commands and results in
[the test record](../testing/xhci-abort-failed-stop-pairing.md).
