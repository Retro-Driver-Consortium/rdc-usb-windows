# Adapted from xHCI98 3.6.0.0, src/vsd/callcheck.py (see its record 30,
# section 6.1). Check each linker-resolved reference against the COFF symbol
# and addend. Public symbols in the map locate each input's contribution.
# COFF layouts and i386 relocation types: Microsoft PE Format, "Section
# Table (Section Headers)", "COFF Relocations (Object Only)" and "COFF
# Symbol Table" (https://learn.microsoft.com/en-us/windows/win32/debug/pe-format).
import re
import struct
import sys
from pathlib import Path

DIR32 = 0x0006
REL32 = 0x0014
EXTERNAL = 2
STATIC = 3
FUNCTION = 0x20
SECTIONS = {'_TEXT': (1, 'CODE', 0x2045), '_DATA': (2, 'DATA', 0x2047)}


class Refuse(Exception):
    pass


def read_le(d):
    le, = struct.unpack_from('<I', d, 0x3c)
    if d[:2] != b'MZ' or d[le:le + 2] != b'LE':
        raise Refuse('not an MZ/LE image')

    def u32(o):
        return struct.unpack_from('<I', d, le + o)[0]

    page_size, page_count = u32(0x28), u32(0x14)
    table, page_map, data_pages = le + u32(0x40), le + u32(0x48), u32(0x80)
    if page_size < 4 or u32(0x2c) > page_size:
        raise Refuse('invalid LE page size')
    objects, pages = {}, {}
    for index in range(1, u32(0x44) + 1):
        size, _, flags, first, count, _ = struct.unpack_from('<6I', d, table + 24 * (index - 1))
        if not size or count != (size + page_size - 1) // page_size or first < 1 or first + count - 1 > page_count:
            raise Refuse('invalid page range for LE object %d' % index)
        data = bytearray()
        for page in range(first, first + count):
            if page in pages:
                raise Refuse('overlapping LE object page ranges')
            pages[page] = (index, len(data))
            entry = page_map + 4 * (page - 1)
            number = int.from_bytes(d[entry:entry + 3], 'big')
            if d[entry + 3] != 0 or not 1 <= number <= page_count:
                raise Refuse('LE page %d is not an ordinary file page' % page)
            start = data_pages + (number - 1) * page_size
            length = (u32(0x2c) or page_size) if number == page_count else page_size
            if start + length > len(d):
                raise Refuse('LE page %d runs past the file end' % page)
            data.extend(d[start:start + length])
        if len(data) < size:
            raise Refuse('LE object %d lacks mapped bytes' % index)
        objects[index] = flags, bytes(data[:size])
    if len(pages) != page_count:
        raise Refuse('some LE pages do not belong to an object')
    return objects, pages, page_size, le + u32(0x68), le + u32(0x6c)


def le_fixups(d, image):
    # The page's object and offset identify the source independently of
    # the target object encoded by the record. Count a cross-page site once.
    objects, pages, page_size, page_table, records = image
    fixups = {}
    tails, expected_tails = set(), set()
    for page, (obj, base) in sorted(pages.items()):
        start, end = struct.unpack_from('<II', d, page_table + 4 * (page - 1))
        if not start <= end <= len(d) - records:
            raise Refuse('invalid fixup table range for page %d' % page)
        data = d[records + start:records + end]
        at = 0
        while at < len(data):
            source, flags = struct.unpack_from('<BB', data, at)
            at += 2
            if source not in (7, 0x27) or flags & ~0x50:
                raise Refuse('page %d: fixup is not an internal 32-bit offset' % page)
            if source == 0x27:
                count = data[at]
                at += 1
                if not count:
                    raise Refuse('page %d: empty fixup source list' % page)
            else:
                offsets = (struct.unpack_from('<h', data, at)[0],)
                at += 2
            target_format = ('H' if flags & 0x40 else 'B') + ('I' if flags & 0x10 else 'H')
            target = struct.unpack_from('<' + target_format, data, at)
            at += struct.calcsize('<' + target_format)
            if target[0] not in objects or target[1] >= len(objects[target[0]][1]):
                raise Refuse('page %d: fixup target %d:%#x outside its object' % (page, *target))
            if source == 0x27:
                offsets = struct.unpack_from('<%dh' % count, data, at)
                at += 2 * count
            for offset in offsets:
                site = obj, base + offset
                if not -3 <= offset < page_size or not 0 <= site[1] <= len(objects[obj][1]) - 4:
                    raise Refuse('page %d: fixup source %#x outside its object' % (page, offset))
                if offset < 0:
                    tail = page, site, target
                    if tail in tails:
                        raise Refuse('page %d: duplicate fixup tail' % page)
                    tails.add(tail)
                    continue
                if site in fixups:
                    raise Refuse('duplicate LE fixup at %d:%#x' % site)
                fixups[site] = target
                if offset + 4 > page_size:
                    expected_tails.add((page + 1, site, target))
    if tails != expected_tails:
        raise Refuse('cross-page fixup heads and tails disagree')
    return fixups


