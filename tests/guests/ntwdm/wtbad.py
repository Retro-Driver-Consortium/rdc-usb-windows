"""Copies of the WDM shim's test driver made wrong on purpose, one fault
each, for reading what Windows 98's own loader refuses beside what the
shim's loader refused (the shim, src/ntwdm, was retired; docs/design/0013-nt-wdm-shim-below.md,
sections 4 and 13; docs/testing/ntwdm-win98-reference.md). Kept for the
Windows 98 first edition rig, wdm98fe.py, which copies its output.

  python wtbad.py SYS OUTDIR

SYS is rdcuwtst.sys as built (out\\ntwdm\\x86\\tests). Each copy is written
to OUTDIR under an 8.3 name, its PE checksum computed again, so that the
fault named is the only difference; the list of copies and their SHA-256
is printed. The layouts are the PE format's (Microsoft, "PE Format": the
COFF file header, the optional header's data directories, the section
table, the import directory). Python 3 standard library only.

  WTBIMP.SYS  two import names changed by one letter each,
              ntoskrnl.exe!PoSetPowerState to PoSetPowerStatx and
              IoIsWdmVersionAvailable to IoIsWdmVersionAvailablx (the
              shim's NT readings' wrong copy, rdcuwbad.sys)
  WTBMOD.SYS  an imported module unknown: HAL.dll named HAX.dll
  WTBNRL.SYS  no base relocations: data directory 5 zeroed and
              IMAGE_FILE_RELOCS_STRIPPED (0x0001) set, as a link with
              /FIXED leaves an image (the .reloc section left as data)
  WTBNRD.SYS  no base relocations: data directory 5 zeroed, the flag clear
  WTBRAW.SYS  a bad section: .data's raw data said to run 64 KB past the
              end of the file (SizeOfRawData)
  WTBVIR.SYS  a bad section: .data's virtual size 64 KB, past SizeOfImage
"""

import hashlib
import os
import struct
import sys


class Pe(object):
    def __init__(self, data):
        self.d = bytearray(data)
        self.pe = struct.unpack_from('<I', self.d, 0x3C)[0]
        self.nsec = struct.unpack_from('<H', self.d, self.pe + 6)[0]
        optsz = struct.unpack_from('<H', self.d, self.pe + 20)[0]
        self.opt = self.pe + 24
        self.sect = self.opt + optsz

    def u32(self, off):
        return struct.unpack_from('<I', self.d, off)[0]

    def put32(self, off, v):
        struct.pack_into('<I', self.d, off, v)

    def dir_off(self, i):
        return self.opt + 96 + i * 8

    def section(self, name):
        for i in range(self.nsec):
            o = self.sect + i * 40
            if self.d[o:o + 8].rstrip(b'\0') == name:
                return o
        raise SystemExit('no section %r' % name)

    def rva_off(self, rva):
        for i in range(self.nsec):
            o = self.sect + i * 40
            vs, va, rs, rp = struct.unpack_from('<IIII', self.d, o + 8)
            if va <= rva < va + max(vs, rs):
                return rva - va + rp
        raise SystemExit('RVA %x in no section' % rva)

    def imports(self):
        """(module name offset, [(name offset, name)]) for each module."""
        out = []
        at = self.rva_off(self.u32(self.dir_off(1)))
        while True:
            ilt, _, _, name, iat = struct.unpack_from('<IIIII', self.d, at)
            if name == 0:
                return out
            names = []
            t = self.rva_off(ilt or iat)
            while True:
                e = self.u32(t)
                if e == 0:
                    break
                if not e & 0x80000000:
                    o = self.rva_off(e) + 2
                    names.append((o, bytes(self.d[o:self.d.index(b'\0', o)])))
                t += 4
            mo = self.rva_off(name)
            out.append((mo, bytes(self.d[mo:self.d.index(b'\0', mo)]), names))
            at += 20

    def rename(self, old, new):
        for mo, mod, names in self.imports():
            if mod == old:
                self.d[mo:mo + len(old)] = new
                return
            for o, n in names:
                if n == old:
                    self.d[o:o + len(old)] = new
                    return
        raise SystemExit('no import %r' % old)

    def checksum(self):
        """The PE checksum: the 16-bit one's-complement sum of the file's
        words with the field itself taken as zero, plus the file's length."""
        co = self.opt + 64
        self.put32(co, 0)
        b = bytes(self.d) + (b'\0' if len(self.d) & 1 else b'')
        s = 0
        for (w,) in struct.iter_unpack('<H', b):
            s += w
            s = (s & 0xFFFF) + (s >> 16)
        self.put32(co, (s + len(self.d)) & 0xFFFFFFFF)


def make(src):
    out = {}

    p = Pe(src)
    p.rename(b'PoSetPowerState', b'PoSetPowerStatx')
    p.rename(b'IoIsWdmVersionAvailable', b'IoIsWdmVersionAvailablx')
    out['WTBIMP.SYS'] = p

    p = Pe(src)
    p.rename(b'HAL.dll', b'HAX.dll')
    out['WTBMOD.SYS'] = p

    p = Pe(src)
    p.put32(p.dir_off(5), 0)
    p.put32(p.dir_off(5) + 4, 0)
    struct.pack_into('<H', p.d, p.pe + 22, struct.unpack_from('<H', p.d, p.pe + 22)[0] | 0x0001)
    out['WTBNRL.SYS'] = p

    p = Pe(src)
    p.put32(p.dir_off(5), 0)
    p.put32(p.dir_off(5) + 4, 0)
    out['WTBNRD.SYS'] = p

    p = Pe(src)
    o = p.section(b'.data')
    p.put32(o + 16, p.u32(o + 16) + 0x10000)
    out['WTBRAW.SYS'] = p

    p = Pe(src)
    o = p.section(b'.data')
    p.put32(o + 8, 0x10000)
    out['WTBVIR.SYS'] = p
    return out


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    with open(sys.argv[1], 'rb') as f:
        src = f.read()
    os.makedirs(sys.argv[2], exist_ok=True)
    for name, p in sorted(make(src).items()):
        p.checksum()
        with open(os.path.join(sys.argv[2], name), 'wb') as f:
            f.write(p.d)
        print('%s %d %s' % (name, len(p.d), hashlib.sha256(p.d).hexdigest()))


if __name__ == '__main__':
    sys.exit(main())
