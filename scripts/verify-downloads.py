"""Verify and extract published downloads or their build inputs."""
import argparse
import hashlib
from pathlib import Path, PurePosixPath
import re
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
# INTEGRATE.TXT rides at the root of every download from 0.1.5.0 on.
INTEGRATE_FROM = (0, 1, 5, 0)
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


def check_scope(names, deny):
    if deny is not None:
        for name in sorted(names):
            if deny.search(name):
                raise ValueError(f"Legacy payload under {SCOPE}: {name}")


def check_scoped_setup(name, data):
    # The root launcher and the USB boot front end share the basename.
    if b"\\BOOT\\W9X\\SETUP.EXE" in data:
        raise ValueError(f"Legacy payload under {SCOPE}: {name} (9x USB boot front end)")


def check_scoped_tree(root, scope="98-up"):
    global SCOPE
    SCOPE = scope
    if not root.is_dir():
        raise ValueError(f"Package directory is missing: {root}")
    deny = re.compile(Path(__file__).with_name(DENY_FILES[scope]).read_text(
        encoding="ascii").strip(), re.IGNORECASE)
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


def extract(archive, target, deny=None, published=False, require_fe=True, uas_family=True, integrate=False,
            cm_folder=True, older=False, storage_family=True, hosted_net=False):
    with zipfile.ZipFile(archive) as z:
        entries = {}
        for entry in z.infolist():
            check_name(entry.filename)
            key = entry.filename.lower()
            if key in entries or entry.is_dir() or entry.external_attr >> 28 == 10:
                raise ValueError(f"Unsupported or duplicate entry: {entry.filename}")
            entries[key] = entry
        check_scope(entries, deny)
        if deny is not None:
            for name, entry in entries.items():
                if PurePosixPath(name).name == "setup.exe":
                    check_scoped_setup(entry.filename, z.read(entry))
        manifest = z.read(entries.pop(SUMS.lower()))
        expected = sums(manifest)
        if entries.keys() != expected.keys():
            raise ValueError(f"{archive.name}: archive and manifest inventories differ")
        empty = {key for key, entry in entries.items() if not entry.file_size}
        if empty:
            raise ValueError(f"Empty release entries: {sorted(empty)}")
        required = REQUIRED | ({"boot/readme.txt"} if deny is None else set())
        if not uas_family:
            required = (required - UAS_FAMILY) | UAS_EARLIER
        if published:
            required |= PUBLISHED_ROOT
        required |= TREE_REQUIRED
        if integrate:
            required.add("integrate.txt")
        if require_fe:
            required.add("98-me/fe/rdcuxhci.inf")
        if not required <= entries.keys():
            raise ValueError(f"Incomplete release base: {sorted(required - entries.keys())}")
        check_uas_layout(entries, uas_family)
        # older: the scope carries Windows 95 and NT 3.1 to 4.0 (full and
        # noboot, from 0.1.5.0 on): their base files are required, and the
        # connection manager's and networking's sets with them.
        check_cm_layout(set(entries.keys()), cm_folder, older=older, hosted_net=hosted_net)
        check_storage_layout(set(entries.keys()), storage_family)
        if integrate and not ascii_crlf(z.read(entries["integrate.txt"])):
            raise ValueError("INTEGRATE.TXT must be ASCII with CRLF line endings")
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
            if SCOPE == "noboot":
                required.add("tools/rdcuinst/rdcuwz31.exe")
                for family in ("95", "nt3-4"):
                    required.update(f"{family}/{name}" for name in OLDER_BASE)
            if not required <= entries.keys():
                raise ValueError(f"Incomplete {SCOPE} base: {sorted(required - entries.keys())}")
        for key, entry in entries.items():
            path = target / entry.filename
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as f, z.open(entry) as source:
                shutil.copyfileobj(source, f)
            with path.open("rb") as f:
                if digest(f) != expected[key]:
                    raise ValueError(f"SHA-256 mismatch: {path}")
        print(f"{archive.name}: {archive.stat().st_size} bytes, {len(expected)} payload files verified")
        return expected, manifest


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
                        "(those downloads carry no boot/), else full")
    p.add_argument("--version", help="Read the published download of this version")
    a = p.parse_args()
    if a.version and not re.fullmatch(r"[0-9]+(?:\.[0-9]+){3}", a.version):
        p.error("--version must have four numeric components")
    if a.release_scope is None:
        a.release_scope = "98-up" if a.version in PUBLISHED_98UP else "full"
    for path in a.out.iterdir():
        if path.is_file() and path.name.lower().endswith(("-external.zip", "-external.zip.sha256")):
            p.exit(1, f"FAIL: unexpected external download: {path.name}\n")
    published = bool(a.version) or (a.out / PUBLISHED_BASE).is_file()
    base_zip = f"rdc-usb-windows-{a.version}.zip" if a.version else (PUBLISHED_BASE if published else BASE)
    deny = None
    global SCOPE
    if a.release_scope != "full":
        SCOPE = a.release_scope
    if a.release_scope != "full" or (published and not a.version):
        rule = Path(__file__).with_name(DENY_FILES[SCOPE])
        deny = re.compile(rule.read_text(encoding="ascii").strip(), re.IGNORECASE)
    a.destination.mkdir(parents=True, exist_ok=False)
    target = a.destination / "base"
    # Unversioned build outputs use the current layout. The implicit
    # published filename is the original 0.1.1.0 download.
    require_fe = (tuple(map(int, a.version.split("."))) >= (0, 1, 3, 0)
                  if a.version else not published)
    uas_family = (tuple(map(int, a.version.split("."))) >= UAS_FAMILY_FROM
                  if a.version else not published)
    integrate = bool(a.version) and tuple(map(int, a.version.split("."))) >= INTEGRATE_FROM
    # A version before 0.1.6.0 is the published 0.1.5.0 or a candidate whose
    # source still names it: either layout, whole (check_cm_layout).
    cm_folder = ((True if tuple(map(int, a.version.split("."))) >= CM_FOLDER_FROM else None)
                 if a.version else not published)
    # Before 0.1.6.0, either storage layout, whole (check_storage_layout).
    storage_family = ((True if tuple(map(int, a.version.split("."))) >= STORAGE_FAMILY_FROM else None)
                      if a.version else not published)
    payload, manifest = extract(a.out / base_zip, target, deny=deny, published=published,
                                require_fe=require_fe, uas_family=uas_family, integrate=integrate,
                                cm_folder=cm_folder, storage_family=storage_family,
                                hosted_net=bool(a.version and tuple(map(int, a.version.split("."))) < HOSTED_NET_DROP),
                                older=(a.release_scope in ("full", "noboot") and
                                       (tuple(map(int, a.version.split("."))) >= OLDER_FROM if a.version
                                        else not published)))
    (target / SUMS).write_bytes(manifest)
    check_tree(target, payload, deny)


if __name__ == "__main__":
    main()
