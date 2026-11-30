#!/usr/bin/env python3
"""check-surface.py - the contract surface of rdcuxhci.sys (design record 0060,
step W1; task 2.3).

The image must reach rdc-usb-core only through the contract: every external
name one of its objects takes from the core's objects has to be declared in
rdcuhost.h or in the xHCI part's list (design record 0060, section 11). The
check reads the COFF object files the build made, finds the undefined externals
of each driver object that some core object defines (a common symbol, section
0 with a nonzero value, defines its name and uses it too; an absolute one,
section -1, defines it), and holds that taken name
to the allowed list.

    python scripts/check-surface.py --self-test
    python scripts/check-surface.py check --driver DIR --core DIR [--allow FILE]

The driver's and the core's .obj files are read from DIR, every file ending in
.obj below it. A directory that does not exist, or that holds no .obj file, is
a failure: the check does not pass without objects to read, so a wrong build
path or a missing core build is caught rather than read as an empty surface.
The symbol table of each object is read from the object's bytes, with every
count held against what remains (a malformed table fails rather than reads out
of it): a symbol's auxiliary records must lie within the table's count, and a
long name's offset must point past the string table's length word to a name
that ends inside the table. A name is read only from the string table when its
entry points there. A /bigobj object (a 56-byte header, 20-byte symbol records)
is read as well. An object compiled with /GL (link-time code generation, which
the WDK's amd64 build does unless FORCENATIVEOBJECT=1 is set) holds the
compiler's intermediate language and no symbol table: it fails with that said,
so the objects to check are built native.
Without --allow the taken names are listed, sorted, one a line; with it, each
is held to a name of the file (one a line, # a comment) and a taken name not
listed fails. A taken name is listed as it stands or, taken by an x86 object
(COFF machine I386), undecorated: x86 names a __cdecl function _Name, a
__stdcall one _Name@n and a __fastcall one @Name@n, and the lists hold C
names; an amd64 object's names are C names, a leading underscore its own
(design record 0060, step W6). Exit 0 when the surface is empty or every name is listed, 1
otherwise.

Python 3, standard library only.
"""

import base64
import contextlib
import io
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, ".."))

IMG_SYM_CLASS_EXTERNAL = 2
IMAGE_FILE_MACHINE_I386 = 0x014C
IMAGE_FILE_MACHINE_AMD64 = 0x8664
SYM_SIZE = 18
BIG_SYM_SIZE = 20
ANON_HDR_SIZE = 56
# ANON_OBJECT_HEADER_BIGOBJ's class id {D1BAA1C7-BAEE-4BA9-AF20-FAF66AA4DCB8}.
BIGOBJ_CLASS_ID = bytes.fromhex("c7a1bad1eebaa94baf20faf66aa4dcb8")


def coff_header(data):
    """(machine, symbol table offset, symbol count, record size, big) of an
    object, from its header.

    A regular COFF object has a 20-byte header and 18-byte symbol records. A
    /bigobj object (the compiler's anonymous object of class
    BIGOBJ_CLASS_ID, Sig1 0 and Sig2 0xFFFF) has a 56-byte header, 32-bit
    counts and 20-byte symbol records whose section number is 32 bits wide.
    Any other anonymous object is not read: one compiled with /GL (link-time
    code generation) holds the compiler's intermediate language and no symbol
    table, so a name cannot be read from it; ValueError says so."""
    if len(data) < 20:
        raise ValueError("not a COFF object: shorter than the header")
    sig1, sig2 = struct.unpack_from("<HH", data, 0)
    if sig1 == 0 and sig2 == 0xFFFF:
        if len(data) < ANON_HDR_SIZE:
            raise ValueError("not a COFF object: shorter than the header")
        if data[12:28] != BIGOBJ_CLASS_ID:
            raise ValueError(
                "an anonymous object that is not a /bigobj one (compiled with "
                "/GL it holds intermediate language and no symbol table; build "
                "it native, as with FORCENATIVEOBJECT=1 in the WDK build)")
        machine = struct.unpack_from("<H", data, 6)[0]
        symtab, nsyms = struct.unpack_from("<II", data, 48)
        return machine, symtab, nsyms, BIG_SYM_SIZE, True
    machine = struct.unpack_from("<H", data, 0)[0]
    symtab, nsyms = struct.unpack_from("<II", data, 8)
    return machine, symtab, nsyms, SYM_SIZE, False


