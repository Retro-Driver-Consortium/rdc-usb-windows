"""check-f6-oem.py - the checks of the F6 floppy's txtsetup.oem files
(src/wdm/txtsetup.oem, the 32-bit package, and src/wdm/txtsetup-amd64.oem,
the 64-bit one), for the two F6 issues xHCI98's txtsetup.oem fixed with a
"files from CD" option (xHCI98 docs/issues/10 and 16): text-mode Setup lays
down hidusb.sys and usbstor.sys for a USB keyboard, mouse or stick but not
the three files they import, usbd.sys, hidclass.sys and hidparse.sys, which
on Windows 2000 stops the first GUI-mode boot with STOP c000026c and on
32-bit XP leaves the USB keyboard dead at GUI-mode Setup's unsigned-driver
question. The import copies are carried on driver lines of a second disk
d2 (the floppy, once the user has copied the files from their own CD) and
declared Start 3 by [Config.*] sections, and the option that carries them
is the default.

    python -I scripts/check-f6-oem.py [--self-test | --package <folder-or-zip>]

--package checks the ordinary F6 folders. Use --kit-images DIR and
--version VERSION to check the two floppy images beside the package.
Use --release-scope full for a download with its separate BOOT tree.
--version VERSION with --package or --image names the release the files
belong to: before 0.2.1.0 the 64-bit txtsetup.oem may name the image by its
earlier name. Without it a versioned image file name gives the version.

Source-tree checks:
  - src/wdm/txtsetup.oem: [Defaults] names RDCUXW2K, the option that
    carries the three import copies (usbd.sys, hidclass.sys, hidparse.sys)
    on disk d2 and usbstor.sys beside them (the 32-bit entry's addition for
    a first boot from a USB disk), with [Config.usbd], [Config.hidclass]
    and [Config.hidparse] each `value = "", Start, REG_DWORD, 3`; the other
    option, RDCUXHCI, carries none of them (the first entry keeps the
    limitation, as xHCI98's does).
  - src/wdm/txtsetup-amd64.oem: [Defaults] names RDCUXHCI, the only option;
    it carries none of the three imports and has none of the [Config.*]
    sections (XP x64 keeps the limitation, as xHCI98's does).

Exit 0 when every check passes; 1 otherwise, each failure on its own line.
Standard library only; the files are read as data, nothing in them run.
The source-tree check passes with a note when both templates are absent.
--self-test also exercises altered source copies and packages.
--image IMAGE --folder FAMILY_DIR checks an individual F6 image.
--folder may also name a package ZIP. Use --family if the family cannot
be inferred from the image or folder name.
"""

import os
from hashlib import sha256
import re
from pathlib import Path
import argparse
import runpy
import sys
import subprocess
from tempfile import TemporaryDirectory
import struct
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

OEM32 = os.path.join("src", "wdm", "txtsetup.oem")
OEM64 = os.path.join("src", "wdm", "txtsetup-amd64.oem")

F6_TEMPLATES = {"nt-x86/txtsetup.oem": (OEM32, "RDCUXW2K"),
                "nt-x64/txtsetup.oem": (OEM64, "RDCUXHCI")}
F6_FAMILIES = ("nt-x86", "nt-x64")
# Windows 2000 has no 64-bit version: from this release on the 64-bit image
# is rdc-usb-f6-xp-x64-<version>.img (repack-release.py, f6_image_names).
# Releases before it shipped rdc-usb-f6-2kxp-x64-<version>.img, and their
# nt-x64\txtsetup.oem names that image in one comment line, so a package of
# such a version may carry either form of that line.
F6_XP_X64_FROM = (0, 2, 1, 0)
X64_NAME_LINE = b"# rdc-usb-f6-xp-x64-<version>.img published beside it (design records\r\n"
X64_NAME_LINE_BEFORE = b"# rdc-usb-f6-2kxp-x64-<version>.img published beside it (design records\r\n"
# Either prefix with either family: f6_image_names decides which one a release uses.
F6_IMAGE_NAME = re.compile(r"rdc-usb-f6-(?:2kxp|xp)-(x86|x64)-([0-9]+(?:\.[0-9]+){3})\.img")
SHORT_NAME = re.compile(r"[A-Z0-9_-]{1,8}(?:\.[A-Z0-9_-]{1,3})?")
F6_CATALOG = "rdcuxhci.cat"
F6_CERTIFICATE = "nt-x64/rdcutest.cer"
IMAGE_SUFFIXES = (".img", ".ima", ".vfd", ".flp", ".dsk", ".fdi")
FLOPPY_SIZES = {kib * 1024 for kib in (160, 180, 320, 360, 720, 1200, 1440, 2880)}
D2_MEDIA = {"usbd.sy_", "hidclass.sy_", "hidparse.sy_", "usbstor.sy_"}

# Full developer kits have a separate BOOT inventory, checked by boot-package.py.
BOOT_OEM = re.compile(r"boot/(?:setup-nt/(?:x86|x64|nt(?:31|35|4)x?)|convert/nt)/txtsetup\.oem")
BOOT_IMAGE = re.compile(r"boot/images/rdcu(?:2k|xp|2003|x64|nt(?:31|35|4x?)|n(?:31|35)x)\.img")

