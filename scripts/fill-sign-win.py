"""Fill only the cut metadata in a copy of the Windows signing script.

  python -I -B scripts/fill-sign-win.py <copy.ps1> <cut>
  python -I -B scripts/fill-sign-win.py --check-signed <signed zip> <cut>

The copy must protect the pinned function-driver files at their package paths
(the UAS set in nt-x64/, design record 0072, section 2.4) and sign none of them.
--check-signed holds the signed download, before publication, to the pinned
bytes of every protected file and refuses a UAS file outside the family folders.
"""

from difflib import unified_diff
from hashlib import sha256
import os
import posixpath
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
# The signed UAS set sits in nt-x64/ beside rdcuxhci.inf (design record 0072,
# section 2.2); the other signed sets keep their USBDRV folders.
PROTECTED = re.compile(r"^(?:USBDRV/(?:audio|gamepad|midi)/nt-x64/|nt-x64/rdcuas\.(?:inf|sys|cat)$|"
                       r"(?:.*/)?rdc-usb-function-drivers\.cer$)", re.I)
PROTECTED_SETS = {"audio": "usbdrv/audio/nt-x64/", "gamepad": "usbdrv/gamepad/nt-x64/",
                  "midi": "usbdrv/midi/nt-x64/", "uas": "nt-x64/rdcuas."}
# Where the UAS files may be in a download (verify-downloads.py's UAS_FAMILY).
UAS_FAMILY = {
    "98-me/rdcuas.inf", "98-me/rdcuas.sys", "98-me/rdcuasio.inf", "98-me/rdcuasio.pdr",
    "nt-x86/rdcuas.inf", "nt-x86/rdcuas.sys",
    "nt-x64/rdcuas.inf", "nt-x64/rdcuas.sys", "nt-x64/rdcuas.cat",
}
# The signing script's own pattern for the same files: the copy must use it
# for its exclusion and for Confirm-PreservedFd, and sign none of them.
PROTECTED_PS = ("$protectedFdPath = '^(?:USBDRV/(?:audio|gamepad|midi)/nt-x64/|"
                r"nt-x64/rdcuas\.(?:inf|sys|cat)$|(?:.*/)?rdc-usb-function-drivers\.cer$)'")
ADDITIONS = {"nt-x64/rdcuxhci.cat", "nt-x64/cm/rdcucm.cat", "nt-x64/cm/rdcucmf.cat",
             "nt-x64/cm/tbnet/rdcunet.cat", "nt-x64/rdcutest.cer"}
PARSE = r"""
$tokens = $null
$errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile(
    $env:RDCU_CUT_PARSE_FILE, [ref]$tokens, [ref]$errors)
if ($errors.Count) { Write-Output "PowerShell parse failed ($($errors.Count) errors)"; exit 1 }
"""


# The signing script's preservation guard, verbatim (design record 0072,
# section 2.4): the copy is the maintainers' own, so the check is for drift,
# and the signed download's --check-signed is the safety net. Each line, or
# the function as a block of lines, is in the copy exactly once, whole on
# its own line (nothing, a comment mark included, before it).
GUARD_FUNCTION = [
    "function Confirm-PreservedFd([string]$Tree) {",
    "    $actual = @(Get-RelativeFiles $Tree | Where-Object { $_ -match $protectedFdPath })",
    "    if ($actual.Count -ne $protectedFdHashes.Count -or",
    "        @(Compare-Object @($protectedFdHashes.Keys) $actual -CaseSensitive).Count -ne 0) {",
    "        throw \"Unexpected protected FD files in $Tree\"",
    "    }",
    "    foreach ($member in $actual) {",
    "        if ((Get-Sha256 (Join-Path $Tree $member)) -cne $protectedFdHashes[$member]) {",
    "            throw \"Pinned FD file differs in $Tree for $member\"",
    "        }",
    "    }",
    "}",
]
GUARD_CALLS = [
    "    if ($name -in $baseZips) { Confirm-PreservedFd $tree }",
    "    Confirm-PreservedFd $tree",
]


def check_guards(text):
    lines = text.replace("\r\n", "\n").split("\n")
    for line in [PROTECTED_PS] + GUARD_CALLS:
        require(lines.count(line) == 1, "The copy must hold this guard line once, as it stands: " + line.strip())
    starts = [i for i, line in enumerate(lines) if line == GUARD_FUNCTION[0]]
    require(len(starts) == 1 and lines[starts[0]:starts[0] + len(GUARD_FUNCTION)] == GUARD_FUNCTION,
            "The copy must hold Confirm-PreservedFd once, as it stands")
    # PowerShell command names are not case-sensitive.
    require(text.lower().count("confirm-preservedfd") == 3,
            "The copy must call Confirm-PreservedFd only at its two guard lines")


def normpath(name):
    """A listed path with its . and .. parts resolved, as Windows opens it."""
    return posixpath.normpath(name.replace("\\", "/"))


