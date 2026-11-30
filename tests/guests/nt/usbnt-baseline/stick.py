"""A USB stick image: an MBR with one FAT16 partition, with Python alone.

  stick.py make IMAGE MB LABEL FILE...  a fresh image of MB megabytes (16 to
                                        512), one primary FAT16 partition
                                        (type 06) from sector 63, each FILE
                                        in its root (8.3 names, upper case)
  stick.py list IMAGE                   the partition's root directory
  stick.py get IMAGE NAME OUT           copies the root file NAME out (- for
                                        standard output)

The guest's usb-storage device is given IMAGE as a raw drive. Only the root
directory is written or read: the baseline needs no more. Read back after the
guest has stopped, the root shows what the guest wrote there.
"""
import os
import struct
import sys

SECTOR = 512
START = 63                  # the partition's first sector, as DOS and NT put it
HEADS, SPT = 16, 63
PER_CLUSTER = 4             # 2 KB clusters: 16 to 512 MB stay a FAT16 volume
ROOT_ENTRIES = 512
RESERVED = 1
FATS = 2


def name83(path):
    base = os.path.basename(path).upper()
    stem, _, ext = base.partition(".")
    if not stem or len(stem) > 8 or len(ext) > 3:
        raise ValueError("not an 8.3 name: " + base)
    return stem.ljust(8).encode("ascii") + ext.ljust(3).encode("ascii")


def chs(lba):
    c = lba // (HEADS * SPT)
    h = (lba // SPT) % HEADS
    s = lba % SPT + 1
    if c > 1023:
        c, h, s = 1023, HEADS - 1, SPT
    return bytes([h, ((c >> 2) & 0xC0) | s, c & 0xFF])


def layout(total):
    """Sectors of the partition, of one FAT, and the data start (relative)."""
    part = total - START
    root = ROOT_ENTRIES * 32 // SECTOR
    fat = 1
    while True:
        clusters = (part - RESERVED - FATS * fat - root) // PER_CLUSTER
        need = ((clusters + 2) * 2 + SECTOR - 1) // SECTOR
        if need <= fat:
            break
        fat = need
    return part, fat, RESERVED + FATS * fat + root, clusters


def make(image, mb, label, files):
    total = mb * 1024 * 1024 // SECTOR
    part, fat_sectors, data_rel, clusters = layout(total)
    if not 4085 <= clusters < 65525:
        raise ValueError("not a FAT16 size")
    with open(image, "wb") as f:
        f.truncate(total * SECTOR)

    def put(lba, data):
        with open(image, "r+b") as f:
            f.seek(lba * SECTOR)
            f.write(data)

    mbr = bytearray(SECTOR)
    struct.pack_into("<I", mbr, 440, 0x55534E54)      # disk signature
    e = bytearray(16)
    e[0] = 0x00
    e[1:4] = chs(START)
    e[4] = 0x06
    e[5:8] = chs(total - 1)
    struct.pack_into("<II", e, 8, START, part)
    mbr[446:462] = e
    mbr[510:512] = b"\x55\xAA"
    put(0, mbr)

    b = bytearray(SECTOR)
    b[0:3] = b"\xEB\x3C\x90"
    b[3:11] = b"MSDOS5.0"
    small = part if part < 65536 else 0
    struct.pack_into("<HBHBHHBHHHII", b, 11, SECTOR, PER_CLUSTER, RESERVED, FATS,
                     ROOT_ENTRIES, small, 0xF8, fat_sectors, SPT, HEADS, START,
                     0 if small else part)
    struct.pack_into("<BBBI", b, 36, 0x80, 0, 0x29, 0x55534231)
    b[43:54] = label.upper().ljust(11)[:11].encode("ascii")
    b[54:62] = b"FAT16   "
    b[62:64] = b"\xEB\xFE"
    b[510:512] = b"\x55\xAA"
    put(START, b)

    fat = [0xFFF8, 0xFFFF]
    root = bytearray(ROOT_ENTRIES * 32)
    root[0:11] = label.upper().ljust(11)[:11].encode("ascii")
    root[11] = 0x08
    slot, cluster = 1, 2
    csize = PER_CLUSTER * SECTOR
    for path in files:
        data = open(path, "rb").read()
        n = (len(data) + csize - 1) // csize
        first = cluster if n else 0
        for i in range(n):
            fat.append(cluster + 1 if i < n - 1 else 0xFFFF)
            put(START + data_rel + (cluster - 2) * PER_CLUSTER,
                data[i * csize:(i + 1) * csize].ljust(csize, b"\0"))
            cluster += 1
        if cluster - 2 > clusters:
            raise ValueError("files do not fit")
        d = bytearray(32)
        d[0:11] = name83(path)
        d[11] = 0x20
        struct.pack_into("<HHHI", d, 22, 12 << 11, (15 << 9) | (1 << 5) | 1, first, len(data))
        root[slot * 32:(slot + 1) * 32] = d
        slot += 1
    fatb = bytearray(fat_sectors * SECTOR)
    for i, v in enumerate(fat):
        struct.pack_into("<H", fatb, i * 2, v)
    for k in range(FATS):
        put(START + RESERVED + k * fat_sectors, fatb)
    put(START + RESERVED + FATS * fat_sectors, root)


def _volume(image):
    img = open(image, "rb").read()
    start = struct.unpack_from("<I", img, 446 + 8)[0]
    bs = start * SECTOR
    per = img[bs + 13]
    reserved, fats, rootn = struct.unpack_from("<HBH", img, bs + 14)
    fat_sectors = struct.unpack_from("<H", img, bs + 22)[0]
    fat_at = bs + reserved * SECTOR
    root_at = fat_at + fats * fat_sectors * SECTOR
    data_at = root_at + rootn * 32
    return img, per, fat_at, root_at, rootn, data_at


def entries(image):
    img, per, fat_at, root_at, rootn, data_at = _volume(image)
    out = []
    for i in range(rootn):
        e = img[root_at + i * 32:root_at + (i + 1) * 32]
        if e[0] == 0:
            break
        if e[0] == 0xE5 or e[11] & 0x08 or e[11] == 0x0F:
            continue
        stem = e[0:8].decode("ascii", "replace").rstrip()
        ext = e[8:11].decode("ascii", "replace").rstrip()
        first, size = struct.unpack_from("<HI", e, 26)
        out.append((stem + ("." + ext if ext else ""), first, size, e[11]))
    return out


def get(image, name):
    img, per, fat_at, root_at, rootn, data_at = _volume(image)
    csize = per * SECTOR
    for n, first, size, _ in entries(image):
        if n.upper() == name.upper():
            data = bytearray()
            c = first
            while 2 <= c < 0xFFF8 and len(data) < size:
                o = data_at + (c - 2) * csize
                data += img[o:o + csize]
                c = struct.unpack_from("<H", img, fat_at + c * 2)[0]
            return bytes(data[:size])
    raise KeyError(name)


def main():
    if len(sys.argv) >= 5 and sys.argv[1] == "make":
        make(sys.argv[2], int(sys.argv[3]), sys.argv[4], sys.argv[5:])
    elif len(sys.argv) == 3 and sys.argv[1] == "list":
        for n, first, size, attr in entries(sys.argv[2]):
            print("%-12s %10d" % (n, size))
    elif len(sys.argv) == 5 and sys.argv[1] == "get":
        data = get(sys.argv[2], sys.argv[3])
        if sys.argv[4] == "-":
            sys.stdout.buffer.write(data)
        else:
            open(sys.argv[4], "wb").write(data)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
