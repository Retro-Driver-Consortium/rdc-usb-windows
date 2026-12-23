"""Write and verify the Windows release download."""

import argparse
from datetime import date
from pathlib import Path
import re
import runpy
from tempfile import TemporaryDirectory
from zipfile import BadZipFile, ZIP_DEFLATED, ZipFile, ZipInfo

HERE = Path(__file__).resolve().parent
SUMS = "SHA256.TXT"
README = "readme.txt"
INTEGRATE = "INTEGRATE.TXT"
SETTINGS = "SETTINGS.TXT"
OTHERPKGS = "otherpkgs.txt"
OTHERPKGS_SOURCE = "docs/using/otherpkgs.txt"
OTHERPKGS_UNTIL = (0, 1, 9, 0)
VERIFY = runpy.run_path(str(HERE / "verify-downloads.py"))
SETTINGS_SOURCE = VERIFY["SETTINGS_SOURCE"]
F6 = runpy.run_path(str(HERE / "check-f6-oem.py"))
# Windows 2000 has no 64-bit version, so from this release on the 64-bit F6
# image is named for XP alone; earlier releases keep the 2kxp-x64 name.
F6_XP_X64_FROM = F6["F6_XP_X64_FROM"]
manifest = F6["manifest"]


def require(condition, message):
    if not condition:
        raise ValueError(message)


def tree(root):
    files = {}
    for path in root.rglob("*"):
        name = path.relative_to(root).as_posix()
        VERIFY["check_name"](name)
        if path.is_file():
            files[name] = path
    files.pop(SUMS, None)
    names = set()
    for name in files:
        require(name.isascii() and name.lower() not in names, f"Unexpected path {name}")
        names.add(name.lower())
    return files


def zip_stamp(day):
    return (day.year, day.month, day.day, 0, 0, 0)


def zip_digest(path):
    with path.open("rb") as stream:
        return VERIFY["digest"](stream)


class DosFileAttributes(int):
    # zipfile substitutes Unix mode bits for a false value. Preserve the
    # original download's DOS attributes while passing that default check.
    def __bool__(self):
        return True


def write_zip(path, files, day):
    sums = manifest({name: zip_digest(source) for name, source in files.items()})
    with ZipFile(path, "x") as archive:
        for name in sorted(files.keys() | {SUMS}):
            entry = ZipInfo(name, zip_stamp(day))
            entry.create_system = 0
            entry.external_attr = DosFileAttributes(0)
            archive.writestr(entry, sums if name == SUMS else files[name].read_bytes(),
                             compress_type=ZIP_DEFLATED, compresslevel=8)
    path.with_suffix(".zip.sha256").write_bytes(manifest({path.name: zip_digest(path)}))


def check_package(names, read_member, member_size, source_root, release_scope, *, f6, allow_unsigned,
                  version=None):
    full = release_scope == "full"
    if not full:
        VERIFY["check_scoped_members"](names, read_member, VERIFY["scope_deny"](release_scope), release_scope)
    if f6:
        faults, notes = F6["check_package_files"](
            names, read_member, member_size, source_root, full=full, allow_unsigned=allow_unsigned,
            version=version)
    elif not full:
        faults, notes = F6["archive_media_faults"](
            ((name, member_size(name)) for name in names), read_member), []
    else:
        return []
    require(not faults, "F6 package: " + "; ".join(faults))
    return notes


def verify_zip(path, files, day, *, source_root, release_scope, f6, allow_unsigned, version=None):
    with ZipFile(path) as archive:
        require(archive.namelist() == sorted(files.keys() | {SUMS}) and not archive.comment,
                f"{path.name}: unexpected inventory, entry order or archive comment")
        digests = {}
        for entry in archive.infolist():
            name = entry.filename
            require(entry.date_time == zip_stamp(day) and entry.compress_type == ZIP_DEFLATED
                    and entry.create_system == 0 and entry.external_attr == 0 and not entry.extra and not entry.comment and not entry.is_dir(),
                    f"{path.name}: unexpected ZIP entry metadata for {name}")
            if name != SUMS:
                with archive.open(entry) as source:
                    digests[name] = VERIFY["digest"](source)
                require(digests[name] == zip_digest(files[name]), f"{path.name}: changed bytes for {name}")
        require(archive.read(SUMS) == manifest(digests), f"{path.name}: manifest differs")
        sizes = {entry.filename: entry.file_size for entry in archive.infolist()}
        notes = check_package(sizes, archive.read, sizes.__getitem__, source_root, release_scope,
                              f6=f6, allow_unsigned=allow_unsigned, version=version)
        for note in notes:
            print(f"NOTE: {note}")
    digest = zip_digest(path)
    require(path.with_suffix(".zip.sha256").read_bytes() == manifest({path.name: digest}),
            f"{path.name}: ZIP sidecar differs")
    print(f"{path.name}: {path.stat().st_size} bytes, {len(files)} files, SHA-256 {digest}")


def integrate_wanted(version):
    """INTEGRATE.TXT rides in the download from the version verify-downloads names; no version means the current rule."""
    return version is None or tuple(map(int, version.split("."))) >= VERIFY["INTEGRATE_FROM"]


