# scripts/arrival-wdm

The maps preserve the arrival of the Windows side of xHCI98 3.6.0.0 and
the subsequent adaptations.

| File | Holds |
|---|---|
| `wdm-xhci98.json` | The plan: each source file of xHCI98 3.6.0.0 and the file it arrives as, and `moved_whole`, the sources moved into rdc-usb-core whole. The x86 helper's four files, xHCI98's `src/hlpr`, are in it too, arriving in `src/wdm/hlpr` (design record 0001, F5); and the connection manager's Windows side, xHCI98's `src/cm` less tiers A and P, arriving in `src/wdm/cm`, with `src/xhci_cmnet.h` as `src/wdm/rdcu_cmnet.h` (design record 0017, section 8), and since rdc-usb-core's design record 0051, step 4, tier B's `cm_oscp.*` and `cm_ports.*`, which arrived in its candidate first, their text the core's. Since rdc-usb-core's design record 0064, section 7, the status record's builder (`src/cm/cm_statb.h`, `cm_status.c`) is not in the plan, being that repository's `src/usb4`, and what left `cm_oscp.*` for its `cm_oscs.*` (the SMBIOS half) is regions of `permitted-differences.json`. A row may name a `manifest` of its own: the rows of `src/wdm/cm` name `src/wdm/cm/ARRIVAL.tsv`, those of `src/vxd/pfw` (`RDCUPFW.VXD`, xHCI98's `src/pfw` less its `nt` folder, build and gate; design record 0017, section 3.5) `src/vxd/pfw/ARRIVAL.tsv`, those of `src/wdm/pfw` (`RDCUPFW.SYS`) `src/wdm/pfw/ARRIVAL.tsv`, the others are listed in `src/wdm/ARRIVAL.tsv` |
| `net-xhci98.json` | The plan of USB4 networking's Windows side (design record 0032, section 8): xHCI98's `src/net` less `net_frame.*`, arriving in `src/wdm/net` with a manifest per folder (`src/wdm/net/ARRIVAL.tsv`, `src/wdm/net/ndis5/ARRIVAL.tsv`, `src/wdm/net/ndis6/ARRIVAL.tsv`) |
| `renames-additions.json` | The rename rows the operating-system side needs that rdc-usb-core's `renames.json` lacks |
| `permitted-differences.json` | The code changes beyond the map, each with its reason: regions of a C source (lines pinned by their SHA-1, replaced by the text that arrives), line rules for an INF, `.rc` or build file, and `field_moves`, the field-path rules for core state |

## The check

Run `python scripts/check-arrival-evidence.py` for the first Windows copy
of each recorded file and `scripts/check-arrival-sha.ps1` for the live
manifests. Both are run by the build. The former xHCI98 comparison and its
self-tests are retired. The file identities are in
[`docs/provenance/source-files.tsv`](../../docs/provenance/source-files.tsv).

The evidence check compares the xHCI98 rows' permitted-region counts and
the permitted line counts for `.rc` and `.manifest` rows with the
installer and WDM permitted-differences inventories. It compares
the WINUSB row's permitted-region count in `src/wdm/ehci/ARRIVAL.tsv`
with the count of
`src/usbdi.c` regions in
[`docs/provenance/ehci-permitted-differences.json`](../../docs/provenance/ehci-permitted-differences.json).

The separately pinned msi4nt header, `src/wdm/msi4nt.h`, remains verbatim
with CRLF endings. The local evidence check holds the working file to
its recorded source blob and LF and CRLF SHA-256 hashes. The live manifest,
the origin in the WDM arrival plan and the provenance exceptions row
agree with the expected upstream commit. Verify separately that the upstream
release is the pinned commit. The pin and hashes are recorded under "Exceptions" in
[the provenance record](../../docs/legal-provenance.md).

The source ranges of the controller logic moved into rdc-usb-core are
recorded in that repository. The Windows adaptations are recorded in
`permitted-differences.json`, including the field and record moves.
