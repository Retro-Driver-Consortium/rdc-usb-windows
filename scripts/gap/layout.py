"""Field offsets of kernel structures, computed from DDK header declarations.

    python -I scripts/gap/layout.py --ddk <out>/ddk [--out <file.csv>]
    python -I scripts/gap/layout.py --kit <name>=<header>[,<header>...] ...
        [--out <file.csv>]

--ddk takes the folder extract.py writes and lays out every kit of
media.KITS found there; --kit names headers directly.

For each kit, the declarations of DRIVER_OBJECT, DRIVER_EXTENSION,
DEVICE_OBJECT, IRP and IO_STACK_LOCATION are parsed and laid out by the
32-bit x86 rules of the Microsoft compiler: each field aligned to its own
alignment, capped by the packing in force at the structure's declaration
(8 by default; #pragma pack and pshpackN.h / poppack.h are followed), a
structure's alignment the largest of its fields', its size rounded up to
that.  Nested types are laid out from their own declarations in the same
headers.  A name beginning with P that has no structure declaration is
taken as a pointer; an enum is 4 bytes.  Preprocessor conditionals are
taken with _X86_ and i386 defined and everything else undefined; those met
inside the structures read are reported on standard error.

Output: one row per field: kit, structure, field path, offset, size,
header file, line; and one row per IRP_MJ_ code.  Standard library only;
the headers are read as text.
"""

import argparse
import csv
import os
import re
import sys

PRIM = {
    'char': (1, 1), 'CHAR': (1, 1), 'UCHAR': (1, 1), 'CCHAR': (1, 1),
    'BOOLEAN': (1, 1), 'KIRQL': (1, 1), 'KPROCESSOR_MODE': (1, 1),
    'BYTE': (1, 1),
    'short': (2, 2), 'SHORT': (2, 2), 'USHORT': (2, 2), 'CSHORT': (2, 2),
    'WCHAR': (2, 2), 'wchar_t': (2, 2), 'WORD': (2, 2),
    'int': (4, 4), 'long': (4, 4), 'unsigned': (4, 4), 'LONG': (4, 4),
    'ULONG': (4, 4), 'DWORD': (4, 4), 'NTSTATUS': (4, 4), 'KSPIN_LOCK': (4, 4),
    'ULONG_PTR': (4, 4), 'LONG_PTR': (4, 4), 'SIZE_T': (4, 4),
    'HANDLE': (4, 4), 'ACCESS_MASK': (4, 4), 'DEVICE_TYPE': (4, 4),
    'float': (4, 4),
    '__int64': (8, 8), 'double': (8, 8), 'LONGLONG': (8, 8),
    'ULONGLONG': (8, 8),
}
QUALIFIERS = {'volatile', 'const', 'signed', 'POINTER_ALIGNMENT', 'IN', 'OUT',
              'OPTIONAL', 'unsigned'}
DEFINED = {'_X86_', 'i386', '_M_IX86'}
STRUCTS = ['DRIVER_OBJECT', 'DRIVER_EXTENSION', 'DEVICE_OBJECT', 'IRP',
           'IO_STACK_LOCATION']


