"""Verify and extract published downloads or their build inputs."""
import argparse
from contextlib import nullcontext
import hashlib
from pathlib import Path, PurePosixPath
import re
import runpy
import shutil
import zipfile

BASE = "rdcu-release.zip"
PUBLISHED_BASE = "rdc-usb-windows-0.1.1.0.zip"
PUBLISHED_ROOT = {"readme.txt", "license", "license-docs.md"}
SUMS = "SHA256.TXT"
# The scope the scoped checks name in their messages: 98-up or noboot.
SCOPE = "98-up"
DENY_FILES = {"98-up": "release-scope-deny.txt", "noboot": "release-scope-deny-noboot.txt"}
TREE_REQUIRED = {
    "tools/rdcutree/rdcutr32.exe", "tools/rdcutree/rdcutr64.exe",
    "tools/rdcutree/readme.txt",
}
REQUIRED = {
    "setup.exe", "install.bat", "tools/rdcuinst/rdcuinst.exe",
    "98-me/rdcuehci.sys", "nt-x86/rdcuehci.sys",
    "nt-x86/rdcuflpn.inf", "nt-x64/rdcuflpn.inf",
    "98-me/rdcumsc.sys", "usbdrv/printer/98-me/rdcuprnm.inf",
    "usbdrv/cdc/nt-x86/rdcucdc.inf", "usbdrv/cdc/nt-x64/rdcucdc.inf",
}
# The UAS set: from 0.1.5.0 in the family folders, all nine members (design
# record 0072, section 2.2); before, under usbdrv/uas/, of which the earlier
# check required the two x86 images.
UAS_FAMILY = {
    "98-me/rdcuas.inf", "98-me/rdcuas.sys", "98-me/rdcuasio.inf", "98-me/rdcuasio.pdr",
    "nt-x86/rdcuas.inf", "nt-x86/rdcuas.sys",
    "nt-x64/rdcuas.inf", "nt-x64/rdcuas.sys", "nt-x64/rdcuas.cat",
}
UAS_FAMILY_FROM = (0, 1, 5, 0)
F6_FROM = (0, 1, 9, 0)
PUBLISHED_NOBOOT_FROM = (0, 1, 9, 0)
F6_REQUIRED = {"nt-x86/txtsetup.oem", "nt-x64/txtsetup.oem"}
# INTEGRATE.TXT rides at the root of every download from 0.1.5.0 on.
INTEGRATE_FROM = (0, 1, 5, 0)
INTEGRATE_SOURCE = "docs/using/integrate.txt"
SETTINGS_SOURCE = "docs/using/settings-download.txt"
# SETTINGS.TXT rides at the root of every download from 0.1.9.0 on.
SETTINGS_FROM = (0, 1, 9, 0)
SERIAL_SETS_FROM = (0, 2, 0, 0)
SERIAL_9X = {f"usbdrv/serial/98-me/{name}"
             for name in ("rdcuser9.inf", "rdcuser.sys", "rdcusrpd.vxd")}
SERIAL_NT_X86 = {f"usbdrv/serial/nt-x86/{name}"
                 for name in ("rdcuser2.inf", "rdcuser.sys", "rdcuserc.inf")}
# The 64-bit set, whole or absent at every version: a download made on a
# function-driver release before it has none of it.
SERIAL_NT_X64 = {f"usbdrv/serial/nt-x64/{name}"
                 for name in ("rdcuser2.inf", "rdcuser.sys", "rdcuserc.inf", "rdcuser.cat")}
SERIAL_95 = {f"usbdrv/serial/95/{name}"
             for name in ("rdcuserw.inf", "rdcuser.sys", "rdcusrpd.vxd")}
SERIAL_PORTS_PLACEHOLDER = b"RDCU_SERIAL_PORTS_PLACEHOLDER"
# The Ports child of rdcuserw.inf: in use on Windows 95 alone.
SERIAL_95_LINES = {b"%port%=rdcuser.port,rdcuser\\port", b"[rdcuser.port]", b"[rdcuser.port.addreg]",
                   b"addreg=rdcuser.port.addreg", b"hkr,,devloader,,*vcomm", b"hkr,,portdriver,,rdcusrpd.vxd"}
