"""Compare a retained 9x INF with the installer's flat media copy."""
import re

SPACE = b" \t\r\n"
LINE_CHARS = 1024


def absolute_folder(path):
    if not re.fullmatch(rb'[A-Za-z]:\\[^/:;"<>|?*%\x00-\x1f]*', path):
        return False
    return len(path) == 3 or all(
        part and not part.endswith((b".", b" ")) for part in path[3:].split(b"\\"))


def disk_fields(row):
    quoted = False
    value = False
    commas = 0
    first = 0
    for end, char in enumerate(row):
        if char == ord('"'):
            quoted = not quoted
        if not value:
            if not quoted and char in b";\n":
                raise ValueError("missing disk row assignment")
            if not quoted and char == ord("="):
                value = True
        elif char in b"\r\n" or (not quoted and char == ord(";")):
            break
        elif not quoted and char == ord(","):
            commas += 1
            if commas == 3:
                first = end + 1
            if commas == 4:
                break
    else:
        end = len(row)
    if not value or quoted:
        raise ValueError("invalid disk row")
    return first if commas >= 3 else end, end, max(0, 3 - commas)


def projected_matches(original, installed, folder):
    """Mirror inst_9x_inf_media, comparing only the Windows path without case."""
    if b"\0" in original or not absolute_folder(folder):
        return False
    disks = False
    source = original.split(b"\n")
    cached = installed.split(b"\n")
    if len(source) != len(cached):
        return False
    for row, got in zip(source, cached):
        # inst_raw_line ignores comments outside quotes, then trims.
        plain = re.match(rb'(?:[^";]|"[^"]*(?:"|$))*', row)[0][:LINE_CHARS - 1].strip(SPACE)
        header = re.match(rb"\[([^]]*)\]", plain)
        if header:
            disks = header[1].strip(SPACE).lower() == b"sourcedisksnames"
        if header or not disks or not plain:
            if got != row:
                return False
            continue
        try:
            first, last, commas = disk_fields(row)
        except ValueError:
            return False
        if last - first >= LINE_CHARS:
            return False
        raw = row[first:last].strip(SPACE)
        if len(raw) >= 2 and raw.startswith(b'"') and raw.endswith(b'"'):
            raw = raw[1:-1]
        if not commas and raw.lower() == folder.lower():
            if got != row:
                return False
            continue
        if any(token in raw for token in (b":", b"..", b"%", b'"')):
            return False
        part = raw.lstrip(b"\\/")
        path = folder.rstrip(b"\\") + b"\\" + part if part else folder
        if len(path) >= LINE_CHARS:
            return False
        prefix = row[:first] + b"," * commas + b'"'
        suffix = b'"' + row[last:]
        if (not got.startswith(prefix) or not got.endswith(suffix) or
                got[len(prefix):-len(suffix)].lower() != path.lower()):
            return False
    return True