IMPORTS = ("usbd.sys", "hidclass.sys", "hidparse.sys")
CONFIG_START = 'value = "", Start, REG_DWORD, 3'
D1_TAG = "\\rdcuxhci.sys"
D2_TAG = "\\usbd.sy_"
XHCI_DRIVER = "driver=d1,rdcuxhci.sys,rdcuxhci"
XHCI_INF = "inf=d1,rdcuxhci.inf"
# Setup loads only the first driver line in text mode.
X86_FILES = {
    "RDCUXHCI": [XHCI_DRIVER, "dll=d1,rdcuhlpr.sys", XHCI_INF],
    "RDCUXW2K": [
        XHCI_DRIVER, "driver=d1,rdcuhlpr.sys,rdcuhlpr", XHCI_INF,
        "driver=d2,usbd.sys,usbd",
        "driver=d2,hidclass.sys,hidclass",
        "driver=d2,hidparse.sys,hidparse",
        "driver=d2,usbstor.sys,usbstor",
    ],
}
X64_FILES = {"RDCUXHCI": [XHCI_DRIVER, XHCI_INF]}
XHCI_HARDWARE_IDS = {
    r"pci\cc_0c0330", r"usb\rdcuxhci_root_hub", r"usb\rdcuxhci_hub",
    r"usb\rdcuxhci_hub30", r"usb\rdcuxhci_composite",
}


def read(path):
    """The file's text, or None when it is not in the tree (a scratch tree
    of the checks' own self-tests has no F6 files, so the check passes with
    a note rather than fault there)."""
    p = os.path.join(ROOT, path)
    if not os.path.isfile(p):
        return None
    with open(p, "rb") as f:
        return f.read().decode("ascii", "replace")


def strip_comment(line):
    """A line of a txtsetup.oem without its comment, trimmed: a semicolon
    outside a double-quoted string starts a comment that runs to the end of
    the line, and a line whose first character is '#' is a comment too (a
    rule of txtsetup.oem alone), as scripts/make-packages.ps1 reads it."""
    q = False
    for i, c in enumerate(line):
        if c == '"':
            q = not q
        elif c == ";" and not q:
            line = line[:i]
            break
    t = line.strip()
    if t.startswith("#"):
        return ""
    return t


def sections(text):
    """{section-name: [line, ...]} in file order, each line stripped of its
    comment and trimmed, blank lines left out; section names lower-cased."""
    out = {}
    cur = None
    for raw in text.splitlines():
        t = strip_comment(raw)
        if not t:
            continue
        m = re.match(r"^\[(.+)\]$", t)
        if m:
            cur = m.group(1).strip().lower()
            out.setdefault(cur, [])
        elif cur is not None:
            out[cur].append(t)
    return out


def scsi_options(s):
    """The F6 option names [scsi] lists, in order."""
    return [line.partition("=")[0].strip() if "=" in line else ""
            for line in s.get("scsi", [])]


def scsi_defaults(s):
    return [line.split("=", 1)[1].strip() for line in s.get("defaults", [])
            if re.match(r"^scsi\s*=", line, re.I)]


def check_file_directives(s, options):
    allowed = {f"files.scsi.{option.lower()}" for option in options}
    fails = [f"unexpected [Files.*] section: [{name}]" for name in s
             if name.startswith("files.") and name not in allowed]
    for option, expected in options.items():
        section = f"Files.scsi.{option}"
        rows = s.get(section.lower(), [])
        directives = [re.sub(r"\s*([=,])\s*", r"\1", row.lower()) for row in rows]
        if directives != expected:
            fails.append(f"[{section}] must contain these directives in order: {expected}; got {rows}")
    return fails


def check_hardware_ids(s, options):
    fails = []
    expected = sorted(XHCI_HARDWARE_IDS)
    for option in options:
        section = f"HardwareIds.scsi.{option}"
        rows = s.get(section.lower(), [])
        bindings = [re.fullmatch(r'id\s*=\s*"([^"]+)"\s*,\s*"rdcuxhci"', row, re.I)
                    for row in rows]
        if sorted(match[1].lower() for match in bindings if match) != expected or len(rows) != len(expected):
            fails.append(f"[{section}] must bind the five xHCI hardware IDs to rdcuxhci")
    return fails


def check_disks(s, expected):
    disks = {}
    fails = []
    for row in s.get("disks", []):
        match = re.fullmatch(r'(\w+)\s*=\s*"[^"]+"\s*,\s*([^,]+?)\s*,\s*([^,]+)', row.lower())
        if not match:
            fails.append(f"[Disks] invalid declaration: {row}")
            continue
        disk, tag, directory = match.groups()
        if disk in disks:
            fails.append(f"[Disks] duplicate declaration for {disk}")
        disks[disk] = (tag, directory)
    if disks.keys() != expected.keys():
        fails.append(f"[Disks] must declare exactly {', '.join(expected)}")
    for disk, expected_tag in expected.items():
        if disk not in disks:
            continue
        tag, directory = disks[disk]
        if tag != expected_tag:
            fails.append(f"[Disks] {disk}'s tag must be {expected_tag}, got {tag}")
        if directory != "\\":
            fails.append(f"[Disks] {disk}'s directory must be the floppy root, got {directory}")
    return fails


def check_config(s, imports=()):
    expected = {f"config.{filename[:-4]}" for filename in imports}
    fails = [f"unexpected [Config.*] section: [{name}]" for name in s
             if name.startswith("config.") and name not in expected]
    for name in sorted(expected):
        rows = s.get(name)
        if rows is None:
            fails.append(f"missing [{name}] section")
        elif rows != [CONFIG_START]:
            fails.append(f"[{name}] must contain exactly {CONFIG_START!r}: got {rows}")
    return fails


def check_oem32(text):
    fails = []
    s = sections(text)
    opts = scsi_options(s)
    if scsi_defaults(s) != ["RDCUXW2K"]:
        fails.append("txtsetup.oem: [Defaults] must name RDCUXW2K once")
    if opts != ["RDCUXHCI", "RDCUXW2K"]:
        fails.append("txtsetup.oem: [scsi] must list exactly RDCUXHCI, RDCUXW2K in order: %s" % opts)
    fails.extend("txtsetup.oem: " + fault for fault in check_disks(s, {"d1": D1_TAG, "d2": D2_TAG}))
    fails.extend("txtsetup.oem: " + fault for fault in check_file_directives(s, X86_FILES))
    fails.extend("txtsetup.oem: " + fault for fault in check_hardware_ids(s, X86_FILES))
    fails.extend("txtsetup.oem: " + fault for fault in check_config(s, IMPORTS))
    return fails


