# HID polling intervals on the older systems

Host evidence for design record 0077, section 2.5 and parity row 31.
The change adds regression cases and corrects the carrying description;
no driver, core, installer algorithm, setting default or INF changes.

## Source paths checked

- `src/wdm/rdcuxhcw.inf`: Windows 95's `Xhci.AddReg` writes four binary
  zero bytes with no-clobber; the NT install's `Xhci.AddReg.NT` writes
  `RdcUsbFastPollFsLs` as a DWORD zero.
- `src/installer/rdcu_inst_core.c`: the setting is `INST_APPLY_ANY_XHCI`,
  machine wide; `inst_value_older_apply` admits it on Windows 95 and each
  of NT 3.1, 3.5, 3.51 and 4.0. Its mask permits 0, 2, 3 and 4.
- `src/installer/rdcu_inst_ntw.c`, `set_write` and `set_reapply`: the value
  is written as a DWORD under `Services\RdcUsb`, with its bytes saved in
  the install record. The Windows 95 route writes the same machine-wide
  setting through `src/installer/rdcu_inst_eng.c`.
- `src/wdm/rdcu_hcd_ctl.c`, `hcdReadDwordFrom` and `hcdReadValues`: the
  machine-wide value wins over the driver key, four-byte binary and DWORD
  are accepted, and the mode is passed to `Core->FastPollMode` without an
  older-system exclusion.
- `src/wdm/rdcu_hcd_cfg.c` and `rdcu_hcd_urb.c`: the select's descriptor and
  the composite parent's record reach the core. The HCD reads no hidusbf
  registry value; it takes the changed descriptor supplied by the filter.
- rdc-usb-core `1126f4cd85bc7abefa84ccd90ed9068a86a88a66`, the commit in
  `src/wdm/core.commit`: `src/xhci/xhci_cfgctl.c` chooses the caller's or
  composite record's interval, and `src/xhci/xhci_pipe.c` applies fast
  modes and fallback. No OS test excludes the older systems.
- `src/wdm/ehci/usbdi.c`: the pipe opens with the caller's ordinary endpoint
  descriptor. This path has no xHCI fast-mode extension.

## Host results

Built with MSVC 6.0, C89, warnings as errors, from the pinned core's sources.
The amd64 host legs use WDK 7.1. No driver binary needed rebuilding.

- `tests/run-host-tests.ps1 -Rebuild`: 114 suite executions, 172716 checks,
  zero failures in the final run. `test_ntinst` has 1132 checks and
  `test_w95` 681. The new cases hold every older system's allowed fast
  modes, rejected modes, machine-wide path, recorded bytes collected for
  an update, the NT INF's default and type, and Windows 95's setting record.
- The pinned core's `tests/xhci98/test_pipe.c`, built with
  `src/xhci/xhci_pipe.c`: 19212 checks, zero failures. Its fast-poll,
  fast-code, caller-interval and composite-record cases cover the common
  interval path and fallback. These are host computations, not timed
  reports from a mouse.
- `scripts/check-wwinf.ps1`: seven INFs pass, including Windows 95's
  four-byte binary form and parity with the later systems' settings.
- `scripts/check-suites.py`: 29 self-test cases, 103 suite files and 104
  rows pass; each source exists in the runner's stage.
- Text, roadmap lists, fragments, arrival hashes and settings checks pass.

An initial new assertion compared the differently cased spellings of the
same registry path; it failed, was corrected, then passed on rebuild.

## Guest scope of the HCD interval checks

No guest was submitted, so there is no job id or measured polling rate.
Searches of `tests/guests` for `FastPoll`, `hidusbf` and polling-rate
readings found no rig measuring mouse report intervals. The supplied older
INF and WDM test-driver rigs stage drivers and check their starts and
requests; neither measures a mouse's report rate. A generic mouse start
would not establish above-1000-Hz operation.

NT 4.0 and Windows 95 OSR2 mouse report rates remain unread. NT 3.1, 3.5,
3.51 and other Windows 95 releases remain unread too. The interval
checks above used the HCD and installer settings alone.

## Follow-up with the third-party filter

[Design record 0077, section 2.5](../design/0077-older-systems-parity-rows.md#25-hid-polling-intervals-row-31)
records the archive, the filter imports and the emulator readings with
the supplied installer, program and driver. The NT 4.0 hosted-filter
reading reaches a started mouse and an exported interval setting.
Windows 95 OSR2 starts the mouse through its HID minidriver alone.
The supplied Setup executable stops at the loader on each system.
The emulator rig has no measurement of mouse report intervals.
