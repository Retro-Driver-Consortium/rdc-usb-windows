# Core record 0080, step 1: stream grant

Host-only readings for the Windows companion of core record 0080. No guest
or real-machine reading was made. The exact/partial request adapters,
request layouts, status mapping, settings and INFs keep their behavior.

XhciUsbdxGrantCheck (rdcu_usbdx.c, formerly 370-379) and its prototype leave
this host, as does HcdStreamsGrantOk (rdcu_hcd_cfg.c, formerly 1919-1922).
There are no remaining production callers. Its five pure host assertions
move to the expanded core grant suite. The core calls XhciStreamGrantOk
before allocation. No queue or contract minor change is part of this step.
The core range map pins src/xhci_usbdx.c 353-362 and the prototype in
src/xhci_usbdx.h 262 at xHCI98 commit
044021d0178de83f8c6b0818bc3aa1ecc10cc2f5. The Windows move-map reader now
reads fragments belonging to the core checkout that owns the map.

## Commands and readings

- arrival-wdm/arrival.py check --core <companion> --source-repo <mirror>:
  160 files, 587230 code tokens, 1428 permitted regions in 79 files,
  143 line rules, 0 differences. Move map: 19 sources, 5 moved whole,
  229 moved ranges. Field moves: 12 entries, 239 fields, 1421 sites in
  21 files. The three changed manifest rows are refreshed in the fragment.
- tests/run-host-tests.ps1 -CoreDir <companion> -Rebuild:
  114 successful legs, 0 failures.
- scripts/build-wdm.ps1 -CoreDir <companion>: exit 0, all four images.
  The build uses the companion working tree, including its changes.

| rdcuxhci.sys | Bytes | Compiler/linker warning lines |
|---|---|---|
| x86 release | 571677 | 270 |
| x86 qemu | 669261 | 272 |
| amd64 release | 625152 | 0 |
| amd64 qemu | 1213952 | 12 |

- check-imports.ps1 -Flavour release and -Flavour qemu: exit 0 each,
  12 binaries within the existing lists per flavour. No import allowlist
  changed. No preceding matching image's import-table comparison was run.
- check-surface.py's object scan, split into driver/core objects by the
  staged core source names: x86 release 51/67 objects, 395 core names;
  x86 qemu 51/67 objects, 486 names; 0 unlisted each. The allowlist is the
  contract declarations (including RdcuCoreXhci) and the part entries.
  This calls run_check directly; the scratch-directory self-tests are not
  represented as run. No amd64 surface scan is claimed.
- A separate full state-inventory scan was interrupted without a result;
  no successful full inventory is claimed. The 797 part state rows remain
  unchanged and the core part-list source check passes.
- check-irql.py: 33 files, 1201 functions, 0 missing IRQL statements,
  0 missing lock statements, 0 gaps.
- check-settings.ps1: 194 settings, pass. No setting or INF change.
- gather-fragments.py check: 33 fragments of 12 shared lists, pass.
- check-text.ps1 passes with ASCII and CRLF. git diff --check passes.

An initial invocation of build-wdm.ps1 inside the current shell with all
streams redirected stopped when native build output on stderr was treated
as an error. Running the specified powershell -File invocation completed
successfully; the four images above are from that successful run.

The core's final focused test run has 12 successful compiler/suite legs and
all five altered copies fail. Its testing record is
0080-streamgrant-step1.md in the companion repository.

## Remaining work

Step 2 was parked after this step 1 reading, pending records 0076-0079
and 0081. The production slow worker still owns configuration processing.
With the prerequisites integrated, the queue takes contract 0.32. Steps
2-4 and final emulator readings remain.
