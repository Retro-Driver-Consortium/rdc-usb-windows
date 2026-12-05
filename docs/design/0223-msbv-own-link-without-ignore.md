# 0223. Link the Own boot VxD without /IGNORE

**Status: Agreed** under the maintainers' blanket decision, an
independent review agreeing. The maintainers decided that the
`/IGNORE:4033,4078,4039,4070` link flags inherited from xHCI98 are to go,
with proof that the VxD is functionally identical.

## What the decision named, and what was already done

The decision names `RDCUPFW.VXD` and the Own boot VxD. `RDCUPFW.VXD` needs
nothing more: design record [0135](0135-rdcupfw-vxd-warning-free-link.md)
(release 0.1.2.0) already builds it with Open Watcom `-eoc` native COFF
objects and LINK 5.12 with no `/IGNORE`, one `/SECTION:LDATA_vxdpn,ERW` and a
link name that matches the export file. No OMF-to-COFF conversion remains in
that build, so there is no conversion to redesign; the objconv probe the
open question mentioned (505 of 871 bytes changed) predates 0135 and is not
the route taken. `scripts/build-pfw.ps1` carries no suppression and
`scripts/check-build-warnings.ps1 -IncludeLinker` rejects any linker line.

What was left is the Own build of `RDCUMSBV.VXD`
(`scripts/build-msbv-own.ps1`), the only link in this repository that still
passed `/IGNORE:4078,4070`. Record [0138](0138-msbv-own-without-warning-pragma.md)
kept it until the class pin carried rdc-usb-function-drivers record 0080's
split definition file. The pin (`src/wdm/class.commit`) carries it already:
`src/basic/storage/rdcumsbv.def` names `_TEXT` in `LCODE`, `_DATA` and `_BSS`
in `LDATA` and `CONST` in `LCONST`.

## Change

`build-msbv-own.ps1` links with `/VXD /NODEFAULTLIB`, no `/IGNORE`,
`/SECTION:LDATA_vxdpn,ERW` and `/SECTION:LCONST_vxdpn,ER`, as 0138 and 0080
describe. The two sections keep MSVC 6.0 LINK 6.00 (the compiler and linker
of record) from merging the three COFF attribute classes (LNK4078) and from
warning that a non-executable VxD object may not load (LNK4212, see record
0080). The module name already equals the output name (`RDCUMSBV`). The link as
changed prints no diagnostic at all, so none of the four inherited codes
(LNK4033, LNK4078, LNK4039, LNK4070) is left to suppress.

The script now also stops on any linker diagnostic (a line that carries a
`LNKnnnn` code or the word warning) and requires, after the link, exactly
three LE objects with flags 2045h, 2047h and 2045h. `tests/test-boot-package.py`
(`OwnLinkTests`) holds the text of both scripts to no `/IGNORE`, the two
`/SECTION` options and these two checks.

## What differs, and why the new image is the one that runs

The images were built from the pinned core and class checkouts with the
old and the new link line:

| Item | Result |
|---|---|
| Size | 619,273 bytes, both |
| Differing bytes | 2: the LE object table flags of the data object (2043h to 2047h) and of the constant object (2041h to 2045h); nothing else |
| Sections, segments, fixups, exports, DDB | byte for byte the same (no other byte differs): three LE objects of the same sizes (6DBB5h, 1CC30h, 64CEh), same page indexes, the DDB at export ordinal 1 |
| Linker output | no diagnostic |

So the code, data, relocations, exports and DDB are identical; the only
difference is the two flag words. They change what the VMM does with the
image. The old data object was
read/write and not executable (2043h) and the constants object read-only
and not executable (2041h); LINK 6 warns that such an object has an unknown
VxD section type and may not load (record 0080). The new data object is
read/write/execute (2047h) and the constants object read/execute (2045h),
the choice record 0135 made for `RDCUPFW.VXD` after its 2043h image did not
run on Windows 98 SE.

The guest readings below show the same for the Own VxD: on Windows 98 SE and
ME the old image, named by a `device=` line, emits no line on port 0E9h
and the guest boots normally (where in its load the VMM stops is not
observed), and the new image runs through Init_Complete. The Own VxD had no guest reading before this record (record
0085 says so). The change is therefore a fix as well as a warning removal:
"functionally identical" holds for every byte but the two flag words, and
those are what make the VMM initialise the VxD.

## Guest readings

`tests/guests/msbv-load` (QEMU, no USB controller, the `rdcu-9x` machine)
adds the device line to SYSTEM.INI's `[386Enh]` with an INF, restarts, and
reads the VxD's own lines on port 0E9h from the cold boot. A reading passes
when `sys-critical-init`, `device-init`, `scan-begin`, `hooked`,
`init-complete` and `vxdinit-completed` are present, a whole capture of
SYSTEM.INI shows the line in `[386Enh]` and the image's size in the file
listing, and the INT 13h hook did not fail.
The same reading on the old image is the control. Results are in
[the test record](../testing/msbv-own-link.md).

xHCI98 is read only here: its VxDs link with the four ignores (record 0135
reads how and why); nothing of it changes.

## Not changed

Driver sources, pins, published names, static loading, the DDB, the version
resource and the boot converter. `build-msbv-own.ps1` is not run by the whole
build; BOOT consumes its pinned result.
