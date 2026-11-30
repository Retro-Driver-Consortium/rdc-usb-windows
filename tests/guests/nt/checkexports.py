"""Sets each import of a PE image against the exports of a system's files.

  checkexports.py --system NAME=DIR [--system NAME=DIR ...] IMAGE...

DIR holds the system's own files, expanded from its install image
(NTOSKRNL.EXE, HAL.DLL, KERNEL32.DLL, ADVAPI32.DLL, ...). Each import of each
IMAGE is printed with, per system, "yes" when the file of that module name in
DIR exports it, "no" when it does not, and "no file" when DIR lacks the
module. The PE readers are those of scripts/gap/pe.py. Exits 1 when any
import is not exported somewhere.
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "scripts", "gap"))
import pe  # noqa: E402


def exports_of(path):
    _, entries = pe.Pe(path).exports()
    return set(name for _, name, _ in entries if name)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--system", action="append", required=True)
    ap.add_argument("images", nargs="+")
    a = ap.parse_args()
    systems = []
    for s in a.system:
        name, _, d = s.partition("=")
        files = {f.lower(): os.path.join(d, f) for f in os.listdir(d)}
        systems.append((name, files, {}))
    bad = 0
    print("| Image | Import | " + " | ".join(s[0] for s in systems) + " |")
    print("|---|---|" + "---|" * len(systems))
    for img in a.images:
        for mod, sym in sorted(pe.Pe(img).imports()):
            row = []
            for name, files, cache in systems:
                path = files.get(mod.lower())
                if path is None:
                    row.append("no file")
                    bad += 1
                    continue
                if mod.lower() not in cache:
                    cache[mod.lower()] = exports_of(path)
                ok = sym in cache[mod.lower()]
                row.append("yes" if ok else "**no**")
                bad += 0 if ok else 1
            print("| %s | %s!%s | %s |" % (os.path.basename(img), mod, sym, " | ".join(row)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
