# 0140 - Bound USB Tree waits while the controller is busy

## USB eject from the window and tray (HIGH 1 and LOW)

After confirmation, a plain USB stop runs on a CreateThread worker. Its
heap job owns the confirmed instance IDs, action arguments and answer.
The worker takes the existing cross-process eject mutex, makes fresh
private walks and keeps the last device-change check before CONFIGMG.
The loaded API table and OS version are read-only after startup on the
release 1 systems. The UI thread allocates both private walk arrays and
a 65538-byte relations buffer before starting the worker, and frees
them after the thread exits or if starting fails. The x86 Tree uses
the single-threaded MSVC runtime. The worker and its callees must make
no CRT heap calls and use no CRT routine with mutable shared state.
The Tree's tr_printf and tr_sprintf use its own bounded formatter with
caller-owned text and local state. The byte and string primitives on
this path operate on their arguments alone.
The Windows 2000 Code 24 fact used for revalidation is captured before
handoff. A new stopped mark comes back in the answer and is applied on
the UI thread. The worker neither reads the displayed walk nor writes
the UI's list of stopped devices. The legacy WINWDM-backed walk retains its
synchronous path, since that API uses mutable global state and is outside
release 1. The command-line USB stop uses the
same transaction synchronously.

The hidden tray window receives a WM_APP completion. A nonblocking
thread-handle check also collects the result if posting fails. The
existing action guard spans confirmation, the worker and its answer,
including the existing elevation offer. Automatic polls and model refreshes
are deferred until the result arrives, so a UI CONFIGMG walk cannot queue
behind the removal. The main window's status bar
shows the pending stop. Closing that window suppresses a successful
answer. A failed answer uses an unowned message box, including the
elevation offer when available. A process exit requested during a
stop closes the visible window and removes the icon, keeping the
hidden receiver and process alive until the worker finishes. During
that wait the tray suppresses its own input and polling messages,
and cancels click and model-refresh timers when it receives their
messages. The hidden receiver is destroyed when the stop finishes.
Power and device broadcasts follow the normal handlers and session
messages follow the default window procedure. Result
wording, success and failure icons, and the Windows 98 SE/ME accepted
query followed by removal stay as before. The ten-second mutex wait for
this USB stop is on its worker. The unit eject and restart entry points
refuse while it is running.

The tunnel unit eject itself stays open. Its driver query, Windows
removal, mark, tunnel watch and elevation path make a separate
transaction with their own state and message pumping. That path and
restart retain their existing mutex behavior when started on their
own.

xHCI98: its Tree's hold and Quick Save workers hand heap job answers
back through WM_TRHOLD and WM_TRQS (xhcitr.c, hold_thread and qs_thread).
Their callers allocate the workers' scratch for the single-threaded CRT.
Its Tree still calls CONFIGMG QueryRemove and Remove on the UI thread
(usb_eject_ui to usb_run). Its connection manager makes its own CONFIGMG
calls on a call worker (src/cm/cm_ejectos.c). The dispatch of a plain
USB stop here adopts the Tree's worker pattern. The cross-process
mutex timeout is paid there as part of the whole transaction.

### Eject worker call audit

- Dispatch and transaction: usb_eject_thread, usb_run, usb_after,
  usb_call_available, usb_facts, usb_set_buf, usb_relations, env_w2k and
  dn_started use the job, automatic storage or startup state. The only
  message call is PostMessageA. The native CONFIGMG callbacks are Eject,
  QueryRemove, Remove, ListSize and List.
- Mutex: ej_lock, ej_unlock, env_ns, make_sa and proc use OpenMutexA,
  CreateMutexA, WaitForSingleObject, ReleaseMutex and CloseHandle.
  GetModuleHandleA and GetProcAddress find AllocateAndInitializeSid,
  FreeSid, InitializeSecurityDescriptor, InitializeAcl,
  AddAccessAllowedAce and SetSecurityDescriptorDacl in Advapi32.
  The SID calls use the Windows API's own storage.
