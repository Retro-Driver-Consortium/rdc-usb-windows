"""stamp-pe.py - make the PE images of a build the same bytes on every build of a commit.

    python stamp-pe.py --commit-time ROOT PATH...     stamp with ROOT's HEAD commit time
    python stamp-pe.py --epoch SECONDS PATH...        stamp with the given time
    python stamp-pe.py --check ... PATH...            report what would change, change nothing

The linkers of the toolchains this project builds with (MSVC 6.0, the Windows 2000 DDK, WDK 7.1,
Open Watcom 2's PE output) write the time of the link into the image and none of them has a
reproducible-build switch. This tool is the SOURCE_DATE_EPOCH step for them: for each PE image
under the paths it sets to the epoch

  - the file header's TimeDateStamp,
  - every debug directory entry's TimeDateStamp,
  - the export directory's and every resource directory's TimeDateStamp where it is not zero,
  - the CodeView record's identity: NB10's signature becomes the epoch; RSDS's GUID (a fresh
    random value on each link) becomes the first 16 bytes of the SHA-256 of the image with that
    field zeroed, so two different images never share one, the age and path kept,

IMAGE_DEBUG_MISC's Reserved bytes (MSVC 6.0's link leaves uninitialised memory there) are zeroed,
and then recomputes the optional header's CheckSum where the linker set one (not zero). Nothing
else is touched, and an image that carries an Authenticode signature is refused: stamp before
signing. The change is idempotent. A path may be a file or a folder (searched for .sys, .exe,
.dll, .drv, .cpl, .ocx, .pdr and .mpd). Files that are not PE images (a VxD's LE image, a 16-bit
NE image, a DOS program, an INF) are left alone.

Python 3, standard library only.
"""

import argparse
from hashlib import sha256
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import time

SUFFIXES = {".sys", ".exe", ".dll", ".drv", ".cpl", ".ocx", ".pdr", ".mpd"}
CODEVIEW = 2
MISC = 4


class PeError(ValueError):
    pass


def require(condition, message):
    if not condition:
        raise PeError(message)


def commit_epoch(root):
    """SOURCE_DATE_EPOCH when set, else the committer time of the tree's HEAD."""
    given = os.environ.get("SOURCE_DATE_EPOCH", "")
    if given:
        require(given.isdigit(), "SOURCE_DATE_EPOCH must be a number of seconds")
        return int(given)
    text = subprocess.check_output(["git", "-C", str(root), "log", "-1", "--format=%ct", "HEAD"]).decode("ascii")
    require(text.strip().isdigit(), f"{root}: no commit time")
    return int(text)