# The published downloads of the 98-up scope, which carry no boot/: read by
# version without a scope, they are read in it.
PUBLISHED_98UP = {"0.1.1.0", "0.1.2.0", "0.1.3.0", "0.1.4.0"}
UAS_EARLIER = {"usbdrv/uas/98-me/rdcuas.sys", "usbdrv/uas/nt-x86/rdcuas.sys"}
# Roadmap task 18.10 (maintainers: "Align in next release"): from 0.1.6.0 on,
# the connection manager is in 95/cm/ and nt3-4/cm/ and Thunderbolt
# networking in their cm/tbnet/; 0.1.5.0 had them loose and in
# usbdrv/network/<95|nt3-4>/.
CM_FOLDER_FROM = (0, 1, 6, 0)
HOSTED_NET_DROP = (0, 1, 8, 0)
CM_OLDER = {"95/cm/rdcucmw.inf", "95/cm/rdcucm.sys",
            "nt3-4/cm/rdcucmw.inf", "nt3-4/cm/rdcucm.sys", "nt3-4/cm/rdcucmf.inx"}
NET_OLDER = {"95/cm/tbnet/rdcunetw.inf", "95/cm/tbnet/rdcunet.sys",
             "nt3-4/cm/tbnet/rdcunetw.inf", "nt3-4/cm/tbnet/rdcunet.sys"}
# Record 0267. Each version-specific pair can arrive independently.
NATIVE_NET_OLDER = (
    {"95/cm/tbnet/rdcun95.sys", "95/cm/tbnet/rdcun95.inf"},
    {"nt3-4/cm/tbnet/rdcunet.sys", "nt3-4/cm/tbnet/oemsetup.inf"},
    {"nt3-4/cm/tbnet/nt31/rdcun31.sys", "nt3-4/cm/tbnet/nt31/oemsetup.inf"},
)
# The base files of 95/ and nt3-4/ in a download whose scope carries them.
OLDER_BASE = ("rdcuxhcw.inf", "rdcuxhci.sys", "rdcuehcw.inf", "rdcuehci.sys", "rdcuusbd.sys")
# The same as package paths, for the fixtures that stand for a full download.
OLDER_REQUIRED = {f"{family}/{name}" for family in ("95", "nt3-4") for name in OLDER_BASE}
# The older families are carried from 0.1.5.0 on.
OLDER_FROM = (0, 1, 5, 0)
# 0.1.5.0's places (the published download).
CM_EARLIER = {"95/rdcucmw.inf", "95/rdcucm.sys",
              "nt3-4/rdcucmw.inf", "nt3-4/rdcucm.sys", "nt3-4/rdcucmf.inx"}
NET_EARLIER = {"usbdrv/network/95/rdcunetw.inf", "usbdrv/network/95/rdcunet.sys",
               "usbdrv/network/nt3-4/rdcunetw.inf", "usbdrv/network/nt3-4/rdcunet.sys"}
CM_LOOSE = {"95/rdcucmw.inf", "95/rdcucm.sys",
            "nt3-4/rdcucmw.inf", "nt3-4/rdcucm.sys", "nt3-4/rdcucmf.inx", "95/rdcucmf.inx",
            "95/rdcunetw.inf", "95/rdcunet.sys", "nt3-4/rdcunetw.inf", "nt3-4/rdcunet.sys"}
REQUIRED |= UAS_FAMILY
# Design record 0072, section 2.5 (roadmap task 18.7): from 0.1.6.0 on, the
# storage set of Windows 95 and NT 3.1 to 4.0, also their UAS driver, is in
# 95/ and nt3-4/ themselves; 0.1.5.0 had it in usbdrv/storage/<95|nt3-4>/.
STORAGE_FAMILY_FROM = (0, 1, 6, 0)
STORAGE_NAMES = {"rdcumscw.inf", "rdcumsc.sys", "rdcumsiw.inf", "rdcumsio.pdr"}
# The set's two INFs are for these systems alone (98 to 10 carry rdcumsc.sys
# and rdcumsio.pdr under other INFs), so either name anywhere else is a set
# out of its place.
STORAGE_OWN = {"rdcumscw.inf", "rdcumsiw.inf"}
STORAGE_OLDER = ({f"95/{name}" for name in STORAGE_NAMES},
                 {"nt3-4/rdcumscw.inf", "nt3-4/rdcumsc.sys"})