- Walk: walk_into, walk_from, walk_find_id, dn_read, cm_prop, dword_prop,
  prop_ok, prop9x, reg_text, driver_key_path and join use caller storage,
  stack storage and RegOpenKeyExA, RegQueryValueExA and RegCloseKey.
  The native CONFIGMG callbacks are Locate, Child, Sibling, DeviceId,
  Property and Status. tr_wcm_whole
  short-circuits on the worker path because WINWDM is inactive.
- Tree helpers: tr_text_init, tr_put, tr_printf, tr_sprintf, tr_vprintf,
  tr_ch, tr_num, tr_copy, tr_eq, tr_up, tr_starts_ci, tr_tidy_name,
  tr_letters_add, tr_node_is_hid, tr_node_is_hub, tr_msz_has_prefix,
  tr_usb_ios_disk, tr_msz_has, tr_held_for_eject, tr_usb_recheck,
  tr_id_in, tr_usb_rule, tr_usb_answer_nt, tr_usb_answer9x,
  tr_eject_cr, tr_fill1 and tr_usb_after_kind use local state and
  immutable text.
- Shared installer helpers: inst_ids_split, inst_dev_canon, name_ids,
  inst_pci_vendev, inst_hex4, inst_upper, inst_xhci_name, inst_nhi_name,
  name_row, name_put, inst_name_base,
  inst_tb_is_nhi, inst_tb_is_usbhc, inst_tb_candidate, inst_msz_class,
  inst_msz_has, inst_eq, inst_eqn, inst_eject_nt, inst_eject9x_query,
  inst_eject9x_remove and inst_eject_code use local state and immutable
  tables. Byte and string operations here and in the Tree use no CRT
  locale, formatting, error or heap state. The CRT calls are memory and
  string primitives (memcpy, memset, strlen, strchr, strstr, strcmp,
  strcpy and strcat).

## Forwarded descriptor reads (HIGH 2)

A forwarded hub descriptor IRP has a 500 ms queue budget, measured by
the existing interrupt-time clock. A one-shot timer and DPC expire
queued requests even while the controller thread holds the power gate
in a long pass. The controller lock and the existing cancel-routine
claim arbitrate timer, serve, cleanup and flush. Completion takes place
with the lock released. The queue close cancels an armed timer or
waits for its callback's last use of the controller. Once taken, a
request whose queue budget has expired is refused before forwarding.
A request claimed for service within the queue budget keeps the
existing five-second transfer wait and independent transfer buffer.
A transfer timeout cancels and retires that read and returns
STATUS_CANCELLED, as in record 0117. The separate wait preserves
the standard-request timing in USB 2.0 section 9.2.6.4 and avoids
retiring live reads early. Timer granularity and brief lock contention
are additional to the nominal queue budget. A power-gate probe alone
would leave a race between dispatch and the next long pass. A pass-only expiry cannot
run while that pass is stuck.

The hub IOCTL layout, cached descriptor path, validation and ordinary
completion are preserved. Busy returns STATUS_DEVICE_BUSY, zero
information. Microsoft's USBView sample (Windows-driver-samples,
usb/usbview/enum.c, GetConfigDescriptor, GetBosDescriptor and
GetStringDescriptor) drops the descriptor on a failed DeviceIoControl
and retains the connection node. The compatibility evidence is source
inspection. The Tree treats ERROR_BUSY as busy. A descriptor
DeviceIoControl that takes at least 400 ms is also treated as busy
if it fails or reports success with no descriptor bytes. The elapsed
time covers alternate status mappings on 98 SE and ME, which still
need a guest reading. Additional reads on that port are skipped for
the life of the model. The details pane tells the user to press F5
to read again. Automatic scans use existing fallbacks.

