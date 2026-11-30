# The core pins of src/wdm and src/wdm/ehci moved to rdc-usb-core d3a3a82

Both pins, `src/wdm/core.commit` (`d937c44`, the contract at 0.13, `rdcuxhci-pin-d937c44.md`) and `src/wdm/ehci/core.commit` (`b8eb202`, `rdcuehci-contract-host.md`), now name rdc-usb-core `d3a3a823a49d28a3c965d794a34ae20072a849df`, the merge of the core's batch holding record 0056 step 7's rest, record 0060 steps 2a and 2b, record 0056 step 7x and record 0061 step 4; the contract is at 0.15. Both older commits are ancestors of it. Host-only; not visible in a guest.

## What was run

On the build host, single readings, `-CoreDir` or `--core` a detached checkout of `d3a3a82`:

| Check | Result |
|---|---|
| `scripts/arrival-wdm/arrival.py check`, `--source-repo` xHCI98 at `044021d` | 162 files, 584070 code tokens compared, 564 permitted regions in 70 files, 133 line rules, 0 differences |
| the same with `--plan net-xhci98.json` | 21 files, 22405 code tokens, 2 permitted regions, 133 line rules, 0 differences |
| `scripts/arrival-nt/arrival.py check --plan ehci-usbnt.json` | 1 file, 22803 code tokens, 130 permitted regions, 0 differences |
| `scripts/arrival-installer/arrival.py check` | 115 files, 950422 code tokens, 1456 permitted regions, 3 line rules, 0 differences; guard table 0 differences |

## Not run here

The builds of `rdcuxhci.sys` and `rdcuehci.sys` at the new pin, which the whole build of the batch does. No guest reading is made here: `rdcuehci.sys` on the contract has had none (`rdcuehci-contract-host.md`), and `rdcuxhci.sys` at the new pin has had none either.
