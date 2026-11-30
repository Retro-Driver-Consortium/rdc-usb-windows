"""Set ThisUpdate in an unsigned MakeCat catalog without changing its layout."""

import argparse
from datetime import date
from pathlib import Path
import re


def fields(data, start, end):
    result = []
    while start < end:
        if end - start < 2:
            raise ValueError("truncated catalog DER header")
        tag, size = data[start:start + 2]
        start += 2
        if size & 0x80:
            count = size & 0x7f
            if not 0 < count <= 4 or start + count > end:
                raise ValueError("invalid catalog DER length")
            size = int.from_bytes(data[start:start + count], "big")
            start += count
        if start + size > end:
            raise ValueError("truncated catalog DER field")
        result.append((tag, start, start + size))
        start += size
    return result


def stamp_catalog(data, day):
    # See boot-package.py's deterministic_catalog for the same unsigned
    # envelope. Our CDF adds CATATTR1 (OSAttr), which MakeCat appends as a
    # sixth CTL field, the context-specific [0] extensions (0xa0).
    def expect(bounds, tags):
        actual = fields(data, *bounds)
        if [tag for tag, _, _ in actual] != tags:
            raise ValueError("unexpected unsigned catalog layout")
        return [(start, end) for _, start, end in actual]

    top, = expect((0, len(data)), [0x30])
    oid, content = expect(top, [0x06, 0xa0])
    if data[slice(*oid)] != bytes.fromhex("2a864886f70d010702"):
        raise ValueError("invalid catalog envelope")
    message, = expect(content, [0x30])
    _, algorithms, inner, signers = expect(message, [0x02, 0x31, 0x30, 0x31])
    if algorithms[0] != algorithms[1] or signers[0] != signers[1]:
        raise ValueError("catalog already signed")
    oid, content = expect(inner, [0x06, 0xa0])
    if data[slice(*oid)] != bytes.fromhex("2b0601040182370a01"):
        raise ValueError("invalid catalog content type")
    ctl, = expect(content, [0x30])
    _, identity, issued, _, _, extensions = expect(ctl, [0x30, 0x04, 0x17, 0x30, 0x30, 0xa0])
    expect(extensions, [0x30])
    if identity[1] - identity[0] != 16 or not re.fullmatch(rb"[0-9]{12}Z", data[slice(*issued)]):
        raise ValueError("invalid catalog CTL metadata")
    if not 1950 <= day.year <= 2049:
        raise ValueError("release date is outside the CTL UTCTime range (1950 through 2049)")
    instant = f"{day.year % 100:02d}{day.month:02d}{day.day:02d}000000Z".encode("ascii")
    return data[:issued[0]] + instant + data[issued[1]:]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catalog", type=Path)
    parser.add_argument("day", type=date.fromisoformat)
    args = parser.parse_args()
    try:
        stamped = stamp_catalog(args.catalog.read_bytes(), args.day)
        args.catalog.write_bytes(stamped)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"{args.catalog}: {exc}\n")


if __name__ == "__main__":
    main()