def settings_wanted(version):
    """SETTINGS.TXT rides in the download from the version verify-downloads names."""
    return version is None or tuple(map(int, version.split("."))) >= VERIFY["SETTINGS_FROM"]


def input_files(base, readme, root, version=None):
    native = tree(base)
    if version is not None and not VERIFY["version_has_f6"](version):
        native = {name: path for name, path in native.items() if name.lower() not in VERIFY["F6_REQUIRED"]}
    require(native and all(path.stat().st_size for path in native.values()),
            "Base payload is missing or contains empty files")
    extra = {README: readme, "LICENSE": root / "LICENSE", "LICENSE-docs.md": root / "LICENSE-docs.md"}
    if integrate_wanted(version):
        extra[INTEGRATE] = root / VERIFY["INTEGRATE_SOURCE"]
    if settings_wanted(version):
        extra[SETTINGS] = root / SETTINGS_SOURCE
    missing = [path.as_posix() for path in extra.values() if not path.is_file() or not path.stat().st_size]
    require(not missing, f"Missing or empty root documentation: {', '.join(missing)}")
    for name in (INTEGRATE, SETTINGS):
        if name in extra:
            require(VERIFY["ascii_crlf"](extra[name].read_bytes()), f"{name} must use ASCII and CRLF")
    # The list of the other USB driver packages (task 13.16) rode at the root
    # up to 0.1.8.0; from OTHERPKGS_UNTIL on the release zip leaves it out
    # (maintainers). It stays in the source tree as docs/using/otherpkgs.txt.
    other = root / OTHERPKGS_SOURCE
    if other.is_file() and version is not None and tuple(map(int, version.split("."))) < OTHERPKGS_UNTIL:
        require(other.stat().st_size and other.read_bytes().isascii(), f"{OTHERPKGS} must be ASCII and not empty")
        extra[OTHERPKGS] = other
    require(not {name.lower() for name in native} & {name.lower() for name in extra},
            "Base already has root documentation")
    data = readme.read_bytes()
    require(data.isascii() and data.endswith(b"\r\n") and
            data.count(b"\n") == data.count(b"\r") == data.count(b"\r\n"),
            "Root readme must use ASCII and CRLF")
    native.update(extra)
    return native


def f6_image_names(version):
    require(re.fullmatch(r"[0-9]+(?:\.[0-9]+){3}", version), "Invalid release version")
    x64 = "xp" if tuple(map(int, version.split("."))) >= F6_XP_X64_FROM else "2kxp"
    return {"nt-x86": f"rdc-usb-f6-2kxp-x86-{version}.img", "nt-x64": f"rdc-usb-f6-{x64}-x64-{version}.img"}


def downloads(version):
    images = f6_image_names(version)
    if not VERIFY["version_has_f6"](version):
        images = {}
    return [f"rdc-usb-windows-{version}.zip", *images.values()]


def download_files(version):
    return [file for name in downloads(version) for file in (name, name + ".sha256")]


def repack(dest, version, day, files, *, base=None, source_root=None, release_scope="full",
           allow_unsigned=False):
    for name in files:
        VERIFY["check_name"](name)
    name, *images = downloads(version)
    if images:
        require(base is not None, "The F6 images need the base family folders")
    require(README in files, "Missing root readme")
    if images:
        check_package(files, lambda name: files[name].read_bytes(), lambda name: files[name].stat().st_size,
                      source_root, release_scope, f6=True, allow_unsigned=allow_unsigned, version=version)
    with TemporaryDirectory(dir=dest.parent, prefix=".repack-") as temp:
        stage = Path(temp) / "downloads"
        stage.mkdir()
        write_zip(stage / name, files, day)
        verify_zip(stage / name, files, day, source_root=source_root, release_scope=release_scope,
                   f6=bool(images), allow_unsigned=allow_unsigned, version=version)
        if images:
            F6["make_download_images"](stage, base, source_root, f6_image_names(version),
                                       allow_unsigned=allow_unsigned, version=version)
        stage.rename(dest)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("pack", "verify"))
    for name in ("base", "readme", "root", "out"):
        parser.add_argument(f"--{name}", required=True, type=Path)
    parser.add_argument("--version", required=True)
    parser.add_argument("--release-scope", choices=("full", "98-up", "noboot"), default="full")
    parser.add_argument("--date", required=True, type=date.fromisoformat)
    parser.add_argument("--allow-unsigned", action="store_true")
    args = parser.parse_args()
    try:
        files = input_files(args.base, args.readme, args.root, args.version)
        if args.mode == "pack":
            repack(args.out, args.version, args.date, files, base=args.base, source_root=args.root,
                   release_scope=args.release_scope, allow_unsigned=args.allow_unsigned)
        else:
            name, *images = downloads(args.version)
            verify_zip(args.out / name, files, args.date, source_root=args.root,
                       release_scope=args.release_scope, f6=bool(images), allow_unsigned=args.allow_unsigned,
                       version=args.version)
            if images:
                F6["check_download_images"](args.out, args.base, args.root, f6_image_names(args.version),
                                           allow_unsigned=args.allow_unsigned, version=args.version)
    except (OSError, ValueError, BadZipFile) as error:
        parser.exit(1, f"FAIL: {error}\n")


if __name__ == "__main__":
    main()