class Image:
    def __init__(self, data):
        self.data = bytearray(data)
        d = self.data
        require(len(d) >= 64 and d[:2] == b"MZ", "not an MZ image")
        self.pe, = struct.unpack_from("<I", d, 60)
        require(self.pe + 24 <= len(d) and d[self.pe:self.pe + 4] == b"PE\0\0", "not a PE image")
        sections, = struct.unpack_from("<H", d, self.pe + 6)
        size, = struct.unpack_from("<H", d, self.pe + 20)
        self.opt = self.pe + 24
        require(self.opt + size <= len(d) and size >= 96, "truncated optional header")
        magic, = struct.unpack_from("<H", d, self.opt)
        require(magic in (0x10B, 0x20B), "unknown optional header")
        count_at = self.opt + (92 if magic == 0x10B else 108)
        require(count_at + 4 <= self.opt + size, "truncated optional header")
        self.dir_count, = struct.unpack_from("<I", d, count_at)
        self.dirs = count_at + 4
        self.dir_count = min(self.dir_count, (self.opt + size - self.dirs) // 8)
        table = self.opt + size
        require(table + 40 * sections <= len(d), "truncated section table")
        self.sections = [struct.unpack_from("<IIII", d, table + 40 * i + 8) for i in range(sections)]

    def entry(self, index):
        if index >= self.dir_count:
            return 0, 0
        return struct.unpack_from("<II", self.data, self.dirs + 8 * index)

    def offset(self, rva, length=1):
        """File offset of an RVA, or None where no section's raw data holds it."""
        for virtual_size, virtual, raw_size, raw in self.sections:
            # Only bytes the file holds: a section with no raw data maps nothing.
            if raw_size and virtual <= rva and rva + length <= virtual + min(raw_size, virtual_size or raw_size):
                return raw + rva - virtual if raw + rva - virtual + length <= len(self.data) else None
        return None

    def put(self, offset, value):
        struct.pack_into("<I", self.data, offset, value)


def stamp_resources(image, epoch):
    rva, size = image.entry(2)
    base = image.offset(rva, size) if rva and size >= 16 else None
    if base is None:
        return
    end = base + size
    seen = set()

    def walk(offset, depth):
        # Every header, entry and child stays inside the declared resource range.
        if offset in seen or depth > 3 or offset < base or offset + 16 > end:
            return
        seen.add(offset)
        if struct.unpack_from("<I", image.data, offset + 4)[0]:
            image.put(offset + 4, epoch)
        named, ids = struct.unpack_from("<HH", image.data, offset + 12)
        for i in range(named + ids):
            at = offset + 16 + 8 * i
            if at + 8 > end:
                return
            target, = struct.unpack_from("<I", image.data, at + 4)
            if target & 0x80000000:
                walk(base + (target & 0x7FFFFFFF), depth + 1)

    walk(base, 0)


def stamp_debug(image, epoch):
    rva, size = image.entry(6)
    if not rva or not size:
        return []
    start = image.offset(rva, size)
    require(start is not None and size % 28 == 0, "invalid debug directory")
    records = []
    for at in range(start, start + size, 28):
        image.put(at + 4, epoch)
        kind, length, _, raw = struct.unpack_from("<IIII", image.data, at + 12)
        if kind == CODEVIEW and length >= 8 and raw and raw + length <= len(image.data):
            records.append((raw, length))
        elif kind == MISC and length >= 12 and raw and raw + length <= len(image.data):
            # IMAGE_DEBUG_MISC: DataType, Length, Unicode, Reserved[3]. MSVC 6.0's link
            # leaves uninitialised bytes in Reserved, which differ from link to link.
            image.data[raw + 9:raw + 12] = bytes(3)
    return records


def checksum(data, field):
    """The image checksum as the linker and CheckSumMappedFile compute it."""
    total = 0
    padded = bytes(data) + (b"\0" if len(data) % 2 else b"")
    for i in range(0, len(padded), 2):
        if i in (field, field + 2):
            continue
        total += padded[i] | (padded[i + 1] << 8)
        total = (total & 0xFFFF) + (total >> 16)
    total = (total & 0xFFFF) + (total >> 16)
    return (total + len(data)) & 0xFFFFFFFF


def is_signed(data):
    return any(Image(data).entry(4))


def normalize(data, epoch):
    """The same image with its build-time fields set from `epoch`; the input is not changed."""
    require(0 <= epoch < 2 ** 32, "epoch is outside the 32-bit TimeDateStamp range")
    image = Image(data)
    require(not any(image.entry(4)), "the image is signed: stamp before signing")
    d = image.data
    image.put(image.pe + 8, epoch)
    rva, size = image.entry(0)
    if rva and size and image.offset(rva, 8) is not None:
        at = image.offset(rva, 8)
        if struct.unpack_from("<I", d, at + 4)[0]:
            image.put(at + 4, epoch)
    stamp_resources(image, epoch)
    guids = []
    for raw, length in stamp_debug(image, epoch):
        magic = bytes(d[raw:raw + 4])
        if magic == b"NB10" and length >= 16:
            image.put(raw + 8, epoch)
        elif magic == b"RSDS" and length >= 24:
            guids.append(raw + 4)
    for at in guids:
        d[at:at + 16] = bytes(16)
    stored_at = image.opt + 64
    stored, = struct.unpack_from("<I", d, stored_at)
    image.put(stored_at, 0)
    if guids:
        digest = sha256(bytes(d)).digest()
        for n, at in enumerate(guids):
            d[at:at + 16] = sha256(digest + bytes([n])).digest()[:16]
    if stored:
        image.put(stored_at, checksum(d, stored_at))
    return bytes(d)


BUILD_STRING = re.compile(rb"(?<![A-Za-z0-9])(?:Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [ 0-3][0-9] [0-9]{4} [0-2][0-9]:[0-5][0-9]:[0-5][0-9](?![0-9])")
MONTHS = ("Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec")


def stamp_build_string(data, epoch):
    """Replace the one __DATE__ __TIME__ string of a program with the epoch's, same width.

    Open Watcom's RDCUQUAL.EXE (a DOS program, no PE header) carries the compile time as the
    20 bytes `Mmm dd yyyy hh:mm:ss`. Exactly one such string must be present: none or several
    is an error, never a guess. Returns the new bytes.
    """
    found = list(BUILD_STRING.finditer(data))
    require(len(found) == 1, f"expected one build date string, found {len(found)}")
    t = time.gmtime(epoch)
    text = f"{MONTHS[t.tm_mon - 1]} {t.tm_mday:2d} {t.tm_year} {t.tm_hour:02d}:{t.tm_min:02d}:{t.tm_sec:02d}"
    return data[:found[0].start()] + text.encode("ascii") + data[found[0].end():]


def candidates(paths):
    for path in paths:
        path = Path(path)
        if path.is_dir():
            yield from (p for p in sorted(path.rglob("*")) if p.is_file() and p.suffix.lower() in SUFFIXES)
        else:
            require(path.is_file(), f"{path}: not found")
            yield path


def is_pe(data):
    if len(data) < 64 or data[:2] != b"MZ":
        return False
    at, = struct.unpack_from("<I", data, 60)
    return at + 4 <= len(data) and data[at:at + 4] == b"PE\0\0"


def stamp(paths, epoch, change=True, skip_signed=False):
    """Stamp every PE image under the paths. Returns (images seen, images changed).

    An image with an Authenticode signature was finished elsewhere, so it cannot be stamped:
    it is refused, or with skip_signed left exactly as it is (and counted as seen).
    """
    seen = changed = 0
    for path in candidates(paths):
        data = path.read_bytes()
        if not is_pe(data):
            continue
        seen += 1
        if skip_signed and is_signed(data):
            continue
        try:
            result = normalize(data, epoch)
        except PeError as error:
            raise PeError(f"{path}: {error}") from None
        if result != data:
            changed += 1
            if change:
                path.write_bytes(result)
    return seen, changed


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--commit-time", metavar="ROOT", help="stamp with ROOT's HEAD commit time")
    group.add_argument("--epoch", type=int, help="stamp with this many seconds since 1970")
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 if an image would change")
    parser.add_argument("--skip-signed", action="store_true", help="leave signed images as they are")
    parser.add_argument("--build-string", action="store_true",
                        help="the paths are programs with one __DATE__ __TIME__ string: set it from the epoch")
    parser.add_argument("paths", nargs="+")
    args = parser.parse_args()
    epoch = args.epoch if args.epoch is not None else commit_epoch(args.commit_time)
    if args.build_string:
        changed = 0
        for path in map(Path, args.paths):
            data = path.read_bytes()
            result = stamp_build_string(data, epoch)
            if result != data:
                changed += 1
                if not args.check:
                    path.write_bytes(result)
        print(f"{len(args.paths)} programs, {changed} {'would change' if args.check else 'stamped'}, epoch {epoch}")
        return 1 if args.check and changed else 0
    seen, changed = stamp(args.paths, epoch, change=not args.check, skip_signed=args.skip_signed)
    print(f"{seen} PE images, {changed} {'would change' if args.check else 'stamped'}, epoch {epoch}")
    return 1 if args.check and changed else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