def coff_symbols(data):
    """(defined, undefined) sets of external symbol names in one COFF object.

    Each set holds str names. A table whose length or count runs past the
    file's bytes, or whose string table a name points out of, raises
    ValueError; nothing outside the file is read."""
    _, symtab, nsyms, size, big = coff_header(data)
    end = symtab + nsyms * size
    if nsyms > 0x1000000 or symtab > len(data) or end > len(data):
        raise ValueError("the symbol table runs past the file's end")
    strlen = 0
    strbase = end
    if end + 4 <= len(data):
        strlen = struct.unpack_from("<I", data, end)[0]
    if strlen and (strlen < 4 or end + strlen > len(data)):
        raise ValueError("the string table runs past the file's end")
    defined = set()
    undefined = set()
    i = symtab
    k = 0
    while k < nsyms:
        name = data[i:i + 8]
        if name[:4] == b"\0\0\0\0":
            off = struct.unpack_from("<I", data, i + 4)[0]
            if strlen == 0 or off < 4 or off >= strlen:
                raise ValueError("a symbol's name points out of the string table")
            p = strbase + off
            q = data.find(b"\0", p, strbase + strlen)
            if q < 0:
                raise ValueError("a symbol's name has no end in the string table")
            name = data[p:q]
        else:
            name = name.split(b"\0")[0]
        if big:
            section = struct.unpack_from("<i", data, i + 12)[0]
            storage = data[i + 18]
            naux = data[i + 19]
        else:
            section = struct.unpack_from("<h", data, i + 12)[0]
            storage = data[i + 16]
            naux = data[i + 17]
        if naux > nsyms - k - 1:
            raise ValueError("a symbol's auxiliary records run past the table")
        if storage == IMG_SYM_CLASS_EXTERNAL:
            n = name.decode("ascii", "replace")
            value = struct.unpack_from("<I", data, i + 8)[0]
            if section == 0 and value != 0:
                # A common symbol (its Value the size of its storage): it
                # defines the name and uses it too, so one the other side
                # defines is taken.
                defined.add(n)
                undefined.add(n)
            elif section == 0:
                undefined.add(n)
            elif section > 0 or section == -1:
                # A section's symbol, or an absolute one (-1): defined.
                defined.add(n)
        i += (1 + naux) * size
        k += 1 + naux
    return defined, undefined


def obj_files(root):
    found = []
    for base, dirs, files in os.walk(root):
        for f in files:
            if f.lower().endswith(".obj"):
                found.append(os.path.join(base, f))
    return sorted(found)


def surface(driver_dir, core_dir, by_machine=None):
    """The taken names, sorted, and how many objects each side gave; with
    by_machine a dict, the names each driver object takes are added to the
    set it keeps for the object's COFF machine.

    A directory that does not exist, or that holds no .obj file, raises
    ValueError: an empty surface is never read as a passing one."""
    for label, d in (("driver", driver_dir), ("core", core_dir)):
        if not os.path.isdir(d):
            raise ValueError("the %s object directory does not exist: %s"
                             % (label, d))
    core_defined = set()
    ncore = 0
    for p in obj_files(core_dir):
        with open(p, "rb") as f:
            d = f.read()
        defined, _ = coff_symbols(d)
        core_defined |= defined
        ncore += 1
    if ncore == 0:
        raise ValueError("no .obj file under the core object directory: %s"
                         % core_dir)
    taken = set()
    ndrv = 0
    for p in obj_files(driver_dir):
        with open(p, "rb") as f:
            d = f.read()
        _, undefined = coff_symbols(d)
        taken |= undefined & core_defined
        if by_machine is not None:
            m = coff_header(d)[0]
            by_machine.setdefault(m, set()).update(undefined & core_defined)
        ndrv += 1
    if ndrv == 0:
        raise ValueError("no .obj file under the driver object directory: %s"
                         % driver_dir)
    return sorted(taken), ndrv, ncore