STORAGE_EARLIER = ({f"usbdrv/storage/95/{name}" for name in STORAGE_NAMES},
                   {"usbdrv/storage/nt3-4/rdcumscw.inf", "usbdrv/storage/nt3-4/rdcumsc.sys"})


def check_uas_layout(names, uas_family):
    """The UAS members in the place the archive's version puts them."""
    if not uas_family:
        stray = sorted(name for name in names if PurePosixPath(name).name.startswith("rdcuas")
                       and not name.startswith("usbdrv/uas/"))
        if stray:
            raise ValueError(f"UAS files outside usbdrv/uas/ in an earlier download: {stray}")
        return
    stray = sorted(name for name in names if name.startswith("usbdrv/uas/") or
                   (PurePosixPath(name).name.startswith("rdcuas") and name not in UAS_FAMILY))
    if stray:
        raise ValueError(f"UAS files outside the family folders: {stray}")


def check_cm_layout(names, cm_folder, older=False, hosted_net=False):
    """Check the connection manager layout and, for old releases, its miniport."""
    if older:
        missing = sorted(f"{family}/{name}" for family in ("95", "nt3-4") for name in OLDER_BASE
                         if f"{family}/{name}" not in names)
        if missing:
            raise ValueError(f"Incomplete Windows 95 and NT 3.1 to 4.0 base: {missing}")
    placed = sorted(name for name in names if name.startswith(("95/cm/", "nt3-4/cm/")))
    old = sorted(name for name in names
                 if name in CM_LOOSE or name.startswith(("usbdrv/network/95/", "usbdrv/network/nt3-4/")))
    if cm_folder is None:
        if placed and old:
            raise ValueError(f"Both layouts of the connection manager in one download: {placed + old}")
        cm_folder = not old
    if cm_folder:
        if old:
            raise ValueError(f"Connection manager or networking files in their earlier places: {old}")
        cm_set, net_set, found = CM_OLDER, NET_OLDER, placed
    else:
        if placed:
            raise ValueError(f"cm/ folders in 95/ or nt3-4/ of an earlier download: {placed}")
        cm_set, net_set, found = CM_EARLIER, NET_EARLIER, old
    native_groups = NATIVE_NET_OLDER if cm_folder and not hosted_net else ()
    native_paths = set().union(*NATIVE_NET_OLDER)
    if not hosted_net:
        net_set = set()
    payload = {PurePosixPath(name).name for name in CM_OLDER | NET_OLDER | native_paths}
    in_family = {name for name in names if name.startswith(("95/", "nt3-4/"))
                 and PurePosixPath(name).name in payload}
    stray = sorted((set(found) | in_family) - cm_set - net_set - set().union(*native_groups))
    if stray:
        raise ValueError(f"Unexpected connection manager or networking files for 95 and NT 3.1 to 4.0: {stray}")
    groups = [(cm_set, "connection manager"), (net_set, "Thunderbolt networking")]
    groups.extend((group, "native Thunderbolt networking pair") for group in native_groups)
    for group, label in groups:
        have = group & names
        if have and have != group:
            raise ValueError(f"Incomplete {label} in 95/ and nt3-4/: {sorted(group - have)}")
    if ((net_set | set().union(*native_groups)) & names) and not (cm_set & names):
        raise ValueError("Thunderbolt networking in 95/ and nt3-4/ without the connection manager")
    if older:
        families = ("98-me", "nt-x86", "nt-x64")
        native_cm = any(n.startswith(f"{fam}/cm/rdcucm") and "/" not in n[len(f"{fam}/cm/"):]
                        for n in names for fam in families)
        native_net = hosted_net and any(n.startswith(f"{fam}/cm/tbnet/")
                                        for n in names for fam in families)
        for group, carried, label in ((cm_set, native_cm, "connection manager"),
                                      (net_set, native_net, "Thunderbolt networking")):
            if carried and not group <= names:
                raise ValueError(f"The {label} is carried for 98 to 10 but not whole for 95 and NT 3.1 to 4.0: "
                                 f"{sorted(group - names)}")