def check_oem64(text):
    fails = []
    s = sections(text)
    opts = scsi_options(s)
    if scsi_defaults(s) != ["RDCUXHCI"]:
        fails.append("txtsetup-amd64.oem: [Defaults] must name RDCUXHCI once")
    if opts != ["RDCUXHCI"]:
        fails.append("txtsetup-amd64.oem: [scsi] is not RDCUXHCI alone: %s" % opts)
    fails.extend("txtsetup-amd64.oem: " + fault for fault in check_disks(s, {"d1": D1_TAG}))
    fails.extend("txtsetup-amd64.oem: " + fault for fault in check_file_directives(s, X64_FILES))
    fails.extend("txtsetup-amd64.oem: " + fault for fault in check_hardware_ids(s, X64_FILES))
    fails.extend("txtsetup-amd64.oem: " + fault for fault in check_config(s))
    return fails


def read_floppy(data, name, *, boot=False):
    """Read a flat RDCU 1.44 MB floppy and count its free clusters and slots."""
    def require(ok, message):
        if not ok:
            raise ValueError(f"{name}: {message}")

    require(len(data) == 1474560 and data[510:512] == b"\x55\xaa" and
            data[11:24] == bytes.fromhex("000201010002e000400bf00900") and
            struct.unpack_from("<HHII", data, 24) == (18, 2, 0, 0), "wrong FAT12 geometry")
    require(data[:3] == b"\xeb\x3c\x90", "wrong FAT12 boot jump")
    label = b"RDCU_F6    "
    require(data[38] != 0x29 or data[43:54] == label, "wrong FAT12 label")
    fat = data[512:5120]
    require(fat == data[5120:9728] and fat[:3] == b"\xf0\xff\xff", "invalid FAT copies")

    def fat_entry(cluster):
        index = cluster * 3 // 2
        word, = struct.unpack_from("<H", fat, index)
        return (word >> (4 * (cluster % 2))) & 0xfff

    used = set()
    files = {}
    slots = 0
    labeled = False
    for offset in range(9728, 16896, 32):
        entry = data[offset:offset + 32]
        first, attr = entry[0], entry[11]
        if first == 0:
            if boot:
                require(not any(data[offset:16896]), "entries after root terminator")
            slots += (16896 - offset) // 32
            break
        if first == 0xe5 and not boot:
            slots += 1
            continue
        if boot and offset == 9728:
            require(attr == 8, "wrong FAT12 label")
        cluster, size = struct.unpack_from("<HI", entry, 26)
        require(entry[20:22] == b"\0\0", "invalid FAT12 root entry")
        if attr == 8:
            require(not labeled and entry[:11] == label and cluster == size == 0, "wrong FAT12 label")
            labeled = True
            continue
        require(attr == 32 if boot else attr & ~0x27 == 0, "invalid FAT12 root entry")
        base, ext = entry[:8].rstrip(b" "), entry[8:11].rstrip(b" ")
        filename = (base + (b"." + ext if ext else b"")).decode("ascii", "replace")
        require(SHORT_NAME.fullmatch(filename) and filename.lower() not in files,
                f"invalid or duplicate FAT12 short name {filename!r}")
        require(size <= 2847 * 512 and (size or cluster == 0), f"invalid FAT12 size for {filename}")
        payload = bytearray()
        for start in range(0, size, 512):
            require(2 <= cluster <= 2848 and cluster not in used, f"invalid FAT12 chain for {filename}")
            used.add(cluster)
            pos = 16896 + (cluster - 2) * 512
            payload.extend(data[pos:pos + min(size - start, 512)])
            cluster = fat_entry(cluster)
        if size:
            require(cluster == 0xfff if boot else cluster >= 0xff8, f"FAT12 chain has no end for {filename}")
        files[filename.lower()] = bytes(payload)
    require(labeled, "missing FAT12 volume label")
    require(all(fat_entry(cluster) == 0 for cluster in range(2, 2849) if cluster not in used),
            "orphan FAT12 cluster")
    return files, (2847 - len(used)) * 512, slots


def check_floppy(name, data, expected, tag, reserve):
    try:
        files, free, slots = read_floppy(data, name)
    except ValueError as error:
        return [str(error)]
    faults = []
    if tag and tag not in files:
        faults.append(f"{name}: missing [Disks] d1 tag {tag}")
    for filename in sorted(files.keys() & D2_MEDIA):
        faults.append(f"{name}: CD file {filename}")
    for filename in sorted(files.keys() - expected.keys() - D2_MEDIA):
        faults.append(f"{name}: unexpected FAT12 file {filename}")
    for filename in sorted(expected):
        if filename not in files:
            faults.append(f"{name}: missing FAT12 file {filename}")
        elif files[filename] != expected[filename]:
            faults.append(f"{name}: FAT12 bytes differ for {filename}")
    if reserve and (free < 131072 or slots < 4):
        faults.append(f"{name}: requires 131072 free bytes and 4 free root entries "
                      f"(has {free} bytes and {slots} entries)")
    return faults


def missing_templates(source_root):
    return [f"missing source template: {source_root / template}"
            for template, _ in F6_TEMPLATES.values() if not (source_root / template).is_file()]


def is_image_file(name, size, read_member):
    if name.lower().removesuffix(".sha256").endswith(IMAGE_SUFFIXES):
        return True
    if size not in FLOPPY_SIZES:
        return False
    # A driver or archive can occupy the same number of bytes as a floppy.
    sector = read_member(name)[:512]
    return (sector[510:512] == b"\x55\xaa" or
            (sector[11:13] == b"\x00\x02" and int.from_bytes(sector[19:21], "little") * 512 == size))


