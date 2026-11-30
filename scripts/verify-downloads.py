"""Verify and extract published downloads or their build inputs."""
import argparse
import hashlib
from pathlib import Path, PurePosixPath
import re
import shutil
import zipfile

BASE = "rdcu-release.zip"
EXT = "rdcu-release-external.zip"
PUBLISHED_BASE = "rdc-usb-windows-0.1.1.0.zip"
PUBLISHED_EXT = "rdc-usb-windows-0.1.1.0-external.zip"
PUBLISHED_ROOT = {"readme.txt", "license", "license-docs.md"}
SUMS = "SHA256.TXT"
TREE_REQUIRED = {
    "tools/rdcutree/rdcutr32.exe", "tools/rdcutree/rdcutr64.exe",
    "tools/rdcutree/readme.txt",
}
REQUIRED = {
    "setup.exe", "install.bat", "tools/rdcuinst/rdcuinst.exe",
    "98-me/rdcuehci.sys", "nt-x86/rdcuehci.sys",
    "nt-x86/rdcuflpn.inf", "nt-x64/rdcuflpn.inf",
    "98-me/rdcumsc.sys", "usbdrv/uas/98-me/rdcuas.sys", "usbdrv/printer/98-me/rdcuprnm.inf",
    "usbdrv/uas/nt-x86/rdcuas.sys", "usbdrv/cdc/nt-x86/rdcucdc.inf", "usbdrv/cdc/nt-x64/rdcucdc.inf",
}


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
    if (not name or any(not part or part in {".", ".."} or part[-1] in ". "
                        for part in name.split("/"))
            or any(c in name for c in '\\:*?"<>|') or any(ord(c) < 32 for c in name)
            or PurePosixPath(name).is_absolute()):
        raise ValueError(f"Unsafe archive path: {name!r}")


def check_scope(names, deny):
    if deny is not None:
        for name in sorted(names):
            if deny.search(name):
                raise ValueError(f"Legacy payload under 98-up: {name}")


def check_scoped_setup(name, data):
    # The root launcher and vendor installers can share the basename.
    if b"\\BOOT\\W9X\\SETUP.EXE" in data:
        raise ValueError(f"Legacy payload under 98-up: {name} (9x USB boot front end)")


def check_scoped_tree(root):
    if not root.is_dir():
        raise ValueError(f"Package directory is missing: {root}")
    deny = re.compile(Path(__file__).with_name("release-scope-deny.txt").read_text(
        encoding="ascii").strip(), re.IGNORECASE)
    paths = {path.relative_to(root).as_posix(): path for path in root.rglob("*")}
    check_scope(paths, deny)
    for name, path in paths.items():
        if path.name.lower() == "setup.exe" and path.is_file():
            check_scoped_setup(name, path.read_bytes())


def extract(archive, target, external=False, deny=None, published=False):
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
        external_names = {name for name in entries if name.startswith("extdrv/")}
        native_names = entries.keys() - external_names
        if external:
            if not published and native_names:
                raise ValueError("External archive has paths outside EXTDRV")
            inner = {f"extdrv/{key}": value for key, value in
                     sums(z.read(entries["extdrv/sha256.txt"])).items()}
            controls = {f"extdrv/{name}" for name in
                        ("sha256.txt", "notice.md", "stage.txt", "control.txt")}
            if len(inner) != 1053 or external_names != inner.keys() | controls:
                raise ValueError("External archive differs from the pinned inventory")
            if any(expected[key] != value for key, value in inner.items()):
                raise ValueError("External archive and payload manifests disagree")
        if not external or published:
            required = REQUIRED | ({"boot/readme.txt"} if deny is None else set())
            if published:
                required |= PUBLISHED_ROOT
            required |= TREE_REQUIRED
            if not required <= native_names or (not external and external_names):
                raise ValueError(f"Incomplete release base: {sorted(required - native_names)}")
        if deny is not None and (not external or published):
            required = {
                "98-me/rdcuxhci.sys", "98-me/rdcuxhci.inf",
                "98-me/rdcumsio.pdr", "usbdrv/uas/98-me/rdcuasio.pdr",
                "nt-x86/rdcuxhci.sys", "nt-x86/rdcuxhci.inf", "nt-x86/rdcuhlpr.sys",
                "nt-x64/rdcuxhci.sys", "nt-x64/rdcuxhci.inf", "usbdrv/uas/nt-x64/rdcuas.sys",
            }
            tools = ("rdcudi", "rdcuwiz", "rdcuscr", "rdcufin",
                     "rdcuin64", "rdcuwz64", "rdcusc64", "rdcufn64")
            required.update(f"tools/rdcuinst/{name}.exe" for name in tools)
            if not required <= native_names:
                raise ValueError(f"Incomplete 98-up base: {sorted(required - native_names)}")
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


def check_union(root, expected, deny=None):
    files = {p.relative_to(root).as_posix().lower(): p for p in root.rglob("*") if p.is_file()}
    check_scope(files, deny)
    if files.keys() != expected.keys() | {SUMS.lower()}:
        raise ValueError(f"Unexpected union inventory in {root}")
    for key, want in expected.items():
        with files[key].open("rb") as f:
            if digest(f) != want:
                raise ValueError(f"Combined tree hash differs: {key}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("destination", type=Path, help="New extraction directory")
    p.add_argument("--external-only", action="store_true")
    p.add_argument("--release-scope", choices=("full", "98-up"), default="full")
    a = p.parse_args()
    published = any((a.out / name).is_file() for name in (PUBLISHED_BASE, PUBLISHED_EXT))
    base_zip, external_zip = (PUBLISHED_BASE, PUBLISHED_EXT) if published else (BASE, EXT)
    deny = None
    if published or a.release_scope == "98-up":
        rule = Path(__file__).with_name("release-scope-deny.txt")
        deny = re.compile(rule.read_text(encoding="ascii").strip(), re.IGNORECASE)
    a.destination.mkdir(parents=True, exist_ok=False)
    if a.external_only:
        payload, manifest = extract(a.out / external_zip, a.destination, external=True, deny=deny, published=published)
        (a.destination / SUMS).write_bytes(manifest)
        check_union(a.destination, payload, deny)
        return
    base, base_manifest = extract(a.out / base_zip, a.destination / "base", deny=deny, published=published)
    (a.destination / "base" / SUMS).write_bytes(base_manifest)
    combined = a.destination / "combined"
    if not published:
        shutil.copytree(a.destination / "base", combined)
    external, external_manifest = extract(a.out / external_zip, combined, external=True,
                                          deny=deny, published=published)
    if published:
        native = {name: value for name, value in external.items() if not name.startswith("extdrv/")}
        if native != base:
            raise ValueError("Published external download differs from the base payload")
        external = {name: value for name, value in external.items() if name.startswith("extdrv/")}
    # Keep each archive's root manifest with the files extracted from it.
    (combined / SUMS).write_bytes(external_manifest)
    check_union(combined, base | external, deny)
    print(f"Combined tree verified: {len(base)} base + {len(external)} external payload files")


if __name__ == "__main__":
    main()