def check_storage_layout(names, storage_family):
    """The storage set of 95/ and nt3-4/ in the place the archive's version
    puts them. storage_family True (0.1.6.0 on, and unversioned build
    outputs): 95/ and nt3-4/ themselves; False (published earlier versions):
    usbdrv/storage/95/ and usbdrv/storage/nt3-4/; None (0.1.5.0, published,
    or a candidate whose source still names it): either layout, never both.
    In the layout read, each family's set whole or absent (on 95 its four
    files, on nt3-4 the INF and the image), a member nowhere else under 95/
    or nt3-4/, the set's own INFs nowhere else in the archive, and nothing
    else in usbdrv/storage/95/ or usbdrv/storage/nt3-4/."""
    def member(name):
        return PurePosixPath(name).name.lower() in STORAGE_NAMES
    old = sorted(n for n in names if n.startswith(("usbdrv/storage/95/", "usbdrv/storage/nt3-4/")))
    placed = sorted(n for n in names if n not in old and
                    ((n.startswith(("95/", "nt3-4/")) and member(n)) or PurePosixPath(n).name.lower() in STORAGE_OWN))
    if storage_family is None:
        if placed and old:
            raise ValueError(f"Both layouts of the storage set in one download: {placed + old}")
        storage_family = not old
    if storage_family:
        if old:
            raise ValueError(f"Storage files of 95 and NT 3.1 to 4.0 in their earlier places: {old}")
        sets, found = STORAGE_OLDER, placed
    else:
        if placed:
            raise ValueError(f"Storage files outside usbdrv/storage/<95|nt3-4>/ in an earlier download: {placed}")
        sets, found = STORAGE_EARLIER, old
    stray = sorted(set(found) - sets[0] - sets[1])
    if stray:
        raise ValueError(f"Unexpected storage files for 95 and NT 3.1 to 4.0: {stray}")
    for group in sets:
        have = group & names
        if have and have != group:
            raise ValueError(f"Incomplete storage set for 95 and NT 3.1 to 4.0: {sorted(group - have)}")


def digest(stream):
    h = hashlib.sha256()
    for block in iter(lambda: stream.read(1024 * 1024), b""):
        h.update(block)
    return h.hexdigest()


def sums(data):
    result = {}
    for line in data.decode("utf-8-sig").splitlines():
        if not line.strip():
            continue
        match = re.fullmatch(r"([0-9a-fA-F]{64})  (.+)", line)
        if not match:
            raise ValueError(f"Malformed manifest row: {line!r}")
        expected, name = match.groups()
        check_name(name)
        key = name.lower()
        if key in result:
            raise ValueError(f"Duplicate manifest path: {name}")
        result[key] = expected.lower()
    if not result:
        raise ValueError("Empty manifest")
    return result


def check_name(name):
    if "extdrv" in name.lower().replace("\\", "/").split("/"):
        raise ValueError(f"EXTDRV is forbidden in the release: {name}")
    if (not name or any(not part or part in {".", ".."} or part[-1] in ". "
                        for part in name.split("/"))
            or any(c in name for c in '\\:*?"<>|') or any(ord(c) < 32 for c in name)
            or PurePosixPath(name).is_absolute()):
        raise ValueError(f"Unsafe archive path: {name!r}")


def scope_deny(scope):
    return re.compile(Path(__file__).with_name(DENY_FILES[scope]).read_text(
        encoding="ascii").strip(), re.IGNORECASE)


