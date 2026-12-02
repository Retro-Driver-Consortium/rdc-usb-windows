"""Fill only the cut metadata in a copy of the Windows signing script."""

from difflib import unified_diff
from hashlib import sha256
import os
from pathlib import Path
import re
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile

RUN = runpy.run_path(str(Path(__file__).with_name("cut-run.py")))
CUT = RUN["CUT"]
require, replace_once, blob = (RUN[name] for name in ("require", "replace_once", "blob"))
PROTECTED = re.compile(r"^(?:USBDRV/(?:audio|gamepad|midi|uas)/nt-x64/|"
                       r"(?:.*/)?rdc-usb-function-drivers\.cer$)", re.I)
ADDITIONS = {"nt-x64/rdcuxhci.cat", "nt-x64/cm/rdcucm.cat", "nt-x64/cm/rdcucmf.cat",
             "nt-x64/cm/tbnet/rdcunet.cat", "nt-x64/rdcutest.cer"}
PARSE = r"""
$tokens = $null
$errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile(
    $env:RDCU_CUT_PARSE_FILE, [ref]$tokens, [ref]$errors)
if ($errors.Count) { Write-Output "PowerShell parse failed ($($errors.Count) errors)"; exit 1 }
"""


def quoted(text):
    return "'" + str(text).replace("'", "''") + "'"


def fill(text, *, root, archive, version, commit, digest, inventory, entries, infs, day):
    changes = [
        (r"^\$root = '[^\n]*'$", f"$root = {quoted(root)}"),
        (r"^\$inputDir = [^\n]+$", f"$inputDir = {quoted(archive.parent)}"),
        (r"^# Unsigned inputs from [^\n]+$", f"# Unsigned inputs from {commit}."),
        (r"^\$inputs = \[ordered\]@\{\n(?:[ \t]*'[A-Za-z0-9.-]+\.zip'[ \t]*=[ \t]*'[0-9a-f]{64}'\n)+\}$",
         f"$inputs = [ordered]@{{\n    {quoted(archive.name)} = '{digest}'\n}}"),
        (r"^\$baseZips = @\((?:'[A-Za-z0-9.-]+\.zip'(?:, )?)+\)$",
         f"$baseZips = @({quoted(archive.name)})"),
        (r"^# CRLF checkout of the inventory from Windows build commit [^\n]+$",
         f"# CRLF checkout of the inventory from Windows build commit {commit}."),
        (r"^if \(\$fdInventoryHash -cne '[A-Fa-f0-9]{64}'", "if ($fdInventoryHash -cne " + quoted(inventory)),
        (r"^if \(\$inputs.Count -ne \d+ -or \$expectedFileEntries -ne \d+ -or \$expectedOwnedInfs -ne \d+\) \{$",
         f"if ($inputs.Count -ne 1 -or $expectedFileEntries -ne {entries} -or $expectedOwnedInfs -ne {infs}) {{"),
        (r"'\d+ external hashes verified, 0 finding\(s\)'\) -f ",
         "'0 external hashes verified, 0 finding(s)') -f "),
        (r"^\$env:RDCU_DRIVERVER_DATE = '\d\d/\d\d/\d{4}'$",
         f"$env:RDCU_DRIVERVER_DATE = '{day:%m/%d/%Y}'"),
        (r"^\$releaseDay = \[datetime\]::new\(\d{4}, \d+, \d+\)$",
         f"$releaseDay = [datetime]::new({day.year}, {day.month}, {day.day})"),
    ]
    require(text.count("$summary[0] -cne $expectedSummary") == 1
            and text.count("Confirm-PreservedFd $tree") >= 2,
            "The copy must include the count and protected-file guards")
    catalogs = set(re.findall(r"^[ \t]*'(nt-x64/[^']+\.cat)'[ \t]*=[ \t]*@\(", text, re.M))
    require(catalogs == ADDITIONS - {"nt-x64/rdcutest.cer"}, "Unexpected Windows catalog list in the copy")
    for pattern, replacement in changes:
        text = replace_once(text, pattern, lambda _: replacement)
    pattern = r"(DriverVer\\s\*=\\s\*)\d\d/\d\d/\d{4},\d+(?:\\\.\d+){3}"
    return replace_once(text, pattern, lambda match: match[1] + f"{day:%m/%d/%Y}," + version.replace(".", r"\."))


