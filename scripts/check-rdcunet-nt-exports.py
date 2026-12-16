r"""Check the NT 3.50 image allow list and the NT 3.1 lookup object.

Build the standalone x86 object with scripts\build-rdcunet-nt.ps1 -LookupOnly,
then pass its rdcu_nc_lookup_nt.gate.obj path as --lookup-object.
"""
import argparse
import csv
from pathlib import Path
import re
import struct
import sys


def native_exports(directory):
    exports = set()
    with (directory / "winwdm-names.csv").open(encoding="ascii", newline="") as stream:
        for row in csv.DictReader(stream):
            module = row["module"]
            if module in {"ntoskrnl.exe", "hal.dll"} and row["NT 3.5"] == module:
                exports.add((module, row["name"]))
    # This table records native exports even when WDMHOST also answers them.
    with (directory / "calls.csv").open(encoding="ascii", newline="") as stream:
        for row in csv.DictReader(stream):
            module = row["module"]
            if module in {"ntoskrnl.exe", "hal.dll"} and row["NT 3.5"] == "present":
                exports.add((module, row["name"]))
    for entry in read_names(directory / "nt35-native-exports.txt"):
        module, name = entry.split("!", 1)
        exports.add((module, name))
    return exports


def read_names(path):
    lines = path.read_text(encoding="ascii").splitlines()
    return {line.strip() for line in lines if line.strip() and not line.lstrip().startswith("#")}


def undefined_externals(path):
    data = path.read_bytes()
    machine, _, _, symtab, count, optional_size, _ = struct.unpack_from("<HHIIIHH", data)
    end = symtab + count * 18
    if machine != 0x14C or optional_size or not count or symtab < 20 or end + 4 > len(data):
        raise ValueError("expected an x86 COFF object with a symbol table")
    string_size, = struct.unpack_from("<I", data, end)
    if string_size < 4 or end + string_size > len(data):
        raise ValueError("invalid COFF string table")
    strings = data[end:end + string_size]
    names = set()
    i = 0
    while i < count:
        name, _, section, _, storage, aux = struct.unpack_from(
            "<8sIhHBB", data, symtab + i * 18
        )
        i += 1 + aux
        if i > count:
            raise ValueError("truncated COFF auxiliary symbol records")
        if section != 0 or storage not in {2, 105}:  # external or weak external
            continue
        zeros, offset = struct.unpack("<II", name)
        if zeros == 0:
            if not 4 <= offset < string_size:
                raise ValueError("invalid COFF symbol name offset")
            name = strings[offset:strings.index(b"\0", offset)]
        else:
            name = name.rstrip(b"\0")
        names.add(name.decode("ascii"))
    if not names:
        raise ValueError("no undefined externals in the lookup object")
    return names


def missing_exports(symbols, exports):
    # x86 import pointers, stdcall and cdecl have prefixes; stdcall and
    # fastcall also encode argument bytes. Keep the export spelling itself.
    missing = set()
    for symbol in symbols:
        name = symbol.removeprefix("__imp_")
        if name.startswith(("_", "@")):
            name = name[1:]
        name = re.sub(r"@\d+$", "", name)
        if name not in exports:
            missing.add(symbol)
    return missing


def check_lookup(directory, path, ndis, self_test):
    kernel = read_names(directory / "nt31-ntoskrnl-exports.txt")
    hal = read_names(directory / "nt31-hal-exports.txt")
    exports = kernel | hal | ndis
    symbols = undefined_externals(path)
    missing = missing_exports(symbols, exports)
    if missing:
        raise ValueError("missing lookup exports: " + ", ".join(sorted(missing)))

    # The catalog gives export names, so separately pin the calling
    # convention of the four entries the later DDK replaces with macros.
    stdcall = {symbol.removeprefix("__imp_") for symbol in symbols}
    required = {
        "_IoCallDriver@8", "_ObDereferenceObject@4",
        "_KeAcquireSpinLock@8", "_KeReleaseSpinLock@8",
    }
    if required - stdcall:
        raise ValueError("missing stdcall lookup symbols: " + ", ".join(sorted(required - stdcall)))

    if self_test:
        for module, name, symbol in (
            (kernel, "IoCallDriver", "__imp__IoCallDriver@8"),
            (hal, "KeAcquireSpinLock", "__imp__KeAcquireSpinLock@8"),
        ):
            if (name not in module or symbol not in symbols or
                    missing_exports(symbols, exports - {name}) != {symbol}):
                raise ValueError(f"lookup gate self-test failed for {name}")
        print("Lookup gate self-test passed (altered kernel and HAL lists rejected)")
    print(f"NT 3.1 lookup export check passed ({len(symbols)} undefined externals)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lookup-object", required=True, type=Path)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    directory = root / "docs/gap-analysis"
    catalog = directory / "nt35-ndis-exports.txt"
    allow = root / "scripts/imports/rdcunet.sys-nt3-x86.allow"
    ndis = read_names(catalog)
    exports = {("ndis.sys", name) for name in ndis}
    exports.update(native_exports(directory))
    names = set()
    for number, line in enumerate(allow.read_text(encoding="ascii").splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        module, sep, name = line.split()[0].partition("!")
        if not sep or not name or module.lower() not in {
            "ndis.sys", "ntoskrnl.exe", "hal.dll"
        }:
            print(f"{allow.name}:{number}: invalid import {line}", file=sys.stderr)
            return 1
        names.add((module.lower(), name))
    missing = sorted(names - exports)
    if not names or missing:
        details = ", ".join(f"{module}!{name}" for module, name in missing)
        print(f"Missing NT 3.50 exports: {details or 'empty allow list'}", file=sys.stderr)
        return 1
    print(f"NT 3.50 native export check passed ({len(names)} names)")
    check_lookup(directory, args.lookup_object, ndis, args.self_test)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, struct.error) as error:
        sys.exit(str(error))