xHCI98: task 50.32 section 8.8.1 in 13-superspeed-hcd.md gives a
snapshot one 500 ms grace wait per power-gate hold and a BUSY answer
from memory. The Windows snapshot already has that mechanism. xHCI98
expressly leaves live descriptors and the stop and restart waits open.
A forwarded read has a queue deadline here and needs no snapshot bit.

## Door gate (MED, open)

Start and stop can still hold the door gate for their whole length,
and HcdWaitEvent has no NT deadline. The live descriptor queue uses
the hub door and does not acquire that gate. Broadening this to queries,
hold polls or other door opens needs a separate caller audit, including
the 9x failure-to-acquire path and existing lifecycle ownership rules.

xHCI98: task 50.32 calls out door-gate time as additional to its
snapshot grace, and retains its 9x wait behavior. This record leaves
door-gate ownership alone.

## Readings

Run host cases for the long-pass deadline, a free queue, tick wrap,
and competing cancel, flush and service. Check refusal of a second
action, result handoff, post failure and closing while a job is active.
Exercise the real stop entry point, including the synchronous WINWDM
path, the quit and missing-receiver paths, and failure to start. Count
CRT heap operations during the worker on NT and 9x, and exercise the
tray exit filter and cancellation of both one-shot timers. Check
explicit busy, a slow failed descriptor, a fast unrelated failure,
a slow success with data and a slow success with no descriptor bytes.
Check expiry with the power gate held, including exactly-once
completion, and give a read claimed at 400 ms the full transfer wait.
Check that the deadline DPC re-arms for the next request and that
queue close waits for a DPC already queued. Run the Tree regressions against the preceding
implementation and against the change. Run the relevant host suites.
Build and check the x86 driver for 98 SE and XP, the amd64 driver,
and both Tree images. A guest should hold the controller busy through
a descriptor request and separately through a confirmed stop, then
scroll, repaint and close the window or wait for the answer. Check
USBView on the same hub and an ordinary live descriptor after release
of the hold.

## Amendment - Revalidate a confirmed USB stop

A device-change broadcast can arrive while confirmation is open for
another USB device. On XP, S1 was stopped and detached, and the
subsequent confirmation for S2 behind a hub was accepted. The stop was
refused because the global notification count had advanced since the
Tree model was read. The broadcast itself does not identify the changed
device.

After taking the eject mutex, read the notification count and walk the
current tree. Find the confirmed instance ID and check its current
parent, stop-set member IDs and eligibility against the confirmation.
Use the freshly resolved devnode if the count still matches the reading
taken before the walk. If it moved during the walk or validation,
discard that reading and try once more. A second movement uses the
existing device-list-changed refusal. Keep the existing refusals for a
stable walk that cannot verify the target, parent, member set or
eligibility. On 98 SE and ME, a successful QueryRemove still always
leads to Remove.

An accepted residual is that an identical serial-less device replugged
into the same port while the confirmation dialog is open can have the
same instance ID, parent and stop-set member IDs. It matches the
confirmed identity and is stopped. Windows still vetoes stops of
devices in use.

The window and tray worker, the synchronous legacy window route, and
the plain /eject CLI all use usb_run. Thunderbolt/USB4 unit eject
(ej_unit_run through ej_run, also used by its CLI) already uses fresh
walks and controller query epoch and content checks. Controller
restart (rst_ui and the elevated and CLI routes through rst_call)
compares a fresh safety digest to the confirmed digest. Neither has
the global model-generation guard.

xHCI98: same gap. xhcitr/xhcitr.c checks the current parent and stop
set, then compares chgCount to the model generation in usb_run
(lines 11127-11139).

Test the production transaction in the host fixture with an unrelated
departure, a departed target, a changed member set and repeated
notifications during validation. Also test a single notification during
validation followed by a stable reread. Check the refusal cases issue
no CONFIGMG stop, and the 98 SE/ME accepted query still leads to
removal. Run the full host suite and build both Tree architectures.