def read_map(text):
    # The "Start Length Name Class" table lists the segments in the VxD.
    header = re.search(r'(?m)^ +Start +Length +Name +Class[ \t\r]*\n', text)
    if header is None:
        raise Refuse('the LINK map has no segment table')
    segments = []
    for line in text[header.end():].splitlines():
        if not line.strip():
            break
        row = re.fullmatch(r'\s*([0-9a-f]{4}):([0-9a-f]{8})\s+([0-9a-f]{8})H\s+(\S+)\s+(\S+)\s*', line, re.I)
        if row is None:
            raise Refuse('unreadable map segment: ' + line)
        obj, start, size = (int(field, 16) for field in row.groups()[:3])
        segments.append((obj, start, size, row[4], row[5]))
    if [(obj, start, name, kind) for obj, start, _, name, kind in segments] != [
            (obj, 0, name, kind) for name, (obj, kind, _) in SECTIONS.items()]:
        raise Refuse('expected only _TEXT in object 1 and _DATA in object 2, got %r' % (segments,))

    publics = {}
    pattern = r'(?m)^[ \t]+([0-9a-f]{4}):([0-9a-f]{8})[ \t]+(\S+)[ \t]+[0-9a-f]{8}(?:[ \t]+[fi]+)?[ \t]+(\S+\.obj)[ \t\r]*$'
    for row in re.finditer(pattern, text, re.I):
        address = int(row[1], 16), int(row[2], 16), row[4].lower()
        if publics.setdefault(row[3], address) != address:
            raise Refuse('conflicting map addresses for %s' % row[3])
    return segments, publics


def check_layout(segments, objects):
    expected = {obj: (SECTIONS[name][2], size) for obj, _, size, name, _ in segments}
    got = {obj: (flags, len(data)) for obj, (flags, data) in objects.items()}
    if got != expected:
        raise Refuse('LE objects (flags, size) %r, expected %r' % (got, expected))


def read_coff(data):
    machine, count, _, table, num_symbols, optional, _ = struct.unpack_from('<HHIIIHH', data)
    if machine != 0x14c or optional or not table or not num_symbols:
        raise Refuse('expected an i386 COFF object with a symbol table')
    strings = table + 18 * num_symbols
    string_size, = struct.unpack_from('<I', data, strings)
    if string_size < 4 or strings + string_size > len(data):
        raise Refuse('invalid COFF string table')

    def long_name(offset):
        if not 4 <= offset < string_size:
            raise Refuse('invalid COFF string offset')
        end = data.find(b'\0', strings + offset, strings + string_size)
        if end < 0:
            raise Refuse('unterminated COFF name')
        return data[strings + offset:end].decode('ascii')

    sections = {}
    for number in range(1, count + 1):
        at = 20 + 40 * (number - 1)
        name, _, _, size, raw, reloc, _, num_reloc, _, flags = struct.unpack_from('<8sIIIIIIHHI', data, at)
        name = name.rstrip(b'\0')
        name = long_name(int(name[1:])) if name.startswith(b'/') else name.decode('ascii')
        if not size and not num_reloc:
            continue
        if name not in SECTIONS:
            raise Refuse('unexpected nonempty COFF section ' + name)
        if not raw or raw + size > table or (num_reloc and not reloc) or reloc + 10 * num_reloc > table:
            raise Refuse('invalid COFF data or relocation range for ' + name)
        # COMDAT and relocation-overflow records require separate handling.
        if flags & (0x1000 | 0x01000000):
            raise Refuse('unsupported COFF section flags for ' + name)
        entries = [struct.unpack_from('<IIH', data, reloc + 10 * i) for i in range(num_reloc)]
        sections[number] = name, data[raw:raw + size], entries

    symbols = {}
    index = 0
    while index < num_symbols:
        at = table + 18 * index
        name, value, section, symbol_type, kind, aux = struct.unpack_from('<8sIhHBB', data, at)
        if kind in (EXTERNAL, STATIC):
            name = long_name(struct.unpack_from('<I', name, 4)[0]) if name[:4] == b'\0' * 4 else name.rstrip(b'\0').decode('ascii')
            symbols[index] = name, value, section, kind, symbol_type
        index += 1 + aux
    if index != num_symbols:
        raise Refuse('COFF auxiliary entries run past the symbol table')
    return sections, symbols


