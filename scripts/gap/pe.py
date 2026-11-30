"""Minimal reader for PE images: exports, imports, version resource.

Standard library only.  The file is read as data; nothing in it is run.
Run with "python -I" (see README.md).
"""

import struct


class PeError(Exception):
    pass


class Pe:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        d = self.data
        if d[:2] != b'MZ':
            raise PeError('no MZ header')
        self.pe_off = struct.unpack_from('<I', d, 0x3C)[0]
        if d[self.pe_off:self.pe_off + 4] != b'PE\0\0':
            raise PeError('no PE signature')
        coff = self.pe_off + 4
        (self.machine, nsect, self.timestamp, _, _, opt_size,
         self.characteristics) = struct.unpack_from('<HHIIIHH', d, coff)
        opt = coff + 20
        self.magic = struct.unpack_from('<H', d, opt)[0]
        if self.magic == 0x10B:
            ndir_off = opt + 92
        elif self.magic == 0x20B:
            ndir_off = opt + 108
        else:
            raise PeError('unknown optional header magic %#x' % self.magic)
        ndirs = struct.unpack_from('<I', d, ndir_off)[0]
        self.dirs = []
        for i in range(min(ndirs, 16)):
            self.dirs.append(struct.unpack_from('<II', d, ndir_off + 4 + 8 * i))
        self.sections = []
        s = opt + opt_size
        for i in range(nsect):
            name = d[s:s + 8].rstrip(b'\0').decode('ascii', 'replace')
            vsize, va, rsize, rptr = struct.unpack_from('<IIII', d, s + 8)
            self.sections.append((name, va, max(vsize, rsize), rptr, rsize))
            s += 40

    def is_64(self):
        return self.magic == 0x20B

    def rva2off(self, rva):
        for name, va, size, rptr, rsize in self.sections:
            if va <= rva < va + size:
                if rva - va >= rsize:
                    return None
                return rptr + (rva - va)
        # Headers, or an image whose sections are not file-aligned.
        if rva < len(self.data):
            return rva
        return None

    def cstr(self, rva):
        o = self.rva2off(rva)
        if o is None:
            return None
        e = self.data.find(b'\0', o)
        return self.data[o:e].decode('ascii', 'replace')

    def exports(self):
        """Return (dll name, [(ordinal, name or None, forwarder or None)])."""
        if len(self.dirs) < 1 or self.dirs[0][0] == 0:
            return None, []
        rva, size = self.dirs[0]
        o = self.rva2off(rva)
        d = self.data
        (_, _, _, _, name_rva, base, nfuncs, nnames, funcs_rva, names_rva,
         ords_rva) = struct.unpack_from('<IIHHIIIIIII', d, o)
        dllname = self.cstr(name_rva)
        fo = self.rva2off(funcs_rva)
        funcs = [struct.unpack_from('<I', d, fo + 4 * i)[0]
                 for i in range(nfuncs)]
        names = {}
        if nnames:
            no = self.rva2off(names_rva)
            oo = self.rva2off(ords_rva)
            for i in range(nnames):
                nrva = struct.unpack_from('<I', d, no + 4 * i)[0]
                idx = struct.unpack_from('<H', d, oo + 2 * i)[0]
                names[idx] = self.cstr(nrva)
        out = []
        for i, frva in enumerate(funcs):
            if frva == 0:
                continue
            fwd = None
            if rva <= frva < rva + size:
                fwd = self.cstr(frva)
            out.append((base + i, names.get(i), fwd))
        return dllname, out

    def imports(self):
        """Return [(module, name or '#ordinal')]."""
        if len(self.dirs) < 2 or self.dirs[1][0] == 0:
            return []
        d = self.data
        o = self.rva2off(self.dirs[1][0])
        out = []
        ptr64 = self.is_64()
        while True:
            oft, _, _, name_rva, ft = struct.unpack_from('<IIIII', d, o)
            if oft == 0 and name_rva == 0 and ft == 0:
                break
            mod = self.cstr(name_rva)
            thunk = oft or ft
            to = self.rva2off(thunk)
            while True:
                if ptr64:
                    v = struct.unpack_from('<Q', d, to)[0]
                    flag = 1 << 63
                    to += 8
                else:
                    v = struct.unpack_from('<I', d, to)[0]
                    flag = 1 << 31
                    to += 4
                if v == 0:
                    break
                if v & flag:
                    out.append((mod, '#%d' % (v & 0xFFFF)))
                else:
                    out.append((mod, self.cstr((v & 0x7FFFFFFF) + 2)))
            o += 20
        return out

    def version(self):
        """FileVersion from the fixed version info, or None."""
        if len(self.dirs) < 3 or self.dirs[2][0] == 0:
            return None
        o = self.rva2off(self.dirs[2][0])
        if o is None:
            return None
        i = self.data.find(b'\xbd\x04\xef\xfe', o)
        if i < 0:
            return None
        ms, ls = struct.unpack_from('<II', self.data, i + 8)
        return '%d.%d.%d.%d' % (ms >> 16, ms & 0xFFFF, ls >> 16, ls & 0xFFFF)


def file_version_any(path):
    """FileVersion of any file carrying a VS_FIXEDFILEINFO (PE or LE)."""
    with open(path, 'rb') as f:
        d = f.read()
    i = d.find(b'\xbd\x04\xef\xfe')
    if i < 0:
        return None
    ms, ls = struct.unpack_from('<II', d, i + 8)
    return '%d.%d.%d.%d' % (ms >> 16, ms & 0xFFFF, ls >> 16, ls & 0xFFFF)
