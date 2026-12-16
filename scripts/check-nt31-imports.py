"""Check the NT 3.1 import allow list against retail export names.

Run with python -I scripts/check-nt31-imports.py [--self-test].
"""

import argparse
from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[1]
ALLOW = ROOT / "scripts/imports/rdcun31.sys-x86.allow"
FACTS = ROOT / "docs/gap-analysis"
MODULES = ("ndis.sys", "ntoskrnl.exe", "hal.dll")


def rows(contents):
    for number, line in enumerate(contents.splitlines(), 1):
        line = line.strip()
        if line and not line.startswith("#"):
            yield number, line


def check(contents, exports):
    count = 0
    errors = []
    for number, line in rows(contents):
        fields = line.split(maxsplit=2)
        module, separator, symbol = fields[0].partition("!")
        if not separator or not symbol or len(fields) < 2:
            errors.append(f"line {number}: malformed import row")
            continue
        module = module.lower()
        if symbol not in exports.get(module, ()):
            errors.append(f"line {number}: missing NT 3.1 export {module}!{symbol}")
        count += 1
    if not count:
        errors.append("no NT 3.1 imports to check")
    return count, errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    exports = {}
    for module in MODULES:
        facts = FACTS / f"nt31-{Path(module).stem}-exports.txt"
        exports[module] = {name for _, name in rows(facts.read_text(encoding="ascii"))}
    contents = ALLOW.read_text(encoding="ascii")
    count, errors = check(contents, exports)
    if errors:
        for error in errors:
            print(f"{ALLOW.name}: {error}", file=sys.stderr)
        return 1
    print(f"NT 3.1 exports: {count} allow-list rows verified")
    if args.self_test:
        missing = "ndis.sys!RdcInvalidTestExport"
        altered = contents + f"\n{missing} all self-test\n"
        altered_count, errors = check(altered, exports)
        if altered_count != count + 1 or len(errors) != 1 or not errors[0].endswith(missing):
            print("NT 3.1 exports: altered allow list was not rejected correctly", file=sys.stderr)
            return 1
        print("NT 3.1 exports self-test: altered allow list rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
