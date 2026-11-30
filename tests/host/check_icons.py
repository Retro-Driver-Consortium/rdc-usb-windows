"""Check generated Tree and Setup ICOs against the tracked pixel map."""
import argparse
from pathlib import Path
import re
import struct
import subprocess
import tempfile


SIZES = (16, 32, 48)
DEPTHS = (4, 32)
MARKS = {'rdcutree.ico': 0x00ff00, 'rdcutree-f.ico': 0xff0000}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_map(path):
    images = {}
    for line in path.read_text(encoding='ascii').splitlines():
        section = re.fullmatch(r'; (\d+) x \1', line)
        if section:
            size = int(section[1])
            require(size not in images, 'duplicate pixel map size: %d' % size)
            images[size] = []
        elif line and not line.startswith(';'):
            images[size].append(line)
    require(set(images) == set(SIZES), 'pixel map sizes')
    for size, rows in images.items():
        require(len(rows) == size and all(len(row) == size for row in rows),
                '%d-pixel map dimensions' % size)
    return images


def stride(size, depth):
    return ((size * depth + 31) // 32) * 4


def read_icon(path, mark, pixel_map):
    data = path.read_bytes()
    require(len(data) >= 6, path.name + ': truncated ICO header')
    reserved, kind, count = struct.unpack_from('<3H', data)
    expected = {(size, depth) for size in SIZES for depth in DEPTHS}
    offset = 6 + count * 16
    require((reserved, kind, count) == (0, 1, len(expected)) and offset <= len(data),
            path.name + ': ICO header or directory')

    colours = (0x000000, 0x808080, 0x00ffff, 0x0000ff, 0xffffff, mark)
    symbols = '#gcbWm'
    rgb = {symbol: tuple(colour.to_bytes(3, 'big'))
           for symbol, colour in zip(symbols, colours)}
    images = {}
    for index in range(count):
        size, height, colours_in_entry, reserved, planes, depth, length, start = (
            struct.unpack_from('<4B2H2I', data, 6 + index * 16))
        key = (size, depth)
        label = '%s %dpx %d-bit' % (path.name, size, depth)
        require(key in expected and key not in images, label + ': image size or depth')
        palette_len = 16 if depth == 4 else 0
        require((height, colours_in_entry, reserved, planes) == (size, palette_len, 0, 1),
                label + ': directory entry')

        xor_stride, and_stride = stride(size, depth), stride(size, 1)
        xor_start = start + 40 + palette_len * 4
        and_start = xor_start + xor_stride * size
        end = and_start + and_stride * size
        require(start == offset and start + length == end and end <= len(data),
                label + ': image offset or length')
        offset = end
        header = struct.unpack_from('<IiiHHIIiiII', data, start)
        require((header[:6], header[9]) == ((40, size, 2 * size, 1, depth, 0), palette_len),
                label + ': DIB header')
        if depth == 4:
            palette = struct.unpack_from('<16I', data, start + 40)
            require(palette == colours + (0,) * 10, label + ': 16-colour palette')

        rows = []
        for y, source_row in enumerate(pixel_map[size]):
            row = size - 1 - y
            xor = xor_start + row * xor_stride
            mask = and_start + row * and_stride
            pixels = []
            for x, symbol in enumerate(source_row):
                pixel = '%s (%d,%d)' % (label, x, y)
                transparent = symbol == '.'
                masked = bool(data[mask + x // 8] & (0x80 >> (x % 8)))
                require(masked == transparent, pixel + ': AND mask')
                want_rgb = (0, 0, 0) if transparent else rgb[symbol]
                want_alpha = 0 if transparent else 255
                if depth == 4:
                    entry = (data[xor + x // 2] >> (4 if x % 2 == 0 else 0)) & 15
                    require(entry == (0 if transparent else symbols.index(symbol)),
                            pixel + ': XOR palette index')
                    actual_rgb = tuple(palette[entry].to_bytes(3, 'big'))
                    actual_alpha = 0 if masked else 255
                else:
                    blue, green, red, actual_alpha = data[xor + 4*x:xor + 4*x + 4]
                    actual_rgb = (red, green, blue)
                require(actual_alpha == want_alpha, pixel + ': alpha')
                require(actual_rgb == want_rgb, pixel + ': XOR colour')
                pixels.append((*actual_rgb, actual_alpha))
            rows.append(pixels)
        # Sample the artwork at fixed positions independent of the pixel map.
        scale = size // 16
        require(rows[6 * scale][8 * scale][:3] == (0, 0, 255), label + ': device box is blue')
        require(rows[1 * scale][10 * scale][:3] == (0, 255, 255), label + ': root is cyan')
        require(rows[7 * scale][2 * scale][:3] == rgb['m'], label + ': mark colour')
        images[key] = rows
    require(offset == len(data), path.name + ': trailing data')
    return images


def check_icons(root):
    scripts = root / 'scripts'
    pixel_map = read_map(scripts / 'icons' / 'tree-icons.txt')
    with tempfile.TemporaryDirectory(prefix='rdcu-icons-') as temp:
        subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass',
                        '-File', str(scripts / 'make-icons.ps1'), '-OutDir', temp],
                       check=True)
        return {name: read_icon(Path(temp) / name, colour, pixel_map)
                for name, colour in MARKS.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path, nargs='?', default=Path(__file__).resolve().parents[2])
    args = parser.parse_args()
    images = check_icons(args.root.resolve())
    for name, frames in images.items():
        for size, depth in frames:
            print('PASS %s %dpx %d-bit' % (name, size, depth))
    print('%d generated icon images checked, 0 failures' % sum(map(len, images.values())))


if __name__ == '__main__':
    main()