def signing_list(text):
    """The paths the copy signs: each $images entry, each $catalogs key and
    its members (in the catalog's folder), from their definitions and any
    later assignment to either, in single or double quotes. Guard patterns
    elsewhere in the copy are not signing lists."""
    paths = []
    lines = text.splitlines()
    # PowerShell variable names are not case-sensitive.
    start_re = re.compile(r"\s*\$(images|catalogs)\s*(?:\+?=|\[)", re.I)
    i = 0
    while i < len(lines):
        start = start_re.match(lines[i])
        if start:
            block = [lines[i]]
            depth = sum(lines[i].count(c) for c in "({") - sum(lines[i].count(c) for c in ")}")
            # The whole logical line: open brackets, or a backtick as the
            # last character. A new assignment to either list always starts
            # its own block.
            while ((depth > 0 or lines[i].endswith("`")) and i + 1 < len(lines)
                   and not start_re.match(lines[i + 1])):
                i += 1
                block.append(lines[i])
                depth += sum(lines[i].count(c) for c in "({") - sum(lines[i].count(c) for c in ")}")
            folder = None
            for line in block:
                found = [q.replace("\\", "/") for pair in re.findall(r"'([^'\r\n]*)'|\"([^\"\r\n]*)\"", line)
                         for q in pair if q]
                if start.group(1).lower() != "catalogs":
                    paths += [normpath(name) for name in found]
                    continue
                if found and "=" in line:
                    # A key line: the catalog, then its members on this line.
                    folder = found[0].rpartition("/")[0]
                    paths.append(normpath(found[0]))
                    found = found[1:]
                # Members, here or on the lines after their key, are in the
                # catalog's folder.
                paths += [normpath((folder + "/" if folder else "") + member) for member in found]
        i += 1
    return paths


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
    check_guards(text)
    require(text.count(PROTECTED_PS) == 1 and text.count("$protectedFdPath =") == 1,
            "The copy must protect the function-driver files at their package paths: " + PROTECTED_PS)
    require("usbdrv/uas/" not in text.lower(), "The copy still names the earlier USBDRV/uas paths")
    require("rdcuas" not in text.replace(PROTECTED_PS, "").lower(),
            "The copy names a UAS file outside its protected pattern")
    require(not [name for name in signing_list(text) if PROTECTED.match(name)],
            "The copy lists a protected function-driver file for signing")
    catalogs = set(re.findall(r"^[ \t]*'(nt-x64/[^']+\.cat)'[ \t]*=[ \t]*@\(", text, re.M))
    require(catalogs == ADDITIONS - {"nt-x64/rdcutest.cer"}, "Unexpected Windows catalog list in the copy")
    for pattern, replacement in changes:
        text = replace_once(text, pattern, lambda _: replacement)
    pattern = r"(DriverVer\\s\*=\\s\*)\d\d/\d\d/\d{4},\d+(?:\\\.\d+){3}"
    return replace_once(text, pattern, lambda match: match[1] + f"{day:%m/%d/%Y}," + version.replace(".", r"\."))


def counts(archive, inventory):
    protected = {name: digest for name, digest in inventory.items() if PROTECTED.match(name)}
    require(len(protected) == 13, "Expected 13 protected function-driver files")
    for family, prefix in PROTECTED_SETS.items():
        extensions = sorted(Path(name).suffix for name in protected if name.startswith(prefix))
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


def check_signed(signed, cut):
    """The signed download before publication: every protected function-driver
    file, the UAS set in nt-x64 and the shared certificate included, as pinned,
    and no other file at a protected path."""
    meta = CUT["load_meta"](cut)
    root, _, _, _, fd = CUT["paths"](meta)
    pins = RUN["inventory_at"](root, fd, meta["pins"]["function"])
    protected = {name: digest for name, digest in pins.items() if PROTECTED.match(name)}
    require(len(protected) == 13, "Expected 13 protected function-driver files")
    with ZipFile(signed) as contents:
        names = {item.filename.lower(): item for item in contents.infolist()}
        require(len(names) == len(contents.infolist()), "Unexpected ZIP member inventory")
        stray = sorted(name for name in names if name.startswith("usbdrv/uas/") or
                       (Path(name).name.startswith("rdcuas") and name not in UAS_FAMILY))
        require(not stray, f"Signed ZIP has UAS files outside the family folders: {stray}")
        found = {name for name in names if PROTECTED.match(name)}
        require(found == protected.keys(),
                f"Signed ZIP protected paths differ: missing {sorted(protected.keys() - found)}, "
                f"extra {sorted(found - protected.keys())}")
        for name, digest in sorted(protected.items()):
            require(sha256(contents.read(names[name])).hexdigest() == digest,
                    f"Signed ZIP changed a pinned function-driver file: {name}")
    print(f"{signed.name}: {len(protected)} pinned function-driver files as released")


if __name__ == "__main__":
    try:
        if sys.argv[1:2] == ["--check-signed"]:
            check_signed(*(Path(arg).resolve() for arg in sys.argv[2:]))
            sys.exit(0)
        prepare(*(Path(arg).resolve() for arg in sys.argv[1:]))
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
