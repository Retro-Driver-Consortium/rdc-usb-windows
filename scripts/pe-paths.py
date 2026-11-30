#!/usr/bin/env python3
"""pe-paths.py - no image this repository builds carries the folder it was
built in (docs/build-and-test.md, "No build path in an image").

    python -I pe-paths.py pdb IMAGE...      the program database's name in a PE
                                            image's CodeView record without its
                                            folder, the checksum made again
    python -I pe-paths.py check [--allow FILE] [--full] [--root DIR]...
                          [--list FILE] IMAGE...
                                            no build path in any of the images
    python -I pe-paths.py --self-test

pdb: the DDK's link.exe (MSVC 6.0's and WDK 7.1's) writes the full path of the
.pdb into the image. The record stays, with its signature, time and age, which
a debugger matches the .pdb by; its name becomes the file's alone. A record
that is the last thing in the file, outside every section, as MSVC 6.0's is,
is cut to its new length, so the file's size does not follow the folder's
name; one inside a section has the rest of it zeroed. The optional header's
checksum is made again if it was set. An image with no such record, or with a
name that has no folder, is left as it is. Run before an image is signed.

check: in each image, read as bytes and as UTF-16LE at both alignments, case
ignored: any of the --root folders, each of its components by its own
name or by any 8.3 alias that name could have (RDC-US~1 for rdc-usb-wt, in both
forms Windows makes), with either slash, and any path with a drive letter that ends
in .c, .h, .cpp, .hpp, .inc, .asm, .obj, .lib or .pdb. A row of --allow lets
one through: "image | flavour | end of the path | reason". With --full a row
that let nothing through in its flavour is stale and fails.

Python 3, standard library only.
"""

import os
import re
import struct
import sys

SUFFIX = rb"\.(?:c|h|cpp|hpp|inc|asm|obj|lib|pdb)"
PATH = re.compile(rb"[a-z]:[\\/][\x20-\x7e]{0,259}?" + SUFFIX + rb"(?![a-z0-9_])", re.I)


def pe_layout(d):
    """(optional header offset, data directory offset, sections) or None."""
    if len(d) < 0x40 or d[:2] != b"MZ":
        return None
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    if pe + 24 > len(d) or d[pe:pe + 4] != b"PE\0\0":
        return None
    nsec, optsize = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", d, opt)[0]
    if magic not in (0x10B, 0x20B):
        raise ValueError("unknown optional header")
    dirs = opt + (96 if magic == 0x10B else 112)
    secs = []
    for k in range(nsec):
        vs, va, rs, rp = struct.unpack_from("<IIII", d, opt + optsize + 40 * k + 8)
        secs.append((va, max(vs, rs), rp, rs))
    return opt, dirs, secs