def counts(archive, inventory):
    protected = {name: digest for name, digest in inventory.items() if PROTECTED.match(name)}
    require(len(protected) == 13, "Expected 13 protected function-driver files")
    for family in ("audio", "gamepad", "midi", "uas"):
        extensions = sorted(Path(name).suffix for name in protected if name.startswith(f"usbdrv/{family}/nt-x64/"))
        require(extensions == [".cat", ".inf", ".sys"], f"Incomplete protected {family} payload")
    require("usbdrv/rdc-usb-function-drivers.cer" in protected, "Missing pinned shared certificate")
    with ZipFile(archive) as contents:
        names = {item.filename.lower(): item for item in contents.infolist()}
        require(len(names) == len(contents.infolist()) and not any(item.is_dir() for item in names.values()),
                "Unexpected ZIP member inventory")
        require(not (ADDITIONS & names.keys()), "Signing additions already exist in unsigned ZIP")
        require({name for name in names if PROTECTED.match(name)} == protected.keys(),
                "Protected ZIP paths differ from the function-driver inventory")
        for name, digest in protected.items():
            require(sha256(contents.read(names[name])).hexdigest() == digest, f"Changed protected member: {name}")
    return len(names) + len(ADDITIONS), sum(Path(name).suffix in {".inf", ".inx"} for name in names)


def prepare(copy, cut):
    require(copy.suffix.lower() == ".ps1", "Supply a .ps1 copy")
    meta = CUT["load_meta"](cut)
    require(meta["sign"] == "None", "Expected an unsigned cut")
    report = (cut / "CUT-REPORT.txt").read_text(encoding="ascii")
    for gate in ("verify-final-downloads", "final-version", "final-base-catalogs"):
        require(re.search(rf"(?m)^{gate} PASS ", report), f"The cut did not pass {gate}")
    root, _, _, _, fd = CUT["paths"](meta)
    commit, version = meta["commit"], meta["version"]
    name, = CUT["PACK"]["downloads"](version)
    archive = cut / "downloads" / name
    digest = CUT["PACK"]["zip_digest"](archive)
    require(archive.with_suffix(".zip.sha256").read_text(encoding="ascii").split() == [digest, name],
            "Unsigned ZIP disagrees with its verified sidecar")
    inventory_file = RUN["INVENTORY"]
    working_inventory = (root / inventory_file).read_bytes()
    git_inventory = blob(root, commit, inventory_file)
    require(working_inventory.replace(b"\r\n", b"\n") == git_inventory.replace(b"\r\n", b"\n"),
            "Inventory differs from the build commit")
    pins = RUN["inventory_at"](root, fd, meta["pins"]["function"])
    entries, infs = counts(archive, pins)
    original = copy.read_bytes()
    old = original.decode("ascii").replace("\r\n", "\n")
    inventory = sha256(working_inventory).hexdigest().upper()
    updated = fill(old, root=root, archive=archive, version=version, commit=commit, digest=digest,
                   inventory=inventory, entries=entries, infs=infs, day=CUT["release_day"](meta["date"]))
    if old == updated:
        raise ValueError("The copy already contains this cut's values")
    newline = "\r\n" if b"\r\n" in original else "\n"
    diff = copy.with_suffix(copy.suffix + ".diff")
    require(not diff.exists(), f"Diff already exists: {diff}")
    with TemporaryDirectory(prefix="fill-sign-win-", dir=copy.parent) as temporary:
        candidate = Path(temporary) / copy.name
        candidate.write_bytes(updated.replace("\n", newline).encode("ascii"))
        env = dict(os.environ, RDCU_CUT_PARSE_FILE=str(candidate))
        shell = CUT["PS"](candidate)[0]
        subprocess.run([shell, "-NoProfile", "-NonInteractive", "-Command", PARSE], env=env, check=True)
        require(copy.read_bytes() == original, "Copy changed during preparation")
        with diff.open("x", encoding="ascii", newline="") as out:
            out.writelines(unified_diff(old.splitlines(keepends=True), updated.splitlines(keepends=True),
                                        fromfile="a/" + copy.name, tofile="b/" + copy.name, n=0))
        try:
            candidate.replace(copy)
        except OSError:
            diff.unlink()
            raise
    print(f"{name} {digest}")
    print(f"Build {commit} inventory {inventory}")
    print(f"Expected one ZIP, {entries} signed entries, {infs} INF/INX, zero external hashes")
    print(f"Parsed copy and wrote {diff}")


if __name__ == "__main__":
    try:
        prepare(*(Path(arg).resolve() for arg in sys.argv[1:]))
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
