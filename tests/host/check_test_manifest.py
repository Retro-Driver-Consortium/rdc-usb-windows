"""Read a host test's embedded process manifest without loading its image."""

import struct
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts" / "gap"))
from pe import Pe, PeError


def embedded_manifest(image):
    directory = 0x80000000
    if len(image.dirs) <= 2 or not all(image.dirs[2]):
        raise PeError("no resource directory")
    rva, size = image.dirs[2]
    base = image.rva2off(rva)
    if (base is None or base + size > len(image.data) or
            image.rva2off(rva + size - 1) != base + size - 1):
        raise PeError("resource directory outside the image")

    def read(fmt, offset):
        if offset + struct.calcsize(fmt) > size:
            raise PeError("resource entry outside the directory")
        return struct.unpack_from(fmt, image.data, base + offset)

    def entries(offset):
        named, ids = read("<HH", offset + 12)
        return [read("<II", offset + 16 + index * 8)
                for index in range(named + ids)]

    offset = 0
    for resource_id in (24, 1):  # RT_MANIFEST, CREATEPROCESS_MANIFEST_RESOURCE_ID
        matches = [value for key, value in entries(offset) if key == resource_id]
        if len(matches) != 1 or not matches[0] & directory:
            raise PeError("expected one embedded process manifest (type 24, id 1)")
        offset = matches[0] & ~directory

    languages = entries(offset)
    if len(languages) != 1 or languages[0][0] > 0xFFFF or languages[0][1] & directory:
        raise PeError("expected one process manifest language")
    data_rva, length = read("<II", languages[0][1])
    offset = data_rva - rva
    if offset < 0 or length == 0 or offset + length > size:
        raise PeError("manifest data outside the resource directory")
    return image.data[base + offset:base + offset + length]


def check(path):
    root = ET.fromstring(embedded_manifest(Pe(path)))
    if (root.tag != "{urn:schemas-microsoft-com:asm.v1}assembly" or
            root.get("manifestVersion") != "1.0"):
        raise PeError("invalid assembly element")
    ns = {"v3": "urn:schemas-microsoft-com:asm.v3"}
    levels = root.findall(
        "v3:trustInfo/v3:security/v3:requestedPrivileges/v3:requestedExecutionLevel", ns)
    if len(levels) != 1 or levels[0].attrib != {"level": "asInvoker", "uiAccess": "false"}:
        raise PeError("manifest must request asInvoker with uiAccess disabled")


if __name__ == "__main__":
    try:
        check(sys.argv[1])
    except (OSError, PeError, struct.error, ET.ParseError) as error:
        print(error)
        sys.exit(1)