def checksum(d, at):
    """The PE checksum of d, the field at `at` read as 0."""
    b = bytearray(d)
    b[at:at + 4] = b"\0\0\0\0"
    if len(b) & 1:
        b += b"\0"
    s = sum(struct.unpack("<%dH" % (len(b) // 2), bytes(b)))
    while s >> 16:
        s = (s & 0xFFFF) + (s >> 16)
    return (s + len(d)) & 0xFFFFFFFF


def fix_pdb(d):
    """The image with each CodeView record's name without its folder, and
    how many records were changed."""
    lay = pe_layout(d)
    if lay is None:
        raise ValueError("not a PE image")
    opt, dirs, secs = lay
    d = bytearray(d)
    ndirs = struct.unpack_from("<I", d, dirs - 4)[0]
    if ndirs <= 6:
        return bytes(d), 0
    rva, size = struct.unpack_from("<II", d, dirs + 48)
    if rva == 0 or size == 0:
        return bytes(d), 0
    # The directory, inside a section.
    off = None
    for va, vs, rp, rs in secs:
        if va <= rva and rva + size <= va + vs and rva - va + size <= rs:
            off = rp + rva - va
    if off is None or size % 28 != 0:
        raise ValueError("the debug directory lies outside every section")
    changed = 0
    for k in range(size // 28):
        e = off + 28 * k
        typ, n, addr, raw = struct.unpack_from("<IIII", d, e + 12)
        if typ != 2 or n == 0:
            continue
        if raw + n > len(d):
            raise ValueError("a CodeView record past the file's end")
        sig = bytes(d[raw:raw + 4])
        head = {b"NB10": 16, b"RSDS": 24}.get(sig)
        if head is None or n <= head:
            raise ValueError("a CodeView record of an unknown form %r" % sig)
        name = bytes(d[raw + head:raw + n]).split(b"\0")[0]
        base = re.split(rb"[\\/]", name)[-1]
        if base == name:
            continue
        if base == b"":
            raise ValueError("a CodeView record naming no file")
        new = base + b"\0"
        inside = any(rp <= raw < rp + rs for va, vs, rp, rs in secs)
        d[raw + head:raw + n] = new + b"\0" * (n - head - len(new))
        struct.pack_into("<I", d, e + 16, head + len(new))
        # The end of the file, outside every section: what follows the name
        # goes, to the 4 bytes the linker rounds the file's end to or not.
        if not inside and raw + n <= len(d) <= raw + n + 3 and not any(d[raw + n:]):
            del d[raw + head + len(new):]
        changed += 1
    if changed:
        at = opt + 64
        if struct.unpack_from("<I", d, at)[0] != 0:
            struct.pack_into("<I", d, at, checksum(bytes(d), at))
    return bytes(d), changed


def component_pattern(name):
    """A path component by its own name or by an 8.3 alias. Windows makes an
    alias from a name that is not 8.3 itself: up to six of its characters
    and ~ and a number, or, from the fifth of a kind on, two of them, four
    hexadecimal digits, ~ and a number; spaces and dots but the last left
    out, + , ; = [ ] as _. A volume may make none, so the pattern is made from
    the name and not read from the disk the image is checked on. A character
    outside ASCII is any one to four bytes, for a code page is not known."""
    def esc(s):
        return b"".join(re.escape(c.encode("ascii")) if ord(c) < 0x80 else b"[^\x20-\x7e]{1,4}" for c in s)
    alts = [esc(name)]
    stem, dot, ext = name.rpartition(".")
    if not dot or stem == "":
        stem, ext = name, ""
    clean = lambda s: "".join("_" if c in "+,;=[]" else c for c in s if c not in " .")
    s, x = clean(stem), clean(ext)[:3]
    is83 = (s == stem and clean(ext) == ext and 0 < len(stem) <= 8 and len(ext) <= 3)
    if not is83 and s != "":
        tail = b"(?:\\." + esc(x) + b")" if x else b""
        # ~1 to ~999999, the stem shortened as the number grows.
        pre = b"|".join(esc(s[:k]) + b"~[0-9]{1,%d}" % (7 - k) for k in range(min(6, len(s)), 0, -1))
        alts.append(b"(?:" + pre + b")" + tail)
        alts.append(esc(s[:2]) + b"[0-9a-f]{4}~[0-9]{1,2}" + tail)
    return b"(?:" + b"|".join(alts) + b")"


def root_pattern(root):
    """A root folder as a pattern: every component by name or alias."""
    parts = [x for x in re.split(r"[\\/]+", root.rstrip("\\/")) if x != ""]
    lead = b"[\\\\/]{2}" if root[:2] in ("\\\\", "//") else b""
    out = []
    for i, x in enumerate(parts):
        out.append(re.escape(x.encode("ascii")) if i == 0 and x.endswith(":") else component_pattern(x))
    return re.compile(lead + b"[\\\\/]+".join(out), re.I)


def hits(d, roots):
    """Every build path of an image, as text; `roots` are root_pattern's."""
    found = set()
    views = [d]
    for a in (0, 1):
        # UTF-16LE read at this alignment: a byte of text where the high
        # byte is zero, else a break.
        lo, hi = d[a::2], d[a + 1::2]
        lo = lo[:len(hi)]
        views.append(bytes(x if y == 0 else 0 for x, y in zip(lo, hi)))
    for v in views:
        for m in PATH.finditer(v):
            found.add(m.group(0).decode("ascii"))
        for r in roots:
            for m in r.finditer(v):
                e = m.end()
                while e < len(v) and e < m.start() + 300 and 0x20 <= v[e] < 0x7F:
                    e += 1
                found.add(v[m.start():e].decode("latin-1").encode("ascii", "replace").decode("ascii"))
    return sorted(found)


def read_allow(path):
    rows = []
    with open(path, "rb") as f:
        for n, l in enumerate(f.read().decode("ascii").split("\n"), 1):
            l = l.strip()
            if l == "" or l.startswith("#"):
                continue
            c = [x.strip() for x in l.split("|", 3)]
            if len(c) != 4 or "" in c:
                sys.exit("pe-paths: %s line %d: not \"image | flavour | end of the path | reason\"" % (path, n))
            rows.append({"image": c[0].lower(), "flavour": c[1], "tail": c[2].lower(), "used": False, "line": n})
    return rows


def flavour_of(path):
    for p in reversed(re.split(r"[\\/]", os.path.dirname(path).lower())):
        if p in ("release", "qemu"):
            return p
    return "none"


def run_check(args):
    roots, images, allow, full = [], [], [], False
    allow_path = ""
    i = 0
    while i < len(args):
        if args[i] == "--root":
            i += 1
            roots.append(root_pattern(args[i]))
        elif args[i] == "--allow":
            i += 1
            allow_path = args[i]
            allow = read_allow(allow_path)
        elif args[i] == "--list":
            i += 1
            with open(args[i], "rb") as f:
                images += [l.strip() for l in f.read().decode("utf-8").splitlines() if l.strip()]
        elif args[i] == "--full":
            full = True
        else:
            images.append(args[i])
        i += 1
    bad = kept = 0
    for p in images:
        with open(p, "rb") as f:
            d = f.read()
        fl = flavour_of(p)
        for h in hits(d, roots):
            row = [r for r in allow if r["image"] == os.path.basename(p).lower()
                   and r["flavour"] == fl and h.lower().endswith(r["tail"])]
            if row:
                kept += 1
                for r in row:
                    r["used"] = True
                continue
            print("pe-paths: %s carries the build path %s" % (p, h))
            bad += 1
    if full:
        for r in allow:
            if not r["used"]:
                print("pe-paths: %s line %d: a row that lets nothing through" % (allow_path, r["line"]))
                bad += 1
    if bad:
        return 1
    print("pe-paths: %d image(s), no build path; %d let through" % (len(images), kept))
    return 0


def make_pe(name, inside, csum=True, sig=b"NB10"):
    """A small PE32 image with one section and a CodeView record."""
    d = bytearray(0x400)
    d[:2] = b"MZ"
    struct.pack_into("<I", d, 0x3C, 0x80)
    d[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HH", d, 0x84, 0x14C, 1)
    struct.pack_into("<H", d, 0x94, 0xE0)
    opt = 0x98
    struct.pack_into("<H", d, opt, 0x10B)
    struct.pack_into("<I", d, opt + 92, 16)
    struct.pack_into("<II", d, opt + 96 + 48, 0x1000, 28)
    struct.pack_into("<IIII", d, opt + 0xE0 + 8, 0x200, 0x1000, 0x200, 0x200)
    rec = sig + b"\0" * (12 if sig == b"NB10" else 20) + name + b"\0"
    raw = 0x240 if inside else 0x400
    struct.pack_into("<IIII", d, 0x200 + 12, 2, len(rec), 0x1040 if inside else 0, raw)
    if inside:
        d[raw:raw + len(rec)] = rec
    else:
        d += rec
    if csum:
        struct.pack_into("<I", d, opt + 64, checksum(bytes(d), opt + 64))
    return bytes(d)


def self_test():
    fails = []

    def ok(what, c):
        if not c:
            fails.append(what)

    for sig in (b"NB10", b"RSDS"):
        a = make_pe(b"e:\\one\\out\\x.pdb", False, sig=sig)
        b = make_pe(b"c:\\a\\much\\longer\\folder\\x.pdb", False, sig=sig)
        fa, n = fix_pdb(a)
        fb, _ = fix_pdb(b)
        ok("%s: one record changed" % sig, n == 1)
        ok("%s: at the end, two folders give one file" % sig, fa == fb)
        ok("%s: the size followed the folder before" % sig, len(a) != len(b))
        ok("%s: the checksum holds" % sig,
           struct.unpack_from("<I", fa, 0x98 + 64)[0] == checksum(fa, 0x98 + 64))
        ok("%s: no path left" % sig, hits(fa, [root_pattern("e:\\one")]) == [])
        ok("%s: a path before" % sig, len(hits(a, [])) == 1)
        ok("%s: done twice is the same" % sig, fix_pdb(fa) == (fa, 0))
        fi, n = fix_pdb(make_pe(b"e:\\one\\x.pdb", True, sig=sig))
        ok("%s: inside a section, the size kept" % sig, n == 1 and len(fi) == 0x400 and hits(fi, []) == [])
    z, _ = fix_pdb(make_pe(b"e:\\one\\x.pdb", False, csum=False))
    ok("a checksum of 0 stays", struct.unpack_from("<I", z, 0x98 + 64)[0] == 0)
    ok("a name with no folder is left", fix_pdb(make_pe(b"x.pdb", False))[1] == 0)
    try:
        fix_pdb(make_pe(b"e:\\x.pdb", False, sig=b"NB99"))
        ok("an unknown record is refused", False)
    except ValueError:
        pass
    try:
        fix_pdb(b"LE image")
        ok("no PE image is refused", False)
    except ValueError:
        pass
    ok("a C file's path is found", hits(b"\0e:\\t\\a b\\x.c\0", []) == ["e:\\t\\a b\\x.c"])
    ok("in upper case too", hits(b"\0E:\\T\\X.C\0", []) == ["E:\\T\\X.C"])
    ok("a forward slash too", hits(b"\0e:/t/x.h\0", []) == ["e:/t/x.h"])
    for pad in (b"", b"\1"):
        ok("wide, alignment %d" % len(pad), hits(pad + "e:\\t\\x.c\0".encode("utf-16le"), []) == ["e:\\t\\x.c"])
    ok("a root is found whatever the suffix", hits(b"\0E:\\Wt\\tree\\out\0", [root_pattern("e:\\wt\\tree")]) == ["E:\\Wt\\tree\\out"])
    ok("a root wide", hits("e:\\wt\\tree\\out\0".encode("utf-16le"), [root_pattern("e:\\wt\\tree")]) == ["e:\\wt\\tree\\out"])
    R = [root_pattern("E:\\rdc-usb-wt\\win-pfw8")]
    for alias in ("E:\\RDC-US~1\\win-pfw8\\out", "e:\\rdc-usb-wt\\win-pfw8", "E:/RDC-US~2/win-pfw8/x", "E:\\RDC-U~12\\win-pfw8",
                  "E:\\RDA1F3~1\\win-pfw8\\out", "e:\\rdc-us~1\\win-pfw8", "E:\\\\RDC-US~1\\\\win-pfw8"):
        for pad in (b"", b"\1"):
            ok("the alias %s, narrow" % alias, len(hits(pad + alias.encode("ascii") + b"\0", R)) == 1)
            ok("the alias %s, wide" % alias, len(hits(pad + (alias + "\0").encode("utf-16le"), R)) == 1)
    for other in ("E:\\RDX-US~1\\win-pfw8", "E:\\RDC-US~1\\other", "F:\\RDC-US~1\\win-pfw8", "E:\\RDC-US~\\win-pfw8"):
        ok("%s is another folder" % other, hits(other.encode("ascii") + b"\0", R) == [])
    ok("a long last component's alias", len(hits(b"d:\\OneDrive\\GIT-PR~1\\RDC-US~3\\x\0", [root_pattern("D:\\OneDrive\\git-projects\\rdc-usb-windows")])) == 1)
    ok("a name with a space, a dot and a plus", len(hits(b"c:\\MYA_BC~1.EXT\\x\0", [root_pattern("c:\\my.a+b c folder.extra")])) == 1)
    ok("an 8.3 name has no alias", hits(b"c:\\TOO~1\\x\0", [root_pattern("c:\\tools")]) == [])
    ok("a name outside ASCII", len(hits(b"c:\\Users\\Jos\xe9\\x\0", [root_pattern("c:\\Users\\Jos\u00e9")])) == 1)
    ok("a share", len(hits(b"\\\\host\\SHARED~1\\x\0", [root_pattern("\\\\host\\shared folder")])) == 1)
    ok("a path with another suffix is not one", hits(b"\0c:\\windows\\win.ini\0c:\\x.config\0c:\\x.pdbx\0", []) == [])
    ok("a name alone is not one", hits(b"\0x.c\0x.pdb\0", []) == [])
    for f in fails:
        print("pe-paths self-test: FAIL: " + f)
    if fails:
        return 1
    print("pe-paths self-test: ok")
    return 0


def main():
    a = sys.argv[1:]
    if a == ["--self-test"]:
        return self_test()
    if len(a) >= 2 and a[0] == "pdb":
        for p in a[1:]:
            with open(p, "rb") as f:
                d = f.read()
            try:
                new, n = fix_pdb(d)
            except (ValueError, struct.error) as e:
                print("pe-paths: %s: %s" % (p, e))
                return 1
            if n:
                with open(p, "wb") as f:
                    f.write(new)
            print("pe-paths: %s: %d record(s) changed" % (os.path.basename(p), n))
        return 0
    if len(a) >= 1 and a[0] == "check":
        return run_check(a[1:])
    print(__doc__)
    return 1


if __name__ == "__main__":
    sys.exit(main())
