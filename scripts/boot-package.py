"""The BOOT inventory, media checks and catalog assembly (record 0002, 9.8)."""

import argparse
from contextlib import contextmanager
import ctypes as c
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import struct
import subprocess
import sys
import time
import uuid


SCRIPTS = Path(__file__).resolve().parent


def load(name):
    spec = importlib.util.spec_from_file_location(name, SCRIPTS / (name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


nt = load("check-ntboot")
f6 = load("check-f6-oem")
NT = ("NT4", "NT35", "NT31")
NT_XHCI = ("NT4X", "NT35X", "NT31X")
NT_SETUP = NT + NT_XHCI
NT_CONVERT = "CONVERT/NT"
NT_INVENTORY = "IMAGES/NTSETUP.TXT"
FLOPPY_CLUSTERS = 2847
FAMILIES = {
    "X86": ("RDCU2K.IMG", "RDCUXP.IMG", "RDCU2003.IMG"),
    "X64": ("RDCUX64.IMG",),
    "NT4": ("RDCUNT4.IMG",),
    "NT35": ("RDCUNT35.IMG",),
    "NT31": ("RDCUNT31.IMG",),
    "NT4X": ("RDCUNT4X.IMG",),
    "NT35X": ("RDCUN35X.IMG",),
    "NT31X": ("RDCUN31X.IMG",),
}
CD = ("USBD.SY_", "HIDCLASS.SY_", "HIDPARSE.SY_", "USBSTOR.SY_")
FRONTENDS = {
    "CONVERT/RDCUBOOT.EXE": "x86",
    "CONVERT/X86/RDCUBOOT.EXE": "x86",
    "CONVERT/X64/RDCUBOOT.EXE": "amd64",
    "W9X/SETUP.EXE": "x86",
}
INPUTS = ("README.TXT", "W9X/RDCUMSBV.VXD", *FRONTENDS)
W9X_INF = "W9X/RDCUMSBV.INF"
W9X_INF_SOURCE = "src/vxd/msbv/RDCUMSBV.INF"
SHORT = re.compile(r"[A-Z0-9_-]{1,8}(?:\.[A-Z0-9_-]{1,3})?\Z")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write_text(path, text):
    path.write_bytes(text.encode("ascii").replace(b"\n", b"\r\n"))


def linked(path):
    info = path.lstat()
    return path.is_symlink() or bool(getattr(info, "st_file_attributes", 0) & 0x400)


def copy(source, target):
    require(source.is_file() and not linked(source), f"missing or linked BOOT input: {source}")
    before = digest(source)
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)
    require(digest(target) == before == digest(source), f"BOOT input changed: {source}")


@contextmanager
def private_dir(parent):
    folder = parent / ("boot-" + uuid.uuid4().hex)
    folder.mkdir()
    try:
        yield folder
    finally:
        shutil.rmtree(folder)


def media_names(family, mode="ready"):
    if family in NT_SETUP:
        names = ["TXTSETUP.OEM", "RDCUBOOT.SYS", "WDMHOST.SYS", "RDCUBOOT.TAG", "RDCUBOOT.CAT"]
        if mode == "local":
            names.append("RDCUDISK.SYS")
    else:
        names = ["TXTSETUP.OEM", "RDCUXHCI.SYS", "RDCUXHCI.INF", "RDCUXHCI.CAT"]
        if family == "X86":
            names.append("RDCUHLPR.SYS")
        if mode == "local":
            require(family == "X86", "full CD-dependent media require X86")
            names.extend(CD)
    return sorted(names)


def setup_payload(family):
    controller = "rdcuxhci.sys" if family in NT_XHCI else "rdcuehci.sys"
    return (controller, "rdcuhdu.sys", "hidclass.sys", "rdcumsc.sys")


def media_clusters(folder, family):
    require(folder.is_dir() and not linked(folder), f"missing or linked Setup folder: {folder}")
    clusters = 0
    for name in media_names(family):
        path = folder / name
        require(path.is_file() and not linked(path), f"missing or linked Setup file: {path}")
        clusters += (path.stat().st_size + 511) // 512
    return clusters


def setup_families(native_only):
    return ("X86", "X64") if native_only else FAMILIES


def image_plan(boot, native_only=False):
    for family in setup_families(native_only):
        images = FAMILIES[family]
        fits = True
        if family in NT_SETUP:
            folder = boot / "SETUP-NT" / family
            clusters = media_clusters(folder, family)
            fits = clusters <= FLOPPY_CLUSTERS
            require(fits or family in NT_XHCI,
                    f"{family}: EHCI image needs {clusters} of {FLOPPY_CLUSTERS} FAT12 clusters")
        for image in images:
            yield family, image, fits


def nt_inventory(plan, flavour, native_only=False):
    lines = [f"NT Setup floppy inventory ({flavour})"]
    for family, image, fits in plan:
        if native_only or family in NT_SETUP:
            status = "present" if fits else "left out: does not fit 1.44 MB"
            lines.append(f"{family} {image} {status}")
    return "\n".join(lines) + "\n"


def inventory(boot, native_only=False):
    paths = {*INPUTS, W9X_INF, "CONVERT/SOURCES.TXT", NT_INVENTORY}
    if not native_only:
        paths.update(f"{NT_CONVERT}/{name}" for name in media_names("NT4"))
    for family in setup_families(native_only):
        paths.update(f"SETUP-NT/{family}/{name}" for name in media_names(family))
    paths.update(f"IMAGES/{image}" for _, image, fits in image_plan(boot, native_only) if fits)
    return sorted(paths)


def exact_tree(root, wanted):
    require(root.is_dir() and not linked(root), f"missing or linked BOOT folder: {root}")
    dirs = {str(parent) for name in wanted for parent in Path(name).parents if str(parent) != "."}
    dirs = {name.replace("\\", "/") for name in dirs}
    seen = set()
    files = set()
    for parent, children, names in os.walk(root):
        for name in children + names:
            item = Path(parent) / name
            rel = item.relative_to(root).as_posix()
            require(rel.upper() not in seen, f"BOOT case collision: {rel}")
            seen.add(rel.upper())
            require(SHORT.fullmatch(name), f"BOOT name must be uppercase 8.3: {rel}")
            require(not linked(item), f"linked BOOT entry: {rel}")
            if name in names:
                require(item.is_file(), f"BOOT entry is not a file: {rel}")
                files.add(rel)
            else:
                require(rel in dirs, f"extra BOOT directory: {rel}")
    difference = sorted(files.symmetric_difference(wanted))
    require(not difference, "BOOT inventory differs: " + ", ".join(difference))


def parse_oem(text):
    sections = {}
    current = None
    for line in text.splitlines():
        line = f6.strip_comment(line)
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            current = line[1:-1].strip().lower()
            require(current not in sections, f"duplicate OEM section [{current}]")
            sections[current] = []
        else:
            require(current is not None and "=" in line, f"invalid OEM row: {line}")
            key, value = line.split("=", 1)
            sections[current].append((key.strip().lower(), value.strip()))
    return sections


def oem_fields(value):
    return tuple(field.strip().strip('"').lower() for field in value.split(","))


def check_f6_oem(text, family, local=False, catalog=True):
    s = parse_oem(text)
    default = "rdcuxw2k" if local else "rdcuxhci"
    options = ["rdcuxhci", "rdcuxw2k"] if local else ["rdcuxhci"]
    require(s.get("defaults") == [("scsi", default)] or
            s.get("defaults") == [("scsi", default.upper())], "incorrect F6 default")
    require(sorted(key for key, _ in s.get("scsi", [])) == options, "incorrect F6 options")
    disks = dict(s.get("disks", []))
    require(sorted(key for key, _ in s.get("disks", [])) == (["d1", "d2"] if local else ["d1"]),
            "incorrect F6 disks")
    require(oem_fields(disks["d1"])[-2:] == ("\\rdcuxhci.sys", "\\"), "incorrect d1 tag")
    if local:
        require(oem_fields(disks["d2"])[-2:] == ("\\usbd.sy_", "\\"), "incorrect d2 tag")
    for key in s:
        if key.startswith(("files.scsi.", "hardwareids.scsi.")):
            require(key.rsplit(".", 1)[1] in options, f"unexpected F6 section {key}")
        if key.startswith("config."):
            require(local and key in ("config.usbd", "config.hidclass", "config.hidparse"),
                    f"unexpected F6 section {key}")
    for option in options:
        rows = [("driver", ("d1", "rdcuxhci.sys", "rdcuxhci"))]
        full = option == "rdcuxw2k"
        if family == "X86":
            rows.append(("driver", ("d1", "rdcuhlpr.sys", "rdcuhlpr")) if full else
                        ("dll", ("d1", "rdcuhlpr.sys")))
        rows.append(("inf", ("d1", "rdcuxhci.inf")))
        if catalog:
            rows.append(("catalog", ("d1", "rdcuxhci.cat")))
        if full:
            for sysname in ("usbd", "hidclass", "hidparse", "usbstor"):
                rows.append(("driver", ("d2", sysname + ".sys", sysname)))
        actual = [(key, oem_fields(value)) for key, value in s.get("files.scsi." + option, [])]
        require(actual == rows, f"incorrect F6 file rows or catalog placement for {option}")
    if local:
        for sysname in ("usbd", "hidclass", "hidparse"):
            require(s.get("config." + sysname) == [("value", f6.CONFIG_START.split("=", 1)[1].strip())],
                    f"incorrect full X86 configuration for {sysname}")


def make_oem(template, family, local=False):
    source = template.read_text(encoding="ascii")
    is_full = family == "X86"
    check_f6_oem(source, family, is_full, catalog=False)
    lines = []
    for section, rows in parse_oem(source).items():
        if is_full and not local and (section.endswith(".rdcuxw2k") or section.startswith("config.")):
            continue
        lines.append(f"[{section}]")
        for key, value in rows:
            if is_full and not local:
                if (section, key) in (("disks", "d2"), ("scsi", "rdcuxw2k")):
                    continue
                if section == "defaults":
                    value = "RDCUXHCI"
            lines.append(f"{key} = {value}")
            if section.startswith("files.scsi.") and key == "inf":
                lines.append("catalog = d1, rdcuxhci.cat")
        lines.append("")
    text = "\n".join(lines)
    check_f6_oem(text, family, local)
    return text


def inf_catalog(text, add=False):
    lines = text.splitlines()
    versions = [i for i, line in enumerate(lines) if f6.strip_comment(line).lower() == "[version]"]
    require(len(versions) == 1, "BOOT INF needs one [Version]")
    catalogs = [i for i, line in enumerate(lines) if re.match(r"\s*CatalogFile(?:\.[^=]+)?\s*=", line, re.I)]
    end = next((i for i in range(versions[0] + 1, len(lines)) if lines[i].lstrip().startswith("[")), len(lines))
    if add:
        require(all(versions[0] < i < end for i in catalogs), "catalog outside BOOT INF [Version]")
        lines = [line for i, line in enumerate(lines) if i not in catalogs]
        lines.insert(versions[0] + 1, "CatalogFile=RDCUXHCI.CAT")
        return "\n".join(lines) + "\n"
    require(len(catalogs) == 1 and versions[0] < catalogs[0] < end and
            f6.strip_comment(lines[catalogs[0]]).replace(" ", "").lower() == "catalogfile=rdcuxhci.cat",
            "BOOT INF needs CatalogFile=RDCUXHCI.CAT in [Version]")


def image_pe(path, arch, driver):
    p = nt.pe.Pe(path)
    x64 = arch == "amd64"
    subsystem = struct.unpack_from("<H", p.data, p.pe_off + 24 + 68)[0]
    require(p.machine == (0x8664 if x64 else 0x14c) and p.is_64() == x64 and
            (subsystem == 1 if driver else subsystem in (2, 3)) and p.sections and
            all(raw + size <= len(p.data) for _, _, _, raw, size in p.sections if size),
            f"{path.name}: wrong architecture or PE type for {arch}")
    return p


def imports(path, root, arch, driver):
    image = image_pe(path, arch, driver)
    allow = root / "scripts/imports" / f"{path.name.lower()}-{arch}.allow"
    allowed = nt.allowed_imports(allow.read_text(encoding="ascii"))
    bad = [f"{module}!{name}" for module, name in image.imports()
           if (module.lower(), name) not in allowed]
    require(not bad, f"{path.name}: imports outside {allow.name}: {', '.join(bad)}")
    return image


def host_check(path, root):
    # The release hash and notice hash must already have a provenance entry.
    provenance = (root / "docs/legal-provenance.md").read_text(encoding="ascii")
    pattern = (r"^\| BOOT WDMHOST \| https://[^ |]+/rdc-winwdm \| `[0-9a-f]{40}"
               r"` \| (?:`WDMHOST\.SYS`|WDMHOST\.SYS) \| `(?P<host_hash>[0-9a-f]{64})` \| "
               r"(?P<quote>`?)(?P<notice>[A-Za-z0-9._-]+)(?P=quote) \| `(?P<notice_hash>[0-9a-f]{64})` \|"
               r"(?: `[A-Za-z0-9.+-]+` \|)?$")
    pins = list(re.finditer(pattern, provenance, re.M))
    require(len(pins) == 1, "BOOT requires a pinned WDMHOST.SYS release and notice in legal-provenance.md")
    host_hash, notice, notice_hash = pins[0].group("host_hash", "notice", "notice_hash")
    require(digest(path) == host_hash, "WDMHOST.SYS differs from its pinned release")
    image = image_pe(path, "x86", True)
    require(nt.PROVIDER in image.data, "WDMHOST.SYS lacks the boot provider contract")
    csv = (root / "docs/gap-analysis/usbnt-exports.csv").read_text(encoding="ascii")
    names = "\n".join(f"{mod}!{name}" for mod, name in image.imports())
    faults = nt.check_allow(names, csv)
    require(not faults, "WDMHOST.SYS NT imports: " + "; ".join(faults))
    return notice, notice_hash


def own_pin(root, name):
    path = root / "src/wdm" / (name + ".commit")
    pins = [line for line in path.read_text(encoding="ascii").splitlines()
            if re.fullmatch(r"[0-9a-f]{40}", line)]
    require(len(pins) == 1, f"{path.name}: expected one full commit for the Windows Own build")
    return pins[0]


def own_check(folder, manifest, root):
    expected = {
        "format": "RDCU-OWN-1",
        "core": own_pin(root, "core"),
        "class": own_pin(root, "class"),
        "sha256": digest(folder / "RDCUMSBV.VXD"),
    }
    require(json.loads(manifest.read_text(encoding="ascii")) == expected,
            "stale or mismatched Windows Own build manifest")
    vxd_check(folder / "RDCUMSBV.VXD")


def vxd_check(path):
    data = path.read_bytes()
    off = struct.unpack_from("<I", data, 60)[0]
    require(data[:2] == b"MZ" and data[off:off + 2] == b"LE" and
            struct.unpack_from("<I", data, off + 0x74)[0] == 0 and
            b"RDCUMSBV" in data and b"_RDCUMSBV_DDB" in data, "invalid RDCUMSBV.VXD image")
    # The ownership resolver's diagnostic comes from the Windows Own
    # body in rdcumsbo.c. The core-free probe has the same DDB name.
    require(b"unknown edge\0" in data, "RDCUMSBV.VXD lacks the Windows Own body")


def fat_check(path, folder, names):
    data = path.read_bytes()
    require(len(data) == 1474560 and data[510:512] == b"\x55\xaa" and
            data[11:24] == bytes.fromhex("000201010002e000400bf00900") and
            struct.unpack_from("<HHII", data, 24) == (18, 2, 0, 0),
            f"{path.name}: wrong FAT12 geometry")
    fat = data[512:5120]
    require(fat == data[5120:9728] and fat[:3] == b"\xf0\xff\xff",
            f"{path.name}: invalid FAT copies")
    used = set()
    files = set()
    for off in range(9728, 16896, 32):
        entry = data[off:off + 32]
        if not any(entry):
            require(not any(data[off:16896]), f"{path.name}: entries after root terminator")
            break
        if off == 9728:
            require(entry[11] == 8 and entry[:11] == b"RDCU_F6    ", f"{path.name}: wrong label")
            continue
        require(entry[11] == 32, f"{path.name}: invalid FAT12 root entry")
        base, ext = entry[:8].decode("ascii").rstrip(), entry[8:11].decode("ascii").rstrip()
        name = base + ("." + ext if ext else "")
        require(name in names and name not in files, f"{path.name}: unexpected FAT12 file {name}")
        files.add(name)
        cluster, size = struct.unpack_from("<HI", entry, 26)
        payload = (folder / name).read_bytes()
        require(size == len(payload), f"{path.name}: size differs for {name}")
        if not size:
            require(cluster == 0, f"{path.name}: empty file has a cluster")
        for start in range(0, size, 512):
            require(2 <= cluster <= 2848 and cluster not in used, f"{path.name}: invalid FAT12 chain")
            used.add(cluster)
            pos = 16896 + (cluster - 2) * 512
            part = payload[start:start + 512]
            require(data[pos:pos + len(part)] == part, f"{path.name}: FAT12 bytes differ for {name}")
            index = cluster * 3 // 2
            cluster = (int.from_bytes(fat[index:index + 2], "little") >> (4 if cluster % 2 else 0)) & 0xfff
        if size:
            require(cluster == 0xfff, f"{path.name}: FAT12 chain has no end")
    require(files == set(names), f"{path.name}: incomplete FAT12 inventory")
    for cluster in range(2, 2849):
        if cluster not in used:
            index = cluster * 3 // 2
            value = (int.from_bytes(fat[index:index + 2], "little") >> (4 if cluster % 2 else 0)) & 0xfff
            require(not value, f"{path.name}: orphan FAT12 cluster")


class Blob(c.Structure):
    _fields_ = [("size", c.c_uint32), ("data", c.POINTER(c.c_ubyte))]


class Algorithm(c.Structure):
    _fields_ = [("oid", c.c_char_p), ("parameters", Blob)]


class Indirect(c.Structure):
    _fields_ = [("object", Algorithm), ("algorithm", Algorithm), ("digest", Blob)]


class Member(c.Structure):
    _fields_ = [("size", c.c_uint32), ("tag", c.c_wchar_p), ("name", c.c_wchar_p),
                ("subject", c.c_uint32 * 4), ("flags", c.c_uint32),
                ("indirect", c.POINTER(Indirect))]


class Attribute(c.Structure):
    _fields_ = [("size", c.c_uint32), ("name", c.c_wchar_p), ("flags", c.c_uint32),
                ("length", c.c_uint32), ("value", c.c_void_p)]


def windows_api(library, name, result, *args):
    api = getattr(c.WinDLL(library, use_last_error=True), name)
    api.argtypes = args
    api.restype = result
    return api


def catalog_members(path):
    handle, wide, number = c.c_void_p, c.c_wchar_p, c.c_uint32
    open_cat = windows_api("wintrust", "CryptCATOpen", handle, wide, number, handle, number, number)
    close_cat = windows_api("wintrust", "CryptCATClose", c.c_int, handle)
    enum = windows_api("wintrust", "CryptCATEnumerateMember", c.POINTER(Member), handle, c.POINTER(Member))
    attr = windows_api("wintrust", "CryptCATGetAttrInfo", c.POINTER(Attribute),
                       handle, c.POINTER(Member), wide)
    cat = open_cat(str(path), 4, None, 0, 0)
    require(cat and cat != handle(-1).value, f"{path.name}: invalid catalog")
    try:
        members = {}
        member = enum(cat, None)
        while member:
            record = member.contents
            indirect = record.indirect.contents
            require(indirect.algorithm.oid == b"1.3.14.3.2.26" and indirect.digest.size == 20,
                    f"{path.name}: unexpected catalog digest algorithm")
            tag = c.string_at(indirect.digest.data, 20).hex()
            require(tag == record.tag.lower(), f"{path.name}: catalog tag differs from digest")
            value = attr(cat, member, "RdcSha256")
            require(value and value.contents.length <= 512, f"{path.name}: missing catalog file attribute")
            binding = c.string_at(value.contents.value, value.contents.length).decode("utf-16-le").rstrip("\0")
            require(binding not in members, f"{path.name}: duplicate catalog member")
            members[binding] = tag
            member = enum(cat, member)
        return members
    finally:
        close_cat(cat)


def sip_hash(path):
    import msvcrt

    buf = (c.c_ubyte * 20)()
    size = c.c_uint32(len(buf))
    calc = windows_api("wintrust", "CryptCATAdminCalcHashFromFileHandle", c.c_int,
                       c.c_void_p, c.POINTER(c.c_uint32), c.c_void_p, c.c_uint32)
    with path.open("rb") as f:
        ok = calc(msvcrt.get_osfhandle(f.fileno()), c.byref(size), buf, 0)
        require(ok and size.value == len(buf),
                f"{path.name}: cannot hash catalog member (error {c.get_last_error()}, size {size.value})")
    return bytes(buf).hex()


def signer_count(path, embedded=False):
    handle, number = c.c_void_p, c.c_uint32
    query = windows_api("crypt32", "CryptQueryObject", c.c_int, number, c.c_wchar_p,
                        number, number, number, handle, handle, handle, handle,
                        c.POINTER(handle), handle)
    param = windows_api("crypt32", "CryptMsgGetParam", c.c_int, handle, number, number,
                        handle, c.POINTER(number))
    close = windows_api("crypt32", "CryptMsgClose", c.c_int, handle)
    msg = handle()
    require(query(1, str(path), 1 << (10 if embedded else 8), 2, 0, None, None, None, None, c.byref(msg), None),
            f"{path.name}: unreadable signing state")
    try:
        count, size = number(), number(4)
        require(param(msg, 5, 0, c.byref(count), c.byref(size)), f"{path.name}: unreadable signer count")
        return count.value
    finally:
        close(msg)


def catalog_name(family):
    return "RDCUBOOT.CAT" if family in NT_SETUP else "RDCUXHCI.CAT"


def catalog_bindings(folder, family, local=False):
    cat = catalog_name(family)
    # The full X86 catalog binds the local CD bytes too. Distributed media
    # always use the ready inventory (design record 0002, question 1993).
    return {name + ":" + digest(folder / name): sip_hash(folder / name)
            for name in media_names(family, "local" if local and family == "X86" else "ready")
            if name != cat}


def check_catalog(folder, family, local=False, signed=False):
    path = folder / catalog_name(family)
    require(catalog_members(path) == catalog_bindings(folder, family, local),
            f"{path}: incorrect catalog membership")
    require(bool(signer_count(path)) == signed, f"{path}: unexpected catalog signing state")
    print(f"{family}: catalog membership checked, {'signed' if signed else 'unsigned'}")


def der_fields(data, start, end):
    fields = []
    while start < end:
        tag, size = data[start:start + 2]
        start += 2
        if size & 0x80:
            count = size & 0x7f
            require(0 < count <= 4 and start + count <= end, "invalid catalog DER length")
            size = int.from_bytes(data[start:start + count], "big")
            start += count
        require(start + size <= end, "truncated catalog DER field")
        fields.append((tag, start, start + size))
        start += size
    return fields


def deterministic_catalog(data):
    # See stamp-catalog-date.py's stamp_catalog for the same unsigned
    # envelope. The BOOT CDF has no CATATTR1, so its CTL has five fields
    # and omits the context-specific [0] extensions (0xa0).
    # The builder supplies the SIP member records. Serialize its unsigned
    # CTL with stable ListIdentifier and ThisUpdate fields before signing
    # or hashing the final catalog. The PKCS#7 envelope must have no signers.
    def fields(bounds, tags):
        actual = der_fields(data, *bounds)
        require([tag for tag, _, _ in actual] == tags, "unexpected unsigned catalog layout")
        return [(start, end) for _, start, end in actual]

    top, = fields((0, len(data)), [0x30])
    oid, content = fields(top, [0x06, 0xa0])
    require(data[slice(*oid)] == bytes.fromhex("2a864886f70d010702"), "invalid catalog envelope")
    message, = fields(content, [0x30])
    _, algorithms, inner, signers = fields(message, [0x02, 0x31, 0x30, 0x31])
    require(algorithms[0] == algorithms[1] and signers[0] == signers[1], "catalog already signed")
    oid, content = fields(inner, [0x06, 0xa0])
    require(data[slice(*oid)] == bytes.fromhex("2b0601040182370a01"), "invalid catalog content type")
    ctl, = fields(content, [0x30])
    _, identity, issued, _, members = fields(ctl, [0x30, 0x04, 0x17, 0x30, 0x30])
    instant = time.strftime("%y%m%d%H%M%SZ", time.gmtime(0)).encode("ascii")
    require(identity[1] - identity[0] == 16 and issued[1] - issued[0] == len(instant),
            "invalid catalog CTL metadata")
    stable_id = hashlib.sha256(data[slice(*members)]).digest()[:16]
    return data[:identity[0]] + stable_id + data[identity[1]:issued[0]] + instant + data[issued[1]:]


def make_catalog(folder, family, makecat, local=False):
    cat = catalog_name(family)
    temporary_cat = folder / "RDCU.CAT"
    lines = ["[CatalogHeader]", "Name=RDCU.CAT", "PublicVersion=0x0000001",
             "EncodingType=0x00010001", "[CatalogFiles]"]
    for binding in catalog_bindings(folder, family, local):
        name = binding.split(":")[0]
        lines += [f"<HASH>{name}={name}", f"<HASH>{name}ATTR1=0x10010001:RdcSha256:{binding}"]
    definition = folder / "RDCU.CDF"
    require(not (folder / cat).exists(), f"{cat} already exists in staging")
    write_text(definition, "\n".join(lines) + "\n")
    try:
        subprocess.run([str(makecat), definition.name], cwd=folder, check=True)
        unsigned = deterministic_catalog(temporary_cat.read_bytes())
    finally:
        definition.unlink()
        if temporary_cat.exists():
            temporary_cat.unlink()
    (folder / cat).write_bytes(unsigned)
    check_catalog(folder, family, local)


def check_media(folder, family, root, local=False, signed=False, full=False):
    exact_tree(folder, media_names(family, "local" if local else "ready"))
    oem = (folder / "TXTSETUP.OEM").read_text(encoding="ascii")
    if family in NT_SETUP:
        header = (root / "src/ntboot/rdcukeys.h").read_text(encoding="ascii")
        faults = nt.check_oem(oem, header)
        require(not faults, "; ".join(faults))
        provider = imports(folder / "RDCUBOOT.SYS", root, "x86", True)
        if not full:
            resources = nt.resources(provider)
            wanted = {Path(name).stem.upper() for name in setup_payload(family)} | {"RDCUKEYS"}
            require(set(resources) == wanted, f"{family}: incorrect Setup provider set")
        host_check(folder / "WDMHOST.SYS", root)
        if local:
            image_pe(folder / "RDCUDISK.SYS", "x86", True)
    else:
        check_f6_oem(oem, family, local)
        inf_catalog((folder / "RDCUXHCI.INF").read_text(encoding="ascii"))
        image = imports(folder / "RDCUXHCI.SYS", root, "x86" if family == "X86" else "amd64", True)
        embedded = len(image.dirs) > 4 and bool(image.dirs[4][1])
        require(embedded == signed, f"{family}: unexpected RDCUXHCI.SYS signing state")
        if signed:
            require(signer_count(folder / "RDCUXHCI.SYS", embedded=True),
                    "X64: RDCUXHCI.SYS has no embedded signer")
        if family == "X86":
            imports(folder / "RDCUHLPR.SYS", root, "x86", True)
    check_catalog(folder, family, local, signed)


def sources_text(boot, native_only=False):
    lines = ["RDCU-SOURCES 1"]
    families = ("X86", "X64", "W9X") if native_only else ("X86", "X64", *NT, "W9X")
    for family in families:
        lines.append(f"[{family}]")
        if family == "W9X":
            paths = ["W9X/RDCUMSBV.VXD", W9X_INF, "W9X/SETUP.EXE"]
        else:
            folder = NT_CONVERT if family in NT else f"SETUP-NT/{family}"
            paths = [f"{folder}/{name}" for name in media_names(family)]
            worker = "X64" if family == "X64" else "X86"
            paths += ["CONVERT/RDCUBOOT.EXE", f"CONVERT/{worker}/RDCUBOOT.EXE"]
        for rel in paths:
            role = Path(rel).name
            if rel.startswith("CONVERT/") and rel.endswith(".EXE"):
                role = "LAUNCHER" if rel.count("/") == 1 else "WORKER"
            lines.append(f"file {role} {digest(boot / rel)} BOOT/{rel}")
        if family in NT:
            provider = boot / NT_CONVERT / "RDCUBOOT.SYS"
            for name, data in sorted(nt.resources(nt.pe.Pe(provider)).items()):
                lines.append(f"resource {name} {hashlib.sha256(data).hexdigest()}")
    return "\n".join(lines) + "\n"


def preflight(inputs, root, frontends=None):
    require(inputs.is_dir() and not linked(inputs), f"missing or linked BOOT inputs: {inputs}")
    files = ("W9X/RDCUMSBV.VXD", "OWN.JSON", *FRONTENDS) if frontends else (*INPUTS, "WDMHOST.SYS", "OWN.JSON")
    for rel in files:
        source = frontends if frontends and rel in FRONTENDS else inputs
        path = source / rel
        for part in reversed(Path(rel).parents):
            if part != Path("."):
                parent = source / part
                require(parent.is_dir() and not linked(parent), f"missing or linked BOOT input folder: {parent}")
        require(path.is_file() and path.stat().st_size and not linked(path), f"missing BOOT input: {path}")

    inf = root / W9X_INF_SOURCE
    require(inf.is_file() and inf.stat().st_size and not linked(inf), f"missing BOOT INF source: {inf}")


def release_notice(inputs, root):
    name, wanted = host_check(inputs / "WDMHOST.SYS", root)
    path = inputs / name
    try:
        require(path.is_file() and not linked(path), f"missing or linked WDMHOST release notice: {name}")
        notice = path.read_bytes()
    except OSError as error:
        raise ValueError(f"unreadable WDMHOST release notice: {name}") from error
    require(hashlib.sha256(notice).hexdigest() == wanted, f"changed WDMHOST release notice: {name}")
    return notice


def x64_source(ordinary, signed):
    driver = ordinary / "rdcuxhci.sys"
    image = image_pe(driver, "amd64", True)
    require(signed or len(image.dirs) <= 4 or not image.dirs[4][1],
            "signed ordinary X64 driver requires -BootSignedX64 with a separately signed ready X64 folder")
    return driver


def assemble(args):
    root, inputs, boot = args.root, args.inputs, args.boot
    native_only = args.release_scope == "98-up"
    frontends = args.frontends if native_only else None
    preflight(inputs, root, frontends)
    own_check(inputs / "W9X", inputs / "OWN.JSON", root)
    x64_driver = x64_source(args.package / "nt-x64", args.signed_x64)
    if not native_only:
        notice = release_notice(inputs, root)
        allow = (root / "scripts/imports/rdcuboot.sys-x86.allow").read_text(encoding="ascii")
        csv = (root / "docs/gap-analysis/usbnt-exports.csv").read_text(encoding="ascii")
        faults = nt.check_allow(allow, csv)
        for built, carried in ((args.provider, nt.CARRIED),
                               (args.ehci_provider, setup_payload("NT4")),
                               (args.xhci_provider, setup_payload("NT4X"))):
            faults += nt.check_built(built, args.hosted, allow, (4000, 10000), carried)
        require(not faults, "; ".join(faults))
    for rel in INPUTS:
        if native_only and rel == "README.TXT":
            copy(root / "src/bootconv/README-98UP.TXT", boot / rel)
        else:
            copy(frontends / rel if native_only and rel in FRONTENDS else inputs / rel, boot / rel)
    copy(root / W9X_INF_SOURCE, boot / W9X_INF)
    if not native_only:
        # The release notice travels inside the prescribed BOOT README slot.
        with (boot / "README.TXT").open("ab") as readme:
            readme.write(b"\r\nWDMHOST.SYS release notice\r\n\r\n" + notice)
        stage_nt(boot / NT_CONVERT, args.provider, inputs, root, args.makecat, "NT4", full=True)
    for family in setup_families(native_only):
        folder = boot / "SETUP-NT" / family
        if family in NT_SETUP:
            built = args.xhci_provider if family in NT_XHCI else args.ehci_provider
            stage_nt(folder, built, inputs, root, args.makecat, family)
            continue
        folder.mkdir(parents=True)
        ordinary = args.package / ("nt-x86" if family == "X86" else "nt-x64")
        template = root / "src/wdm" / ("txtsetup.oem" if family == "X86" else "txtsetup-amd64.oem")
        write_text(folder / "TXTSETUP.OEM", make_oem(template, family))
        inf = (ordinary / "rdcuxhci.inf").read_text(encoding="ascii")
        write_text(folder / "RDCUXHCI.INF", inf_catalog(inf, add=True))
        copy(ordinary / "rdcuxhci.sys" if family == "X86" else x64_driver, folder / "RDCUXHCI.SYS")
        if family == "X86":
            copy(ordinary / "rdcuhlpr.sys", folder / "RDCUHLPR.SYS")
        if family == "X64" and args.signed_x64:
            signed = args.signed_x64
            check_media(signed, family, root, signed=True)
            for name in ("TXTSETUP.OEM", "RDCUXHCI.INF"):
                require(digest(signed / name) == digest(folder / name), f"signed X64 {name} differs")
            require(sip_hash(signed / "RDCUXHCI.SYS") == sip_hash(folder / "RDCUXHCI.SYS"),
                    "signed X64 driver differs from the build")
            copy(signed / "RDCUXHCI.SYS", folder / "RDCUXHCI.SYS")
            copy(signed / "RDCUXHCI.CAT", folder / "RDCUXHCI.CAT")
        else:
            make_catalog(folder, family, args.makecat)
        check_media(folder, family, root, signed=family == "X64" and bool(args.signed_x64))
    write_text(boot / "CONVERT/SOURCES.TXT", sources_text(boot, native_only))


def stage_nt(folder, built, inputs, root, makecat, family, full=False):
    for name in ("TXTSETUP.OEM", "RDCUBOOT.SYS", "RDCUBOOT.TAG"):
        copy(built / name.lower(), folder / name)
    copy(inputs / "WDMHOST.SYS", folder / "WDMHOST.SYS")
    make_catalog(folder, family, makecat)
    check_media(folder, family, root, full=full)


class Nt34Inputs:
    """The package's files for NT 3.1 to 4.0 read by name: nt3-4/, its
    connection manager folders nt3-4/cm/ and nt3-4/cm/tbnet/ (roadmap task
    18.10) and the class folders USBDRV/<class>/nt3-4/ (the one folder
    winwdm/ held before them), as the flat inputs folder the provider build
    is given."""

    def __init__(self, package):
        self.package = Path(package)

    def __truediv__(self, name):
        flat = self.package / "nt3-4" / name
        if flat.exists():
            return flat
        for sub in ("cm", "cm/tbnet"):
            placed = self.package / "nt3-4" / sub / name
            if placed.exists():
                return placed
        found = sorted((self.package / "USBDRV").glob("*/nt3-4/" + name))
        return found[0] if found else flat


def check_provider(folder, hosted, carried, full=False):
    res = nt.resources(nt.pe.Pe(folder / "RDCUBOOT.SYS"))
    wanted = {Path(name).stem.upper(): (hosted / name).read_bytes()
              for name in carried if not full or (hosted / name).is_file()}
    require({key: data for key, data in res.items() if key != "RDCUKEYS"} == wanted and
            "RDCUKEYS" in res and (not full or "RDCUXHCI" in wanted),
            f"{folder.name}: provider resources differ from packaged host inputs")
    required = [name for name, inf in nt.DRIVERS
                if name.upper() in wanted and (hosted / inf).is_file()]
    faults = nt.check_keys(res["RDCUKEYS"].decode("ascii"), (4000, 10000), required,
                           exact=not full)
    require(not faults, f"{folder.name}: " + "; ".join(faults))


def check_boot(boot, root, signed, package, flavour="release", frontends=None, inputs=None):
    native_only = frontends is not None
    plan = list(image_plan(boot, native_only))
    exact_tree(boot, inventory(boot, native_only))
    require((boot / NT_INVENTORY).read_text(encoding="ascii") == nt_inventory(plan, flavour, native_only),
            "BOOT NTSETUP.TXT differs from the FAT12 capacity of its Setup folders")
    full = boot / NT_CONVERT
    hosted = Nt34Inputs(package)
    if native_only:
        own_check(inputs / "W9X", inputs / "OWN.JSON", root)
        require(digest(boot / "W9X/RDCUMSBV.VXD") == digest(inputs / "W9X/RDCUMSBV.VXD"),
                "BOOT W9X driver differs from the pinned input")
        require(digest(boot / "README.TXT") == digest(root / "src/bootconv/README-98UP.TXT"),
                "BOOT README does not match 98-up")
    else:
        check_media(full, "NT4", root, full=True)
        check_provider(full, hosted, nt.CARRIED, full=True)
    for rel, arch in FRONTENDS.items():
        # The dedicated user-mode allowlists are supplied with their front ends.
        image_pe(boot / rel, arch, False)
        if native_only:
            require(digest(boot / rel) == digest(frontends / rel), f"BOOT {rel} differs from the 98-up build")
    vxd_check(boot / "W9X/RDCUMSBV.VXD")
    require(digest(boot / W9X_INF) == digest(root / W9X_INF_SOURCE),
            "W9X: BOOT INF differs from its source")
    for family in setup_families(native_only):
        folder = boot / "SETUP-NT" / family
        check_media(folder, family, root, signed=family == "X64" and signed)
        if family in NT_SETUP:
            require(all((hosted / inf).is_file() for name, inf in nt.DRIVERS
                        if name + ".sys" in setup_payload(family)),
                    f"{family}: hosted Setup INF is missing")
            check_provider(folder, hosted, setup_payload(family))
        else:
            x86 = family == "X86"
            ordinary = package / ("nt-x86" if x86 else "nt-x64")
            inf = inf_catalog((ordinary / "rdcuxhci.inf").read_text(encoding="ascii"), add=True)
            require(inf == (folder / "RDCUXHCI.INF").read_text(encoding="ascii"),
                    f"{family}: BOOT INF differs from the package input")
            driver_hash = sip_hash if signed and not x86 else digest
            require(driver_hash(ordinary / "rdcuxhci.sys") == driver_hash(folder / "RDCUXHCI.SYS"),
                    f"{family}: BOOT driver differs from the package input")
            if x86:
                require(digest(ordinary / "rdcuhlpr.sys") == digest(folder / "RDCUHLPR.SYS"),
                        "X86: BOOT helper differs from the package input")
    for family, image, fits in plan:
        if fits:
            fat_check(boot / "IMAGES" / image, boot / "SETUP-NT" / family, media_names(family))
    require(len({digest(boot / "IMAGES" / name) for name in FAMILIES["X86"]}) == 1,
            "X86 ready images differ")
    require((boot / "CONVERT/SOURCES.TXT").read_text(encoding="ascii") == sources_text(boot, native_only),
            "BOOT SOURCES.TXT differs from its inputs")


def local_x86(args):
    folder = args.boot
    check_media(args.package, "X86", args.root)
    full = make_oem(args.template, "X86", local=True)
    for name in CD:
        require((args.cd / name).is_file() and (args.cd / name).stat().st_size,
                f"no {name} in the target CD I386 folder")
    target_version = {"w2k": "5.0", "xp": "5.1", "w2003": "5.2"}.get(args.target)
    folder.parent.mkdir(parents=True, exist_ok=True)
    with private_dir(folder.parent) as expanded:
        versions = set()
        expand = str(Path(os.environ["SystemRoot"]) / "System32/expand.exe")
        for name in CD:
            driver = name[:-1] + "S"
            output = expanded / driver
            result = subprocess.run([expand, str(args.cd / name), str(output)],
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            if result.returncode or not output.is_file():
                subprocess.run([expand, str(args.cd / name), "-F:" + driver, str(expanded)], check=True)
            version = image_pe(output, "x86", True).version()
            require(version, f"{name}: CD driver has no file version")
            versions.add(".".join(version.split(".")[:2]))
        require(len(versions) == 1 and versions <= {"5.0", "5.1", "5.2"} and
                (target_version is None or versions == {target_version}),
                "the four CD files must come from the selected X86 Windows 2000, XP or Server 2003 media")
    folder.mkdir()
    for name in ("RDCUXHCI.SYS", "RDCUXHCI.INF", "RDCUHLPR.SYS"):
        copy(args.package / name, folder / name)
    for name in CD:
        copy(args.cd / name, folder / name)
    write_text(folder / "TXTSETUP.OEM", full)
    make_catalog(folder, "X86", args.makecat, local=True)
    check_media(folder, "X86", args.root, local=True)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("command", choices=("inventory", "images", "preflight", "assemble", "check",
                                         "media", "image", "local-x86"))
    for opt in ("boot", "root", "inputs", "package", "provider", "hosted", "makecat", "signed-x64",
                "template", "cd", "image", "ehci-provider", "xhci-provider"):
        cli.add_argument("--" + opt, type=lambda s: Path(os.path.abspath(s)))
    cli.add_argument("--frontends", help=argparse.SUPPRESS)
    cli.add_argument("--release-scope", choices=("full", "98-up", "noboot"), default="full")
    cli.add_argument("--family", choices=FAMILIES)
    cli.add_argument("--flavour", type=str.lower, choices=("release", "qemu"), default="release")
    cli.add_argument("--target", choices=("w2k", "xp", "w2003"))
    cli.add_argument("--local", action="store_true")
    cli.add_argument("--signed", action="store_true")
    args = cli.parse_args()
    if args.frontends is not None:
        cli.error("--frontends is no longer supported")
    if args.release_scope != "full":
        scope = args.release_scope
        if args.inputs:
            print(f"NOTE: --inputs is ignored with --release-scope {scope}.")
        if args.command in ("inventory", "images", "preflight"):
            return
        if args.command != "check":
            cli.error(f"USB boot media are outside {scope}")
        if args.package is None:
            cli.error("check requires --package")
        if args.boot is not None:
            require(not args.boot.exists() and not args.boot.is_symlink(),
                    f"BOOT path present under {scope}: {args.boot}")
        verifier = runpy.run_path(str(SCRIPTS / "verify-downloads.py"))
        verifier["check_scoped_tree"](args.package, scope)
        print(f"OK: no USB boot payload under {scope}")
        return

    required = {
        "inventory": ("boot",),
        "images": ("boot",),
        "preflight": ("inputs", "root"),
        "assemble": ("inputs", "root", "boot", "package", "makecat"),
        "check": ("boot", "root", "package"),
        "media": ("boot", "root", "family"),
        "image": ("boot", "image", "family"),
        "local-x86": ("boot", "root", "package", "template", "cd", "makecat"),
    }
    required["assemble"] += ("provider", "ehci_provider", "xhci_provider", "hosted")
    missing = ["--" + name for name in required.get(args.command, ()) if getattr(args, name) is None]
    if missing:
        cli.error(f"{args.command} requires " + ", ".join(missing))
    if args.command == "inventory":
        print("\n".join(inventory(args.boot)))
    elif args.command == "images":
        for family, name, fits in image_plan(args.boot):
            if fits:
                print(f"{family} {name}")
    elif args.command == "preflight":
        preflight(args.inputs, args.root, None)
        own_check(args.inputs / "W9X", args.inputs / "OWN.JSON", args.root)
        release_notice(args.inputs, args.root)
    elif args.command == "assemble":
        assemble(args)
        status = args.boot / NT_INVENTORY
        status.parent.mkdir(exist_ok=True)
        write_text(status, nt_inventory(image_plan(args.boot), args.flavour))
    elif args.command == "check":
        check_boot(args.boot, args.root, args.signed, args.package, args.flavour)
    elif args.command == "media":
        check_media(args.boot, args.family, args.root, args.local, args.signed)
        for name in media_names(args.family, "local" if args.local else "ready"):
            print("FILE " + name)
    elif args.command == "image":
        fat_check(args.image, args.boot, media_names(args.family, "local" if args.local else "ready"))
    elif args.command == "local-x86":
        local_x86(args)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, struct.error, subprocess.CalledProcessError, nt.pe.PeError) as error:
        sys.exit(f"BOOT: {error}")
