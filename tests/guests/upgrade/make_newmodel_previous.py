"""Make a previous-release ZIP without the Pico serial model for 98se-upg."""
import argparse
from copy import copy
from pathlib import Path
import re
import zipfile

from package_input import Package, digest
from profiles import NEW_MODEL


def make_previous(source, output):
    with Package(source) as package:
        inf = package.read(NEW_MODEL.inf)
        hardware_id = NEW_MODEL.instance.encode("ascii")
        if not any(hardware_id in line.lower() for line in inf.splitlines()):
            raise ValueError(f"{NEW_MODEL.inf} has no Pico hardware ID")
        updated_inf = b"".join(line for line in inf.splitlines(keepends=True)
                               if hardware_id not in line.lower() and not re.search(rb"\bpico\b", line, re.I))

        manifest = []
        for line in package.manifest.decode("utf-8").splitlines(keepends=True):
            bom = "\ufeff" if line.startswith("\ufeff") else ""
            _, separator, name = line.removeprefix(bom).partition("  ")
            if name.rstrip("\r\n").replace("\\", "/").lower() == NEW_MODEL.inf:
                line = bom + digest(updated_inf) + separator + name
            manifest.append(line)

        replacements = {
            package.members[package.prefix + NEW_MODEL.inf]: updated_inf,
            package.members[package.prefix + "sha256.txt"]: "".join(manifest).encode("utf-8"),
        }
        with zipfile.ZipFile(output, "x") as archive:
            archive.comment = package.zip.comment
            for entry in package.zip.infolist():
                data = replacements.get(entry.filename)
                if data is None:
                    data = package.zip.read(entry)
                archive.writestr(copy(entry), data)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("previous", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    try:
        make_previous(args.previous, args.output)
    except (OSError, ValueError, KeyError, zipfile.BadZipFile) as exc:
        cli.exit(1, f"{cli.prog}: {exc}\n")
