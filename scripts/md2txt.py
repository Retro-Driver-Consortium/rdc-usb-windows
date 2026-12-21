"""Render the two release settings pages as a single plain-text reference."""

import argparse
from pathlib import Path
import re
from textwrap import wrap

WIDTH = 76
SOURCES = ("docs/using/settings.md", "docs/using/settings-ehci.md")
DOWNLOAD = Path("docs/using/settings-download.txt")
SETTING_NAME = re.compile(r"\bRdcUsb[A-Za-z0-9_]+\b")
TITLE = "RDC USB settings reference"
INTRO = ("Every registry setting the RDC USB drivers read, where it is, "
         "its range and default, and what it does.")
HEADING = re.compile(r"(#{1,6})[ \t]+(.+?)(?:[ \t]+#+)?[ \t]*$")
LIST_ITEM = re.compile(r"([ \t]*)([-+*]|\d+[.)])[ \t]+(.+)")
BLOCK_MARKER = re.compile(r"<!--[\s\S]*?(?:-->|\Z)|^[ \t]*(?P<fence>`{3,}|~{3,})[^\n]*",
                          re.MULTILINE)
INLINE = re.compile(
    r"(?P<code>`[^`]+`)|"
    r"\[(?P<link>[^]\n]+)\]\((?:[^()\n]|\([^()\n]*\))*\)|"
    r"(?P<emphasis>\*{1,3})(?=\S)(?P<words>.+?)(?<=\S)(?P=emphasis)"
)


# Keep the shared source patterns and LICENSE-docs.md allowance in step with release-cut.py.
SOURCE_POINTER = re.compile(r"(?<![\w.-])(?:docs|src)[\\/](?:[\w.-]+[\\/])*[\w.-]*|"
                            r"[\w.-]+\.md(?![\w-]|\.\w)|\bdesign(?:[ \t]+|[ \t]*\n[ \t]*)records?\b|\broadmap\b",
                            re.IGNORECASE)


def plain(text):
    def replace(match):
        if match["code"] is not None:
            return match["code"][1:-1]
        return plain(match["link"] if match["link"] is not None else match["words"])

    return INLINE.sub(replace, text)


def wrapped(text, first="", rest=""):
    words = text.split()
    lines = []
    if first and words and len(first) + len(words[0]) > WIDTH:
        lines.append(first.rstrip())
        first = rest
    return lines + wrap(" ".join(words), WIDTH, initial_indent=first, subsequent_indent=rest,
                        break_long_words=False, break_on_hyphens=False)


def heading(title, mark):
    lines = wrapped(title)
    return lines + [mark * min(WIDTH, max(map(len, lines), default=0))]


def cells(line):
    return [cell.strip().replace(r"\|", "|")
            for cell in re.split(r"(?<!\\)\|", line.strip()[1:-1])]


def table_header(lines, index):
    if index + 1 >= len(lines) or not all(line.strip().startswith("|") and line.strip().endswith("|")
                                          for line in lines[index:index + 2]):
        return None
    headers, divider = map(cells, lines[index:index + 2])
    if len(headers) == len(divider) and all(re.fullmatch(r":?-+:?", cell) for cell in divider):
        return headers
    return None


def read_source(path):
    data = path.read_bytes()
    try:
        text = data.decode("ascii")
    except UnicodeDecodeError as error:
        line = data.count(b"\n", 0, error.start) + 1
        raise ValueError(f"{path}:{line}: byte 0x{data[error.start]:02X} is not ASCII") from None
    return text.replace("\r\n", "\n")


def blocks(text, path):
    # Keep fenced code verbatim, including text that looks like an HTML comment.
    pending = []

    def located_prose():
        origins = []
        at_line_start = True
        for first, last in pending:
            number = text.count("\n", 0, first) + 1
            for line in text[first:last].splitlines(keepends=True):
                if at_line_start:
                    origins.append(number)
                at_line_start = line.endswith("\n")
                number += 1
        lines = "".join(text[first:last] for first, last in pending).splitlines()
        for indexes, block in prose_blocks(lines):
            yield [origins[index] for index in indexes], block

    start = 0
    while marker := BLOCK_MARKER.search(text, start):
        fence = marker["fence"]
        if fence is None:
            if not marker[0].endswith("-->"):
                line = text.count("\n", 0, marker.start()) + 1
                raise ValueError(f"{path}:{line}: unclosed HTML comment")
            line_start = text.rfind("\n", 0, marker.start()) + 1
            line_end = text.find("\n", marker.end())
            if line_end == -1:
                line_end = len(text)
            if (line_start >= start and not text[line_start:marker.start()].strip()
                    and not text[marker.end():line_end].strip()):
                pending.append((start, line_start))
                start = line_end + 1
            else:
                pending.append((start, marker.start()))
                start = marker.end()
            continue
        pending.append((start, marker.start()))
        start = marker.end()
        yield from located_prose()
        pending.clear()
        close = re.compile(rf"^[ \t]*{fence[0]}{{{len(fence)},}}[ \t]*$", re.MULTILINE)
        start += 1  # Skip the newline after the opening fence.
        end = close.search(text, start)
        code = text[start:end.start() if end else len(text)]
        block = ["    " + line if line else "" for line in code.splitlines()]
        first = text.count("\n", 0, start) + 1
        yield range(first, first + len(block)), block
        start = end.end() if end else len(text)
    pending.append((start, len(text)))
    yield from located_prose()


