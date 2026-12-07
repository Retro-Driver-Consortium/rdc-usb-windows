"""Write and verify the Windows release download."""

import argparse
from datetime import date
from pathlib import Path
import re
import runpy
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

HERE = Path(__file__).resolve().parent
SUMS = "SHA256.TXT"
README = "readme.txt"
INTEGRATE = "INTEGRATE.TXT"
INTEGRATE_SOURCE = "docs/using/integrate.txt"
OTHERPKGS = "otherpkgs.txt"
OTHERPKGS_SOURCE = "docs/using/otherpkgs.txt"
VERIFY = runpy.run_path(str(HERE / "verify-downloads.py"))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def manifest(files):
    return "".join(f"{files[name]}  {name}\r\n" for name in sorted(files)).encode("ascii")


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


def verify_zip(path, files, day):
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
    digest = zip_digest(path)
    require(path.with_suffix(".zip.sha256").read_bytes() == manifest({path.name: digest}),
            f"{path.name}: ZIP sidecar differs")
    print(f"{path.name}: {path.stat().st_size} bytes, {len(files)} files, SHA-256 {digest}")


def integrate_wanted(version):
    """INTEGRATE.TXT rides in the download from the version verify-downloads names; no version means the current rule."""
    return version is None or tuple(map(int, version.split("."))) >= VERIFY["INTEGRATE_FROM"]


def input_files(base, readme, root, version=None):
    native = tree(base)
    require(native and all(path.stat().st_size for path in native.values()),
            "Base payload is missing or contains empty files")
    extra = {README: readme, "LICENSE": root / "LICENSE", "LICENSE-docs.md": root / "LICENSE-docs.md"}
    if integrate_wanted(version):
        extra[INTEGRATE] = root / INTEGRATE_SOURCE
    require(all(path.is_file() and path.stat().st_size for path in extra.values()),
            f"Missing or empty root documentation (the readme, the licenses and {INTEGRATE_SOURCE})")
    if INTEGRATE in extra:
        require(VERIFY["ascii_crlf"](extra[INTEGRATE].read_bytes()), f"{INTEGRATE} must use ASCII and CRLF")
    # The list of the other USB driver packages (task 13.16) rides at the root
    # when the source tree holds it; make-packages.ps1 -ReleaseZip requires it.
    other = root / OTHERPKGS_SOURCE
    if other.is_file():
        require(other.stat().st_size and other.read_bytes().isascii(), f"{OTHERPKGS} must be ASCII and not empty")
        extra[OTHERPKGS] = other
    require(not {name.lower() for name in native} & {name.lower() for name in extra},
            "Base already has a root readme, list or licenses")
    data = readme.read_bytes()
    require(data.isascii() and data.endswith(b"\r\n") and
            data.count(b"\n") == data.count(b"\r") == data.count(b"\r\n"),
            "Root readme must use ASCII and CRLF")
    native.update(extra)
    return native


def downloads(version):
    require(re.fullmatch(r"[0-9]+(?:\.[0-9]+){3}", version), "Invalid release version")
    stem = f"rdc-usb-windows-{version}"
    return [stem + ".zip"]


def repack(dest, version, day, files):
    for name in files:
        VERIFY["check_name"](name)
    name, = downloads(version)
    require(README in files, "Missing root readme")
    with TemporaryDirectory(dir=dest.parent, prefix=".repack-") as temp:
        stage = Path(temp) / "downloads"
        stage.mkdir()
        write_zip(stage / name, files, day)
        verify_zip(stage / name, files, day)
        stage.rename(dest)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("pack", "verify"))
    for name in ("base", "readme", "root", "out"):
        parser.add_argument(f"--{name}", required=True, type=Path)
    parser.add_argument("--version", required=True)
    parser.add_argument("--date", required=True, type=date.fromisoformat)
    args = parser.parse_args()
    try:
        files = input_files(args.base, args.readme, args.root, args.version)
        if args.mode == "pack":
            repack(args.out, args.version, args.date, files)
        else:
            name, = downloads(args.version)
            verify_zip(args.out / name, files, args.date)
    except (OSError, ValueError) as error:
        parser.exit(1, f"FAIL: {error}\n")


if __name__ == "__main__":
    main()
