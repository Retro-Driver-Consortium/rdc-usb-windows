# The Own boot VxD linked without /IGNORE

Testing record for design record [0223](../design/0223-msbv-own-link-without-ignore.md).
Every guest line below is an emulator reading, single, one image on one base.

## Build and image comparison (host)

`scripts/build-msbv-own.ps1` with MSVC 6.0 (LINK 6.00) from the pinned
checkouts: rdc-usb-function-drivers `e67b169ccec925d531c977d08ae4d8a52aa50585`
and rdc-usb-core `b67d9ff9910302b4e921f590fb46cbee66e1b5b2`.

| Link line | `RDCUMSBV.VXD` SHA-256 | LE objects (size, flags) |
|---|---|---|
| Before: `/IGNORE:4078,4070`, no `/SECTION` | `0c1d79a928a3dba209def1e1a9c671cca57f93fb13f77e92708508d186594f5e` | 6DBB5h 2045h, 1CC30h 2043h, 64CEh 2041h |
| After: no `/IGNORE`, `/SECTION:LDATA_vxdpn,ERW`, `/SECTION:LCONST_vxdpn,ER` | `9b9de4015bfd8eed3a2a82360e29782da6b039fe54a05c2daf4ed58d565075ed` | 6DBB5h 2045h, 1CC30h 2047h, 64CEh 2045h |

Both are 619,273 bytes and differ in two bytes (the flag words above).
The linker printed no diagnostic for the new line. The build script stops on
any `LNK` or warning line and on any other object flags. The strict input
audit (`input_warning_findings`, `scripts/build-release.py`) finds no
suppression in `scripts/build-msbv-own.ps1` or `scripts/build-pfw.ps1`.

## Windows 98 SE and ME load readings

`tests/guests/msbv-load` (QEMU 11.1.0, `-machine pc,usb=off -cpu pentium3
-m 256`, TCG, no USB controller): the INF adds
`device=C:\WINDOWS\SYSTEM\RDCUMSBV.VXD` to `[386Enh]`, the guest restarts, and the
cold boot's port 0E9h and COM1 are read. Run through guestq as owner
relwarn (jobs `relwarn-msbv-98se-old-r2`, `-98se-new-r2`, `-me-old-r2`,
`-me-new-r2`). Bases: Windows 98 SE `w98se-nonusb.qcow2` SHA-256
`4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9`,
Windows ME `winme-stock-base.qcow2` SHA-256
`4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2`.

| System | Image | Verdict | Port 0E9h |
|---|---|---|---|
| 98 SE | before (0c1d79a9...) | FAIL | empty: no line from the VxD; SYSTEM.INI carried the line and the listing the file; the desktop came up |
| 98 SE | after (9b9de401...) | PASS | 319 lines: `sys-critical-init`, `device-init`, `scan-begin` (two disks), `hooked` (INT 13h), INT 13h calls and returns, `init-complete`, `vxdinit-completed` |
| ME | before | FAIL | empty, as 98 SE |
| ME | after | PASS | 421 lines, the same stages |

The jobs ran with the first judge (stages through `hooked`); the retained
evidence was judged again offline with the final `msbv_eval.py`, which also
requires `init-complete` and `vxdinit-completed`, a whole SYSTEM.INI capture
with the line in `[386Enh]` and the image's size in the listing: both after
readings PASS and both before readings FAIL on the stage rows alone, with
the INI and listing rows true. The raw port 0E9h and serial captures of
those runs were not kept, so that second judgement cannot be repeated; what
remains are the queue's per-job summaries (`guestq/logs/relwarn-msbv-*-r2.log`),
which list the same stages and line counts and the image hashes above. The
verdicts rest on those summaries (maintainers' merge check).

The after image's scan found no USB controller and started none ("no
controller started: no enumeration window"): the guest has no USB boot disk,
so this is a load and Init reading, not a USB boot. The boot converter's
own USB boot reading remains as recorded in
[boot-converter-9x](boot-converter-9x.md).
