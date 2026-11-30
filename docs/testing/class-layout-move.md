# The class pins and paths after rdc-usb-class-drivers' layout split

Roadmap questions 420 (decided under the maintainers' standing instruction, review pending), tasks 15.5 and 8.8: `src/nt/class.commit` and `src/wdm/class.commit` on rdc-usb-class-drivers' `427c03e` (its record 0011, task 0.11), `scripts/build-nt.ps1`'s folder list on `src/basic/storage` and `src/basic/hid`, `scripts/make-packages.ps1`'s six INF sources and `tests/test-checks.ps1`'s fixture on `src/class/inf`, and the comment of `src/nt/ntdrv.h` that names the two folders, with its region in `scripts/arrival-nt/permitted-differences.json` and its row in `src/nt/ARRIVAL.tsv`. Single readings on the build host; nothing was run on a guest.

## What was run

Each rdc-usb-class-drivers checkout a clone at the commit named, only read. rdc-usb-core at `20c39e03b8ab28a3c80bdc66772b75a694e6ec6e` (the pin of `src/nt/core.commit`) for the NT image; MSVC 6.0 (`cl` 12.00.8804) and the NT 4.0 DDK as `docs/build-and-test.md` has them.

| | Before | After |
|---|---|---|
| This repository | `dev` | this branch |
| NT image's class checkout | `a81deed` (`src/storage`, `src/hid`) | `427c03e` (`src/basic/storage`, `src/basic/hid`) |
| Packaging's class checkout | `74358da` (`src/inf`) | `427c03e` (`src/class/inf`) |

## The NT image

`scripts\build-nt.ps1`, both runs: 23 files compiled, 0 compiler or linker warning lines, `rdcuusb.sys` 270,360 bytes, `rdculog.exe` 3,584, `rdcumon.exe` 11,776, `rdcuejct.exe` 6,656. At the old pin `a81deed`'s two folders and at `427c03e`'s two are the same files (`git diff -M --stat` shows renames with no change of content for `rdcumsco.c`, `rdcumssc.h`, `rdcuhdco.c`, `rdcuhdrp.c`, `rdcuhdin.h`, `rdcuhdtp.c`).

| Compared | Result |
|---|---|
| The stage folder's source files (`out\nt\stage\x86-release`, SHA-256, 43 files that are not objects, resources or images) | Identical but `ntdrv.h` (comment), whose hash `212978eb...` is now `d1727a5b...`, the value of its row in `src/nt/ARRIVAL.tsv` |
| `rdcuusb.sys` bytes, before against after | 10 bytes differ, at offsets `0xd0`, `0xd1`, `0x120`, `0x121`, `0x524`, `0x525`, `0x540`, `0x541`, `0x55c`, `0x55d` (the link's time stamp, its check sum and the debug directory's stamps); two builds of the same tree one second apart differ at the same places (`0xd0`, `0x120`, `0x121`, `0x524`, `0x540`, `0x55c`) |

The linker stamps every image, so no image is byte for byte the same as another build of the same tree; the comparison above is the source files and the stamp-only differences.

## The packages

`scripts\make-packages.ps1 -NoFloppy`, both flavours, with the build's `out\wdm` and `out\ehci` outputs held the same for both runs: 44 files in `out\pkg`, `sha256sum` over each, the two lists identical (no line differs); the log's lines the same but the commit (`74358da...` before, `427c03e...` after) and the source path of each of the six INFs (`src/inf/<name>` before, `src/class/inf/<name>` after). The six INFs at the two commits are the same files (renames with no change of content).

## The checks

| Check | Result |
|---|---|
| `python scripts/arrival-nt/arrival.py check` (core at `20c39e0`) | 16 files, 34,595 code tokens, 326 permitted regions, 15 line rules, 27 rename rows, 0 differences, before and after |
| `scripts/check-text.ps1` | 817 files, ASCII with CRLF endings |
| `tests/test-checks.ps1` | All 184 cases passed (its make-packages fixture now under `src\class\inf`) |
| `scripts/check-settings.ps1` | OK: 183 settings, each written by its driver's installation file or listed as written by the driver itself, and documented |

## Not run

The whole of `scripts/build.ps1` (the other folders' builds are not touched by this change), the WDM and EHCI builds that make the images the packaging takes, and any guest.
