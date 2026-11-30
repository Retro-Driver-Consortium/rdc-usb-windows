"""Minimal reader for LE images (VxDs): objects, pages and internal fixups.

Standard library only.  The file is read as data; nothing in it is run.
Run with "python -I" (see README.md).
"""

import struct


class LeError(Exception):
    pass


def modules(path):
    """[(name, LE header offset)] of a plain LE file or a W3 container.

    A W3 container (VMM32.VXD as shipped in the setup CABs) holds several
    LE modules: after the W3 signature, a word version and a word count,
    then at +16 one 16-byte entry per module: an 8-byte name, the file
    offset of its LE header, its size.  The LE data page offsets inside
    are file offsets.  W4 (compressed) containers are not read.
    """
    with open(path, 'rb') as f:
        d = f.read()
    if d[:2] != b'MZ':
        return []
    h = struct.unpack_from('<I', d, 0x3C)[0]
    sig = d[h:h + 2]
    if sig == b'LE':
        return [(None, h)]
    if sig == b'W3':
        n = struct.unpack_from('<H', d, h + 4)[0]
        out = []
        for i in range(n):
            e = d[h + 16 + 16 * i:h + 32 + 16 * i]
            off = struct.unpack_from('<I', e, 8)[0]
            out.append((e[:8].decode('latin-1').rstrip(), off))
        return out
    if sig == b'W4':
        raise LeError('W4 container (compressed): not read')
    return []


class Le:
    def __init__(self, path, header=None):
        with open(path, 'rb') as f:
            self.data = f.read()
        d = self.data
        if d[:2] != b'MZ':
            raise LeError('no MZ header')
        h = header if header is not None else struct.unpack_from('<I', d, 0x3C)[0]
        if d[h:h + 2] != b'LE':
            raise LeError('no LE signature')
        self.h = h
        u = lambda off: struct.unpack_from('<I', d, h + off)[0]
        self.npages = u(0x14)
        self.page_size = u(0x28)
        self.last_page = u(0x2C)
        obj_tab = h + u(0x40)
        nobj = u(0x44)
        page_map = h + u(0x48)
        fix_page = h + u(0x68)
        fix_rec = h + u(0x6C)
        data_pages = u(0x80)
        self.objects = []
        for i in range(nobj):
            vsize, base, flags, pidx, npg, _ = struct.unpack_from(
                '<IIIIII', d, obj_tab + 24 * i)
            self.objects.append({'vsize': vsize, 'base': base, 'flags': flags,
                                 'pidx': pidx, 'npages': npg})
        # Logical page n (1-based) -> its page number in the object page
        # map, which gives both the place of its data in the file and its
        # entry in the fixup page table.  In most images read here the two
        # numberings are the same; in Windows 98 SE VXDLDR.VXD they are not,
        # and only this reading makes its fixups agree with its bytes (see
        # fixup_self_check and README.md).
        self.page_num = {}
        self.page_file = {}
        self.page_map_in_order = True
        for n in range(1, self.npages + 1):
            e = d[page_map + 4 * (n - 1):page_map + 4 * n]
            num = (e[0] << 16) | (e[1] << 8) | e[2]
            if num != n:
                self.page_map_in_order = False
            self.page_num[n] = num
            self.page_file[n] = data_pages + (num - 1) * self.page_size
        # The bytes of each object as loaded (pages concatenated, zero fill).
        self.image = []
        for o in self.objects:
            buf = bytearray(max(o['vsize'], o['npages'] * self.page_size))
            for k in range(o['npages']):
                n = o['pidx'] + k
                last = self.page_num[n] == self.npages
                size = self.last_page if last else self.page_size
                fo = self.page_file[n]
                chunk = d[fo:fo + size]
                buf[k * self.page_size:k * self.page_size + len(chunk)] = chunk
            self.image.append(buf)
        # Internal fixups: (src object index, src offset, src type,
        # target object index, target offset).
        self.fixups = []
        pages_of = {}
        for oi, o in enumerate(self.objects):
            for k in range(o['npages']):
                pages_of[self.page_num[o['pidx'] + k]] = (oi, k)
        for n in range(1, self.npages + 1):
            start = struct.unpack_from('<I', d, fix_page + 4 * (n - 1))[0]
            end = struct.unpack_from('<I', d, fix_page + 4 * n)[0]
            oi, k = pages_of.get(n, (None, None))
            p = fix_rec + start
            stop = fix_rec + end
            while p < stop:
                src = d[p]
                flg = d[p + 1]
                p += 2
                if src & 0x20:
                    cnt = d[p]
                    p += 1
                    srcoffs = None
                else:
                    srcoffs = [struct.unpack_from('<h', d, p)[0]]
                    p += 2
                kind = flg & 0x03
                if kind != 0:
                    raise LeError('non-internal fixup at page %d' % n)
                if flg & 0x40:
                    tobj = struct.unpack_from('<H', d, p)[0]
                    p += 2
                else:
                    tobj = d[p]
                    p += 1
                stype = src & 0x0F
                if stype == 0x02:
                    toff = 0
                elif flg & 0x10:
                    toff = struct.unpack_from('<I', d, p)[0]
                    p += 4
                else:
                    toff = struct.unpack_from('<H', d, p)[0]
                    p += 2
                if srcoffs is None:
                    srcoffs = [struct.unpack_from('<h', d, p + 2 * j)[0]
                               for j in range(cnt)]
                    p += 2 * cnt
                for so in srcoffs:
                    self.fixups.append((oi, k * self.page_size + so, stype,
                                        tobj - 1, toff))


    def fixup_self_check(self):
        """(sites whose stored dword equals the fixup target, 32-bit sites).

        The linkers of these VxDs store the target offset at most 32-bit
        fixup sites, so a high share means pages and fixups line up.
        """
        same = total = 0
        for so, off, stype, to, toff in self.fixups:
            if stype != 7 or off < 0 or off + 4 > len(self.image[so]):
                continue
            total += 1
            if struct.unpack_from('<I', self.image[so], off)[0] == toff:
                same += 1
        return same, total
