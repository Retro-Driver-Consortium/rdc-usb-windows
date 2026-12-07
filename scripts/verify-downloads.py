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
REQUIRED |= UAS_FAMILY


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


def extract(archive, target, deny=None, published=False, require_fe=True, uas_family=True, integrate=False):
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
                    required.update(f"{family}/{name}" for name in (
                        "rdcuxhcw.inf", "rdcuxhci.sys", "rdcuehcw.inf",
                        "rdcuehci.sys", "rdcuusbd.sys"))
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
    payload, manifest = extract(a.out / base_zip, target, deny=deny, published=published,
                                require_fe=require_fe, uas_family=uas_family, integrate=integrate)
    (target / SUMS).write_bytes(manifest)
    check_tree(target, payload, deny)


if __name__ == "__main__":
    main()
