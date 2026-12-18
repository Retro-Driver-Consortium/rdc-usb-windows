"""Audit shipped PE provenance, INF dates, and signed catalog membership."""

import argparse
import ctypes as c
from datetime import date
from hashlib import sha256
import json
from pathlib import Path
import re
import runpy
import struct
from zipfile import ZipFile

HERE = Path(__file__).resolve().parent
BOOT = runpy.run_path(str(HERE / "boot-package.py"))
REPACK = runpy.run_path(str(HERE / "repack-release.py"))
DER = runpy.run_path(str(HERE / "stamp-catalog-date.py"))["fields"]


def require(condition, message):
    if not condition:
        raise ValueError(message)


def coff_timestamp(data):
    if len(data) >= 64 and data[:2] == b"MZ":
        off, = struct.unpack_from("<I", data, 60)
        if len(data) >= off + 12 and data[off:off + 4] == b"PE\0\0":
            return struct.unpack_from("<I", data, off + 8)[0]
    return None


def check_inf_stamp(name, data, day, version, *, required=False):
    stamp = re.findall(r"^[ \t]*DriverVer[ \t]*=[ \t]*([^;\r\n]+)", data.decode("ascii"), re.I | re.M)
    expected = day.strftime("%m/%d/%Y") + "," + version
    require((not stamp and not required) or (len(stamp) == 1 and stamp[0].strip() == expected),
            f"{name}: DriverVer must match the cut date and version")


def inspect_payload(base, source, core, fd, day, version, zip_path=None, check_producers=False):
    catalog = base / "BOOT"
    require(not catalog.exists() or catalog.is_dir(), "Invalid BOOT path")
    pins = {}
    for line in (source / "scripts/class-release-files.sha256").read_text(encoding="ascii").splitlines():
        if not line.startswith("#"):
            digest, name, _ = line.split("  ")
            pins[name.lower()] = digest
    known = {}
    if check_producers:
        for root in (source / "out", source / "obj", core / "out", fd / "releases"):
            for path in root.rglob("*"):
                if path.suffix.lower() not in {".exe", ".sys", ".dll", ".drv", ".pdr", ".cpl", ".mpd"}:
                    continue
                if root == source / "out" and path.relative_to(root).parts[0] in {"dl", "pkg"}:
                    continue
                if path.is_file():
                    known.setdefault(REPACK["zip_digest"](path), path)

    count = 0
    source_files = REPACK["tree"](base)
    sums = base / "SHA256.TXT"
    if sums.is_file():
        REPACK["VERIFY"]["sums"](sums.read_bytes())
    require(source_files and all(file.stat().st_size for file in source_files.values()),
            f"{base}: missing or empty payload")
    x64_bus = next((file for name, file in source_files.items()
                    if name.lower() == "nt-x64/rdcuxhci.sys"), None)
    require(x64_bus and coff_timestamp(x64_bus.read_bytes()) is not None,
            f"{base}: missing or invalid Windows x64 xHCI image")
    if zip_path:
        verify_unsigned(zip_path, source_files, day)
    for name, file in sorted(source_files.items()):
        pinned = pins.get(name.lower())
        if pinned:
            require(REPACK["zip_digest"](file) == pinned, f"{name}: changed function-driver release file")
            continue
        suffix = file.suffix.lower()
        if suffix in {".inf", ".inx"}:
            check_inf_stamp(name, file.read_bytes(), day, version)
        if check_producers and suffix in {".exe", ".sys", ".dll", ".drv", ".pdr", ".cpl", ".mpd"}:
            timestamp = coff_timestamp(file.read_bytes())
            if timestamp is not None:
                producer = known.get(REPACK["zip_digest"](file))
                # BOOT derivatives have their own checked recipe, bindings
                # and image receipt in make-packages/boot-package.py.
                require(producer is not None or name.startswith("BOOT/"),
                        f"{name}: no byte-identical build output")
                count += 1
                print(f"{name}: COFF timestamp {timestamp:08x}, producer {producer or 'BOOT recipe'}")
    if check_producers:
        require(count, f"{base}: no producer PE matches")
        print(f"{base}: INF stamps and pinned payload checked, {count} producer PE matches")
    else:
        print(f"{base}: INF stamps and pinned payload checked ({len(source_files)} files)")


def verify_unsigned(path, files, day):
    with ZipFile(path) as archive:
        verify = REPACK["VERIFY"]
        for name in archive.namelist():
            verify["check_name"](name)
        verify["sums"](archive.read("SHA256.TXT"))
        require(set(archive.namelist()) == files.keys() | {"SHA256.TXT"},
                f"{path}: ZIP and staged inventories differ")
        for entry in archive.infolist():
            require(entry.date_time == REPACK["zip_stamp"](day), f"{entry.filename}: stale ZIP date")
            if entry.filename != "SHA256.TXT":
                with archive.open(entry) as stream:
                    actual = BOOT["digest"](files[entry.filename])
                    digest = sha256()
                    for block in iter(lambda: stream.read(1024 * 1024), b""):
                        digest.update(block)
                    require(actual == digest.hexdigest(), f"{entry.filename}: staged bytes differ")


