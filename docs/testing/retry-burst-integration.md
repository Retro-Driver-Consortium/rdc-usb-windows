# Retry burst integration at contract 0.27

Core record 0078's retry services use contract 0.27. Core record 0076's
poll settings and timer application reports remain at 0.26. Its paired
host changes were carried from the repository history so this host uses
the core's timer policy alongside the retry move. Both pin files retain
their branch side for the integration lane to repin.

Against E:/rdc-usb-wt/split211-c0078, the readings were:

- arrival.py: 160 files, 583771 code tokens, 1513 regions in 79 files,
  143 line rules and 0 differences. The sibling-core fragment self-test
  also passed, with 0 self-test failures.
- build-wdm.ps1: all 4 architecture/flavour combinations built, with the
  helper, connection manager, miniports, PFW and mark outputs. The xHCI
  warning-line counts were 270 and 272 on x86 release and qemu, and 0 and
  12 on amd64 release and qemu. The amd64 build was repeated with
  FORCENATIVEOBJECT=1 for the core part-list inventories.
- build-ehci.ps1: both flavours built, 0 warning lines each.
- check-imports.ps1: 13 binaries passed for each flavour, unchanged lists.
- check-settings.ps1: 2 pre-existing stale exemptions failed,
  RdcUsbUasFastReset and RdcUsbUasNoAtaPassThrough; left unchanged.
- check-irql.py: 34 files, 1184 functions and 0 gaps.
- gather-fragments.py check: 1 refusal, the existing question 1920 in both
  memedata3 and mscuas; the recorded questions were left unchanged.
- Effective manifest hashes: 15 manifests, 308 rows, 0 stale hashes.
- check-text.ps1: ASCII and CRLF passed; final count in the execution log.

The scratch env.ps1 supplied the kits, TEMP and TMP were the scratch tmp
folder. Python temporary-directory checks used the scratch runtime wrapper
because the default private-directory ACL failed here. No guest reading.
Git denied index.lock creation in both worktrees; working-file conflicts
are resolved, but the index remains unmerged. Neither merge was committed
or aborted. The core's retry-burst-integration.md records its full checks.