def archive_media_faults(members, read_member, *, full=False):
    return [f"unexpected F6 media file: {name}" for name, size in members
            if is_image_file(name, size, read_member) and not (full and BOOT_IMAGE.fullmatch(name.lower()))]


def template_forms(template, source_root, version=None):
    """The accepted bytes of a template: the source's own, and for nt-x64 of a
    release before F6_XP_X64_FROM also the form that names the earlier image."""
    data = (source_root / template).read_bytes()
    forms = [data]
    if (template == OEM64 and version is not None
            and tuple(map(int, version.split("."))) < F6_XP_X64_FROM and data.count(X64_NAME_LINE) == 1):
        forms.append(data.replace(X64_NAME_LINE, X64_NAME_LINE_BEFORE))
    return forms


def check_package_files(names, read_member, member_size, source_root, *, full=False, allow_unsigned=False,
                        version=None):
    """Check ordinary F6 members using a directory or archive's file reader.
    version names the release the package belongs to (None: the source's own)."""
    files = {}
    fails = missing_templates(source_root)
    notes = []
    if fails:
        return fails, notes
    for name in names:
        key = name.lower()
        if key in files:
            fails.append(f"duplicate package path: {name}")
        files[key] = name
        leaf = key.rsplit("/", 1)[-1]
        if leaf == "txtsetup.oem" and key not in F6_TEMPLATES:
            if not (full and BOOT_OEM.fullmatch(key)):
                fails.append(f"unexpected txtsetup.oem: {name}")
        if leaf in D2_MEDIA:
            fails.append(f"unexpected F6 media file: {name}")
        if leaf.startswith("rdcuboot") and not (full and key.startswith("boot/")):
            fails.append(f"unexpected USB boot file: {name}")

    sizes = ((name, member_size(name)) for name in files.values())
    fails.extend(archive_media_faults(sizes, read_member, full=full))
    for oem in F6_TEMPLATES:
        _, _, faults, messages = family_members(
            oem, files, read_member, source_root, allow_unsigned=allow_unsigned, version=version)
        fails.extend(faults)
        notes.extend(messages)
    # The integration guide tells users to trust this certificate.
    if F6_CERTIFICATE in files:
        if member_size(files[F6_CERTIFICATE]) == 0:
            fails.append(f"empty {F6_CERTIFICATE}")
    elif not allow_unsigned:
        fails.append(f"missing {F6_CERTIFICATE}")
    return fails, notes


def family_members(oem, files, read_member, source_root, *, require_catalogs=True, allow_unsigned=False,
                   version=None):
    """Validate the ordinary F6 files and return the exact image inventory."""
    fails = []
    notes = []
    if oem not in files:
        return {}, "", [f"missing {oem}"], notes
    template, _ = F6_TEMPLATES[oem]
    data = read_member(files[oem])
    rest = data.replace(b"\r\n", b"")
    if not data.endswith(b"\r\n") or any(c != 9 and not 32 <= c < 127 for c in rest):
        fails.append(f"{oem} must be ASCII with CRLF line endings")
        return {}, "", fails, notes
    if data not in template_forms(template, source_root, version):
        fails.append(f"{oem} differs from its source template")
    text = data.decode("ascii")
    check_oem = check_oem32 if template == OEM32 else check_oem64
    fails.extend(f"{oem}: {fault}" for fault in check_oem(text))
    family = oem.split("/", 1)[0]
    tag = D1_TAG[1:]
    options = X86_FILES if family == "nt-x86" else X64_FILES
    # Use the approved directives so the OEM and INF cannot enlarge the image.
    approved = {"txtsetup.oem", tag}
    approved.update(row.split(",")[1] for rows in options.values()
                    for row in rows if "=d1," in row)
    if f"{family}/{tag}" not in files:
        fails.append(f"{oem}: missing [Disks] d1 tag file {tag}")
    expected = {}
    for name in sorted(approved):
        path = f"{family}/{name}"
        if path in files:
            expected[name] = read_member(files[path])
        else:
            fails.append(f"{oem}: [Files.*] d1 file missing: {path}")
    if "rdcuxhci.inf" not in expected:
        return expected, tag, fails, notes

    inf = f"{family}/rdcuxhci.inf"
    text = expected["rdcuxhci.inf"].decode("ascii", "replace")
    declaration = re.compile(r"(catalogfile(?:\.[a-z0-9_.]+)?)\s*=\s*(.*)", re.I)
    catalogs = {}
    for row in sections(text).get("version", []):
        match = declaration.fullmatch(row)
        if match:
            catalogs[match[1].lower()] = match[2].strip().strip('"').strip().lower()
    # Match the packaging precedence for the target architecture.
    arch = "ntx86" if family == "nt-x86" else "ntamd64"
    catalog = next((catalogs[key] for key in
                    (f"catalogfile.{arch}", "catalogfile.nt", "catalogfile")
                    if key in catalogs), None)
    if catalog is not None and (family == "nt-x86" or catalog != F6_CATALOG):
        fails.append(f"{inf}: unexpected catalog {catalog!r}")
    if family == "nt-x64":
        path = f"{family}/{F6_CATALOG}"
        if catalog == F6_CATALOG and path in files:
            expected[F6_CATALOG] = read_member(files[path])
        elif require_catalogs and not (allow_unsigned and catalog is None):
            if catalog != F6_CATALOG:
                fails.append(f"{inf}: must declare {F6_CATALOG} for amd64")
            elif allow_unsigned and F6_CERTIFICATE not in files:
                notes.append(f"{path} is absent in the unsigned kit")
            else:
                fails.append(f"{inf}: missing catalog {path}")
    return expected, tag, fails, notes