def check_scope(names, deny, scope=None):
    if deny is not None:
        for name in sorted(names):
            if deny.search(name):
                raise ValueError(f"Legacy payload under {scope or SCOPE}: {name}")


def check_scoped_setup(name, data, scope=None):
    # The root launcher and the USB boot front end share the basename.
    if b"\\BOOT\\W9X\\SETUP.EXE" in data:
        raise ValueError(f"Legacy payload under {scope or SCOPE}: {name} (9x USB boot front end)")


def check_scoped_members(names, read_member, deny, scope=None):
    check_scope(names, deny, scope)
    if deny is not None:
        for name in names:
            if PurePosixPath(name).name.lower() == "setup.exe":
                check_scoped_setup(name, read_member(name), scope)


def check_scoped_tree(root, scope="98-up"):
    global SCOPE
    SCOPE = scope
    if not root.is_dir():
        raise ValueError(f"Package directory is missing: {root}")
    deny = scope_deny(scope)
    paths = {path.relative_to(root).as_posix(): path for path in root.rglob("*")}
    for name in paths:
        check_name(name)
    check_scope(paths, deny)
    for name, path in paths.items():
        if path.name.lower() == "setup.exe" and path.is_file():
            check_scoped_setup(name, path.read_bytes())


def ascii_crlf(data):
    """Plain text of a download root: ASCII, every line ended by CR LF, no bare CR or LF."""
    return (data.isascii() and not data.translate(None, b"\t\r\n").translate(None, bytes(range(32, 127)))
            and data.endswith(b"\r\n")
            and data.count(b"\n") == data.count(b"\r") == data.count(b"\r\n"))


def version_has_f6(version):
    return tuple(map(int, version.split("."))) >= F6_FROM


def archive_entries(archive):
    entries = {}
    for entry in archive.infolist():
        check_name(entry.orig_filename)
        key = entry.filename.lower()
        if key in entries or entry.is_dir() or entry.external_attr >> 28 == 10:
            raise ValueError(f"Unsupported or duplicate entry: {entry.filename}")
        entries[key] = entry
    return entries


def inf_lines(data):
    return {line.partition(b";")[0].replace(b" ", b"").replace(b"\t", b"").strip().lower()
            for line in data.splitlines()}


