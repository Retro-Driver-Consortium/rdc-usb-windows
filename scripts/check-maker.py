"""Hold every shipped binary of this project to a version resource that
names its maker.

    python -I scripts/check-maker.py [--list] [--exempt FILE] PATH...
    python -I scripts/check-maker.py --self-test

A PATH is a file, a folder (read with its subfolders) or a .zip. Every
file that starts as a DOS, Windows or OS/2 program is read by its content,
whatever its name: PE (its resource tree), NE (its resource table) and LE,
the VxD form (the record IMAGE_VXD_HEADER.e32_winresoff names). Each must
have CompanyName "Retro Driver Consortium", a FileDescription, a
FileVersion and a ProductName, and its fixed file version must agree with
the FileVersion text. A file that cannot carry one, or does not yet, must
be named in the exemption list (scripts\\maker\\exempt.allow for the
package), one line each:
    <file name> | <reason>
A listed file that passes the check is a fault: its line has to go. --list
prints one row for each file.

Exit 0 when every file passes, 1 otherwise.
"""

import argparse
from pathlib import Path
import struct
import sys
import zipfile

MAKER = "Retro Driver Consortium"
SUFFIXES = (".vxd", ".pdr", ".386", ".sys", ".exe", ".dll", ".drv", ".com", ".scr", ".cpl")
FIELDS = ("CompanyName", "FileDescription", "FileVersion", "ProductName")
RT_VERSION = 16


def u16(b, o):
    return struct.unpack_from("<H", b, o)[0]


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def align4(n):
    return (n + 3) & ~3


def block(b, at, limit, wide, depth=0):
    """One VERSIONINFO block: (key, value bytes, children, end)."""
    head = 6 if wide else 4
    if depth > 4 or at + head > limit:
        raise ValueError("version block outside its record")
    length, vlen = struct.unpack_from("<HH", b, at)
    text = u16(b, at + 4) if wide else 0
    end = at + length
    if length < head or end > limit:
        raise ValueError("version block length")
    step = 2 if wide else 1
    k = at + head
    while k + step <= end and b[k:k + step] != bytes(step):
        k += step
    if k + step > end:
        raise ValueError("version key has no end")
    key = b[at + head:k].decode("utf-16-le" if wide else "cp1252")
    v = at + align4(k + step - at)
    size = vlen * 2 if wide and text else vlen
    # RC versions count a text value in bytes or in characters.
    value = b[v:min(v + size, end)]
    kids = []
    c = at + align4(v + (0 if depth == 3 else size) - at) if depth < 3 else end
    while c + head <= end and u16(b, c):
        name, val, sub, stop = block(b, c, end, wide, depth + 1)
        kids.append((name, val, sub))
        c = at + align4(stop - at)
    return key, value, kids, end


def version(record, wide):
    key, fixed, kids, _ = block(record, 0, len(record), wide)
    if key != "VS_VERSION_INFO" or len(fixed) < 52 or u32(fixed, 0) != 0xFEEF04BD:
        raise ValueError("not a VS_VERSION_INFO record")
    ms, ls = u32(fixed, 8), u32(fixed, 12)
    out = {"fixed": "%d.%d.%d.%d" % (ms >> 16, ms & 0xFFFF, ls >> 16, ls & 0xFFFF)}
    tables = {t[0].upper() for name, _, ts in kids if name == "StringFileInfo" for t in ts}
    spoken = ["%04X%04X" % struct.unpack_from("<HH", v, i) for name, _, vs in kids if name == "VarFileInfo"
              for k, v, _ in vs if k == "Translation" for i in range(0, len(v) - 3, 4)]
    if not spoken or not tables.issuperset(spoken):
        raise ValueError("Translation names no string table, or one that is not there")
    for name, _, tables in kids:
        if name == "StringFileInfo":
            for table, _, strings in tables:
                if table.upper() not in spoken:
                    continue
                got = {s: val.decode("utf-16-le" if wide else "cp1252", "replace").split("\0")[0]
                       for s, val, _ in strings}
                for f in FIELDS:
                    if out.setdefault(f, got.get(f, "")) != got.get(f, ""):
                        raise ValueError("its string tables give two values of " + f)
    return out


