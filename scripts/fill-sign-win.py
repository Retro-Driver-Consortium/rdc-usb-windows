"""Prepare a Windows signing script copy and check its signed downloads.

  python -I -B scripts/fill-sign-win.py <copy.ps1> <cut>
  python -I -B scripts/fill-sign-win.py --make-images <signed zip> <cut> [--signer-thumbprint <sha1 hex>]
  python -I -B scripts/fill-sign-win.py --check-signed <signed zip> <cut> [--signer-thumbprint <sha1 hex>]

The copy must protect the pinned function-driver files at their package paths
(the UAS set in nt-x64/, design record 0072, section 2.4) and sign none of them.
--check-signed holds the signed download, before publication, to the pinned
bytes of every protected file and refuses a UAS file outside the family folders.
From 0.1.9.0 it also checks both F6 images and their hashes beside the ZIP.
For the manual signing return, both modes compare the signed ZIP to the
verified unsigned cut. They check Authenticode before using the signed bytes
to check or build the F6 images.
"""

from difflib import unified_diff
from hashlib import sha256
import argparse
import json
import os
import posixpath
from pathlib import Path
import re
import runpy
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import BadZipFile, ZipFile

RUN = runpy.run_path(str(Path(__file__).with_name("cut-run.py")))
CUT = RUN["CUT"]
AUDIT = runpy.run_path(str(Path(__file__).with_name("audit-release.py")))
require, replace_once, blob = (RUN[name] for name in ("require", "replace_once", "blob"))
# The signed UAS set sits in nt-x64/ beside rdcuxhci.inf (design record 0072,
# section 2.2); the other signed sets keep their USBDRV folders.
PROTECTED = re.compile(r"^(?:USBDRV/(?:audio|gamepad|midi|serial)/nt-x64/|nt-x64/rdcuas\.(?:inf|sys|cat)$|"
                       r"(?:.*/)?rdc-usb-function-drivers\.cer$)", re.I)
PROTECTED_SETS = {"audio": "usbdrv/audio/nt-x64/", "gamepad": "usbdrv/gamepad/nt-x64/",
                  "midi": "usbdrv/midi/nt-x64/", "uas": "nt-x64/rdcuas."}
# The 64-bit serial set: whole when the pinned release has it, else absent
# (design record 0280, "Setup on 64-bit Windows").
PROTECTED_SERIAL = {f"usbdrv/{name}" for name in RUN["SERIAL_X64_SOURCES"]}
# Where the UAS files may be in a download (verify-downloads.py's UAS_FAMILY).
UAS_FAMILY = {
    "98-me/rdcuas.inf", "98-me/rdcuas.sys", "98-me/rdcuasio.inf", "98-me/rdcuasio.pdr",
    "nt-x86/rdcuas.inf", "nt-x86/rdcuas.sys",
    "nt-x64/rdcuas.inf", "nt-x64/rdcuas.sys", "nt-x64/rdcuas.cat",
}
# The signing script's own pattern for the same files: the copy must use it
# for its exclusion and for Confirm-PreservedFd, and sign none of them.
PROTECTED_PS = ("$protectedFdPath = '^(?:USBDRV/(?:audio|gamepad|midi|serial)/nt-x64/|"
                r"nt-x64/rdcuas\.(?:inf|sys|cat)$|(?:.*/)?rdc-usb-function-drivers\.cer$)'")
CATALOG_MEMBERS = {
    "nt-x64/rdcuxhci.cat": ("rdcuxhci.inf", "rdcuxhci.sys"),
    "nt-x64/cm/rdcucm.cat": ("rdcucm.inf", "rdcucm.sys"),
    "nt-x64/cm/rdcucmf.cat": ("rdcucmf.inx", "rdcucm.sys"),
    "nt-x64/cm/tbnet/rdcunet.cat": ("rdcunet.inf", "rdcunet.sys", "rdcunet6.sys"),
}
SIGNING_CERT = "nt-x64/rdcutest.cer"
ADDITIONS = CATALOG_MEMBERS.keys() | {SIGNING_CERT}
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
    require(catalogs == CATALOG_MEMBERS.keys(), "Unexpected Windows catalog list in the copy")
    for pattern, replacement in changes:
        text = replace_once(text, pattern, lambda _: replacement)
    pattern = r"(DriverVer\\s\*=\\s\*)\d\d/\d\d/\d{4},\d+(?:\\\.\d+){3}"
    return replace_once(text, pattern, lambda match: match[1] + f"{day:%m/%d/%Y}," + version.replace(".", r"\."))


