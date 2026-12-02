# xHCI configuration trace, delivery counter and Tree logging range

Host readings on Windows 11 x64 with MSVC 6.0 for x86 and WDK 7.1 for
amd64. The host runner used `-Rebuild`, with rdc-usb-core at `a11ef73e`.
For S2, Q1 and T3, the before readings used the original affected code
at `ce9460258` with the regression checks applied.
The fixes are `643de62f3` (S2),
`d9cde40f3` (T3) and `3f064064b` (Q1). These are host and source readings.

The settings check (`scripts/check-settings.ps1`, run with the core
checkout above) fails on one finding already present on the base.
At line 21215 of `src/installer/rdcu_inst_eng.c`, `stale_usb_save` passes
`r -> Id` to `reg_text3`, and the check reads no `STALE_USB_9X` table.
That check stops the build, so no full 98-up build of these fixes has
been made. Driver builds and guest readings are pending.

- **S2 (X30.3).** xHCI98's `src/hcd_cfg.c:2220-2234` checks the first
  interface's length before tracing its fields. Windows now traces them
  only after `RdcuCfgpSelectWalk` succeeds, and only for a configuration
  with a descriptor. The release build compiles the trace out.
  `test_cfgpure` builds the walk and covers a short first entry on both
  host widths, with 383 checks and zero failures per width. No host
  suite compiles `rdcu_hcd_cfg.c` or runs the QEMU-only trace. There was
  no guest reading.
- **Q1.** xHCI98's `src/hcd_ctl.c:3598-3600` publishes the classified
  MSI or MSI-X subtype. After the split, the core's start wrote the
  coarse message delivery from the contract. The Windows wrapper now
  restores the subtype after the core's start returns success, still
  under the door and power gates. Poller and transfer admission are
  already open then, but no writer of the counter runs for a message
  delivery. Startup writers use no spin lock.
  The interrupt path does not write the counter and the runtime line
  watcher only changes line delivery. Mode 4 publishes through the same
  wrapper after its connection step. A PnP restart repeats the start,
  while resume and in-place recovery preserve the counter. The core
  contract and interrupt routing retain their existing behavior. The
  source search in the Windows driver, Tree, installer and tests found
  no reader that requires 5 for a known subtype. The Tree's mode-4
  claimed-IRQ display requires 3 or 4.
  `test_hcddrain` compiles the actual wrapper with a stubbed core start.
  The counter was 5 for both subtype cases with the old wrapper. It is
  now 3 for MSI and 4 for MSI-X. Generic message, line, poll and failed
  start cases also pass. There were 155 checks, with two failures before
  and zero after. The host test does not run the PCI connection, core
  start, resume or recovery on a controller. A guest reading of the
  counter on a controller with MSI or MSI-X is owed in the candidate
  guest round.
- **T3.** xHCI98's `xhcitr/tr_snap.c:14104-14110` advertised 0-4, which
  matched its `TR_LV_MAX` of 4 in `xhcitr/tr_core.h:1611`. RDC's three
  levels are defined in design record 0064. The retained snapshot
  wording now uses the 0-2 range already accepted by the Tree.
  No existing host suite drives this branch. `test_trkey` checks for
  the range in the legacy-switch response in the staged snapshot source.
  There were 181 checks, with one failure before and zero after.
  A separate run of the x86 Tree with `/snaptest -on` returned 2 on both
  images and printed 0-4 before and 0-2 after.
- **T3 neighbour.** xHCI98's `xhcitr/tr_snap.c:9146-9148` carried the
  same claim that the channel was off by default. Item 1 of the
  declined snapshot probe now says the channel was set to level 0
  (off) and gives `RDCUTR32 /setlevel rdcuxhci=1` to restore it.
  Level 1 is the normal default in design record 0064. The wording
  is a draft for the maintainers.
  `test_trkey` checks the wording in the staged snapshot source. It
  ran 182 checks, with one failure against `2dbccb043` with the new
  assertion applied and zero failures with the wording in `176d38c69`.