def pe_record(b, pe):
    magic = u16(b, pe + 24)
    dirs = pe + 24 + {0x10B: 96, 0x20B: 112}[magic]
    if u32(b, dirs - 4) < 3 or not u32(b, dirs + 16):
        return None
    table = pe + 24 + u16(b, pe + 20)
    sections = [struct.unpack_from("<IIII", b, table + 40 * i + 8) for i in range(u16(b, pe + 6))]

    def at(rva):
        for vsize, va, rsize, raw in sections:
            if va <= rva < va + max(vsize, rsize):
                return raw + rva - va
        raise ValueError("resource outside every section")

    base = at(u32(b, dirs + 16))
    node = 0
    for level in range(3):
        count = u16(b, base + node + 12) + u16(b, base + node + 14)
        entries = [struct.unpack_from("<II", b, base + node + 16 + 8 * i) for i in range(count)]
        if level == 0:
            entries = [e for e in entries if e[0] == RT_VERSION]
        if not entries:
            return None
        node = entries[0][1]
        if bool(node >> 31) != (level < 2):
            raise ValueError("resource tree")
        node &= 0x7FFFFFFF
    rva, size = struct.unpack_from("<II", b, base + node)
    return b[at(rva):at(rva) + size]


def ne_record(b, ne):
    t = ne + u16(b, ne + 0x24)
    if t == ne + u16(b, ne + 0x26):
        return None
    shift = u16(b, t)
    t += 2
    while u16(b, t):
        kind, count = struct.unpack_from("<HH", b, t)
        if kind == 0x8000 | RT_VERSION and count:
            off, size = struct.unpack_from("<HH", b, t + 8)
            return b[off << shift:(off + size) << shift]
        t += 8 + 12 * count
    return None


def le_record(b, le):
    off, size = struct.unpack_from("<II", b, le + 0xB8)
    if not off and not size:
        return None
    if off < le + 0xC4 or off + size != len(b) or b[off:off + 6] != b"\xff\x10\x00\xff\x01\x00":
        raise ValueError("version record of the VxD")
    if u32(b, off + 8) != size - 12:
        raise ValueError("version record length of the VxD")
    return b[off + 12:]


def read(b):
    """(form, fields or None) of a program; None for any other file."""
    if b[:2] != b"MZ" or len(b) < 0x40:
        return None
    new = u32(b, 0x3C)
    mark = b[new:new + 4] if 0x40 <= new < len(b) - 4 else b""
    if mark == b"PE\0\0":
        rec, form, wide = pe_record(b, new), "PE", True
    elif mark[:2] == b"NE":
        rec, form, wide = ne_record(b, new), "NE", False
    elif mark[:2] == b"LE":
        rec, form, wide = le_record(b, new), "LE", False
    else:
        return "DOS", None
    return form, version(rec, wide) if rec else None


def faults(b):
    try:
        got = read(b)
    except (ValueError, KeyError, IndexError, struct.error, UnicodeDecodeError) as e:
        return "?", {}, ["its version resource could not be read: %s" % e]
    if got is None:
        return "?", {}, ["not a program Windows loads"]
    form, v = got
    if v is None:
        return form, {}, ["no version resource"]
    bad = ["no " + f for f in FIELDS if not v.get(f)]
    if v.get("CompanyName") and v["CompanyName"] != MAKER:
        bad.append("CompanyName is '%s'" % v["CompanyName"])
    if v.get("FileVersion") and v["FileVersion"] != v["fixed"]:
        bad.append("FileVersion '%s' is not the fixed version %s" % (v["FileVersion"], v["fixed"]))
    return form, v, bad


def files(path):
    p = Path(path)
    if p.is_dir():
        for f in sorted(x for x in p.rglob("*") if x.is_file()):
            yield f.relative_to(p).as_posix(), f.read_bytes()
    elif p.suffix.lower() == ".zip":
        with zipfile.ZipFile(p) as z:
            for entry in sorted(z.infolist(), key=lambda e: e.filename):
                if not entry.is_dir():
                    yield entry.filename, z.read(entry)
    else:
        yield p.name, p.read_bytes()