def surface_obj(drv, core):
    """The taken names for two objects, as surface() but over bytes."""
    cd, _ = coff_symbols(core)
    _, ud = coff_symbols(drv)
    return sorted(ud & cd), 1, 1


def read_allow(path):
    names = set()
    with open(path, "rb") as f:
        for line in f.read().decode("ascii", "replace").split("\n"):
            s = line.split("#", 1)[0].strip()
            if s:
                names.add(s)
    return names


UNDECORATE_RE = (re.compile(r"^@([A-Za-z_]\w*)@\d+$"),     # x86 __fastcall
                 re.compile(r"^_([A-Za-z_]\w*)@\d+$"),     # x86 __stdcall
                 re.compile(r"^_([A-Za-z_]\w*)$"))         # x86 __cdecl


def undecorate(name):
    """The C name of an object's symbol: x86 decorates a __cdecl name with
    a leading underscore, a __stdcall one with it and @ and the bytes of its
    arguments, a __fastcall one with @ at both ends; amd64 decorates none.
    A name of no such form is its own."""
    for r in UNDECORATE_RE:
        m = r.match(name)
        if m:
            return m.group(1)
    return name


def listed(name, allowed, x86):
    """A taken name is listed as it stands, or, taken by an x86 object,
    undecorated (the lists, as rdc-usb-core's xhci-part-entries.txt, hold C
    names). An amd64 name is its C name: its leading underscore is the
    name's own."""
    return name in allowed or (x86 and undecorate(name) in allowed)


def make_coff(symbols, machine=IMAGE_FILE_MACHINE_I386):
    """A COFF object holding the given symbols, for the self-test. Each symbol
    is (name, section, storage, aux)."""
    entries = []
    strings = bytearray(b"\0\0\0\0")
    for name, section, storage, aux in symbols:
        b = name.encode("ascii")
        if len(b) < 8:
            nfield = b + b"\0" * (8 - len(b))
        else:
            off = len(strings)
            nfield = struct.pack("<II", 0, off)
            strings += b + b"\0"
        entries.append(nfield + struct.pack("<IhHBB", 0, section, 0, storage, aux))
    strings[0:4] = struct.pack("<I", len(strings))
    nsyms = len(entries)
    hdr = struct.pack("<HHIIIHH", machine, 1, 0, 20, nsyms, 0, 0)
    return hdr + b"".join(entries) + bytes(strings)


# A native amd64 object of three lines of C (Entry, Defined, an undefined
# Taken), made by the WDK 7.1 x64 compiler with /GL- (base64).
REAL_AMD64_OBJ = (
    "ZIYGAIrLB2sVAgAAEwAAAAAAAAAuZHJlY3R2ZQAAAAAAAAAALwAAAAQBAAAAAAAA"
    "AAAAAAAAAAAAChAALmRlYnVnJFMAAAAAAAAAAHwAAAAzAQAAAAAAAAAAAAAAAAAA"
    "QAAQQi5kYXRhAAAAAAAAAAAAAAAEAAAArwEAAAAAAAAAAAAAAAAAAEAAMMAudGV4"
    "dAAAAAAAAAAAAAAAHAAAALMBAADPAQAAAAAAAAIAAAAgEFBgLnBkYXRhAAAAAAAA"
    "AAAAAAwAAADjAQAA7wEAAAAAAAADAAAAQBAwQC54ZGF0YQAAAAAAAAAAAAAIAAAA"
    "DQIAAAAAAAAAAAAAAAAAAEAQMEAgICAvREVGQVVMVExJQjoiTElCQ01UIiAvREVG"
    "QVVMVExJQjoiT0xETkFNRVMiIAQAAADxAAAAcAAAADIAAREAAAAAeHh4eHh4eHh4"
    "eHh4eHh4eHh4eHh4eHh4eHh4eHh4eHhfbmF0aXZlLm9iagA6ADwRAGIAANAADwAA"
    "AAl4zwAPAAAACXjPAE1pY3Jvc29mdCAoUikgT3B0aW1pemluZyBDb21waWxlcgAF"
    "AAAAiUwkCEiD7CiLTCQw6AAAAAADBQAAAABIg8Qoww0AAAARAAAABAATAAAABwAA"
    "AAQAAAAAABwAAAAAAAAAAAAAABIAAAADAAQAAAASAAAAAwAIAAAAEAAAAAMAAQgB"
    "AAhCAABAY29tcC5pZAl4gwD//wAAAwAuZHJlY3R2ZQAAAAABAAAAAwEvAAAAAAAA"
    "AAAAAAAAAAAAAAAuZGVidWckUwAAAAACAAAAAwF8AAAAAAAAAAAAAAAAAAAAAAAu"
    "ZGF0YQAAAAAAAAADAAAAAwEEAAAAAAAAADLw3jcAAAAAAABEZWZpbmVkAAAAAAAD"
    "AAAAAgAudGV4dAAAAAAAAAAEAAAAAwEcAAAAAgAAAPYkSSEAAAEAAABFbnRyeQAA"
    "AAAAAAAEACAAAgAucGRhdGEAAAAAAAAFAAAAAwEMAAAAAwAAAGQkFCsEAAUAAAAA"
    "AAAABAAAAAAAAAAFAAAAAwAueGRhdGEAAAAAAAAGAAAAAwEIAAAAAAAAAB3ss4IE"
    "AAUAAAAAAAAAEQAAAAAAAAAGAAAAAwBUYWtlbgAAAAAAAAAAACAAAgAkTE4zAAAA"
    "AAAAAAAEAAAABgAfAAAAJHBkYXRhJEVudHJ5ACR1bndpbmQkRW50cnkA")