def extract(archive, target=None, deny=None, published=False, require_fe=True, uas_family=True,
            integrate=False, cm_folder=True, older=False, storage_family=True, hosted_net=False,
            f6=False, source_root=None, *, settings=False, serial_sets=False, allow_unsigned=False, scope=None,
            integrate_guide=None, settings_source=None, version=None):
    scope = scope or SCOPE
    # Callers checking a ZIP before publication share the open archive and
    # can verify its payload hashes without extracting them.
    opened = nullcontext(archive) if isinstance(archive, zipfile.ZipFile) else zipfile.ZipFile(archive)
    with opened as z:
        entries = archive_entries(z)
        check_scoped_members([entry.filename for entry in entries.values()], z.read, deny, scope)
        if published and not f6:
            # Older full downloads can still carry the BOOT tree's OEM files.
            if deny is not None:
                check_scope(entries, re.compile(r"(?:^|/)txtsetup\.oem$", re.IGNORECASE), scope)
            elif F6_REQUIRED & entries.keys():
                raise ValueError(f"Unexpected F6 entries: {sorted(F6_REQUIRED & entries.keys())}")
        if SUMS.lower() not in entries:
            raise ValueError(f"{z.filename}: missing {SUMS}")
        manifest = z.read(entries.pop(SUMS.lower()))
        expected = sums(manifest)
        if entries.keys() != expected.keys():
            raise ValueError(f"{z.filename}: archive and manifest inventories differ")
        empty = {key for key, entry in entries.items() if not entry.file_size}
        if empty:
            raise ValueError(f"Empty release entries: {sorted(empty)}")
        required = REQUIRED | ({"boot/readme.txt"} if deny is None else set())
        if not uas_family:
            required = (required - UAS_FAMILY) | UAS_EARLIER
        if published:
            required |= PUBLISHED_ROOT
        required |= TREE_REQUIRED
        if f6:
            required |= F6_REQUIRED
        if integrate:
            required.add("integrate.txt")
        if settings:
            required.add("settings.txt")
        if require_fe:
            required.add("98-me/fe/rdcuxhci.inf")
        for family, members, companion in (("98-me", SERIAL_9X, "rdcusrpd.vxd"),
                                            ("nt-x86", SERIAL_NT_X86, "rdcuserc.inf")):
            present = members & entries.keys()
            pair = members - {f"usbdrv/serial/{family}/{companion}"}
            if present != members and (serial_sets or present not in (set(), pair)):
                raise ValueError(f"serial/{family}: incomplete serial set: {sorted(members - present)}")
        present = SERIAL_NT_X64 & entries.keys()
        if present and present != SERIAL_NT_X64:
            raise ValueError(f"serial/nt-x64: incomplete serial set: {sorted(SERIAL_NT_X64 - present)}")
        if serial_sets and older:
            required |= SERIAL_95
        if not required <= entries.keys():
            raise ValueError(f"Incomplete release base: {sorted(required - entries.keys())}")
        if serial_sets and older:
            serial_95 = z.read(entries["usbdrv/serial/95/rdcuserw.inf"])
            if SERIAL_PORTS_PLACEHOLDER in serial_95:
                raise ValueError("serial/95: rdcuserw.inf still has the Ports placeholder")
            # The Windows 95 lines are in use in the 95 copy alone.
            if not SERIAL_95_LINES <= inf_lines(serial_95) or b"\n;95 " in serial_95:
                raise ValueError("serial/95: rdcuserw.inf has no Ports child in use")
            nt_inf = entries.get("usbdrv/serial/nt3-4/rdcuserw.inf")
            if nt_inf is not None and SERIAL_95_LINES & inf_lines(z.read(nt_inf)):
                raise ValueError("serial/nt3-4: rdcuserw.inf has the Windows 95 Ports child")
            if (z.read(entries["usbdrv/serial/95/rdcusrpd.vxd"]) !=
                    z.read(entries["usbdrv/serial/98-me/rdcusrpd.vxd"])):
                raise ValueError("serial/95: rdcusrpd.vxd is not the pinned release's")
        check_uas_layout(entries, uas_family)
        # older: the scope carries Windows 95 and NT 3.1 to 4.0 (full and
        # noboot, from 0.1.5.0 on): their base files are required, and the
        # connection manager's and networking's sets with them.
        check_cm_layout(set(entries.keys()), cm_folder, older=older, hosted_net=hosted_net)
        check_storage_layout(set(entries.keys()), storage_family)
        if integrate:
            guide = z.read(entries["integrate.txt"])
            if not ascii_crlf(guide):
                raise ValueError("INTEGRATE.TXT must be ASCII with CRLF line endings")
            source = integrate_guide
            if source is None and f6:
                source = (source_root or Path(__file__).resolve().parents[1]) / INTEGRATE_SOURCE
            if source is not None and guide != source.read_bytes():
                raise ValueError(f"INTEGRATE.TXT differs from {source}")
        if settings:
            settings_text = z.read(entries["settings.txt"])
            if not ascii_crlf(settings_text):
                raise ValueError("SETTINGS.TXT must be ASCII with CRLF line endings")
            if settings_source is not None and settings_text != settings_source.read_bytes():
                raise ValueError(f"SETTINGS.TXT differs from {settings_source}")
        if deny is not None:
            required = {
                "98-me/rdcuxhci.sys", "98-me/rdcuxhci.inf",
                "98-me/rdcumsio.pdr",
                "nt-x86/rdcuxhci.sys", "nt-x86/rdcuxhci.inf", "nt-x86/rdcuhlpr.sys",
                "nt-x64/rdcuxhci.sys", "nt-x64/rdcuxhci.inf",
            }
            required |= ({"98-me/rdcuasio.pdr", "nt-x64/rdcuas.sys"} if uas_family else
                         {"usbdrv/uas/98-me/rdcuasio.pdr", "usbdrv/uas/nt-x64/rdcuas.sys"})
            tools = ("rdcudi", "rdcuwiz", "rdcuscr", "rdcufin",
                     "rdcuin64", "rdcuwz64", "rdcusc64", "rdcufn64")
            required.update(f"tools/rdcuinst/{name}.exe" for name in tools)
            if scope == "noboot":
                required.add("tools/rdcuinst/rdcuwz31.exe")
                for family in ("95", "nt3-4"):
                    required.update(f"{family}/{name}" for name in OLDER_BASE)
            if not required <= entries.keys():
                raise ValueError(f"Incomplete {scope} base: {sorted(required - entries.keys())}")
        if f6 or deny is not None:
            checker = runpy.run_path(str(Path(__file__).with_name("check-f6-oem.py")))
            sizes = {entry.filename: entry.file_size for entry in entries.values()}
            if f6:
                faults, notes = checker["check_package_files"](
                    sizes, z.read, sizes.__getitem__, source_root, full=deny is None,
                    allow_unsigned=allow_unsigned, version=version)
            else:
                faults, notes = checker["archive_media_faults"](sizes.items(), z.read), []
            if faults:
                raise ValueError("F6 package: " + "; ".join(faults))
            for note in notes:
                print(f"NOTE: {note}")
        for key, entry in entries.items():
            if target is None:
                with z.open(entry) as stream:
                    actual = digest(stream)
            else:
                path = target / entry.filename
                path.parent.mkdir(parents=True, exist_ok=True)
                with path.open("xb") as f, z.open(entry) as source:
                    shutil.copyfileobj(source, f)
                with path.open("rb") as stream:
                    actual = digest(stream)
            if actual != expected[key]:
                raise ValueError(f"SHA-256 mismatch: {entry.filename}")
        return expected, manifest