def code_start(sections, symbols):
    # Watcom places literals before the functions in _TEXT. Unlike OMF,
    # its COFF has no data-in-code markers for wdis to skip those bytes.
    starts = []
    for _, value, section, _, symbol_type in symbols.values():
        if symbol_type != FUNCTION or section <= 0:
            continue
        if section not in sections or sections[section][0] != '_TEXT' or value >= len(sections[section][1]):
            raise Refuse('COFF function is outside _TEXT')
        starts.append(value)
    return min(starts, default=-1)


def coff_references(path, sections, symbols, publics, objects):
    bases = {}
    for name, value, section, kind, _ in symbols.values():
        if kind != EXTERNAL or section not in sections:
            continue
        obj, offset, owner = publics.get(name, (0, 0, ''))
        expected_obj = SECTIONS[sections[section][0]][0]
        if obj != expected_obj or owner != path.name.lower():
            raise Refuse('map does not place %s in %s object %d' % (name, path.name, expected_obj))
        base = obj, offset - value
        if bases.setdefault(section, base) != base:
            raise Refuse('map symbols disagree on the location of ' + sections[section][0])

    for section, (name, data, relocs) in sections.items():
        if section not in bases:
            raise Refuse('no public symbol places ' + name)
        obj, base = bases[section]
        if not 0 <= base <= len(objects[obj][1]) - len(data):
            raise Refuse(name + ' contribution extends outside its LE object')
        for offset, index, kind in relocs:
            if kind not in (DIR32, REL32) or offset + 4 > len(data) or index not in symbols:
                raise Refuse('%s+%#x: unsupported COFF relocation' % (name, offset))
            symbol, value, target_section, storage, _ = symbols[index]
            addend, = struct.unpack_from('<i', data, offset)
            if target_section in bases:
                target_obj, target_base = bases[target_section]
                target = target_obj, target_base + value + addend
            elif target_section == 0 and storage == EXTERNAL and not value and symbol in publics:
                target_obj, target_offset, _ = publics[symbol]
                target = target_obj, target_offset + addend
            else:
                raise Refuse('cannot locate COFF relocation target ' + symbol)
            if target[0] not in objects or not 0 <= target[1] < len(objects[target[0]][1]):
                raise Refuse('relocation target %s%+#x outside its object' % (symbol, addend))
            yield (obj, base + offset), kind, target, symbol


def check_references(objects, references, fixups):
    calls = absolutes = 0
    seen, absolute_sources = set(), set()
    for source, kind, target, name in references:
        obj, offset = source
        if kind == DIR32:
            absolutes += 1
            absolute_sources.add(source)
            got = fixups.get(source)
        else:
            calls += 1
            displacement, = struct.unpack_from('<i', objects[obj][1], offset)
            # An inter-object displacement cannot survive independent object loading.
            got = obj, offset + 4 + displacement
        if source in seen or got != target:
            raise Refuse('MISMATCH %d:%#x (%s): COFF wants %r, LE has %r' % (obj, offset, name, target, got))
        seen.add(source)
    extra = set(fixups) - absolute_sources
    if extra:
        raise Refuse('LE fixups without corresponding DIR32 relocations: %r' % sorted(extra))
    if not calls or not absolutes:
        raise Refuse('expected both REL32 and DIR32 relocations')
    return calls, absolutes