# The same source made with /bigobj (a 56-byte header, 20-byte symbols;
# base64).
REAL_AMD64_BIGOBJ = (
    "AAD//wIAZIaKywdrx6G60e66qUuvIPr2aqTcuAAAAAAAAAAAAAAAAAAAAAAGAAAA"
    "OQIAABMAAAAuZHJlY3R2ZQAAAAAAAAAALwAAACgBAAAAAAAAAAAAAAAAAAAAChAA"
    "LmRlYnVnJFMAAAAAAAAAAHwAAABXAQAAAAAAAAAAAAAAAAAAQAAQQi5kYXRhAAAA"
    "AAAAAAAAAAAEAAAA0wEAAAAAAAAAAAAAAAAAAEAAMMAudGV4dAAAAAAAAAAAAAAA"
    "HAAAANcBAADzAQAAAAAAAAIAAAAgEFBgLnBkYXRhAAAAAAAAAAAAAAwAAAAHAgAA"
    "EwIAAAAAAAADAAAAQBAwQC54ZGF0YQAAAAAAAAAAAAAIAAAAMQIAAAAAAAAAAAAA"
    "AAAAAEAQMEAgICAvREVGQVVMVExJQjoiTElCQ01UIiAvREVGQVVMVExJQjoiT0xE"
    "TkFNRVMiIAQAAADxAAAAbQAAAC8AAREAAAAAeHh4eHh4eHh4eHh4eHh4eHh4eHh4"
    "eHh4eHh4eHh4eHhfYmlnLm9iagA6ADwRAGIAANAADwAAAAl4zwAPAAAACXjPAE1p"
    "Y3Jvc29mdCAoUikgT3B0aW1pemluZyBDb21waWxlcgAAAAAFAAAAiUwkCEiD7CiL"
    "TCQw6AAAAAADBQAAAABIg8Qoww0AAAARAAAABAATAAAABwAAAAQAAAAAABwAAAAA"
    "AAAAAAAAABIAAAADAAQAAAASAAAAAwAIAAAAEAAAAAMAAQgBAAhCAABAY29tcC5p"
    "ZAl4gwD/////AAADAC5kcmVjdHZlAAAAAAEAAAAAAAMBLwAAAAAAAAAAAAAAAAAA"
    "AAAAzwAuZGVidWckUwAAAAACAAAAAAADAXwAAAAAAAAAAAAAAAAAAAAAAM8ALmRh"
    "dGEAAAAAAAAAAwAAAAAAAwEEAAAAAAAAADLw3jcAAAAAAADPAERlZmluZWQAAAAA"
    "AAMAAAAAAAIALnRleHQAAAAAAAAABAAAAAAAAwEcAAAAAgAAAPYkSSEAAAEAAADP"
    "AEVudHJ5AAAAAAAAAAQAAAAgAAIALnBkYXRhAAAAAAAABQAAAAAAAwEMAAAAAwAA"
    "AGQkFCsEAAUAAADPAAAAAAAEAAAAAAAAAAUAAAAAAAMALnhkYXRhAAAAAAAABgAA"
    "AAAAAwEIAAAAAAAAAB3ss4IEAAUAAADPAAAAAAARAAAAAAAAAAYAAAAAAAMAVGFr"
    "ZW4AAAAAAAAAAAAAACAAAgAkTE4zAAAAAAAAAAAEAAAAAAAGAB8AAAAkcGRhdGEk"
    "RW50cnkAJHVud2luZCRFbnRyeQA=")