def verify_versioned_archive(archive, version, scope, root=None, *, target=None, allow_unsigned=False,
                             candidate=False):
    parts = tuple(map(int, version.split(".")))
    source_root = root or Path(__file__).resolve().parents[1]
    f6 = version_has_f6(version)
    guide = None
    settings_source = None
    if parts >= INTEGRATE_FROM and candidate:
        guide = source_root / INTEGRATE_SOURCE
        if parts >= SETTINGS_FROM:
            settings_source = source_root / SETTINGS_SOURCE
    elif parts >= INTEGRATE_FROM:
        # Published snapshots preserve the guide from their own cut.
        snapshot_version = ".".join(map(str, parts))
        snapshot = source_root / "releases" / snapshot_version / "INTEGRATE.TXT"
        if snapshot.is_file():
            guide = snapshot
        elif not f6:
            raise ValueError(f"Missing historical INTEGRATE.TXT snapshot: {snapshot}")
    # Older downloads and candidates can carry either layout, each whole.
    deny = scope_deny(scope) if scope != "full" else None
    return extract(archive, target, deny=deny, scope=scope, published=True,
                   f6=f6, source_root=source_root,
                   require_fe=parts >= (0, 1, 3, 0), uas_family=parts >= UAS_FAMILY_FROM,
                   integrate=parts >= INTEGRATE_FROM, settings=parts >= SETTINGS_FROM,
                   serial_sets=parts >= SERIAL_SETS_FROM,
                   integrate_guide=guide, settings_source=settings_source,
                   cm_folder=True if parts >= CM_FOLDER_FROM else None,
                   storage_family=True if parts >= STORAGE_FAMILY_FROM else None,
                   hosted_net=parts < HOSTED_NET_DROP,
                   older=scope in ("full", "noboot") and parts >= OLDER_FROM,
                   allow_unsigned=allow_unsigned, version=version)