def prose_blocks(lines):
    index = 0
    while index < len(lines):
        first = index
        line = lines[index]
        index += 1
        if not line.strip():
            continue
        title = HEADING.fullmatch(line)
        if title:
            block = heading(plain(title[2]), "=" if len(title[1]) == 1 else "-")
            yield [first] * len(block), block
            continue
        headers = table_header(lines, index - 1)
        if headers:
            index += 1  # The divider carries no information once the fields have labels.
            while index < len(lines) and lines[index].strip().startswith("|") and lines[index].strip().endswith("|"):
                row = cells(lines[index])
                if len(row) != len(headers):
                    raise ValueError(f"Table row has {len(row)} cells, expected {len(headers)}: {row[0]}")
                block = wrapped(plain(row[0]))
                for label, value in zip(headers[1:], row[1:]):
                    prefix = f"  {plain(label)}: "
                    block.extend(wrapped(plain(value), prefix, " " * len(prefix)) or [prefix.rstrip()])
                yield [index] * len(block), block
                index += 1
            continue

        block = []
        indexes = []
        item_index = first
        while item := LIST_ITEM.fullmatch(line):
            indent, marker, body = item.groups()
            prefix = f"{indent.expandtabs(4)}{marker} "
            continuation = " " * len(prefix)
            while index < len(lines):
                next_index = index
                while next_index < len(lines) and not lines[next_index].strip():
                    next_index += 1
                if next_index == len(lines):
                    break
                next_line = lines[next_index]
                if not next_line.expandtabs(4).startswith(continuation) or LIST_ITEM.fullmatch(next_line):
                    break
                if next_index != index:
                    rendered_paragraph = wrapped(plain(body), prefix, continuation)
                    block.extend(rendered_paragraph + [""])
                    indexes.extend([item_index] * (len(rendered_paragraph) + 1))
                    prefix = continuation
                    item_index = next_index
                    body = next_line.strip()
                else:
                    body += " " + next_line.strip()
                index = next_index + 1
            rendered_item = wrapped(plain(body), prefix, continuation)
            block.extend(rendered_item)
            indexes.extend([item_index] * len(rendered_item))
            if index == len(lines):
                break
            line = lines[index]
            if LIST_ITEM.fullmatch(line):
                item_index = index
                index += 1
        if block:
            yield indexes, block
            continue

        paragraph = [line.strip()]
        while index < len(lines) and lines[index].strip():
            line = lines[index]
            if HEADING.fullmatch(line) or LIST_ITEM.fullmatch(line) or table_header(lines, index):
                break
            paragraph.append(line.strip())
            index += 1
        block = wrapped(plain(" ".join(paragraph)))
        yield [first] * len(block), block


def render(root):
    sections = [(Path(__file__).name, [1] * len(block), block)
                for block in (heading(TITLE, "="), wrapped(INTRO))]
    for source in SOURCES:
        if source != SOURCES[0]:
            sections.append((source, [1], ["=" * WIDTH]))
        path = root / source
        page = list(blocks(read_source(path), path))
        if not page or not page[0][1] or set(page[0][1][-1]) != {"="}:
            raise ValueError(f"{source}: expected an H1 heading at the start")
        sections.extend((source, number, block) for number, block in page)
    rendered = []
    for source, origins, block in sections:
        section = "\n".join(block)
        for match in SOURCE_POINTER.finditer(section):
            if match[0] != "LICENSE-docs.md":
                number = origins[section.count("\n", 0, match.start())]
                reference = " ".join(match[0].rstrip(".").split())
                raise ValueError(f"{source}:{number}: rendered text names source reference {reference}")
        rendered.append(section)
    text = "\n\n".join(rendered) + "\n"
    return text.replace("\n", "\r\n").encode("ascii")


def check_download(root):
    try:
        data = (root / DOWNLOAD).read_bytes()
    except FileNotFoundError:
        raise ValueError(f"{DOWNLOAD.name}: file is missing") from None
    except OSError as error:
        raise ValueError(f"{DOWNLOAD.name}: {error}") from None
    if not data:
        raise ValueError(f"{DOWNLOAD.name}: file is empty")
    if not data.isascii():
        raise ValueError(f"{DOWNLOAD.name}: file must use ASCII")
    if re.search(rb"[\x00-\x09\x0b\x0c\x0e-\x1f\x7f]", data):
        raise ValueError(f"{DOWNLOAD.name}: file contains a control byte")

    text = data.decode("ascii").replace("\r\n", "\n")
    if not data.endswith(b"\r\n") or re.search(rb"(?<!\r)\n|\r(?!\n)", data):
        raise ValueError(f"{DOWNLOAD.name}: every line must end with CRLF")
    if match := SOURCE_POINTER.search(text):
        reference = " ".join(match[0].rstrip(".").split())
        raise ValueError(f"{DOWNLOAD.name}: names source reference {reference}")

    # Count all occurrences in the raw Markdown of both pages, including comments.
    expected = {name for source in SOURCES for name in SETTING_NAME.findall(read_source(root / source))}
    actual = set(SETTING_NAME.findall(text))
    problems = []
    for label, names in (("missing names", expected - actual), ("extra names", actual - expected)):
        if names:
            problems.append(f"{DOWNLOAD.name}: {label}: {', '.join(sorted(names))}")
    if problems:
        raise ValueError("\n".join(problems))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path, help="Output path relative to --root")
    parser.add_argument("--check", action="store_true", help="Check the existing file without writing it")
    args = parser.parse_args()
    output = args.root / args.out
    try:
        data = render(args.root)
        if not args.check:
            output.write_bytes(data)
        elif not output.is_file() or output.read_bytes() != data:
            parser.exit(1, f"{output}: missing or differs from generated settings text\n")
        else:
            print("OK: settings.txt is current", flush=True)
            check_download(args.root)
            print("OK: settings-download.txt names every setting")
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