def check_family_image(image, family, names, read_member, source_root, *,
                       require_catalogs=False, allow_unsigned=False, version=None):
    faults = missing_templates(source_root)
    if faults:
        raise ValueError("; ".join(faults))
    files = {}
    for name in names:
        key = name.lower()
        if key in files:
            raise ValueError(f"duplicate family path: {name}")
        files[key] = name
    expected, tag, faults, _ = family_members(
        f"{family}/txtsetup.oem", files, read_member, source_root,
        require_catalogs=require_catalogs, allow_unsigned=allow_unsigned, version=version)
    if not faults:
        faults = check_floppy(image.name, image.read_bytes(), expected, tag, family == "nt-x86")
    if faults:
        raise ValueError("; ".join(faults))
    print(f"OK: {image.name}: FAT12 root matches {family}")


def check_folder_image(image, family, folder, source_root, **catalog_options):
    files = {f"{family}/{path.name}": path for path in folder.iterdir() if path.is_file()}
    check_family_image(image, family, files, lambda name: files[name].read_bytes(), source_root,
                       **catalog_options)


def manifest(files):
    return "".join(f"{files[name]}  {name}\r\n" for name in sorted(files)).encode("ascii")


def hash_path(path):
    return path.with_suffix(path.suffix + ".sha256")


def image_manifest(image):
    return manifest({image.name: sha256(image.read_bytes()).hexdigest()})


def check_image_inventory(directory, images, *, build=False, full=False):
    image_dirs = ("f6/release", "f6/qemu") if build else ("",)
    allowed = {Path(folder, name) for folder in image_dirs for name in images.values()}
    allowed |= {hash_path(path) for path in allowed}
    allowed = {path.as_posix() for path in allowed}
    for path in sorted(directory.rglob("*")):
        if not path.is_file() or not is_image_file(path.name, path.stat().st_size, lambda _: path.read_bytes()):
            continue
        relative = path.relative_to(directory).as_posix()
        if relative in allowed:
            continue
        # A full build's unpacked base trees also hold the legacy BOOT media.
        if build and full:
            base = re.fullmatch(r"base/(?:release|qemu)/(.+)", relative, re.I)
            if base and BOOT_IMAGE.fullmatch(base[1].lower()):
                continue
        raise ValueError(f"Unexpected floppy image in {directory}: {relative}")


def check_download_images(directory, base, source_root, images, *, allow_unsigned=False, version=None):
    check_image_inventory(directory, images)
    for family, name in images.items():
        image = directory / name
        sidecar = hash_path(image)
        if sidecar.read_bytes() != image_manifest(image):
            raise ValueError(f"{sidecar.name}: SHA-256 differs for {name}")
        check_folder_image(image, family, base / family, source_root,
                           require_catalogs=True, allow_unsigned=allow_unsigned, version=version)


def make_download_images(directory, base, source_root, images, powershell=None, *, allow_unsigned=False,
                         version=None):
    if powershell is None:
        powershell = Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"
    builder = Path(__file__).with_name("make-f6-floppy.ps1")
    directory.mkdir(parents=True, exist_ok=True)
    check_image_inventory(directory, images)
    with TemporaryDirectory(dir=directory, prefix=".f6-") as temp:
        stage = Path(temp)
        for family, name in images.items():
            image = stage / name
            options = ["-NoCdFiles"] if family == "nt-x86" else []
            result = subprocess.run([powershell, "-NoProfile", "-NonInteractive", "-ExecutionPolicy",
                                     "Bypass", "-File", builder, "-Package", base / family,
                                     "-Out", image, *options], stdin=subprocess.DEVNULL)
            if result.returncode:
                raise ValueError(f"could not make {name}")
            hash_path(image).write_bytes(image_manifest(image))
        check_download_images(stage, base, source_root, images, allow_unsigned=allow_unsigned, version=version)
        for file in stage.iterdir():
            file.replace(directory / file.name)


def fixture_floppy(files):
    """Small independent writer for package checker fixtures."""
    image = bytearray(1474560)
    image[:3] = b"\xeb\x3c\x90"
    image[11:36] = bytes.fromhex("000201010002e000400bf00900120002000000000000000000")
    image[38] = 0x29
    image[43:62] = b"RDCU_F6    FAT12   "
    image[510:512] = b"\x55\xaa"
    image[9728:9740] = b"RDCU_F6    \x08"
    fat = bytearray(4608)
    fat[:3] = b"\xf0\xff\xff"
    cluster = 2
    for index, (name, payload) in enumerate(files.items(), 1):
        base, _, ext = name.upper().partition(".")
        entry = 9728 + 32 * index
        image[entry:entry + 12] = f"{base:8}{ext:3} ".encode("ascii")
        struct.pack_into("<HI", image, entry + 26, cluster if payload else 0, len(payload))
        start = 16896 + (cluster - 2) * 512
        image[start:start + len(payload)] = payload
        end = cluster + (len(payload) + 511) // 512
        for number in range(cluster, end):
            offset, shift = number * 3 // 2, 4 * (number % 2)
            value = 0xfff if number + 1 == end else number + 1
            old, = struct.unpack_from("<H", fat, offset)
            struct.pack_into("<H", fat, offset, old | (value << shift))
        cluster = end
    image[512:5120] = image[5120:9728] = fat
    return bytes(image)


