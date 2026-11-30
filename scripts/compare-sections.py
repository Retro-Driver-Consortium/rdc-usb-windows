"""compare-sections.py - the masked comparison of PE images' sections
(rdc-usb-core design record 0051, section 8, "How the sections are
compared"), for the steps of a move that change no code the images build.

    python scripts/compare-sections.py compare DIR_A DIR_B [--only NAME ...]
    python scripts/compare-sections.py plant DIR_A OUT_DIR

compare: each image under DIR_A (*.sys, *.exe, *.dll, by relative path) is
compared with the image of the same path under DIR_B, both builds made by
the same script in the same stage folder. Its sections by name and order,
their raw bytes, after masking what names the link and not the code, the
masks located from each image itself: every IMAGE_DEBUG_DIRECTORY entry's
TimeDateStamp (4 bytes), and, where a CodeView record lies in a section,
its signature and age (RSDS: the 16 + 4 bytes after the magic; NB10: the
4 + 4 bytes after the magic and offset). Nothing else is masked. The two
images' mask lists must be the same, each mask inside its structure and
inside one section's raw data, and the CodeView records, in a section or
not, must differ in nothing but signature and age (the path compared). The
header's time stamp and checksum are not section data: reported, not
compared. Exit 0 when every image is the same under the masks.

plant: copies each image of DIR_A to OUT_DIR with one byte of its first
section changed, outside the masks: the control's second half, which
compare must report as differing.

Python 3, standard library only.
"""
import os
import struct
import sys


class PeError(Exception):
    pass


def u16(b, o):
    return struct.unpack_from("<H", b, o)[0]


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def parse(path):
    b = open(path, "rb").read()
    if b[:2] != b"MZ":
        raise PeError("%s: no MZ" % path)
    pe = u32(b, 0x3C)
    if b[pe:pe + 4] != b"PE\0\0":
        raise PeError("%s: no PE signature" % path)
    coff = pe + 4
    nsec = u16(b, coff + 2)
    stamp = u32(b, coff + 4)
    optsz = u16(b, coff + 16)
    opt = coff + 20
    magic = u16(b, opt)
    if magic == 0x10B:
        dd = opt + 96
    elif magic == 0x20B:
        dd = opt + 112
    else:
        raise PeError("%s: optional header magic %x" % (path, magic))
    checksum = u32(b, opt + 64)
    ndd = u32(b, dd - 4)
    dbg_rva, dbg_size = (0, 0)
    if ndd > 6:
        dbg_rva, dbg_size = struct.unpack_from("<II", b, dd + 6 * 8)
    st = opt + optsz
    secs = []
    for i in range(nsec):
        o = st + 40 * i
        name = b[o:o + 8].rstrip(b"\0").decode("ascii", "replace")
        vsize, va, rsize, rptr = struct.unpack_from("<IIII", b, o + 8)
        secs.append({"name": name, "va": va, "vsize": vsize, "rptr": rptr, "rsize": rsize})
    return {"path": path, "bytes": b, "stamp": stamp, "checksum": checksum,
            "magic": magic, "secs": secs, "dbg": (dbg_rva, dbg_size)}


def rva_to_off(img, rva):
    for s in img["secs"]:
        if s["va"] <= rva < s["va"] + max(s["vsize"], s["rsize"]):
            d = rva - s["va"]
            if d >= s["rsize"]:
                return None, None
            return s["rptr"] + d, s
    return None, None


def sec_of_off(img, off, length):
    for i, s in enumerate(img["secs"]):
        if s["rptr"] <= off and off + length <= s["rptr"] + s["rsize"]:
            return i, s
    return None, None