def protected_files(inventory):
    protected = {name: digest for name, digest in inventory.items() if PROTECTED.match(name)}
    serial = {name for name in protected if name.startswith("usbdrv/serial/")}
    require(not serial or serial == PROTECTED_SERIAL, "Incomplete protected serial payload")
    require(len(protected) - len(serial) == 13, "Expected 13 protected function-driver files beside the serial set")
    return protected


def counts(archive, inventory):
    protected = protected_files(inventory)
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
    commit, version = meta["commit"], CUT["cut_version"](meta)
    pack = CUT["PACK"]
    archive, *images = [cut / "downloads" / name for name in pack["downloads"](version)]
    digest = pack["zip_digest"](archive)
    require(pack["F6"]["hash_path"](archive).read_text(encoding="ascii").split() == [digest, archive.name],
            "Unsigned ZIP disagrees with its verified sidecar")
    image_reports = []
    for image in images:
        sidecar = pack["F6"]["hash_path"](image)
        image_digest = pack["zip_digest"](image)
        require(sidecar.read_bytes() == pack["manifest"]({image.name: image_digest}),
                f"Unsigned image {image.name} disagrees with its verified sidecar")
        image_reports.append(f"{image.name} {image_digest} ({sidecar.name})")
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
    print(f"{archive.name} {digest}")
    for report in image_reports:
        print(report)
    print(f"Build {commit} inventory {inventory}")
    print(f"Signing input: one ZIP, {entries} signed entries, {infs} INF/INX, zero external hashes")
    print(f"Parsed copy and wrote {diff}")
    print("Verification defaults to the approved release certificate.")
    print("For a rehearsal with another certificate, add --signer-thumbprint '<SHA-1 thumbprint>'.")
    mode = "--make-images" if images else "--check-signed"
    print("Use the signed ZIP in the publication folder.")
    print(f"  & {quoted(sys.executable)} -I -B {quoted(Path(__file__).resolve())} "
          f"{mode} '<signed zip>' {quoted(cut)}")


def check_single_signature(path, embedded):
    # Authenticode reports one signature. Reject secondary signatures so
    # its certificate check covers the entire signing envelope.
    data = path.read_bytes()
    if embedded:
        pe, = struct.unpack_from("<I", data, 60)
        optional = pe + 24
        require(data[pe:pe + 4] == b"PE\0\0" and data[optional:optional + 2] == b"\x0b\x02",
                "expected an x64 PE image")
        offset, size = struct.unpack_from("<II", data, optional + 112 + 4 * 8)
        require(offset > 0 and size >= 8 and offset + size <= len(data), "invalid certificate table")
        length, revision, kind = struct.unpack_from("<IHH", data, offset)
        require(8 <= length <= size and ((length + 7) & ~7) == size and
                (revision, kind) == (0x200, 2), "expected one embedded signature")
        data = data[offset + 8:offset + length]
        # WIN_CERTIFICATE can include alignment bytes after ContentInfo.
        require(len(data) >= 2, "missing embedded signature")
        size_byte = data[1]
        width = size_byte & 0x7f if size_byte & 0x80 else 0
        require(size_byte != 0x80 and width <= 4 and len(data) >= 2 + width,
                "invalid signature length")
        size = int.from_bytes(data[2:2 + width], "big") if width else size_byte
        end = 2 + width + size
        require(0 <= len(data) - end < 8 and not any(data[end:]), "invalid signature padding")
        data = data[:end]

    der = AUDIT["DER"]

    def children(field):
        _, start, end = field
        return der(data, start, end)

    # ContentInfo wraps SignedData, whose last field is the signerInfos SET.
    outer = der(data, 0, len(data))
    require(len(outer) == 1 and outer[0][0] == 0x30, "invalid signature envelope")
    content = children(outer[0])
    require(len(content) == 2 and content[1][0] == 0xa0, "invalid signature content")
    message = children(content[1])
    require(len(message) == 1 and message[0][0] == 0x30, "invalid signed message")
    fields = children(message[0])
    require(fields and fields[-1][0] == 0x31, "missing signer set")
    signers = children(fields[-1])
    require(len(signers) == 1 and signers[0][0] == 0x30, "expected one signer")
    signer = children(signers[0])
    if signer and signer[-1][0] == 0xa1:
        for attribute in children(signer[-1]):
            fields = children(attribute)
            # SPC_NESTED_SIGNATURE_OBJID (1.3.6.1.4.1.311.2.4.1).
            require(not any(tag == 6 and data[start:end] == bytes.fromhex("2b060104018237020401")
                            for tag, start, end in fields), "unexpected nested signature")