# The first 64 bytes of the same source made with /GL: an anonymous object
# of the link-time code generation class, which holds no symbol table
# (base64).
REAL_AMD64_GL_HEAD = (
    "AAD//wEAZIaKywdrOP6zDKXZq02sm9a2IiZTwvoOAAATDAcAissHa+gNAAAPAAAA"
    "AAAAAC5kcmVjdHZlAAAAAA==")

def self_test():
    fails = []

    def ok(what, cond):
        if not cond:
            fails.append(what)

    def rejects(what, data):
        try:
            coff_symbols(data)
            ok(what, False)
        except (ValueError, struct.error):
            pass

    d, u = coff_symbols(make_coff([
        ("Short", 1, IMG_SYM_CLASS_EXTERNAL, 0),
        ("Undefined", 0, IMG_SYM_CLASS_EXTERNAL, 0),
        ("ALongSymbolNameBeyondEight", 3, IMG_SYM_CLASS_EXTERNAL, 0),
        ("Static", 0, 3, 0),
    ]))
    ok("defined and undefined externals separated",
       d == {"Short", "ALongSymbolNameBeyondEight"} and u == {"Undefined"})
    ok("a non-external symbol is not read", "Static" not in d and "Static" not in u)
    rejects("a header shorter than 20 bytes fails", b"\0" * 10)
    big = bytearray(make_coff([("Undefined", 0, IMG_SYM_CLASS_EXTERNAL, 0)]))
    struct.pack_into("<I", big, 12, 100)
    rejects("a symbol table past the end fails", bytes(big))
    long = bytearray(make_coff([("ALongSymbolNameBeyondEight", 0, IMG_SYM_CLASS_EXTERNAL, 0)]))
    strtab = 20 + SYM_SIZE
    struct.pack_into("<I", long, strtab, 0xFFFF)
    rejects("a string table past the end fails", bytes(long))
    rejects("auxiliary records past the table's count fail",
            make_coff([("Foo", 1, IMG_SYM_CLASS_EXTERNAL, 255)]))
    rejects("auxiliary records one past the table's count fail",
            make_coff([("Foo", 1, IMG_SYM_CLASS_EXTERNAL, 1)]))
    inlen = bytearray(make_coff([("ALongSymbolNameBeyondEight", 0,
                                  IMG_SYM_CLASS_EXTERNAL, 0)]))
    struct.pack_into("<I", inlen, 20 + 4, 1)
    rejects("a name offset inside the string table's length fails", bytes(inlen))
    noend = bytearray(make_coff([("ALongSymbolNameBeyondEight", 0,
                                  IMG_SYM_CLASS_EXTERNAL, 0)]))
    noend[-1] = 0x41
    rejects("a name with no end in the string table fails", bytes(noend))
    d, u = coff_symbols(make_coff([("Foo", 1, IMG_SYM_CLASS_EXTERNAL, 1),
                                   ("Aux", 0, 0, 0),
                                   ("Bar", 0, IMG_SYM_CLASS_EXTERNAL, 0)]))
    ok("an auxiliary record within the count is passed over",
       d == {"Foo"} and u == {"Bar"})
    # Real amd64 objects: the native one, the /bigobj one, and the head of
    # a /GL one.
    native = base64.b64decode(REAL_AMD64_OBJ)
    bigobj = base64.b64decode(REAL_AMD64_BIGOBJ)
    gl = base64.b64decode(REAL_AMD64_GL_HEAD)
    for what, blob in (("a native amd64 object", native),
                       ("a /bigobj amd64 object", bigobj)):
        d, u = coff_symbols(blob)
        ok(what + " is read", d == {"Entry", "Defined"} and u == {"Taken"})
        ok(what + " reports machine amd64",
           coff_header(blob)[0] == IMAGE_FILE_MACHINE_AMD64)
    rejects("an anonymous /GL object, which has no symbol table, fails",
            gl + b"\0" * 100)
    rejects("a /bigobj object with another class id fails",
            bigobj[:12] + b"\x00" + bigobj[13:])
    rejects("a /bigobj header cut short fails", bigobj[:40])
    rejects("a /bigobj object cut inside its symbol table fails", bigobj[:600])
    rejects("a native amd64 object cut inside its symbol table fails",
            native[:struct.unpack_from("<I", native, 8)[0] + 20])
    alt = bytearray(bigobj)
    struct.pack_into("<I", alt, 52, 0x7FFFFFF)
    rejects("a /bigobj object with a symbol count past the file fails", bytes(alt))
    alt = bytearray(bigobj)
    struct.pack_into("<I", alt, 48, len(bigobj) + 1)
    rejects("a /bigobj object with its table past the file fails", bytes(alt))
    alt = bytearray(bigobj)
    alt[struct.unpack_from("<I", alt, 48)[0] + 19] = 200
    rejects("a /bigobj object with auxiliary records past the table fails",
            bytes(alt))
    # The wrong reader on the right bytes (the failure that was seen): the
    # /bigobj object read with the regular 20-byte header and 18-byte
    # records would put its symbol table past the file's end.
    ok("a /bigobj object's regular-header fields are past its end",
       struct.unpack_from("<I", bigobj, 8)[0] + 18 * struct.unpack_from("<I", bigobj, 12)[0]
       > len(bigobj))
    # By machine: a /bigobj object gives its machine from offset 6.
    tmp = tempfile.mkdtemp(prefix="check-surface-self-test-")
    try:
        d = os.path.join(tmp, "driver")
        c = os.path.join(tmp, "core")
        os.mkdir(d)
        os.mkdir(c)
        with open(os.path.join(d, "a.obj"), "wb") as f:
            f.write(bigobj)
        with open(os.path.join(c, "b.obj"), "wb") as f:
            f.write(make_coff([("Taken", 1, IMG_SYM_CLASS_EXTERNAL, 0)],
                              IMAGE_FILE_MACHINE_AMD64))
        by = {}
        taken, _, _ = surface(d, c, by)
        ok("a /bigobj driver object takes a name from a core object",
           taken == ["Taken"] and by == {IMAGE_FILE_MACHINE_AMD64: {"Taken"}})
        with open(os.path.join(d, "g.obj"), "wb") as f:
            f.write(gl + b"\0" * 100)
        with contextlib.redirect_stdout(io.StringIO()):
            ok("a /GL object among the driver's fails the check",
               run_check(d, c, None) == 1)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    drv = make_coff([
        ("XhciCtlStart", 0, IMG_SYM_CLASS_EXTERNAL, 0),
        ("KeAcquireSpinLock", 0, IMG_SYM_CLASS_EXTERNAL, 0),
        ("HcdOwnHelper", 0, IMG_SYM_CLASS_EXTERNAL, 0),
    ])
    core = make_coff([
        ("XhciCtlStart", 1, IMG_SYM_CLASS_EXTERNAL, 0),
        ("HcdOwnHelper", 1, IMG_SYM_CLASS_EXTERNAL, 0),
    ])
    taken, _, _ = surface_obj(drv, core)
    ok("only names the core defines are taken",
       taken == ["HcdOwnHelper", "XhciCtlStart"])
    ok("an unlisted taken name fails", [x for x in taken if x not in {"XhciCtlStart"}] == ["HcdOwnHelper"])
    ok("every listed taken name passes", [x for x in taken if x not in {"XhciCtlStart", "HcdOwnHelper"}] == [])
    # A common symbol (section 0, Value its size) defines its name.
    common = bytearray(make_coff([("CoreGlobal", 0, IMG_SYM_CLASS_EXTERNAL, 0)]))
    struct.pack_into("<I", common, 20 + 8, 4)
    taken, _, _ = surface_obj(
        make_coff([("CoreGlobal", 0, IMG_SYM_CLASS_EXTERNAL, 0)]), bytes(common))
    ok("a name the core holds as a common symbol is taken",
       taken == ["CoreGlobal"])
    taken, _, _ = surface_obj(bytes(common), bytes(common))
    ok("a common symbol on both sides is taken", taken == ["CoreGlobal"])
    taken, _, _ = surface_obj(
        make_coff([("CoreAbs", 0, IMG_SYM_CLASS_EXTERNAL, 0)]),
        make_coff([("CoreAbs", -1, IMG_SYM_CLASS_EXTERNAL, 0)]))
    ok("a name the core defines as an absolute symbol is taken",
       taken == ["CoreAbs"])

    def rejects_surface(what, drv_dir, core_dir):
        try:
            surface(drv_dir, core_dir)
            ok(what, False)
        except ValueError:
            pass

    # The directories are made under the system's temporary folder, so no
    # file of the tree is written and the cases can run anywhere.
    tmp = tempfile.mkdtemp(prefix="check-surface-self-test-")
    try:
        drv_ok = os.path.join(tmp, "driver")
        core_ok = os.path.join(tmp, "core")
        drv_empty = os.path.join(tmp, "driver-empty")
        core_empty = os.path.join(tmp, "core-empty")
        for p in (drv_ok, core_ok, drv_empty, core_empty):
            os.mkdir(p)
        with open(os.path.join(drv_ok, "rdcuxhci.obj"), "wb") as f:
            f.write(drv)
        with open(os.path.join(core_ok, "xhci.obj"), "wb") as f:
            f.write(core)
        found, ndrv, ncore = surface(drv_ok, core_ok)
        ok("two directories' objects are read",
           found == ["HcdOwnHelper", "XhciCtlStart"] and (ndrv, ncore) == (1, 1))
        rejects_surface("a missing driver directory fails",
                        os.path.join(tmp, "no-driver"), core_ok)
        rejects_surface("a missing core directory fails",
                        drv_ok, os.path.join(tmp, "no-core"))
        rejects_surface("an empty driver directory fails", drv_empty, core_ok)
        rejects_surface("an empty core directory fails", drv_ok, core_empty)
        # The check as a whole, with a list: a listed taken name passes, an
        # unlisted one fails, a list that is not there fails, a missing
        # folder fails, each with its exit.
        allow_ok = os.path.join(tmp, "allow.txt")
        allow_other = os.path.join(tmp, "other.txt")
        with open(allow_ok, "wb") as f:
            f.write(b"XhciCtlStart\nHcdOwnHelper # a note\n")
        with open(allow_other, "wb") as f:
            f.write(b"SomethingElse\n")
        quiet = contextlib.redirect_stdout(io.StringIO())
        with quiet:
            ok("a taken name on the list passes",
               run_check(drv_ok, core_ok, allow_ok) == 0)
            ok("a taken name off the list fails",
               run_check(drv_ok, core_ok, allow_other) == 1)
            ok("a missing list fails",
               run_check(drv_ok, core_ok, os.path.join(tmp, "no.txt")) == 1)
            ok("a missing driver folder fails the check",
               run_check(os.path.join(tmp, "no-driver"), core_ok, allow_ok) == 1)
            ok("an empty core folder fails the check",
               run_check(drv_ok, core_empty, allow_ok) == 1)
            ok("no list names every taken name and passes",
               run_check(drv_ok, core_ok, None) == 0)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    # An x86 object's decorated names against a list of C names; an amd64
    # object's names are C names already.
    names = {"XhciCtlStart"}
    ok("a __stdcall name is listed undecorated",
       listed("_XhciCtlStart@8", names, True))
    ok("a __fastcall name is listed undecorated",
       listed("@XhciCtlStart@8", names, True))
    ok("a __cdecl name is listed undecorated",
       listed("_XhciCtlStart", names, True))
    ok("an amd64 name is listed as it stands",
       listed("XhciCtlStart", names, False))
    ok("an amd64 name with a leading underscore is not undecorated",
       not listed("_XhciCtlStart", names, False))
    ok("a decorated name off the list fails",
       not listed("_XhciCtlStop@8", names, True))
    ok("a decoration's argument bytes are not dropped from a longer name",
       not listed("_XhciCtlStart@8x", names, True))
    ok("a name that is the list's with a suffix fails",
       not listed("_XhciCtlStartEx@8", names, True))
    # The whole check by each object's machine: _XhciCtlStart taken by an
    # x86 object passes a list of XhciCtlStart, taken by an amd64 one fails.
    tmp = tempfile.mkdtemp(prefix="check-surface-self-test-")
    try:
        allow = os.path.join(tmp, "allow.txt")
        with open(allow, "wb") as f:
            f.write(b"XhciCtlStart\n")
        for label, machine, want in (("x86", IMAGE_FILE_MACHINE_I386, 0),
                                     ("amd64", IMAGE_FILE_MACHINE_AMD64, 1)):
            d = os.path.join(tmp, label + "-driver")
            c = os.path.join(tmp, label + "-core")
            os.mkdir(d)
            os.mkdir(c)
            with open(os.path.join(d, "a.obj"), "wb") as f:
                f.write(make_coff([("_XhciCtlStart", 0, IMG_SYM_CLASS_EXTERNAL, 0)],
                                  machine))
            with open(os.path.join(c, "b.obj"), "wb") as f:
                f.write(make_coff([("_XhciCtlStart", 1, IMG_SYM_CLASS_EXTERNAL, 0)],
                                  machine))
            with contextlib.redirect_stdout(io.StringIO()):
                got = run_check(d, c, allow)
            ok("_XhciCtlStart taken by an %s object against XhciCtlStart exits %d"
               % (label, want), got == want)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    for f in fails:
        print("check-surface self-test: FAIL: " + f)
    if fails:
        return 1
    print("check-surface self-test: ok")
    return 0


