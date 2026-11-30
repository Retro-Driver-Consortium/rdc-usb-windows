# 0084 - x98os standalone EHCI on 98 SE and ME

Status: Agreed under the maintainers' blanket decision, independent
agreement obtained before implementation.

On 98 SE and ME, x98os EHCI jobs use QEMU usb-ehci without companions,
as in the earlier rdcuehci readings recorded in issue-0018-readings.md.
All HID devices on those jobs request usb_version=2; storage is already
High Speed. The selected PCI function is 8086:24CD and must still bind
rdcuehci. Controller selection, device arguments, guest disable/enable
commands and evidence checks share the guest-specific plan.

x06fs on these EHCI jobs is skipped: NOT READ by design, never PASS.
Full/Low-Speed root devices and a Full-Speed hub require a companion;
Windows' own driver serves those speeds in the UHCI job. The plan omits
this procedure, records the skip in saved check output, and the judge rejects even synthetic passing evidence for
this combination. ME currently schedules no x06fs procedure either.

The installer policy in record 0061 remains unchanged. Windows 2000/XP
retain ICH9 EHCI with three UHCI companions and their explicit have-disk
route; other controller jobs and production drivers remain unchanged.

Validation: isolated rig selftests check actual runner arguments and QMP
HID attachment, the skipped plan and generated scripts, the 24CD function's
rdcuehci binding and missing/wrong binding rejection. Temporary altered
copies restore each incorrect selection or weaken the checks; the relevant
selftest must fail. Run the repository text check. These are host rig
checks, not guest readings; no guest jobs are submitted.
