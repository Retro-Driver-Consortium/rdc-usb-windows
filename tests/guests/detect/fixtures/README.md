# Detection fixtures

Excerpts of `RDDET.EXE` reports from the readings of `docs/testing/usb-stack-detection-facts.md`, emulator readings: each file holds the report's header and one controller's section (`nt40-usbnt.txt`: the services and the tree), descriptive strings replaced by `(text)`. They are facts observed in the guests, kept as input for host tests of the installer's detection. `expected.txt` lists the answer the rule of that record gives for each, one line per file: `<file> <type> <answer>`; `check.py` sets `condense.py`'s `verdict()` against it.

```
python tests\guests\detect\fixtures\check.py
```