def package_self_test():
    source = Path(ROOT)
    files = {name: (source / template).read_bytes() for name, (template, _) in F6_TEMPLATES.items()}
    files.update({"nt-x86/rdcuxhci.sys": b"driver", "nt-x64/rdcuxhci.sys": b"driver",
                  "nt-x86/rdcuhlpr.sys": b"helper", "nt-x86/rdcuxhci.inf": b"[Version]\r\n",
                  "nt-x64/rdcuxhci.inf": b"[Version]\r\nCatalogFile=rdcuxhci.cat\r\n"})
    member_cases = (
        ("rdcuf632.img", b"stray", "unexpected F6 media file"),
        ("nt-x86/txtsetup.oem", None, "missing nt-x86/txtsetup.oem"),
        ("nt-x64/txtsetup.oem", b"bad\r\n", "source template"),
        ("nt-x86/txtsetup.oem", b"\x80\n", "ASCII with CRLF"),
        ("nt-x64/rdcuxhci.sys", None, "d1 tag file"),
        ("nt-x86/rdcuhlpr.sys", None, "[Files.*] d1 file missing"),
        ("nt3-4/txtsetup.oem", b"stray", "unexpected txtsetup.oem"),
        ("BOOT/SETUP-NT/X86/txtsetup.oem", b"stray", "unexpected txtsetup.oem"),
        ("nt-x86/usbd.sy_", b"stray", "unexpected F6 media file"),
        ("tools/floppy.img", b"stray", "unexpected F6 media file"),
        ("nt-x64/rdcutest.cer", b"certificate", "missing catalog nt-x64/rdcuxhci.cat"),
    )
    cases = tuple((name, {name: data}, expected) for name, data, expected in member_cases)
    def check(members, root=source, *, allow_unsigned=False):
        return check_package_files(members, members.__getitem__, lambda name: len(members[name]),
                                   root, allow_unsigned=allow_unsigned)

    good, notes = check(files, allow_unsigned=True)
    signed = {**files, "nt-x64/rdcutest.cer": b"certificate", "nt-x64/rdcuxhci.cat": b"catalog"}
    signed_fails, signed_notes = check(signed)
    bad = []
    failures, _ = check({**signed, F6_CERTIFICATE: b""})
    if f"empty {F6_CERTIFICATE}" not in failures:
        bad.append(f"empty {F6_CERTIFICATE}")
    # The 64-bit template's image-name line: releases before F6_XP_X64_FROM
    # shipped it naming rdc-usb-f6-2kxp-x64; such a package still verifies at
    # its own version and is refused from F6_XP_X64_FROM on and for the source.
    x64 = files["nt-x64/txtsetup.oem"]
    if x64.count(X64_NAME_LINE) != 1:
        bad.append("the 64-bit template's image-name line")
    before = {**signed, "nt-x64/txtsetup.oem": x64.replace(X64_NAME_LINE, X64_NAME_LINE_BEFORE)}
    for version, accepted in (("0.1.9.0", True), ("0.2.0.0", True), ("0.2.1.0", False), (None, False)):
        failures = check_package_files(before, before.__getitem__, lambda name: len(before[name]),
                                       source, version=version)[0]
        refused = any("nt-x64/txtsetup.oem differs from its source template" in fault for fault in failures)
        if refused == accepted or (accepted and failures):
            bad.append(f"earlier 64-bit image name at {version}")
    for name, edits, expected in cases:
        changed = {key: data for key, data in (files | edits).items() if data is not None}
        failures, _ = check(changed, allow_unsigned=True)
        if not any(expected in fault for fault in failures):
            bad.append(name)
    with TemporaryDirectory() as temp:
        root = Path(temp)
        failures, _ = check(files, root)
        for template, _ in F6_TEMPLATES.values():
            path = root / template
            if not any(str(path) in fault for fault in failures):
                bad.append(f"missing template {template}")
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes((source / template).read_bytes())

        name = "nt-x86/txtsetup.oem"
        original = files[name]
        mutations = (
            (re.sub(rb'^id = .*\r\n', b'', original, flags=re.M), "[HardwareIds.scsi.RDCUXHCI]", {}),
            (original.replace(b'[HardwareIds.scsi.RDCUXW2K]', b'[HardwareIds.scsi.Other]'),
             "[HardwareIds.scsi.RDCUXW2K]", {}),
            (original.replace(b"\\usbd.sy_", b"\\usbd0.sy_"), "d2's tag", {}),
            (original.replace(b"\\rdcuxhci.sys, \\\r\n", b"\\rdcuxhci.sys, \\SUBDIR\r\n"),
             "d1's directory", {}),
            (original.replace(b"driver = d1, rdcuxhci.sys, rdcuxhci",
                              b"driver = d1, rdcuehci.sys, rdcuehci"),
             "[Files.scsi.RDCUXHCI]", {"nt-x86/rdcuehci.sys": b"driver"}),
            (original.replace(b"[Files.scsi.RDCUXHCI]", b'RDCUEHCI = "EHCI"\r\n\r\n[Files.scsi.RDCUXHCI]')
             + b"\r\n[Files.scsi.RDCUEHCI]\r\ndriver = d1, rdcuehci.sys, rdcuehci\r\n",
             "[scsi] must list exactly", {"nt-x86/rdcuehci.sys": b"driver"}),
            (original + b"\r\n[Files.scsi.Other]\r\ndriver = d1, other.sys, other\r\n",
             "unexpected [Files.*] section", {"nt-x86/other.sys": b"unrelated"}),
        )
        for changed_oem, expected, extra in mutations:
            (root / OEM32).write_bytes(changed_oem)
            changed = {**files, **extra, name: changed_oem}
            failures, _ = check(changed, root, allow_unsigned=True)
            if not any(expected in fault for fault in failures):
                bad.append(f"matching template and package: {expected}")
    print(f"check-f6-oem package self-test: {len(cases) + len(F6_TEMPLATES) + len(mutations) + 5} mutations, {len(bad)} not caught")
    for name in bad:
        print(f"  not caught: {name}")
    return not bad and not good and bool(notes) and not signed_fails and not signed_notes