def verify_signed_files(cut, meta, base, windows, signer_thumbprint):
    plan = cut / "signing-plan.json"
    if meta["sign"] == "None":
        # Manual signing has no receipt. Use the cut's fixed additions and
        # the Windows images identified by its unsigned inventory.
        plan = base / "signing-plan.json"
        receipt = {"Images": sorted(windows - ADDITIONS),
                   "Catalogs": [{"Path": name, "Members": members}
                                for name, members in CATALOG_MEMBERS.items()]}
        plan.write_text(json.dumps(receipt), encoding="ascii")
    else:
        receipt = json.loads(plan.read_text(encoding="ascii"))
    images = set(receipt["Images"])
    catalogs = {row["Path"] for row in receipt["Catalogs"]}
    require(images and catalogs and (images | catalogs) == windows - {SIGNING_CERT},
            "Unexpected signed Windows x64 inventory")
    for name in sorted(images | catalogs):
        try:
            check_single_signature(base / name, embedded=name in images)
        except (ValueError, struct.error) as error:
            raise ValueError(f"{name}: {error}") from error

    for row in receipt["Catalogs"]:
        AUDIT["check_catalog_members"](base / row["Path"], row["Members"])
    verifier = Path(__file__).with_name("verify-release-signing.ps1")
    signer = [] if signer_thumbprint is None else ["-SignerThumbprint", signer_thumbprint]
    result = subprocess.run(CUT["PS"](verifier, "-Base", base, "-Plan", plan, *signer),
                            capture_output=True, text=True, errors="replace")
    require(result.returncode == 0, "Authenticode verification failed: " + result.stderr.strip())


def verify_manual_return(cut, meta, base, version, signed_hashes, protected):
    pack = CUT["PACK"]
    path = cut / "downloads" / pack["downloads"](version)[0]
    with path.open("rb") as stream:
        # The final ZIP includes the release texts the packer adds after
        # the cut records its staged unsigned inventory.
        require(pack["VERIFY"]["digest"](stream) == meta.get("final_zip_sha256"),
                "Unsigned ZIP differs from the cut's verified ZIP")
        stream.seek(0)
        with ZipFile(stream) as unsigned:
            entries = pack["VERIFY"]["archive_entries"](unsigned)
            original = pack["VERIFY"]["sums"](unsigned.read(entries["sha256.txt"]))
            images = {name for name in original if name.startswith("nt-x64/")
                      and name.endswith(".sys") and name not in protected}
            CUT["verify_signing_delta"](original, signed_hashes, images, CATALOG_MEMBERS.keys(),
                                        certificate=SIGNING_CERT in signed_hashes)
            for name in sorted(images):
                before = base / "unsigned.sys"
                before.write_bytes(unsigned.read(entries[name]))
                require(AUDIT["BOOT"]["sip_hash"](before) == AUDIT["BOOT"]["sip_hash"](base / name),
                        f"{name}: signed driver differs from the unsigned cut")