def exemptions(path):
    out = {}
    for n, line in enumerate(Path(path).read_text(encoding="ascii").splitlines(), 1):
        if line.strip() and not line.startswith("#"):
            name, bar, why = (x.strip() for x in line.partition("|"))
            if not bar or not name or not why or name.lower() in out:
                raise ValueError("%s:%d: not '<file name> | <reason>', or a name twice" % (path, n))
            out[name.lower()] = why
    return out


def run(paths, exempt, listing=False, say=print):
    bad = seen = 0
    used = set()
    for path in paths:
        for name, b in files(path):
            leaf = name.rsplit("/", 1)[-1].lower()
            if b[:2] != b"MZ" and not leaf.endswith(SUFFIXES):
                continue
            seen += 1
            form, v, why = faults(b)
            if leaf in exempt:
                used.add(leaf)
                why = [] if why else ["names its maker: take its line out of the exemption list"]
            if listing:
                say(" | ".join([name, form] + [v.get(f, "-") for f in FIELDS]))
            for w in why:
                say("ERROR: maker check: %s: %s" % (name, w))
            bad += bool(why)
    if not seen:
        say("ERROR: maker check: no program found")
        bad += 1
    if not bad:
        say("OK: maker check: %d program file(s), %d exempt, each other one names %s" % (seen, len(used), MAKER))
    return 1 if bad else 0