class Header:
    def __init__(self, paths):
        self.lines = []      # (file, line number, text)
        self.active = []     # line taken by the preprocessor?
        self.cond_at = {}    # index -> (directive, taken)
        self.pack = []       # structure packing in force at each line
        self.pack_lines = []
        for p in paths:
            with open(p, 'rb') as f:
                text = f.read().decode('latin-1')
            stack = []       # (this branch taken, some branch taken)
            packs = [8]
            # Split on LF only: the kits' headers carry form feeds and
            # other bytes that str.splitlines would count as line breaks.
            for i, line in enumerate(text.split('\n'), 1):
                line = line.rstrip('\r')
                idx = len(self.lines)
                self.lines.append((os.path.basename(p), i, line))
                st = line.strip()
                self.pack.append(packs[-1])
                if st.startswith('#') and all(x[0] for x in stack):
                    m = re.match(r'#\s*include\s*[<"]pshpack(\d)\.h[>"]', st)
                    if m:
                        packs.append(int(m.group(1)))
                    elif re.match(r'#\s*include\s*[<"]poppack\.h[>"]', st):
                        packs.pop()
                    m = re.match(r'#\s*pragma\s+pack\s*\((.*?)\)', st)
                    if m:
                        arg = m.group(1).replace(' ', '')
                        if arg.startswith('push'):
                            n = arg.split(',')[-1]
                            packs.append(int(n) if n.isdigit() else packs[-1])
                        elif arg.startswith('pop'):
                            if len(packs) > 1:
                                packs.pop()
                        elif arg == '':
                            packs[-1] = 8
                        elif arg.isdigit():
                            packs[-1] = int(arg)
                    self.pack_lines.append((os.path.basename(p), i, st,
                                            packs[-1]))
                if st.startswith('#'):
                    d = st[1:].strip()
                    word = re.match(r'\w*', d).group(0)
                    if word == 'ifdef':
                        v = d.split()[1] in DEFINED
                        stack.append([v, v])
                    elif word == 'ifndef':
                        v = d.split()[1] not in DEFINED
                        stack.append([v, v])
                    elif word == 'if':
                        v = self._eval_cond(d[2:])
                        stack.append([v, v])
                    elif word == 'elif' and stack:
                        v = (not stack[-1][1]) and self._eval_cond(d[4:])
                        stack[-1] = [v, stack[-1][1] or v]
                    elif word == 'else' and stack:
                        stack[-1] = [not stack[-1][1], True]
                    elif word == 'endif' and stack:
                        stack.pop()
                    if word in ('ifdef', 'ifndef', 'if', 'elif', 'else'):
                        self.cond_at[idx] = (st, stack[-1][0] if stack else True)
                    self.active.append(False)
                    continue
                self.active.append(all(x[0] for x in stack))
        self.macros = {}
        self.aliases = {}
        self.aggregates = {}   # name -> index of 'typedef struct' line
        self.enums = set()
        self.conds = []
        for idx, (_, _, line) in enumerate(self.lines):
            m = re.match(r'\s*#\s*define\s+(\w+)\s+(.+?)\s*(//.*)?$', line)
            if m and '(' not in m.group(1):
                self.macros.setdefault(m.group(1), m.group(2).strip())
            if not self.active[idx]:
                continue
            m = re.match(r'\s*typedef\s+(?:struct\s+|union\s+)?(\w+)\s+'
                         r'(\*?\s*\w+)\s*(?:,\s*\*?\s*\w+\s*)*;', line)
            if m and '{' not in line:
                new = m.group(2).replace(' ', '')
                if not new.startswith('*'):
                    self.aliases.setdefault(new, m.group(1))
            m = re.match(r'\s*typedef\s+enum\s*(\w*)\s*(\{|$)', line)
            if m:
                end = self._find_end(idx)
                if end is not None:
                    names = self._clean(end)
                    names = names[names.index('}') + 1:]
                    for n in re.findall(r'(\*?)\s*(\w+)', names):
                        if not n[0]:
                            self.enums.add(n[1])
            m = re.match(r'\s*typedef\s+(struct|union)\s*(\w*)\s*(\{|$)', line)
            if m:
                tag = m.group(2)
                if tag:
                    self.aggregates.setdefault('struct ' + tag, idx)
                end = self._find_end(idx)
                if end is not None:
                    names = self._clean(end)
                    names = names[names.index('}') + 1:]
                    for n in re.findall(r'(\*?)\s*(\w+)', names):
                        if not n[0]:
                            self.aggregates.setdefault(n[1], idx)

    def _clean(self, j):
        t = re.sub(r'/\*.*?\*/', ' ', self.lines[j][2])
        return re.sub(r'//.*', '', t)

    def _find_end(self, idx):
        depth = 0
        seen = False
        for j in range(idx, min(idx + 2000, len(self.lines))):
            if not self.active[j]:
                continue
            for ch in self._clean(j):
                if ch == '{':
                    depth += 1
                    seen = True
                elif ch == '}':
                    depth -= 1
                    if seen and depth == 0:
                        return j
        return None

    def body_tokens(self, idx):
        """Tokens of the aggregate declared at line idx, preprocessed."""
        end = self._find_end(idx)
        toks = []
        in_comment = False
        for j in range(idx, end + 1):
            f, ln, line = self.lines[j]
            if j in self.cond_at:
                self.conds.append((f, ln) + self.cond_at[j])
            if in_comment:
                if '*/' in line:
                    line = line[line.index('*/') + 2:]
                    in_comment = False
                else:
                    continue
            line = re.sub(r'/\*.*?\*/', ' ', line)
            if '/*' in line:
                line = line[:line.index('/*')]
                in_comment = True
            line = re.sub(r'//.*', '', line)
            if not self.active[j]:
                continue
            for t in re.findall(r'\w+|[{}\[\]();,*:]|[^\s\w]', line):
                toks.append((t, f, ln))
        return toks

    def _eval_cond(self, expr):
        e = re.sub(r'defined\s*\(\s*(\w+)\s*\)',
                   lambda m: '1' if m.group(1) in DEFINED else '0', expr)
        e = re.sub(r'defined\s+(\w+)',
                   lambda m: '1' if m.group(1) in DEFINED else '0', e)
        e = re.sub(r'[A-Za-z_]\w*', '0', e)
        e = e.replace('!', ' not ').replace('&&', ' and ').replace('||', ' or ')
        try:
            return bool(eval(e, {'__builtins__': {}}))
        except Exception:
            return False

    def value(self, expr):
        def sub(m):
            n = m.group(0)
            if n in self.macros:
                return '(' + str(self.value(self.macros[n])) + ')'
            return n
        e = re.sub(r'sizeof\s*\(\s*(\w+)\s*\)',
                   lambda m: str(self.size_align(m.group(1))[0]), expr)
        e = re.sub(r'[A-Za-z_]\w*', sub, e)
        e = re.sub(r'(0x[0-9a-fA-F]+|\d+)[uUlL]+', r'\1', e)
        if not re.fullmatch(r'[\s0-9a-fA-Fx()+\-*/]+', e):
            raise ValueError('cannot evaluate %r' % expr)
        return int(eval(e.replace('/', '//'), {'__builtins__': {}}))

    def size_align(self, name, seen=()):
        if name in PRIM:
            return PRIM[name]
        if name in self.enums:
            return 4, 4
        if name in self.aggregates:
            lay = self.layout(name)
            return lay['size'], lay['align']
        if name in self.aliases and name not in seen:
            return self.size_align(self.aliases[name], seen + (name,))
        if name.startswith('P') or name == 'PVOID':
            return 4, 4
        raise KeyError('no declaration for type %s' % name)

    def layout(self, name):
        idx = self.aggregates[name]
        toks = self.body_tokens(idx)
        kind = toks[1][0]
        i = [toks.index(next(t for t in toks if t[0] == '{')) + 1]
        fields = []
        size, align = self._members(toks, i, kind, fields, '', 0,
                                    self.pack[idx])
        return {'size': size, 'align': align, 'fields': fields,
                'file': toks[0][1], 'line': toks[0][2],
                'pack': self.pack[idx]}

    def _members(self, toks, i, kind, fields, prefix, base, pk):
        off = 0
        maxsize = 0
        align = 1
        bits_unit = None   # (offset, size, used bits)
        while toks[i[0]][0] != '}':
            t, f, ln = toks[i[0]]
            if t in ('struct', 'union') and (toks[i[0] + 1][0] == '{' or
                                             toks[i[0] + 2][0] == '{'):
                sub = t
                i[0] += 1
                if toks[i[0]][0] != '{':
                    i[0] += 1
                i[0] += 1
                subfields = []
                # Lay out the nested aggregate at offset 0, then place it.
                s_size, s_align = self._members(toks, i, sub, subfields,
                                                '', 0, pk)
                i[0] += 1   # past '}'
                dname = ''
                while toks[i[0]][0] != ';':
                    if re.match(r'\w+$', toks[i[0]][0]):
                        dname = toks[i[0]][0]
                    i[0] += 1
                i[0] += 1
                bits_unit = None
                o = 0 if kind == 'union' else _round(off, s_align)
                p = prefix + dname + '.' if dname else prefix
                # An anonymous member has no row of its own: C reaches its
                # fields by their own names.
                if dname:
                    fields.append((prefix + dname, base + o, s_size, f, ln))
                for (fp, fo, fs, ff, fl) in subfields:
                    fields.append((p + fp, base + o + fo, fs, ff, fl))
                align = max(align, s_align)
                if kind == 'union':
                    maxsize = max(maxsize, s_size)
                else:
                    off = o + s_size
                continue
            # A plain member declaration up to ';'.
            decl = []
            while toks[i[0]][0] != ';':
                decl.append(toks[i[0]])
                i[0] += 1
            i[0] += 1
            words = [x[0] for x in decl]
            j = 0
            tname = None
            ptr_base = False
            while j < len(words):
                w = words[j]
                if w in QUALIFIERS:
                    j += 1
                    continue
                if w in ('struct', 'union', 'enum'):
                    tname = ('struct ' if w != 'enum' else 'enum ') + words[j + 1]
                    j += 2
                    break
                tname = w
                j += 1
                if j < len(words) and words[j] in ('int', 'long', 'short',
                                                   'char'):
                    j += 1
                break
            rest = decl[j:]
            # split declarators by ','
            parts = []
            cur = []
            depth = 0
            for x in rest:
                if x[0] == '[':
                    depth += 1
                if x[0] == ']':
                    depth -= 1
                if x[0] == ',' and depth == 0:
                    parts.append(cur)
                    cur = []
                else:
                    cur.append(x)
            parts.append(cur)
            for dcl in parts:
                ws = [x[0] for x in dcl]
                ptr = ws.count('*') > 0
                names = [w for w in ws if re.match(r'[A-Za-z_]\w*$', w)
                         and w not in QUALIFIERS]
                fname = names[0]
                n = 1
                for dim in re.findall(r'\[([^\]]*)\]', ' '.join(ws)):
                    n *= self.value(dim)
                bits = None
                if ':' in ws:
                    bits = self.value(' '.join(ws[ws.index(':') + 1:]))
                if ptr:
                    s, al = 4, 4
                elif tname.startswith('enum '):
                    s, al = 4, 4
                elif tname.startswith('struct '):
                    lay = self.layout(tname)
                    s, al = lay['size'], lay['align']
                else:
                    s, al = self.size_align(tname)
                al = min(al, pk)
                if bits is not None and kind != 'union':
                    if bits_unit and bits_unit[1] == s and \
                            bits_unit[2] + bits <= s * 8:
                        bits_unit = (bits_unit[0], s, bits_unit[2] + bits)
                        fields.append((prefix + fname, base + bits_unit[0],
                                       s, dcl[0][1], dcl[0][2]))
                        continue
                    o = _round(off, al)
                    bits_unit = (o, s, bits)
                    fields.append((prefix + fname, base + o, s, dcl[0][1],
                                   dcl[0][2]))
                    off = o + s
                    align = max(align, al)
                    continue
                bits_unit = None
                total = s * n
                align = max(align, al)
                if kind == 'union':
                    fields.append((prefix + fname, base, total, dcl[0][1],
                                   dcl[0][2]))
                    maxsize = max(maxsize, total)
                else:
                    o = _round(off, al)
                    fields.append((prefix + fname, base + o, total, dcl[0][1],
                                   dcl[0][2]))
                    off = o + total
        size = maxsize if kind == 'union' else off
        return _round(size, align), align