def self_test():
    # Watcom uses slash offsets for long section names and section-local
    # static symbols with an in-place addend for literals. Include a file
    # auxiliary slot to exercise relocation indices across auxiliary records.
    code = struct.pack('<iii', 8, 4, 0) + bytes(8)
    data = bytes(4)
    relocs = b''.join(struct.pack('<IIH', *entry) for entry in
                      ((0, 3, DIR32), (4, 4, DIR32), (8, 2, REL32), (0, 2, DIR32)))
    raw = 100
    reloc = raw + len(code) + len(data)
    table = reloc + len(relocs)
    header = struct.pack('<HHIIIHH', 0x14c, 2, 0, table, 6, 0, 0)
    sections = b''.join(struct.pack('<8sIIIIIIHHI', *entry) for entry in (
        (b'/4', 0, 0, len(code), raw, reloc, 0, 3, 0, 0x60100020),
        (b'_DATA', 0, 0, len(data), raw + len(code), reloc + 30, 0, 1, 0, 0xc0300040)))
    names = b'_TEXT\0LongDataName\0'
    symbols = b''.join(struct.pack('<8sIhHBB', *entry) for entry in (
        (b'.file', 0, -2, 0, 103, 1), (b't.c', 0, 0, 0, 0, 0),
        (b'F', 12, 1, 0x20, EXTERNAL, 0), (b'$S1', 4, 1, 0, STATIC, 0),
        (struct.pack('<II', 0, 10), 0, 0, 0, EXTERNAL, 0),
        (b'D', 0, 2, 0, EXTERNAL, 0)))
    coff = header + sections + code + data + relocs + symbols + struct.pack('<I', len(names) + 4) + names
    image = {1: (0x2045, bytes(16) + bytes(20)), 2: (0x2047, bytes(8))}
    publics = {'F': (1, 28, 't.obj'), 'D': (2, 0, 't.obj'), 'LongDataName': (2, 0, 'u.obj')}
    parsed = read_coff(coff)
    if code_start(*parsed) != 12:
        raise Refuse('self-test: COFF function boundary')
    references = list(coff_references(Path('t.obj'), *parsed, publics, image))
    valid = {(1, 16): (1, 28), (1, 20): (2, 4), (2, 0): (1, 28)}
    if check_references(image, references, valid) != (1, 3):
        raise Refuse('self-test: COFF reference counts')
    bad_call = dict(image)
    bad_call[1] = 0x2045, bytes(24) + struct.pack('<i', -4) + bytes(8)
    # Retarget the REL32 at code offset 8 to symbol D in the data object.
    cross_object_coff = coff[:reloc + 24] + struct.pack('<I', 5) + coff[reloc + 28:]
    cross_object = list(coff_references(Path('t.obj'), *read_coff(cross_object_coff), publics, image))
    unsupported_coff = coff[:reloc + 8] + struct.pack('<H', 0x0007) + coff[reloc + 10:]
    map_text = (' Start Length Name Class\n'
                ' 0001:00000000 00001294H _TEXT CODE\n'
                ' 0002:00000000 00000be4H _DATA DATA\n')
    read_map(map_text)
    layout_segments = [(1, 0, 36, '_TEXT', 'CODE'), (2, 0, 8, '_DATA', 'DATA')]
    check_layout(layout_segments, image)
    for label, action in (
        ('wrong DIR32 object', lambda: check_references(image, references, {**valid, (1, 20): (1, 4)})),
        ('missing DIR32', lambda: check_references(image, references, {(1, 16): (1, 28), (2, 0): (1, 28)})),
        ('unexpected LE fixup', lambda: check_references(image, references, {**valid, (1, 24): (1, 28)})),
        ('wrong REL32', lambda: check_references(bad_call, references, valid)),
        ('REL32 between objects', lambda: check_references(image, cross_object, valid)),
        ('unsupported COFF relocation', lambda: list(coff_references(
            Path('t.obj'), *read_coff(unsupported_coff), publics, image))),
        ('relocation through auxiliary entry', lambda: list(coff_references(
            Path('t.obj'), *read_coff(coff[:reloc + 4] + struct.pack('<I', 1) + coff[reloc + 8:]), publics, image))),
        ('unexpected map segment', lambda: read_map(
            map_text + ' 0002:00000be4 00000004H _BSS DATA\n')),
        ('unexpected object flags', lambda: check_layout(
            layout_segments, {**image, 2: (0x2043, bytes(8))})),
        ('third LE object', lambda: check_layout(
            layout_segments, {**image, 3: (0x2043, bytes(4))})),
        ('unexpected COFF section', lambda: read_coff(coff[:60] + b'_BSS\0\0\0\0' + coff[68:])),
    ):
        try:
            action()
        except Refuse:
            continue
        raise Refuse('self-test: accepted ' + label)
    print('callcheck self-test: ok')