def check_tree(root, expected, deny=None):
    files = {p.relative_to(root).as_posix().lower(): p for p in root.rglob("*") if p.is_file()}
    check_scope(files, deny)
    if files.keys() != expected.keys() | {SUMS.lower()}:
        raise ValueError(f"Unexpected extracted inventory in {root}")
    for key, want in expected.items():
        with files[key].open("rb") as f:
            if digest(f) != want:
                raise ValueError(f"Extracted file hash differs: {key}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("destination", type=Path, help="New extraction directory")
    p.add_argument("--release-scope", choices=("full", "98-up", "noboot"),
                   help="Default: 98-up for the published versions 0.1.1.0 to 0.1.4.0 "
                        "and noboot for published versions from 0.1.9.0 on, else full")
    versions = p.add_mutually_exclusive_group()
    versions.add_argument("--version", help="Read the versioned download of this version")
    versions.add_argument("--build-version", help="Version of an unversioned build archive")
    p.add_argument("--candidate", action="store_true",
                   help="With --version, compare the integration guide and settings text to the source tree used to pack the archive")
    p.add_argument("--root", type=Path,
                   help="Release source tree for INTEGRATE.TXT, SETTINGS.TXT and the F6 templates")
    p.add_argument("--allow-unsigned", action="store_true",
                   help="Verify an unsigned candidate before the x64 F6 catalog and certificate are added")
    a = p.parse_args()
    if a.candidate and not a.version:
        p.error("--candidate requires --version")
    root = a.root or Path(__file__).resolve().parents[1]
    version = a.version or a.build_version
    if version and not re.fullmatch(r"[0-9]+(?:\.[0-9]+){3}", version):
        p.error("The version must have four numeric components")
    version_parts = tuple(map(int, version.split("."))) if version else ()
    if a.release_scope is None:
        if a.version in PUBLISHED_98UP:
            a.release_scope = "98-up"
        elif a.version and version_parts >= PUBLISHED_NOBOOT_FROM:
            a.release_scope = "noboot"
        else:
            a.release_scope = "full"
    published = bool(a.version) or (not a.build_version and (a.out / PUBLISHED_BASE).is_file())
    if not published and not a.build_version:
        p.error("--build-version is required for an unsigned build archive")
    pack = runpy.run_path(str(Path(__file__).with_name("repack-release.py")))
    base_zip = pack["downloads"](a.version)[0] if a.version else (PUBLISHED_BASE if published else BASE)
    image_dir = a.out if published else a.out / "f6/release"
    # Older build archives may predate sidecars. Check them if the build made them.
    f6 = version is not None and (version_has_f6(version)
                                 or (not published and image_dir.is_dir()))
    images = pack["f6_image_names"](version) if f6 else {}
    for path in a.out.iterdir():
        if path.is_file() and path.name.lower().endswith(("-external.zip", "-external.zip.sha256")):
            raise ValueError(f"unexpected external download: {path.name}")
    pack["F6"]["check_image_inventory"](a.out, images, build=not published, full=a.release_scope == "full")
    scope = "98-up" if published and not a.version and a.release_scope == "full" else a.release_scope
    a.destination.mkdir(parents=True, exist_ok=False)
    target = a.destination / "base"
    archive_path = a.out / base_zip
    deny = scope_deny(scope) if scope != "full" else None
    if a.version:
        payload, manifest = verify_versioned_archive(
            archive_path, a.version, scope, a.root, target=target, allow_unsigned=a.allow_unsigned,
            candidate=a.candidate)
    else:
        # Build outputs use the current layout. The implicit published
        # filename is the original 0.1.1.0 download.
        payload, manifest = extract(
            archive_path, target, deny=deny, scope=scope, published=published, f6=f6, source_root=root,
            allow_unsigned=a.allow_unsigned, version=version, require_fe=not published, uas_family=not published,
            cm_folder=not published, storage_family=not published,
            serial_sets=version_parts >= SERIAL_SETS_FROM,
            older=scope in ("full", "noboot") and not published)
    print(f"{base_zip}: {archive_path.stat().st_size} bytes, {len(payload)} payload files verified")
    (target / SUMS).write_bytes(manifest)
    check_tree(target, payload, deny)
    if f6:
        pack["F6"]["check_download_images"](image_dir, target, root, images,
                                            allow_unsigned=a.allow_unsigned, version=version)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        raise SystemExit(f"FAIL: {error}") from None