def catalog_digests(path):
    api = BOOT["windows_api"]
    handle, number = c.c_void_p, c.c_uint32
    member_ptr = c.POINTER(BOOT["Member"])
    open_cat = api("wintrust", "CryptCATOpen", handle, c.c_wchar_p, number, handle, number, number)
    close_cat = api("wintrust", "CryptCATClose", c.c_int, handle)
    members = api("wintrust", "CryptCATEnumerateMember", member_ptr, handle, member_ptr)
    catalog = open_cat(str(path), 4, None, 0, 0)
    require(catalog and catalog != handle(-1).value, f"{path}: invalid catalog")
    try:
        digests = []
        member = members(catalog, None)
        while member:
            record = member.contents
            indirect = record.indirect.contents
            require(indirect.algorithm.oid == b"1.3.14.3.2.26" and indirect.digest.size == 20,
                    f"{path}: unexpected catalog digest algorithm")
            digest = c.string_at(indirect.digest.data, 20).hex()
            require(record.tag.lower() == digest, f"{path}: catalog member tag differs from digest")
            digests.append(digest)
            member = members(catalog, member)
        return sorted(digests)
    finally:
        close_cat(catalog)


def catalog_stamp(path):
    data = path.read_bytes()

    def child(bounds, kind, occurrence=0):
        found = [(start, end) for tag, start, end in DER(data, *bounds) if tag == kind]
        require(len(found) > occurrence, f"{path}: missing catalog DER field {kind:#x}")
        return found[occurrence]

    outer = child((0, len(data)), 0x30)
    message = child(child(outer, 0xa0), 0x30)
    ctl = child(child(child(message, 0x30), 0xa0), 0x30)
    return [data[start:end] for tag, start, end in DER(data, *ctl) if tag in (0x17, 0x18)]


def pinned_x64():
    """nt-x64 .sys and .cat files of the pinned function-driver release, by package path."""
    rows = {}
    for line in (HERE / "class-release-files.sha256").read_text(encoding="ascii").splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[1].lower().startswith("nt-x64/") and parts[1].lower().endswith((".sys", ".cat")):
            rows[parts[1].lower()] = parts[0].lower()
    return rows


def check_catalog_members(path, members):
    expected = sorted(BOOT["sip_hash"](path.parent / name) for name in members)
    require(catalog_digests(path) == expected, f"{path}: catalog membership differs")
    return len(expected)


def verify_catalogs(base, receipt, day):
    plan = json.loads(receipt.read_text(encoding="ascii"))
    actual = {path.relative_to(base).as_posix().lower() for path in (base / "nt-x64").rglob("*")
              if path.suffix.lower() in {".sys", ".cat"}}
    # The pinned function-driver files in nt-x64 (the UAS driver beside the
    # controller drivers) keep their own release's signatures: they are not in
    # this signing plan, so they are checked against their pinned hashes instead.
    for name, digest in pinned_x64().items():
        if name in actual:
            require(sha256((base / name).read_bytes()).hexdigest() == digest,
                    f"{base / name}: differs from the pinned function-driver file")
            actual.discard(name)
    expected = set(name.lower() for name in plan["Images"])
    expected.update(row["Path"].lower() for row in plan["Catalogs"])
    require(expected and expected == actual, f"{base}: unexpected signed Windows x64 inventory")
    for name in plan["Images"]:
        require(BOOT["signer_count"](base / name, embedded=True) == 1, f"{name}: no single embedded signer")
    for row in plan["Catalogs"]:
        path = base / row["Path"]
        require(catalog_stamp(path) == [day.strftime("%y%m%d000000Z").encode("ascii")],
                f"{path}: CTL ThisUpdate differs from the release date")
        count = check_catalog_members(path, row["Members"])
        print(f"{path}: release date and {count} catalog members verified")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("base", "root", "core", "function"):
        parser.add_argument(f"--{name}", type=Path, required=True)
    parser.add_argument("--date", required=True, type=date.fromisoformat)
    parser.add_argument("--version", required=True)
    parser.add_argument("--unsigned-zip", type=Path)
    parser.add_argument("--signing-plan", type=Path)
    args = parser.parse_args()
    inspect_payload(args.base, args.root, args.core, args.function, args.date, args.version,
                    args.unsigned_zip, args.unsigned_zip is not None)
    if args.signing_plan:
        verify_catalogs(args.base, args.signing_plan, args.date)


if __name__ == "__main__":
    main()
