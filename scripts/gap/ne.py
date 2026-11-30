"""The exports of a 16-bit Windows (NE) image: its module name, and each
ordinal its entry table defines with the name its name tables give it.

The format as Microsoft's "Executable-File Header Format" describes the
segmented (new) executable: the offset of the NE header at 0x3C of the
MS-DOS header; in the NE header the entry table's offset (0x04, from the
header) and length (0x06), the resident-name table's offset (0x26, from
the header), and the nonresident-name table's offset (0x2C, from the start
of the file) and length (0x20). Each name table is a run of entries, a
length byte, that many characters and an ordinal word, ended by a length of
0; the first entry of the resident table is the module's name and the first
of the nonresident table its description, both ordinal 0. The entry table
is a run of bundles, a count byte (0 ends it) and an indicator byte: 0 an
unused bundle of count ordinals, 0xFF movable entries of six bytes, any
other value fixed entries of three bytes in that segment; ordinals count
from 1 through the bundles.

Every read is held to the file's bounds; a read past them, a name table
with no end, or a name with a byte outside printable ASCII raises NeError,
so that a failed read is never taken for an absence.
"""

import struct


class NeError(Exception):
    pass


class Ne:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.b = f.read()
        if self.b[:2] != b'MZ':
            raise NeError('no MZ header')
        self.ne = self.u32(0x3C)
        if self.b[self.ne:self.ne + 2] != b'NE':
            raise NeError('no NE header at 0x%X' % self.ne)

    def need(self, off, n):
        if off < 0 or off + n > len(self.b):
            raise NeError('read past the end of the file at 0x%X' % off)

    def u8(self, off):
        self.need(off, 1)
        return self.b[off]

    def u16(self, off):
        self.need(off, 2)
        return struct.unpack_from('<H', self.b, off)[0]

    def u32(self, off):
        self.need(off, 4)
        return struct.unpack_from('<I', self.b, off)[0]

    def names(self, off, end=None):
        """A name table from off: [(name, ordinal)], its first entry first.
        The first entry (the module's name, or the description, which may
        hold spaces) may be any printable ASCII; a name after it has no
        space."""
        out = []
        p = off
        while True:
            if end is not None and p >= end:
                raise NeError('a name table at 0x%X has no end within its length' % off)
            n = self.u8(p)
            if n == 0:
                return out
            self.need(p + 1, n + 2)
            raw = self.b[p + 1:p + 1 + n]
            low = 0x20 if not out else 0x21
            if any(c < low or c > 0x7E for c in raw):
                raise NeError('a name at 0x%X is not printable' % p)
            out.append((raw.decode('ascii'), self.u16(p + 1 + n)))
            p += 1 + n + 2

    def ordinals(self):
        """The set of ordinals the entry table defines."""
        off = self.ne + self.u16(self.ne + 0x04)
        length = self.u16(self.ne + 0x06)
        self.need(off, length)
        end = off + length
        p = off
        ordinal = 1
        got = set()
        while p < end:
            count = self.u8(p)
            if count == 0:
                break
            ind = self.u8(p + 1)
            p += 2
            if ind == 0:
                ordinal += count
                continue
            size = 6 if ind == 0xFF else 3
            if p + count * size > end:
                raise NeError('an entry bundle runs past the entry table')
            for _ in range(count):
                got.add(ordinal)
                ordinal += 1
            p += count * size
        return got

    def exports(self):
        """(module, {ordinal: name}): every ordinal the entry table
        defines, with its name from either name table ('' for none)."""
        res = self.names(self.ne + self.u16(self.ne + 0x26))
        if not res:
            raise NeError('no module name in the resident-name table')
        module = res[0][0]
        nres_off = self.u32(self.ne + 0x2C)
        nres_len = self.u16(self.ne + 0x20)
        nres = self.names(nres_off, nres_off + nres_len) if nres_len else []
        defined = self.ordinals()
        table = dict((o, '') for o in defined)
        for name, o in res[1:] + nres[1:]:
            if o not in defined:
                raise NeError('%s names ordinal %d, which the entry table '
                              'does not define' % (name, o))
            if table[o] and table[o] != name:
                raise NeError('ordinal %d has two names, %s and %s'
                              % (o, table[o], name))
            table[o] = name
        return module, table
