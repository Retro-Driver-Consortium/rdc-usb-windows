"""Exact text recognition for the classic 8-point dialog font.

WinRT OCR identifies prose. For device names and DOS paths, read every
glyph in the Windows raster font, preserving punctuation and spelling.
"""
from functools import lru_cache
import os
from pathlib import Path
import struct
import string


@lru_cache(maxsize=1)
def font():
    data = (Path(os.environ['WINDIR']) / 'Fonts/sserife.fon').read_bytes()

    def word(offset):
        return struct.unpack_from('<H', data, offset)[0]

    ne = struct.unpack_from('<I', data, 0x3c)[0]
    if data[ne:ne + 2] != b'NE':
        raise ValueError('MS Sans Serif raster font has an unknown format')
    table = ne + word(ne + 0x24)
    shift, cursor = word(table), table + 2
    while kind := word(cursor):
        count = word(cursor + 2)
        cursor += 8
        for _ in range(count):
            offset = word(cursor) << shift
            cursor += 12
            if kind == 0x8008 and word(offset) == 0x200 and word(offset + 68) == 8:
                height, first = word(offset + 88), data[offset + 95]
                if height != 13 or first != 32:
                    raise ValueError('Unexpected 8-point dialog font metrics')
                return {char: glyph(data, offset, height, char, first)
                        for char in string.printable[:95]}
    raise ValueError('8-point MS Sans Serif raster font is unavailable')


def glyph(data, offset, height, char, first):
    width, bits = struct.unpack_from('<HH', data, offset + 118 + (ord(char) - first) * 4)
    return tuple(sum(bool(data[offset + bits + (x // 8) * height + y] & (128 >> (x % 8))) << y
                     for y in range(height)) for x in range(width))


def read_line(body, left, top, right, *, selected=False, path=False, edit=False):
    """Read a complete line. Return empty on any undecodable or ambiguous column."""
    readings = read_candidates(body, left, top, right, selected=selected, path=path, edit=edit)
    return next(iter(readings)) if len(readings) == 1 else ''


def read_candidates(body, left, top, right, *, selected=False, path=False, edit=False,
                    clip_tail=0):
    """Return every complete reading of one line as a frozenset.

    With clip_tail (the x of the control's last visible column) the final glyph
    may be cut off by that edge: its ink must reach that column, and the visible
    columns must equal the start of the glyph (at least three columns, with ink
    still missing). Several glyphs can share such a start,
    so the caller gets all candidates and must decide, never a guess.
    """
    if not (0 <= left < right <= body.w and 0 <= top <= body.h - 13):
        return frozenset()
    # DOS path labels contain capitals, numbers and punctuation. Their first
    # two raster rows are blank, where the recorded arrow tip can overlap.
    rows = range(2 if path else 0, 13)
    ink = (255, 255, 255) if selected else (0, 0, 0)
    if selected:
        blue = ((0, 0, 128), (0, 0, 168))
        right = next((x for x in range(left, right) if body.px(x, top + 1) not in blue), right)
    mask = sum(1 << y for y in rows)
    columns = tuple(sum((body.px(x, top + y) == ink) << y for y in rows)
                    for x in range(left, right))
    if edit and not selected:
        caret = next((i for i in range(len(columns) - 1, -1, -1) if columns[i]), None)
        if caret is not None and columns[caret] == mask:
            columns = columns[:caret] + (0,) + columns[caret + 1:]
    last = max((i for i, col in enumerate(columns) if col), default=-1)
    first = next((i for i, col in enumerate(columns) if col), None)
    if first is None:
        return frozenset()
    alphabet = string.ascii_uppercase + string.digits + r':\.-_~' if path else string.printable[:95]
    patterns = {char: tuple(col & mask for col in font()[char])
                for char in alphabet}

    overflow = []

    @lru_cache(maxsize=None)
    def decode(at):
        if at > last:
            return ('',)
        results = set()
        for char, pattern in patterns.items():
            end = at + len(pattern)
            if columns[at:end] == pattern:
                results.update(char + rest for rest in decode(end))
            elif clip_tail and end > last + 1 and at <= last and left + last == clip_tail:
                # a clipped glyph has ink in the control's last visible column
                visible = columns[at:last + 1]
                if (len(visible) >= 3 and visible == pattern[:len(visible)]
                        and any(pattern[len(visible):])):
                    results.add(char)
            if len(results) > (8 if clip_tail else 1):
                overflow.append(at)  # too many readings: fail closed below
                break
        return tuple(results)

    found = frozenset(value for at in range(max(0, first - 2), first + 1)
                      for value in decode(at) if value and not value.startswith(' '))
    return frozenset() if overflow else found