def masks(img):
    """[(section index, offset in section, length, what)], and the CodeView
    records [(file offset, length)]; raises on a mask outside its structure."""
    b = img["bytes"]
    out = []
    cvs = []
    rva, size = img["dbg"]
    if rva == 0 or size == 0:
        return out, cvs
    doff, dsec = rva_to_off(img, rva)
    if doff is None:
        raise PeError("%s: debug directory not in a section's raw data" % img["path"])
    if size % 28:
        raise PeError("%s: debug directory size %d not a multiple of 28" % (img["path"], size))
    for k in range(size // 28):
        e = doff + 28 * k
        ts = e + 4
        si, s = sec_of_off(img, ts, 4)
        if s is None or not (e <= ts and ts + 4 <= e + 28):
            raise PeError("%s: debug entry %d's time stamp outside its section" % (img["path"], k))
        out.append((si, ts - s["rptr"], 4, "debug[%d].TimeDateStamp" % k))
        dtype = u32(b, e + 12)
        dlen = u32(b, e + 16)
        dptr = u32(b, e + 24)
        if dtype == 2 and dlen >= 8:
            magic = b[dptr:dptr + 4]
            if magic == b"RSDS":
                mo, ml = dptr + 4, 20
            elif magic == b"NB10":
                mo, ml = dptr + 8, 8
            else:
                raise PeError("%s: CodeView record of unknown form %r" % (img["path"], magic))
            if not (dptr <= mo and mo + ml <= dptr + dlen):
                raise PeError("%s: CodeView mask outside its record" % img["path"])
            si, s = sec_of_off(img, mo, ml)
            cvs.append((dptr, dlen))
            if s is None:
                # Not section data (e.g. after the last section): nothing to
                # mask in a section comparison; the record is still read.
                continue
            out.append((si, mo - s["rptr"], ml, "debug[%d].CodeView %s signature and age" % (k, magic.decode())))
    return out, cvs


def compare_cv(a, b, cva, cvb):
    if len(cva) != len(cvb):
        return "CodeView record counts differ"
    for (pa, la), (pb, lb) in zip(cva, cvb):
        ra = bytearray(a["bytes"][pa:pa + la])
        rb = bytearray(b["bytes"][pb:pb + lb])
        if len(ra) != len(rb):
            return "CodeView record lengths differ"
        if ra[:4] == b"RSDS":
            ra[4:24] = b"\0" * 20
            rb[4:24] = b"\0" * 20
        else:
            ra[8:16] = b"\0" * 8
            rb[8:16] = b"\0" * 8
        if ra != rb:
            return "CodeView records differ beyond signature and age (path: %r / %r)" % (bytes(ra[24:]), bytes(rb[24:]))
    return None


def masked_sections(img, mlist):
    out = []
    for i, s in enumerate(img["secs"]):
        data = bytearray(img["bytes"][s["rptr"]:s["rptr"] + s["rsize"]])
        for (si, off, ln, _w) in mlist:
            if si == i:
                data[off:off + ln] = b"\0" * ln
        out.append((s["name"], bytes(data)))
    return out


def compare_images(pa, pb):
    """Returns (ok, lines)."""
    lines = []
    a, b = parse(pa), parse(pb)
    ma, cva = masks(a)
    mb, cvb = masks(b)
    ok = True
    la = [(m[0], m[1], m[2]) for m in ma]
    lb = [(m[0], m[1], m[2]) for m in mb]
    if la != lb:
        ok = False
        lines.append("  mask lists differ: %r / %r" % (la, lb))
    why = compare_cv(a, b, cva, cvb)
    if why:
        ok = False
        lines.append("  " + why)
    sa = masked_sections(a, ma)
    sb = masked_sections(b, mb)
    names_a = [n for n, _ in sa]
    names_b = [n for n, _ in sb]
    if names_a != names_b:
        ok = False
        lines.append("  sections differ: %s / %s" % (" ".join(names_a), " ".join(names_b)))
    else:
        for (n, da), (_, db) in zip(sa, sb):
            if da != db:
                ok = False
                if len(da) != len(db):
                    lines.append("  %s: sizes %d / %d" % (n, len(da), len(db)))
                else:
                    diffs = [i for i in range(len(da)) if da[i] != db[i]]
                    lines.append("  %s: %d byte(s) differ, first at +0x%x" % (n, len(diffs), diffs[0]))
    lines.insert(0, "  sections %s; masks %s; header stamp %08x/%08x checksum %08x/%08x; sizes %d/%d" % (
        " ".join(names_a),
        ", ".join("%s+0x%x/%d (%s)" % (a["secs"][m[0]]["name"], m[1], m[2], m[3]) for m in ma) or "none",
        a["stamp"], b["stamp"], a["checksum"], b["checksum"], len(a["bytes"]), len(b["bytes"])))
    return ok, lines


def images(d):
    out = []
    for root, _dirs, files in os.walk(d):
        for f in files:
            if f.lower().endswith((".sys", ".exe", ".dll")):
                out.append(os.path.relpath(os.path.join(root, f), d))
    return sorted(out)


def cmd_compare(da, db, only):
    ia, ib = images(da), images(db)
    if only:
        ia = [p for p in ia if os.path.basename(p).lower() in only]
        ib = [p for p in ib if os.path.basename(p).lower() in only]
    bad = 0
    if ia != ib:
        print("image lists differ: only in A %s; only in B %s" % (sorted(set(ia) - set(ib)), sorted(set(ib) - set(ia))))
        bad += 1
    for p in ia:
        if p not in ib:
            continue
        ok, lines = compare_images(os.path.join(da, p), os.path.join(db, p))
        print("%s %s" % ("same" if ok else "DIFFERS", p))
        for l in lines:
            print(l)
        if not ok:
            bad += 1
    print("%d image(s) compared, %d differing" % (len([p for p in ia if p in ib]), bad))
    return 1 if bad else 0


def cmd_plant(da, out):
    """Copies each image of da to out with one byte of its first section
    changed, outside the masks, at the middle of that section."""
    for p in images(da):
        src = os.path.join(da, p)
        img = parse(src)
        ml, _cv = masks(img)
        s = img["secs"][0]
        off = s["rsize"] // 2
        while any(si == 0 and o <= off < o + ln for (si, o, ln, _w) in ml):
            off += 1
        b = bytearray(img["bytes"])
        b[s["rptr"] + off] ^= 0x01
        dst = os.path.join(out, p)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        open(dst, "wb").write(bytes(b))
        print("planted %s: %s+0x%x" % (p, s["name"], off))
    return 0


def main(argv):
    if len(argv) >= 3 and argv[0] == "compare":
        only = []
        if "--only" in argv:
            only = [x.lower() for x in argv[argv.index("--only") + 1:]]
        return cmd_compare(argv[1], argv[2], only)
    if len(argv) == 3 and argv[0] == "plant":
        return cmd_plant(argv[1], argv[2])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