def run_check(driver_dir, core_dir, allow):
    """The check on two build folders, reading each side's objects; returns
    the exit. A folder that is not there, a side that holds no object, a
    table that cannot be read and a list that cannot be read are failures,
    each said: a wrong path or a build that made no object must not pass as
    an empty surface."""
    by_machine = {}
    try:
        taken, ndrv, ncore = surface(driver_dir, core_dir, by_machine)
    except (ValueError, struct.error, OSError) as e:
        print("check-surface: not read: %s" % e)
        return 1
    if allow is not None:
        try:
            allowed = read_allow(allow)
        except OSError as e:
            print("check-surface: the list is not read: %s" % e)
            return 1
        # A name is held by every machine whose object takes it: an x86
        # object's undecorated, any other's as it stands.
        bad = [x for x in taken
               if any(x in names and not listed(
                          x, allowed, m == IMAGE_FILE_MACHINE_I386)
                      for m, names in by_machine.items())]
        for x in bad:
            print("check-surface: %s is taken from the core and not listed" % x)
        print("check-surface: %d driver object(s), %d core object(s), %d name(s) "
              "taken from the core, %d not listed" % (ndrv, ncore, len(taken), len(bad)))
        return 1 if bad else 0
    for x in taken:
        print(x)
    print("check-surface: %d driver object(s), %d core object(s), %d name(s) "
          "taken from the core" % (ndrv, ncore, len(taken)))
    return 0


def check(args):
    driver_dir = core_dir = None
    allow = None
    i = 0
    while i < len(args):
        a = args[i]
        if a == "--driver" and i + 1 < len(args):
            driver_dir = args[i + 1]
            i += 2
        elif a == "--core" and i + 1 < len(args):
            core_dir = args[i + 1]
            i += 2
        elif a == "--allow" and i + 1 < len(args):
            allow = args[i + 1]
            i += 2
        else:
            print("usage: check-surface.py check --driver DIR --core DIR [--allow FILE]")
            return 2
    if driver_dir is None or core_dir is None:
        print("check-surface: --driver and --core are required")
        return 2
    cases = self_test()
    if cases != 0:
        return cases
    return run_check(driver_dir, core_dir, allow)


def main(argv):
    if argv == ["--self-test"]:
        return self_test()
    if len(argv) >= 1 and argv[0] == "check":
        return check(argv[1:])
    print(__doc__)
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
