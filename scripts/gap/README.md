# scripts/gap

The scripts of the gap analysis (roadmap task 14.1). They regenerate every table in `docs/gap-analysis/` from the maintainers' media and from xHCI98's release binaries; `docs/gap-analysis/README.md` gives the method and the sources.

Python 3, standard library only, nothing installed. Every script reads the media as data and runs nothing from it; run Python with `-I` so that no file of an extraction folder or of the current folder is imported. Extract to a folder outside this repository: the extracted files are third-party binaries and headers, never tracked.

| File | What it does |
|---|---|
| `media.py` | The images read (file name, earlier names, size, SHA-256), the kit headers, the table columns, xHCI98's binaries, the NDIS sample miniports, the Windows 2000 images of the EHCI check and the further images of the framework exports |
| `extract.py` | Finds each image, checks its SHA-256, extracts the kernel, HAL and export-driver files with 7-Zip (and every VxD of a Windows 9x CAB set, and the OSR 2.1 USB supplement over OSR2's), and the kit headers |
| `pe.py` | PE exports, imports and version resource |
| `le.py` | LE modules (VxDs) and W3 containers: objects, pages, internal fixups |
| `vxdexp.py` | The export tables a VxD registers with VXDLDR for PE drivers |
| `analyze.py` | Builds `calls.md`, `calls.csv`, `wdm98se.csv`, `wdm9x.csv`, `usbd.csv`, `frameworks.csv`, `ndis-samples.csv` and the generated parts of `README.md` |
| `layout.py` | Lays out the kits' structure declarations; writes `layout.csv` |
| `ehci.py` | Whether each Windows 2000 image carries `usbehci.sys`, `usbport.sys` and `usbhub20.sys` (fact F2); prints a Markdown table |
| `frameworkexports.py` | The exports of the class framework files of Windows 98 first edition, ME, Windows 2000 (first release, with Service Pack 1, 3 and 4 integrated) and Windows XP (first release, with Service Pack 3 integrated) (task 14.1): system, file, version, size, SHA-256, where it was read from (the CAB set, `I386`, or the driver cache's cabinet `I386\DRVINDEX.INF` names for the file, the service pack's before `DRIVER.CAB`), ordinal, name; writes `framework-exports-systems.csv` |
| `winwdm.py` | What this driver set imports (this repository's x86 import lists, the retired shim's `calls.tsv` where a tree still holds it, rdc-usb-function-drivers' import lists, every name 98 SE gives) set against what rdc-winwdm's two loaders resolve, read from its source as text, and the kernels' exports in the tables above (task 25.1); writes `winwdm-names.csv`. It reads no media: `--winwdm <rdc-winwdm clone> --class <rdc-usb-function-drivers clone> --out docs/gap-analysis/winwdm-names.csv` |
| `userexports.py` | User-mode exports by name and ordinal for the installer and boot converter (design records 0057 section 8 and 0002 section 9.8). Writes `user-exports.csv`, `user-exports-amd64.csv` and a `-files.csv` for each architecture. A failed media read stops generation |
| `win16exports.py`, `ne.py` | The 16-bit exports of Windows 95 the device install helper `RDCUDI.EXE` imports by ordinal: each ordinal the entry table of `SETUPX.DLL`, `KRNL386.EXE` and `USER.EXE` defines and the name their name tables give it (`ne.py`), on Windows 95's first release and OSR2, read from the cabinets each is installed from (`WIN95_<n>.CAB`, `PRECOPY<n>.CAB`; `MINI.CAB` listed, not read), two different read copies stopping the image (design record 0057, step 5); writes `win16-exports.csv` and `win16-exports-files.csv`. Any read that fails stops it with no table written |

## What is needed

- The maintainers' media: the images named in `media.py`, anywhere under one folder. An image is found by its file name or an earlier one, else by its size and SHA-256, and is refused if its SHA-256 differs.
- The installed Windows 2000 DDK, for `inc\wdm.h` and `inc\ntdef.h` (checked by SHA-256). Without it the 2000 kit is "not read".
- The Windows 98 SE DDK's installer `win98se_ddk.exe` (SHA-256 in `media.py`), for `inc\win98\wdm.h` and `ntdef.h`, which `extract.py` takes from its `INCS_DDK.CAB` without running it. Without it the 98 SE kit is "not read".
- The xHCI98 3.6.0.0 snapshot files (its `releases/3.6.0.0` and `scripts/import-gate`). The ASIX driver among the NDIS samples (`media.NDIS_SAMPLES`) is read from xHCI98's git-ignored `tools` folder; where it is absent its row reads "not read".
- 7-Zip (`7z`), for the ISO images, the CABs, the self-extractors and the SZDD files.

## The commands

From the root of a clone, with `<media>` the folder of images, `<work>` an empty folder outside the repository, `<w2kddk>` the installed Windows 2000 DDK, `<w98ddk>` the folder holding `win98se_ddk.exe` and `<xhci98>` the xHCI98 clone:

```
python -I scripts/gap/extract.py --media <media> --out <work> --sevenzip <path to 7z> --w2kddk <w2kddk> --w98ddk <w98ddk>
python -I scripts/gap/analyze.py --extracted <work> --xhci98 <snapshot files> --out docs/gap-analysis
python -I scripts/gap/layout.py --ddk <work>/ddk --out docs/gap-analysis/layout.csv
python -I scripts/gap/ehci.py --media <media> --work <another empty folder> --sevenzip <path to 7z>
python -I scripts/gap/frameworkexports.py --media <media> --work <another empty folder> --out docs/gap-analysis/framework-exports-systems.csv --sevenzip <path to 7z>
python -I scripts/gap/userexports.py --media <media> --work <another empty folder> --out docs/gap-analysis --sevenzip <path to 7z> --server2003-x86 <iso> <sha256>
python -I scripts/gap/win16exports.py --media <media> --work <another empty folder> --out docs/gap-analysis --sevenzip <path to 7z>
```

The tracked x86 export table includes the Server 2003 x86 column. Supply
its ISO and SHA-256 as shown when regenerating that table. The Server 2003
x86, XP x64 and Server 2003 x64 media and their SHA-256 values are listed in
`docs/gap-analysis/README.md`.

`extract.py` prints one line per system and kit, "extracted" or "not read" with the reason; `--only nt31,w98se` limits it to some (the ids are in `media.py`; `w95supp` needs `w95` extracted first, in the same run or before). It takes about three minutes, most of it on the Windows 9x CAB sets. `analyze.py` prints the number of calls, the number not resolved on Windows 98 SE (0 is the validation in `docs/gap-analysis/README.md`) and the name counts per system and module. `layout.py` reports the preprocessor conditionals it met on standard error. `ehci.py`'s table is the one in `docs/gap-analysis/facts.md`, F2.

**Failures are reported, never read as absences.** `extract.py` and `ehci.py` check every 7-Zip call: a non-zero exit code, any text on standard error, or a listing that holds no file stops that image. `extract.py` then removes the image's folder and writes `<work>/<id>.not-read.txt` (or `<work>/ddk/<id>.not-read.txt`) with the reason; `analyze.py` shows that system as "not read: <reason>" in every table, and refuses a Windows 9x folder in which no LE module was found. A setup-folder file named `.cab` that is not a cabinet is named in the "Sources" part of `README.md` and not read as one.

Then `git diff docs/gap-analysis` shows whether the regenerated tables differ from the tracked ones. The prose of `docs/gap-analysis/README.md` outside the generated marker lines, `layout-differences.md`, `facts.md` and `streams.md` are written by hand from these outputs.

Delete `<work>` afterwards; it holds about 140 MB of third-party files.