def check_mailbox(data, objects, publics, fixups):
    le, = struct.unpack_from('<I', data, 0x3c)
    entry, = struct.unpack_from('<I', data, le + 0x5c)
    count, kind, ddb_obj, _, ddb_offset = struct.unpack_from('<BBHBI', data, le + entry)
    if (count, kind) != (1, 3):
        raise Refuse('LE entry table does not open with a 32-bit DDB entry')
    ddb = publics.get('RDCUPFW_DDB')
    mailbox = publics.get('_PfwMailbox')
    if ddb is None or (ddb_obj, ddb_offset) != ddb[:2]:
        raise Refuse('LE entry does not name RDCUPFW_DDB')
    if mailbox is None or mailbox[0] != 2 or mailbox[1] % 4:
        raise Refuse('PfwMailbox is missing or unaligned in the LE data object')
    mailbox_bytes, stub_bytes, stub_header_bytes = 464, 140, 12
    stub_start = mailbox[1] + mailbox_bytes
    if stub_start + stub_bytes > len(objects[2][1]):
        raise Refuse('PfwMailbox and its forwarding table lie outside the LE data object')
    page_bytes, = struct.unpack_from('<I', data, le + 0x28)
    # LINK's LE page is smaller than an x86 page. Keep the probe within
    # one LE page as well, so it works at either alignment.
    if (4096 % page_bytes or
            (stub_start - 1) // page_bytes != (stub_start + stub_header_bytes - 1) // page_bytes):
        raise Refuse('the forwarding header probe crosses the last mailbox page')
    if fixups.get((ddb_obj, ddb_offset + 0x2c)) != mailbox[:2]:
        raise Refuse('DDB+2Ch does not point to PfwMailbox')
    print('callcheck: DDB+2Ch -> PfwMailbox (object 2, offset %#x, 4-byte aligned)' %
          mailbox[1])
    print('callcheck: STB1 storage at %#x (%d bytes, header in the last mailbox page)' %
          (stub_start, stub_bytes))


def main(args):
    if args == ['--self-test']:
        self_test()
        return
    if len(args) == 2 and args[0] == '--code-start':
        print(code_start(*read_coff(Path(args[1]).read_bytes())))
        return
    mailbox = args[:1] == ['--mailbox']
    vxd, map_file, *objs = map(Path, args[1:] if mailbox else args)
    data = vxd.read_bytes()
    image = read_le(data)
    objects = image[0]
    segments, publics = read_map(map_file.read_text(encoding='latin-1'))
    check_layout(segments, objects)
    fixups = le_fixups(data, image)
    references = []
    for path in objs:
        try:
            references.extend(coff_references(path, *read_coff(path.read_bytes()), publics, objects))
        except (Refuse, ValueError, struct.error) as error:
            raise Refuse('%s: %s' % (path.name, error)) from error
    calls, absolutes = check_references(objects, references, fixups)
    if mailbox:
        check_mailbox(data, objects, publics, fixups)
    print('callcheck: %d linker-resolved REL32 references, 0 mismatching' % calls)
    print('callcheck: %d DIR32 relocations, %d LE fixups, 0 mismatching' % (absolutes, len(fixups)))


if __name__ == '__main__':
    try:
        main(sys.argv[1:])
    except (Refuse, OSError, ValueError, IndexError, struct.error) as error:
        sys.exit('callcheck: %s' % error)
