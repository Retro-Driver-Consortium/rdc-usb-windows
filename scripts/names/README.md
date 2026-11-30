# scripts/names

`scan_names.py` reads the file names on a Windows install image and reports those that begin with a prefix: the collision check of the output-file prefix `rdcu` (task 0.9 of `docs/roadmap.md`). The result, and the list of names to avoid, is `docs/names-to-avoid.md`.

## What it needs

- Python 3. Run it with `python -I`, from a directory that is not the work directory.
- 7-Zip (`7z`), which lists ISO images, cabinets (CAB), WIM and ESD images, and FAT floppy images.
- An empty work directory outside the repository, on a disk with room for the largest `install.wim` or `install.esd` being read (several GB). Each image's extraction is deleted after it is read unless `--keep` is given.

## What it does

For each image given:

1. Lists the image with `7z l -slt` and records every file name on it.
2. Extracts to the work directory only the files that hold further names: cabinets (`.cab`, the Windows 9x cabinet sets, `DRIVER.CAB` and `SP*.CAB` of Windows XP and 2000), `.wim`, `.esd` and `.swm` images, single-file compressed files whose names end in `_` (`FILE.EX_`), and the setup lists `TXTSETUP.SIF`, `LAYOUT.INF` and `DOSNET.INF`.
3. Lists each extracted cabinet and image with `7z l -slt` (a WIM or ESD is listed with every one of its editions, without extracting its files), reads the expanded name of each compressed file from its own header (a cabinet's file entry, or the SZDD or KWAJ header), and reads the file names in the file sections of the setup lists.
4. Reports the names that begin with the prefix (`--prefix`, default `rdcu`) and, as context, those that begin with a wider prefix (`--context`, default `rdc`), case-insensitive, each with the place it was found; and the SHA-256 of the image.

An entry is counted once: a file of a cabinet set is listed from every cabinet of the set and counts once. The count of names read is the number of distinct entries (a file name in one place on the image, in one edition of a WIM, or in one setup list); the count of distinct names is the number of different names, case-insensitive.

Nothing from the image is run: 7-Zip reads it, and the script reads headers and text. Containers it does not open (ZIP, MSI, nested ISO and floppy images, cabinets of other installers that 7-Zip cannot read, cabinets inside a WIM) are counted in the output; their own names are still read where they lie. A compressed file in another format (an installer's own compression) keeps its compressed name, which differs from the expanded name only in the last character of the extension, so the prefix check holds for it.

**A failed read is reported, not counted.** Every 7-Zip call is checked: its exit code and its standard error. When the listing of the image itself fails, holds no file, or the extraction of its containers fails, the image's line carries `not_read` with the reason and no counts or hits, so that it never reads as "no name found". A container inside the image whose listing fails is counted under "not opened" (`unopened`, as `.cab (not readable by 7z)`), with the reason in `problems`; the names it did list are kept, and the container is not claimed as read.

A floppy image is given as an image of its own, one per disk. A self-extractor 7-Zip opens (as the OSR 2.1 USB supplement's `USBSUPP.EXE`) is listed with its own contents; an executable inside an image is not opened, so a nested self-extractor is given as an image of its own after extracting it.

The output is one JSON line per image: counts and hits only. The whole file list of an image is not written, and is not to be tracked (`AGENTS.md`, third-party material).

## Running it

```
python -I scripts/names/scan_names.py --7z <path of 7z> --work <empty work directory> --out results.jsonl <image> [<image> ...]
```

`--no-hash` skips the SHA-256, `--keep` keeps the extractions. The images read for `docs/names-to-avoid.md` and the exact command are listed there.

## kept.allow

`kept.allow` is not part of the collision check: it lists the strings of xHCI98's names that the names check (`scripts\check-names.ps1`; design record 0017, section 11.1, B2) lets stay in an image, an INF or a `.def` of the connection manager's parts, one row each: the file name, the whole string, and the reason it is kept. Its format is in the check's head comment.