def check_signed(signed, cut, *, signer_thumbprint=None, make_images=False):
    """The signed download before publication: every protected function-driver
    file, the UAS set in nt-x64 and the shared certificate included, as pinned,
    and no other file at a protected path."""
    if signer_thumbprint is not None:
        require(CUT["HEX40"].fullmatch(signer_thumbprint), "Expected a 40-digit SHA-1 signer thumbprint")
    meta = CUT["load_meta"](cut)
    root, _, _, _, fd = CUT["paths"](meta)
    pack = CUT["PACK"]
    version = CUT["cut_version"](meta)
    f6 = CUT["version_has_f6"](version)
    require(not make_images or f6, f"{version} has no release F6 images")
    expected = pack["downloads"](version)[0]
    require(signed.name == expected, f"Expected signed ZIP name {expected}, got {signed.name}")
    pins = RUN["inventory_at"](root, fd, meta["pins"]["function"])
    protected = protected_files(pins)
    with signed.open("rb") as stream, ZipFile(stream) as contents:
        if make_images and meta["sign"] != "None":
            stream.seek(0)
            require(pack["VERIFY"]["digest"](stream) == meta.get("final_zip_sha256"),
                    "Signed ZIP differs from the cut's verified ZIP")
        names = pack["VERIFY"]["archive_entries"](contents)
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
        hashes, _ = pack["VERIFY"]["verify_versioned_archive"](
            contents, version, meta["scope"], root, candidate=True)
        if "integrate.txt" in names:
            guide = contents.read(names["integrate.txt"]).lower()
            if SIGNING_CERT.replace("/", "\\").encode("ascii") in guide:
                require(SIGNING_CERT in hashes, f"Signed ZIP is missing {SIGNING_CERT} required by INTEGRATE.TXT")
        windows = {name for name in hashes if name.startswith("nt-x64/")
                   and name.endswith((".sys", ".cat", ".cer")) and name not in protected}
        images = pack["f6_image_names"](version) if f6 else {}
        day = CUT["release_day"](meta["date"])
        for name in hashes:
            if name not in pins and name.endswith((".inf", ".inx")):
                AUDIT["check_inf_stamp"](name, contents.read(names[name]), day, version,
                                         required=name == "nt-x64/rdcuxhci.inf")
        with TemporaryDirectory(prefix="signed-f6-") as temp:
            base = Path(temp)
            for family in images:
                (base / family).mkdir()
            for name, entry in names.items():
                parent = name.rpartition("/")[0]
                if (parent in images or name in windows or
                        (name.startswith("nt-x64/") and name.endswith((".inf", ".inx")))):
                    require(not any(Path(part).is_reserved() for part in name.split("/")),
                            f"Unsafe archive path: {entry.filename!r}")
                    path = base / name
                    path.parent.mkdir(parents=True, exist_ok=True)
                    with path.open("xb") as output:
                        output.write(contents.read(entry))
            if meta["sign"] == "None":
                verify_manual_return(cut, meta, base, version, hashes, protected)
            verify_signed_files(cut, meta, base, windows, signer_thumbprint)
            if make_images:
                pack["F6"]["make_download_images"](signed.parent, base, root, images, version=version)
            if f6:
                pack["F6"]["check_download_images"](signed.parent, base, root, images, version=version)
    print(f"{signed.name}: {len(protected)} pinned function-driver files as released")


if __name__ == "__main__":
    try:
        if sys.argv[1:2] in (["--check-signed"], ["--make-images"]):
            parser = argparse.ArgumentParser(prog=f"{Path(__file__).name} {sys.argv[1]}", allow_abbrev=False)
            parser.add_argument("signed_zip", type=Path)
            parser.add_argument("cut", type=Path)
            parser.add_argument("--signer-thumbprint", metavar="SHA1",
                                help="Override the approved release certificate for a rehearsal")
            args = parser.parse_args(sys.argv[2:])
            check_signed(args.signed_zip.resolve(), args.cut.resolve(), signer_thumbprint=args.signer_thumbprint,
                         make_images=sys.argv[1] == "--make-images")
            sys.exit(0)
        prepare(*(Path(arg).resolve() for arg in sys.argv[1:]))
    except (OSError, ValueError, BadZipFile, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