def self_test(oem32, oem64):
    """Each check made to fail by an altered copy of its input. The copies
    are made on LF-normalised text, so a mutation spanning lines matches."""
    oem32 = oem32.replace("\r\n", "\n")
    oem64 = oem64.replace("\r\n", "\n")
    disables_xhci = '\n[Config.rdcuxhci]\nvalue = "", Start, REG_DWORD, 4\n'
    cases = [
        ("the 32-bit file disabling the xHCI service", check_oem32(oem32 + disables_xhci)),
        ("the 64-bit file disabling the xHCI service", check_oem64(oem64 + disables_xhci)),
        ("the default not the import-carrying option",
         check_oem32(oem32.replace("scsi = RDCUXW2K", "scsi = RDCUXHCI"))),
        ("a second 32-bit default",
         check_oem32(oem32.replace("scsi = RDCUXW2K", "scsi = RDCUXW2K\nscsi = RDCUXHCI"))),
        ("an import copy dropped",
         check_oem32(oem32.replace("driver = d2, usbd.sys, usbd",
                                   "driver = d2, usbd0.sys, usbd"))),
        ("an import copy moved off d2",
         check_oem32(oem32.replace("driver = d2, hidclass.sys, hidclass",
                                   "driver = d1, hidclass.sys, hidclass"))),
        ("a Start declaration raised",
         check_oem32(oem32.replace('value = "", Start, REG_DWORD, 3',
                                   'value = "", Start, REG_DWORD, 4'))),
        ("a [Config.*] section removed",
         check_oem32(oem32.replace("[Config.usbd]\nvalue = \"\", Start, REG_DWORD, 3\n", ""))),
        ("usbstor.sys dropped",
         check_oem32(oem32.replace("driver = d2, usbstor.sys, usbstor",
                                   "driver = d2, usbstor0.sys, usbstor"))),
        ("the first entry given the imports",
         check_oem32(oem32.replace("dll    = d1, rdcuhlpr.sys",
                                   "dll    = d1, rdcuhlpr.sys\ndriver = d2, usbd.sys, usbd"))),
        ("an import copy's service key changed",
         check_oem32(oem32.replace("driver = d2, usbd.sys, usbd",
                                   "driver = d2, usbd.sys, usbd0"))),
        ("an import copy's service key empty",
         check_oem32(oem32.replace("driver = d2, hidclass.sys, hidclass",
                                   "driver = d2, hidclass.sys,"))),
        ("disk d1's directory not the root",
         check_oem64(oem64.replace("\\rdcuxhci.sys, \\", "\\rdcuxhci.sys, \\SUBDIR"))),
        ("a second disk d1 declaration",
         check_oem64(oem64.replace("[Disks]", '[Disks]\nD1 = "duplicate", \\rdcuxhci.sys, \\'))),
        ("EHCI substituted for the xHCI driver",
         check_oem64(oem64.replace("driver = d1, rdcuxhci.sys, rdcuxhci",
                                   "driver = d1, rdcuehci.sys, rdcuehci"))),
        ("the disk d2 not declared",
         check_oem32(oem32.replace("d2 = ", "d3 = "))),
        ("disk d2's tag wrong",
         check_oem32(oem32.replace("\\usbd.sy_", "\\usbd0.sy_"))),
        ("disk d2's directory not the root",
         check_oem32(oem32.replace("\\usbd.sy_, \\", "\\usbd.sy_, \\subdir"))),
        ("an extra 32-bit option",
         check_oem32(oem32.replace("[Files.scsi.RDCUXHCI]", 'RDCUEHCI = "EHCI"\n\n[Files.scsi.RDCUXHCI]'))),
        ("an extra 64-bit option",
         check_oem64(oem64.replace("[Files.scsi.RDCUXHCI]", 'RDCUEHCI = "EHCI"\n\n[Files.scsi.RDCUXHCI]'))),
        ("the 64-bit default changed",
         check_oem64(oem64.replace("scsi = RDCUXHCI", "scsi = RDCUXW2K"))),
        ("the 64-bit entry given an import copy",
         check_oem64(oem64.replace("inf    = d1, rdcuxhci.inf",
                                   "inf    = d1, rdcuxhci.inf\ndriver = d2, usbd.sys, usbd"))),
        ("the 64-bit file given a [Config.usbd]",
         check_oem64(oem64.replace("[HardwareIds.scsi.RDCUXHCI]",
                                   "[Config.usbd]\nvalue = \"\", Start, REG_DWORD, 3\n[HardwareIds.scsi.RDCUXHCI]"))),
    ]
    bad = [n for n, f in cases if not f]
    good = check_oem32(oem32) + check_oem64(oem64)
    print("check-f6-oem self-test: %d altered copies, %d not caught; the tree's own inputs %s"
          % (len(cases), len(bad), "pass" if not good else "FAIL"))
    for n in bad:
        print("  not caught: %s" % n)
    return not bad and not good