def _round(v, a):
    return (v + a - 1) // a * a


def lay_kit(name, paths):
    """Rows and notes for one kit."""
    rows = []
    notes = []
    h = Header(paths)
    for s in STRUCTS:
        if s not in h.aggregates:
            rows.append((name, s, '(not declared)', '', '', '', ''))
            continue
        lay = h.layout(s)
        rows.append((name, s, '(size)', '', lay['size'], lay['file'],
                     lay['line']))
        for fp, fo, fs, ff, fl in lay['fields']:
            rows.append((name, s, fp, fo, fs, ff, fl))
    for f, ln, line in h.lines:
        m = re.match(r'\s*#\s*define\s+(IRP_MJ_\w+)\s+(0x[0-9a-fA-F]+)', line)
        if m:
            rows.append((name, '#define', m.group(1), int(m.group(2), 16),
                         '', f, ln))
    for c in h.conds:
        notes.append('%s: %s line %d: "%s" taken as %s' % (
            name, c[0], c[1], c[2], 'true' if c[3] else 'false'))
    return rows, notes


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--kit', action='append', default=[],
                    help='name=header[,header...]')
    ap.add_argument('--ddk', help='the ddk folder written by extract.py: '
                    'lay out every kit of media.KITS found there')
    ap.add_argument('--out')
    a = ap.parse_args()
    kits = []
    for k in a.kit:
        name, paths = k.split('=', 1)
        kits.append((name, paths.split(',')))
    if a.ddk:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import media
        for k in media.KITS:
            d = os.path.join(a.ddk, k['id'])
            if os.path.isdir(d):
                kits.append((k['id'], [os.path.join(d, n)
                                       for n in k['headers']]))
            else:
                sys.stderr.write('%s: not read\n' % k['id'])
    rows = []
    notes = []
    for name, paths in kits:
        r, n = lay_kit(name, paths)
        rows += r
        notes += n
    out = open(a.out, 'w', newline='') if a.out else sys.stdout
    w = csv.writer(out, lineterminator='\r\n')
    w.writerow(['kit', 'structure', 'field', 'offset', 'size', 'file', 'line'])
    for r in rows:
        w.writerow(r)
    if a.out:
        out.close()
    for n in sorted(set(notes)):
        sys.stderr.write(n + '\n')


if __name__ == '__main__':
    main()