def self_test():
    """Made images: each form with a good record passes; each altered one is caught."""
    def text(v, wide):
        return v.encode("utf-16-le" if wide else "cp1252")

    def pad(b):
        return b + bytes(-len(b) % 4)

    def make(key, value, kids, wide, words=False):
        head = pad(bytes(6 if wide else 4) + text(key + "\0", wide)) + value
        for k in kids:
            head = pad(head) + k
        size = len(value) // 2 if words and wide else len(value)
        return (struct.pack("<HHH", len(head), size, int(words)) if wide else struct.pack("<HH", len(head), size)) \
            + head[6 if wide else 4:]

    def record(wide, drop="", spoken=0x4E4, other=None, **change):
        f = dict(CompanyName=MAKER, FileDescription="d", FileVersion="1.2.3.4", ProductName="p")
        f.update(change)
        fixed = struct.pack("<13I", 0xFEEF04BD, 0x10000, 0x10002, 0x30004, 0x10002, 0x30004, 0x3F, 0, 4, 1, 0, 0, 0)
        strings = [make(k, text(v + "\0", wide), [], wide, True) for k, v in f.items() if k != drop]
        tables = [make("040904E4", b"", strings, wide, True)]
        if other:
            tables.insert(0, make(other, b"", [make(k, text(v + "\0", wide), [], wide, True) for k, v in
                                               dict(f, CompanyName=MAKER).items()], wide, True))
        return make("VS_VERSION_INFO", fixed, [
            make("StringFileInfo", b"", tables, wide, True),
            make("VarFileInfo", b"", [make("Translation", struct.pack("<HH", 0x409, spoken), [], wide)], wide, True)], wide)

    def stub(at):
        return b"MZ" + bytes(0x3A) + struct.pack("<I", at)

    def le(rec):
        b = bytearray(stub(0x40) + b"LE\0\0" + bytes(0xC0))
        if rec:
            struct.pack_into("<II", b, 0x40 + 0xB8, len(b), len(rec) + 12)
            b += struct.pack("<BHBHHI", 255, 16, 255, 1, 0x30, len(rec)) + rec
        return bytes(b)

    def ne(rec):
        rec += bytes(-len(rec) % 16)
        head = bytearray(b"NE" + bytes(0x3E))
        struct.pack_into("<HH", head, 0x24, 0x40, 0x40 + (24 if rec else 0))
        table = struct.pack("<HHHIHHHHIH", 4, 0x8010, 1, 0, 0x100 >> 4, len(rec) >> 4, 0, 0x8001, 0, 0) if rec else b""
        return (stub(0x40) + head + table).ljust(0x100, b"\0") + rec

    def pe(rec, wide64=False):
        opt = 112 if wide64 else 96
        b = bytearray(stub(0x40) + b"PE\0\0" + struct.pack("<HHIIIHH", 0, 1, 0, 0, 0, opt + 128, 0))
        o = bytearray(opt + 128)
        struct.pack_into("<H", o, 0, 0x20B if wide64 else 0x10B)
        struct.pack_into("<I", o, opt - 4, 16)
        if rec:
            struct.pack_into("<II", o, opt + 16, 0x1000, 0x200)
        b += o + b".rsrc\0\0\0" + struct.pack("<IIII", 0x1000, 0x1000, 0x1000, 0x400) + bytes(16)
        b = b.ljust(0x400, b"\0")
        for i, kind in enumerate((RT_VERSION, 1, 0x409)):
            b += bytes(14) + struct.pack("<HII", 1, kind, (24 * (i + 1)) | (0x80000000 if i < 2 else 0))
        return bytes(b + struct.pack("<IIII", 0x1000 + 88, len(rec), 0, 0) + rec)

    failed = []

    def want(name, image, says):
        why = faults(image)[2]
        if (not why) != (not says) or (says and says not in "; ".join(why)):
            failed.append("%s: %s" % (name, why))

    forms = [("LE", le, False), ("NE", ne, False), ("PE32", pe, True), ("PE32+", lambda r: pe(r, True), True)]
    for name, form, wide in forms:
        want(name, form(record(wide)), "")
        want(name + " with no resource", form(b""), "no version resource")
        want(name + " with another maker", form(record(wide, CompanyName="Other")), "CompanyName is 'Other'")
        want(name + " with another version", form(record(wide, FileVersion="1.2.3.5")), "is not the fixed version 1.2.3.4")
        want(name + " whose Translation names no table", form(record(wide, spoken=0x4B0)), "Translation names no")
        want(name + " whose maker stands in a table Translation does not name",
             form(record(wide, other="040704E4", CompanyName="Other")), "CompanyName is 'Other'")
        for f in FIELDS:
            want("%s without %s" % (name, f), form(record(wide, drop=f)), "no " + f)
    good = le(record(False))
    want("an LE record cut short", good[:-1], "could not be read")
    want("a DOS program", stub(0), "no version resource")
    want("not a program", b"text", "not a program")

    import tempfile
    with tempfile.TemporaryDirectory() as d:
        root = Path(d)
        (root / "a").mkdir()
        (root / "a" / "good.vxd").write_bytes(good)
        (root / "a" / "note.txt").write_bytes(b"x")
        (root / "dos.exe").write_bytes(stub(0))
        said = []
        for name, exempt, code, words in (
                ("a file with no maker", {}, 1, "dos.exe: no version resource"),
                ("the same, exempt", {"dos.exe": "DOS"}, 0, "2 program file(s), 1 exempt"),
                ("an exemption no longer needed", {"dos.exe": "DOS", "good.vxd": "x"}, 1, "good.vxd: names its maker")):
            said.clear()
            if run([root], exempt, say=said.append) != code or words not in "\n".join(said):
                failed.append("%s: %s" % (name, said))
        with zipfile.ZipFile(root / "p.zip", "w") as z:
            z.writestr("95/BAD.SYS", stub(0))
            import warnings
            with warnings.catch_warnings():
                warnings.simplefilter("ignore")
                z.writestr("95/BAD.SYS", good)
        said.clear()
        if run([root / "p.zip"], {}, say=said.append) != 1 or "95/BAD.SYS" not in "\n".join(said):
            failed.append("a zip: %s" % said)
        if run([root / "a" / "note.txt"], {}, say=said.append) != 1:
            failed.append("no program at all passes")
    for f in failed:
        print("ERROR: maker check self-test: " + f)
    if not failed:
        print("OK: maker check self-test")
    return 1 if failed else 0


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("path", nargs="*")
    p.add_argument("--exempt")
    p.add_argument("--list", action="store_true")
    p.add_argument("--self-test", action="store_true")
    a = p.parse_args()
    if a.self_test:
        return self_test()
    if not a.path:
        p.error("a file, a folder or a .zip")
    try:
        return run(a.path, exemptions(a.exempt) if a.exempt else {}, a.list)
    except (OSError, ValueError, zipfile.BadZipFile) as e:
        print("ERROR: maker check: %s" % e)
        return 1


if __name__ == "__main__":
    sys.exit(main())