def main(argv):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--release-scope", choices=("full", "98-up", "noboot"))
    cli.add_argument("--package", type=Path)
    cli.add_argument("--image", type=Path, help="Check a standalone F6 image")
    cli.add_argument("--folder", type=Path, help="Family folder or package zip for --image")
    cli.add_argument("--family", choices=F6_FAMILIES, help="Family inside a package zip")
    cli.add_argument("--kit-images", type=Path, help="Check the two sidecar images against --package")
    cli.add_argument("--version", help="Release version of the --package or --image files")
    cli.add_argument("--make-images", action="store_true", help="Build the images before checking")
    cli.add_argument("--powershell", type=Path, help=argparse.SUPPRESS)
    cli.add_argument("--root", type=Path, default=Path(ROOT), help="Source tree for the package templates")
    cli.add_argument("--allow-unsigned", action="store_true", help="Check an unsigned candidate before the x64 catalog and certificate are added")
    cli.add_argument("--self-test", action="store_true")
    args = cli.parse_args(argv[1:])
    if args.allow_unsigned and not args.package:
        cli.error("--allow-unsigned needs --package")
    if args.version is not None:
        if not (args.package or args.image):
            cli.error("--version needs --package or --image")
        if not re.fullmatch(r"[0-9]+(?:\.[0-9]+){3}", args.version):
            cli.error("--version must have four numeric components")
    if args.image or args.folder or args.family:
        if not (args.image and args.folder) or args.package or args.kit_images or args.self_test:
            cli.error("--image and --folder must be used together")
        image_name = F6_IMAGE_NAME.fullmatch(args.image.name.lower())
        family = args.family or (f"nt-{image_name[1]}" if image_name else args.folder.name.lower())
        if family not in F6_FAMILIES:
            cli.error("specify --family nt-x86 or --family nt-x64")
        version = args.version or (image_name[2] if image_name else None)
        if image_name:
            if family != f"nt-{image_name[1]}" or version != image_name[2]:
                cli.error("--family and --version must agree with the image's release file name")
            pack = runpy.run_path(str(Path(__file__).with_name("repack-release.py")))
            names = pack["f6_image_names"](image_name[2])
            if args.image.name.lower() not in names.values():
                cli.exit(1, f"FAIL: {args.image.name}: release {image_name[2]} names this image "
                            f"{names['nt-' + image_name[1]]}\n")
        try:
            if args.folder.is_dir():
                check_folder_image(args.image, family, args.folder, args.root, version=version)
            else:
                with zipfile.ZipFile(args.folder) as archive:
                    names = [entry.filename for entry in archive.infolist()
                             if not entry.is_dir() and entry.filename.lower().startswith(family + "/")]
                    check_family_image(args.image, family, names, archive.read, args.root,
                                       version=version)
        except (ValueError, OSError, zipfile.BadZipFile) as error:
            cli.exit(1, f"FAIL: {error}\n")
        return 0
    if args.kit_images:
        if not args.package or not args.package.is_dir() or args.self_test:
            cli.error("--kit-images needs --package pointing to the base tree")
        if not args.version:
            cli.error("--kit-images needs --version")
        try:
            pack = runpy.run_path(str(Path(__file__).with_name("repack-release.py")))
            images = pack["f6_image_names"](args.version)
            if args.make_images:
                make_download_images(args.kit_images, args.package, args.root, images, args.powershell,
                                     allow_unsigned=args.allow_unsigned, version=args.version)
            else:
                check_download_images(args.kit_images, args.package, args.root, images,
                                      allow_unsigned=args.allow_unsigned, version=args.version)
        except (ValueError, OSError) as error:
            cli.exit(1, f"FAIL: {error}\n")
        return 0
    if args.make_images:
        cli.error("--make-images needs --kit-images")
    if args.release_scope in ("98-up", "noboot") and args.package is None:
        cli.error(f"--release-scope {args.release_scope} requires --package")
    if args.package is not None:
        if args.self_test:
            cli.error("--self-test cannot be combined with --package")
        full = args.release_scope == "full"
        try:
            scoped = args.release_scope in ("98-up", "noboot")
            verifier = runpy.run_path(str(Path(__file__).with_name("verify-downloads.py")))
            if args.package.is_dir():
                if scoped:
                    verifier["check_scoped_tree"](args.package, args.release_scope)
                members = {p.relative_to(args.package).as_posix(): p
                           for p in args.package.rglob("*") if p.is_file()}
                fails, notes = check_package_files(members, lambda name: members[name].read_bytes(),
                                                   lambda name: members[name].stat().st_size, args.root,
                                                   full=full, allow_unsigned=args.allow_unsigned,
                                                   version=args.version)
            else:
                with zipfile.ZipFile(args.package) as archive:
                    entries = verifier["archive_entries"](archive)
                    names = [entry.filename for entry in entries.values()]
                    if scoped:
                        verifier["check_scoped_members"](names, archive.read,
                                                         verifier["scope_deny"](args.release_scope),
                                                         args.release_scope)
                    fails, notes = check_package_files(names, archive.read,
                                                       lambda name: archive.getinfo(name).file_size,
                                                       args.root, full=full,
                                                       allow_unsigned=args.allow_unsigned,
                                                       version=args.version)
        except (ValueError, OSError, zipfile.BadZipFile) as error:
            print(f"FAIL: {error}")
            return 1
        for note in notes:
            print(f"NOTE: {note}")
        for fault in fails:
            print(f"FAIL: {fault}")
        if not fails:
            print("OK: check-f6-oem: both family F6 descriptions checked")
        return int(bool(fails))
    test = args.self_test
    oem32 = read(OEM32)
    oem64 = read(OEM64)
    if test:
        if oem32 is None or oem64 is None:
            print("check-f6-oem: --self-test needs %s and %s, and neither is "
                  "in the tree" % (OEM32, OEM64))
            return 1
        if not self_test(oem32, oem64) or not package_self_test():
            return 1
    if oem32 is None and oem64 is None:
        print("NOTE: check-f6-oem: no %s or %s in the tree, nothing checked"
              % (OEM32, OEM64))
        return 0
    fails = []
    if oem32 is not None:
        fails += check_oem32(oem32)
    else:
        print("NOTE: check-f6-oem: %s not in the tree, not checked" % OEM32)
    if oem64 is not None:
        fails += check_oem64(oem64)
    else:
        print("NOTE: check-f6-oem: %s not in the tree, not checked" % OEM64)
    for f in fails:
        print("FAIL: %s" % f)
    if fails:
        return 1
    print("OK: check-f6-oem: the 32-bit default carries the import copies and "
          "their Start declarations, the amd64 option excludes them")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
