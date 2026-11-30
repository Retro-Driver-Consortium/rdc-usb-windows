"""The export tables a Windows 9x VxD hands to the PE loader of VXDLDR.

On Windows 98 and ME a WDM driver's imports of ntoskrnl.exe and hal.dll are
not resolved against a PE file.  NTKERN.VXD (and some other VxDs) register
export tables with VXDLDR at initialisation, by a VxD service call:

    int 20h
    dd  0027000Ch        ; device 0027h (VXDLDR), service 000Ch

preceded by nine pushes.  Read from the data (see README.md), the arguments,
in push order (last argument first), are:

    push <0>                     list head, 0 here
    push offset <addresses>      function addresses, one dword each
    push offset <ordinals>       name ordinals, one word each
    push offset <names>          name pointers, one dword each
    push <ordinal base>
    push <count of names>
    push <count of functions>
    push offset <module name>    "ntoskrnl.exe", "hal.dll", ...
    push offset <handle>         where the table handle is stored

This reader finds every such call by that byte pattern, decodes the nine
pushes, follows the LE fixups of the pointer arguments, and reads the module
name and the name strings.  A call whose pushes do not decode, or whose name
pointers do not all resolve to strings, is reported, not guessed at.

Standard library only; the file is read as data.  Run with "python -I".
"""

import struct

import le

PATTERN = b'\xcd\x20\x0c\x00\x27\x00'
PATTERN_JMP = b'\xcd\x20\x0c\x80\x27\x00'


def _cstr(img, off):
    e = img.find(b'\0', off)
    if e < 0:
        return None
    return img[off:e].decode('latin-1')


def _decode_pushes(L, fx, oi, img, j):
    for st in range(max(0, j - 64), j):
        p = st
        args = []
        ok = True
        while p < j:
            b = img[p]
            if b == 0x6A:
                args.append(('imm', img[p + 1]))
                p += 2
            elif b == 0x68:
                f = fx.get((oi, p + 1))
                if f:
                    args.append(('ptr', f[3], f[4]))
                else:
                    args.append(('imm', struct.unpack_from('<I', img, p + 1)[0]))
                p += 5
            elif 0x50 <= b <= 0x57:
                args.append(('reg', b - 0x50))
                p += 1
            else:
                ok = False
                break
        if ok and p == j and len(args) >= 9:
            return args[-9:]
    return None


def _call_sites(L, fx):
    """Yield (object index, offset of the first byte after the pushes).

    Two forms reach the service: the call itself (int 20h with the service
    dword), and a near call to a routine that begins with the jump form of
    the same service (int 20h, dword 8027000Ch... that is, service 000Ch of
    device 0027h with bit 15 set).
    """
    for oi, img in enumerate(L.image):
        img = img[:L.objects[oi]['vsize']]
        j = img.find(PATTERN)
        while j >= 0:
            yield oi, j, 'int 20h'
            j = img.find(PATTERN, j + 1)
    for (oi, off), f in fx.items():
        if f[2] != 8 or off < 1:
            continue
        img = L.image[oi]
        if img[off - 1] != 0xE8:
            continue
        timg = L.image[f[3]]
        head = timg[f[4]:f[4] + 16]
        k = head.find(PATTERN_JMP)
        if k == 0:
            yield oi, off - 1, 'call to a jump-form wrapper'


def export_tables(path, header=None):
    """Return (tables, problems).

    tables: [(object number, offset of the call, module name, [names],
              count of functions, ordinal base, form of the call)]
    problems: [text]
    """
    L = le.Le(path, header)
    fx = {(f[0], f[1]): f for f in L.fixups}
    tables = []
    problems = []
    for oi, j, form in _call_sites(L, fx):
        img = L.image[oi][:L.objects[oi]['vsize']]
        args = _decode_pushes(L, fx, oi, img, j)
        where = 'object %d offset %#x (%s)' % (oi + 1, j, form)
        if args is None:
            problems.append('%s: pushes not decoded' % where)
            continue
        (_, addrs, ords, names, base, cnames, cfuncs, mod, handle) = args
        if not (names[0] == 'ptr' and mod[0] == 'ptr' and cnames[0] == 'imm'):
            problems.append('%s: arguments not of the expected kinds' % where)
            continue
        modname = _cstr(L.image[mod[1]], mod[2])
        out = []
        bad = 0
        for k in range(cnames[1]):
            f = fx.get((names[1], names[2] + 4 * k))
            if f is None:
                bad += 1
                continue
            out.append(_cstr(L.image[f[3]], f[4]))
        if bad:
            problems.append('%s: %d name pointers without a fixup'
                            % (where, bad))
        tables.append((oi + 1, j, modname, out,
                       cfuncs[1] if cfuncs[0] == 'imm' else None,
                       base[1] if base[0] == 'imm' else None, form))
    return tables, problems
