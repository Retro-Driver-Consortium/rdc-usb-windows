"""Toolchain-free fixtures for the release cut runner."""

from contextlib import nullcontext
from datetime import date
from hashlib import sha1, sha256
import os
import re
from pathlib import Path
import runpy
import struct
import subprocess
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import Mock, patch
from zipfile import ZipFile

SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"
RUN = runpy.run_path(str(SCRIPTS / "cut-run.py"))
CUT = RUN["CUT"]
PS = CUT["PS"]
GIT = RUN["git"]
DAY = date(2027, 1, 2)
SIGN_TEMPLATE = r"""throw 'The parse fixture must never be executed'
$root = 'C:\fixture'
$inputDir = Join-Path $root 'out\dl'
# Unsigned inputs from bcf186819e0f.
$inputs = [ordered]@{
    'rdcu-release.zip' = 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa'
    'rdcu-qemu.zip' = 'bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb'
}
$catalogs = @{
    'nt-x64/rdcuxhci.cat' = @('rdcuxhci.inf', 'rdcuxhci.sys')
    'nt-x64/cm/rdcucm.cat' = @('rdcucm.inf', 'rdcucm.sys')
    'nt-x64/cm/rdcucmf.cat' = @('rdcucmf.inx', 'rdcucm.sys')
    'nt-x64/cm/tbnet/rdcunet.cat' = @('rdcunet.inf', 'rdcunet.sys', 'rdcunet6.sys')
}
$baseZips = @('rdcu-release.zip', 'rdcu-qemu.zip')
$protectedFdPath = '^(?:USBDRV/(?:audio|gamepad|midi|serial)/nt-x64/|nt-x64/rdcuas\.(?:inf|sys|cat)$|(?:.*/)?rdc-usb-function-drivers\.cer$)'
# The guards name protected paths; they sign nothing.
if (@($protectedFdHashes.Keys | Where-Object { $_ -clike 'USBDRV/rdc-usb-function-drivers.cer' }).Count -ne 1) { throw 'One shared certificate' }
# CRLF checkout of the inventory from Windows build commit bcf186819e0f.
if ($fdInventoryHash -cne 'A8D7E9447E91450F9E2DF7125526EF6ED3654D04422287511EC40EDAE20A9321') {
    throw 'Unexpected function-driver inventory hash'
}
$driverVer[0].Line -notmatch '^\s*DriverVer\s*=\s*11/30/2026,0\.1\.1\.0\s*(?:;.*)?$'
if ($inputs.Count -ne 3 -or $expectedFileEntries -ne 1302 -or $expectedOwnedInfs -ne 94) {
    throw 'Unexpected counts'
}
$expectedSummary = ('1057 external hashes verified, 0 finding(s)') -f $inputs.Count
if ($summary[0] -cne $expectedSummary) { throw 'Unexpected summary' }
function Confirm-PreservedFd([string]$Tree) {
    $actual = @(Get-RelativeFiles $Tree | Where-Object { $_ -match $protectedFdPath })
    if ($actual.Count -ne $protectedFdHashes.Count -or
        @(Compare-Object @($protectedFdHashes.Keys) $actual -CaseSensitive).Count -ne 0) {
        throw "Unexpected protected FD files in $Tree"
    }
    foreach ($member in $actual) {
        if ((Get-Sha256 (Join-Path $Tree $member)) -cne $protectedFdHashes[$member]) {
            throw "Pinned FD file differs in $Tree for $member"
        }
    }
}
foreach ($name in $inputs.Keys) {
    if ($name -in $baseZips) { Confirm-PreservedFd $tree }
}
Invoke-Sign $file
foreach ($name in $baseZips) {
    Confirm-PreservedFd $tree
}
$env:RDCU_DRIVERVER_DATE = '11/30/2026'
$releaseDay = [datetime]::new(2026, 11, 30)
"""

PROTECTED_LINE = next(line for line in SIGN_TEMPLATE.splitlines() if line.startswith("$protectedFdPath = "))


def package_path(name):
    # The UAS set is in the family folder (design record 0072, section 2.2).
    return name[len("uas/"):] if name.startswith("uas/") else "USBDRV/" + name


class CutRunTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.work = Path(work.name)

    def commit(self, repo, message):
        subprocess.run(["git", "-C", repo, "-c", "user.name=Fixture",
                        "-c", "user.email=fixture@example.invalid", "-c", "commit.gpgsign=false", "commit",
                        "--allow-empty", "-qm", message], check=True)
        return RUN["git"](repo, "rev-parse", "HEAD")

    def repo(self, name):
        repo = self.work / name
        GIT(self.work, "init", "-q", repo)
        GIT(repo, "config", "--local", "core.autocrlf", "false")
        GIT(repo, "config", "--local", "core.safecrlf", "false")
        return repo

    def put(self, root, path, content):
        target = root / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(content.encode("ascii") if isinstance(content, str) else content)
        return target

    def save(self, root, message):
        GIT(root, "add", "-A")
        return self.commit(root, message)

    def version(self, repo, patch_number=3, *, version=None):
        if version is None:
            version = (1, 2, patch_number, 4)
        self.put(repo, "src/include/rdcu_version.h", "".join(
            f"#define RDCU_VERSION_{name} {number}\n"
            for name, number in zip(("MAJOR", "MINOR", "PATCH", "BUILD"), version)))

    def class_payload(self, fd, windows):
        entries = {}
        for family, name in (("audio", "rdcuaud"), ("gamepad", "rdcupad"),
                             ("midi", "rdcumidi"), ("uas", "rdcuas")):
            for ext in ("cat", "inf", "sys"):
                entries[f"{family}/nt-x64/{name}.{ext}"] = f"{family} {ext}".encode("ascii")
        entries["rdc-usb-function-drivers.cer"] = b"test certificate contents"
        manifest = "## Release Fixture (1.2.3.4), 2027-01-02\n"
        rows = []
        for name, data in entries.items():
            digest = sha256(data).hexdigest()
            self.put(fd, f"releases/{name}", data)
            manifest += f"| `{name}` | {len(data)} | `{digest}` |\n"
            # The game pad files of the pin are not carried (design record 0288).
            if not name.startswith("gamepad/"):
                rows.append(f"{digest}  {package_path(name)}  {name}\n")
        self.put(fd, "releases/MANIFEST.md", manifest)
        pin = self.save(fd, "class release")
        self.put(windows, RUN["INVENTORY"], f"# Pin {pin}, releases/MANIFEST.md.\n"
                 "# Function-driver release 1.2.3.4, DriverVer=01/02/2027,1.2.3.4.\n" + "".join(rows))
        return pin, entries

    def cut_inputs(self, version=(1, 2, 3, 4)):
        windows, core, fd = (self.repo(name) for name in ("windows", "core", "function"))
        old_core = self.commit(core, "base core")
        old_fd, _ = self.class_payload(fd, windows)
        for key, path in RUN["PIN_PATHS"].items():
            self.put(windows, path, (old_fd if key == "function" else old_core) + "\n")
        self.put(windows, "scripts/driverver.ps1", '$script:ClassReleaseDate = "01/02/2027"\n')
        hashes = {dest.lower(): digest for digest, dest, _ in (
            row.split() for row in (windows / RUN["INVENTORY"]).read_text().splitlines()
            if not row.startswith("#"))}
        source = self.put(windows, RUN["INSTALLER_SOURCE"], "".join(
            f'#define {macro} "{hashes[dest]}"\r\n'
            for macro, dest in RUN["INSTALLER_CLASS_TRUST"].items()))
        self.put(windows, RUN["INSTALLER_ARRIVAL"], "file_here\tsha256_here\r\n"
                 f'{RUN["INSTALLER_SOURCE"]}\t{sha256(source.read_bytes()).hexdigest()}\r\n')
        self.version(windows, version=version)
        candidate = self.save(windows, "Windows pins")
        return (windows, core, fd), candidate, old_core, old_fd

    def test_fill_parses_template_copy_and_preserves_hash_guard(self):
        root, fd = self.repo("windows' copy"), self.repo("function")
        pin, entries = self.class_payload(fd, root)
        commit = self.save(root, "pinned inventory")
        cut = self.work / "cut"
        downloads = cut / "downloads"
        downloads.mkdir(parents=True)
        meta = dict(sign="None", commit=commit, version="1.2.3.4", date=DAY.isoformat(),
                    root=str(root), tooling=str(root), core=str(fd), ehci=str(fd), function=str(fd),
                    pins={"function": pin})
        CUT["save_meta"](cut, meta)
        for gate in ("verify-final-downloads", "final-version", "final-base-catalogs"):
            CUT["report"](cut, gate, True, 0, cut / "fixtur\u00e9 log")
        self.assertTrue((cut / "CUT-REPORT.txt").read_bytes().isascii())
        name, *images = CUT["PACK"]["downloads"](meta["version"])
        archive = downloads / name
        with ZipFile(archive, "w") as zipped:
            for path, data in entries.items():
                if not path.startswith("gamepad/"):
                    zipped.writestr(package_path(path), data)
        archive.with_suffix(".zip.sha256").write_bytes(CUT["PACK"]["manifest"](
            {name: CUT["PACK"]["zip_digest"](archive)}))
        for name in images:
            image = self.put(downloads, name, name.encode("ascii"))
            self.put(downloads, name + ".sha256", CUT["PACK"]["F6"]["image_manifest"](image))
        templates = {"shape": SIGN_TEMPLATE.encode("ascii")}
        if os.environ.get("RDCU_CUT_SIGN_TEMPLATE"):
            templates["actual"] = Path(os.environ["RDCU_CUT_SIGN_TEMPLATE"]).read_bytes()
        for label, template in templates.items():
            with self.subTest(template=label):
                copy = self.put(self.work, label + ".ps1", template)
                result = subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "fill-sign-win.py", copy, cut],
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("--make-images '<signed zip>'", result.stdout)
                for image in images:
                    self.assertIn(image + ".sha256", result.stdout)
                digest = sha256((root / RUN["INVENTORY"]).read_bytes()).hexdigest().upper()
                text = copy.read_text(encoding="ascii")
                self.assertIn(f"if ($fdInventoryHash -cne '{digest}') {{", text)
                self.assertIn("windows'' copy", text)
                self.assertIn("$expectedFileEntries -ne 15 -or $expectedOwnedInfs -ne 3", text)
                self.assertTrue(copy.with_suffix(".ps1.diff").is_file())
        sidecar = downloads / (images[0] + ".sha256")
        original = sidecar.read_bytes()
        sidecar.write_bytes(b"wrong digest")
        copy = self.put(self.work, "wrong-image-digest.ps1", SIGN_TEMPLATE)
        fill = runpy.run_path(str(SCRIPTS / "fill-sign-win.py"))
        with self.assertRaisesRegex(ValueError, "Unsigned image .* disagrees with its verified sidecar"):
            fill["prepare"](copy, cut)
        self.assertEqual(copy.read_bytes(), SIGN_TEMPLATE.encode("ascii"))
        sidecar.write_bytes(original)
        # The copy protects the UAS set at its package path and signs none of it.
        earlier = SIGN_TEMPLATE.replace("(?:audio|gamepad|midi|serial)/nt-x64/|nt-x64/rdcuas\\.(?:inf|sys|cat)$|",
                                        "(?:audio|gamepad|midi|uas)/nt-x64/|")
        def listing(line):
            return SIGN_TEMPLATE.replace("$baseZips = @(", line + "\n$baseZips = @(")
        for label, template, message in (
                ("earlier", earlier, "must hold this guard line once"),
                ("commented-pattern", SIGN_TEMPLATE.replace("$protectedFdPath = '", "# $protectedFdPath = '"),
                 "must hold this guard line once"),
                ("dead-pattern", SIGN_TEMPLATE.replace("$protectedFdPath = '^", "if ($false) { $protectedFdPath = '^")
                 .replace("cer$)'\n", "cer$)' }\n"), "must hold this guard line once"),
                ("twice-pattern", SIGN_TEMPLATE.replace("$baseZips = @(", PROTECTED_LINE + "\n$baseZips = @("),
                 "must hold this guard line once"),
                ("unused-pattern", SIGN_TEMPLATE.replace("$_ -match $protectedFdPath", "$_ -match $other"),
                 "must hold Confirm-PreservedFd once"),
                ("weakened-function", SIGN_TEMPLATE.replace('throw "Pinned FD file differs', '# throw "Pinned FD file differs'),
                 "must hold Confirm-PreservedFd once"),
                ("commented-calls", SIGN_TEMPLATE.replace("    Confirm-PreservedFd $tree\n", "    # Confirm-PreservedFd $tree\n"),
                 "must hold this guard line once"),
                ("dead-calls", SIGN_TEMPLATE.replace("    if ($name -in $baseZips) { Confirm-PreservedFd $tree }",
                                                     "    if ($false) { Confirm-PreservedFd $tree }"),
                 "must hold this guard line once"),
                ("extra-call", SIGN_TEMPLATE.replace("Invoke-Sign $file\n", "Invoke-Sign $file\nif ($false) { Confirm-PreservedFd $tree }\n"),
                 "only at its two guard lines"),
                ("member-line", listing("$catalogs['nt-x64/extra.cat'] = @(\n    'rdcuas.inf'\n)"),
                 "names a UAS file outside"),
                ("case-image", listing("$Images += @('USBDRV/midi/nt-x64/rdcumidi.sys')"),
                 "lists a protected function-driver file"),
                ("dotted-member", listing("$CATALOGS['nt-x64/extra.cat'] = @('../USBDRV/./gamepad/nt-x64/rdcupad.sys')"),
                 "lists a protected function-driver file"),
                ("continued-member", listing("$CATALOGS['nt-x64/nested/second.cat'] = `\n    @('../../USBDRV/./gamepad/nt-x64/rdcupad.sys')"),
                 "lists a protected function-driver file"),
                ("spaced-backtick", listing("$catalogs['nt-x64/extra.cat'] = @() ` \n$images += @(\n    'USBDRV/gamepad/nt-x64/rdcupad.sys'\n)"),
                 "lists a protected function-driver file"),
                ("comment-backtick", listing("$catalogs['nt-x64/extra.cat'] = @() # see below `\n$images += @(\n    'USBDRV/gamepad/nt-x64/rdcupad.sys'\n)"),
                 "lists a protected function-driver file"),
                ("trailing-space-call", SIGN_TEMPLATE.replace("    Confirm-PreservedFd $tree\n", "    Confirm-PreservedFd $tree \n"),
                 "must hold this guard line once"),
                ("cased-extra-call", SIGN_TEMPLATE.replace("Invoke-Sign $file\n", "Invoke-Sign $file\nif ($false) { confirm-preservedfd $tree }\n"),
                 "only at its two guard lines"),
                ("listed",listing("$images = @(\n    'nt-x64/rdcuas.sys'\n)"), "names a UAS file outside"),
                ("inline", listing("$images = @('nt-x64/rdcuas.inf')"), "names a UAS file outside"),
                ("quoted", listing('$images += @("USBDRV\\gamepad\\nt-x64\\rdcupad.sys")'),
                 "lists a protected function-driver file"),
                ("image", listing("$images = @(\n    'nt-x64/rdcuxhci.sys',\n    'USBDRV/midi/nt-x64/rdcumidi.sys'\n)"),
                 "lists a protected function-driver file"),
                ("member", listing("$catalogs['USBDRV/audio/nt-x64/rdcuaud.cat'] = @('rdcuaud.inf')"),
                 "lists a protected function-driver file")):
            with self.subTest(refused=label):
                self.assertNotEqual(template, SIGN_TEMPLATE)
                copy = self.put(self.work, label + ".ps1", template.encode("ascii"))
                result = subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "fill-sign-win.py", copy, cut],
                                        capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stderr)
                self.assertEqual(copy.read_bytes(), template.encode("ascii"))
        # Members on the lines after their catalog key are in its folder.
        signing_list = runpy.run_path(str(SCRIPTS / "fill-sign-win.py"))["signing_list"]
        self.assertEqual(signing_list("$catalogs = [ordered]@{\n    'nt-x64/a.cat' = @(\n        'a.inf',\n"
                                      "        'a.sys'\n    )\n}\nif ($_ -clike 'USBDRV/x.cer') { }\n"),
                         ["nt-x64/a.cat", "nt-x64/a.inf", "nt-x64/a.sys"])
        # A backtick followed by a space continues nothing, so a standalone array after it is not listed.
        self.assertEqual(signing_list("$images = @('nt-x64/a.sys') ` \n@('USBDRV/gamepad/nt-x64/rdcupad.sys')\n"),
                         ["nt-x64/a.sys"])
        # The signed download keeps every pinned function-driver file.
        def check_signed(members):
            signed = self.work / "rdc-usb-windows-0.1.8.0.zip"
            with ZipFile(signed, "w") as zipped:
                for path, data in members.items():
                    zipped.writestr(path, data)
            return subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "fill-sign-win.py",
                                   "--check-signed", signed, cut, "--signer-thumbprint", "a" * 40],
                                  capture_output=True, text=True)
        pinned = {package_path(path): data for path, data in entries.items() if not path.startswith("gamepad/")}
        CUT["save_meta"](cut, dict(meta, version="0.1.8.0"))
        for label, members, message in (
                ("resigned", dict(pinned, **{"nt-x64/rdcuas.cat": b"re-signed"}), "changed a pinned"),
                ("missing", {k: v for k, v in pinned.items() if k != "nt-x64/rdcuas.sys"}, "missing ['nt-x64/rdcuas.sys']"),
                ("inf-missing", {k: v for k, v in pinned.items() if k != "nt-x64/rdcuas.inf"}, "missing ['nt-x64/rdcuas.inf']"),
                ("inf-changed", dict(pinned, **{"nt-x64/rdcuas.inf": b"edited"}), "changed a pinned"),
                ("misplaced", dict(pinned, **{"nt-x86/rdcuas.cat": b"uas cat"}), "outside the family folders"),
                ("earlier", dict(pinned, **{"USBDRV/uas/nt-x64/rdcuas.cat": b"uas cat"}), "outside the family folders")):
            with self.subTest(signed=label):
                result = check_signed(members)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stderr)

    def test_signing_default_matches_the_documented_release_certificate(self):
        helper = (SCRIPTS / "verify-release-signing.ps1").read_text(encoding="ascii")
        default = re.search(r'\$approvedThumbprint = "([0-9A-F]{40})"', helper)
        self.assertIsNotNone(default)
        for name in ("releases/README.md", "docs/using/release-notes.md"):
            with self.subTest(document=name):
                doc = (SCRIPTS.parent / name).read_text(encoding="ascii")
                thumbprint = re.search(r'nt-x64/rdcutest\.cer`\s*\((?:SHA-1 )?thumbprint\s+`([0-9A-F]{40})`', doc)
                self.assertIsNotNone(thumbprint)
                self.assertEqual(thumbprint[1], default[1])

    def test_publication_signer_thumbprint_is_optional_and_validated(self):
        for mode in ("--make-images", "--check-signed"):
            for flags, error in (([], "cut.json"),
                                 (["--signer-thumbprint", "a" * 39], "40-digit SHA-1")):
                with self.subTest(mode=mode, flags=flags):
                    result = subprocess.run(
                        [sys.executable, "-I", "-B", SCRIPTS / "fill-sign-win.py",
                         mode, self.work / "return.zip", self.work, *flags],
                        capture_output=True, text=True)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(error, result.stderr)

    def test_protected_files_take_the_64_bit_serial_set_whole_or_not_at_all(self):
        script = runpy.run_path(str(SCRIPTS / "fill-sign-win.py"))
        check, serial = script["protected_files"], script["PROTECTED_SERIAL"]
        pins = {f"usbdrv/{group}/nt-x64/driver.{ext}": "0" for group in ("audio", "midi")
                for ext in ("inf", "sys", "cat")}
        pins.update({f"nt-x64/rdcuas.{ext}": "0" for ext in ("inf", "sys", "cat")})
        pins["usbdrv/rdc-usb-function-drivers.cer"] = "0"
        pins["usbdrv/serial/nt-x86/rdcuser.sys"] = "0"
        self.assertEqual(len(serial), 4)
        self.assertEqual(len(check(pins)), 10)
        self.assertEqual(serial & check({**pins, **dict.fromkeys(serial, "1")}).keys(), serial)
        for missing in serial:
            with self.subTest(missing=missing), self.assertRaisesRegex(ValueError, "Incomplete protected serial"):
                check({**pins, **dict.fromkeys(serial - {missing}, "1")})

    def test_signed_f6_downloads_use_signed_zip_bytes(self):
        for serial in (False, True):
            with self.subTest(serial=serial), tempfile.TemporaryDirectory(dir=self.work) as work:
                self.signed_f6_downloads(Path(work), serial)

    def signed_f6_downloads(self, work, serial):
        script = runpy.run_path(str(SCRIPTS / "fill-sign-win.py"))
        check = script["check_signed"]
        pack = script["CUT"]["PACK"]
        verify, f6 = pack["VERIFY"], pack["F6"]
        root = SCRIPTS.parent
        cut = work / "cut"
        cut.mkdir()
        version = "0.1.9.0"
        meta = dict(version=version, scope="noboot", sign="None", date=DAY.isoformat(),
                    root=str(root), tooling=str(root), core=str(root), ehci=str(root),
                    function=str(root), pins={"function": "fixture"})
        images = pack["f6_image_names"](version)
        archive = work / pack["downloads"](version)[0]
        pinned = {f"usbdrv/{group}/nt-x64/driver.{ext}": b"pinned"
                  for group in ("audio", "midi") for ext in ("inf", "sys", "cat")}
        pinned.update({f"nt-x64/rdcuas.{ext}": b"pinned" for ext in ("inf", "sys", "cat")})
        pinned["usbdrv/rdc-usb-function-drivers.cer"] = b"pinned"
        if serial:
            pinned.update(dict.fromkeys(script["PROTECTED_SERIAL"], b"pinned"))
        pins = {name: sha256(data).hexdigest() for name, data in pinned.items()}
        required = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"] | verify["OLDER_REQUIRED"]
        required |= {"98-me/fe/rdcuxhci.inf", "98-me/rdcuxhci.sys", "98-me/rdcuxhci.inf", "98-me/rdcumsio.pdr"}
        required |= {f"tools/rdcuinst/{tool}.exe" for tool in
                     ("rdcudi", "rdcuwiz", "rdcuscr", "rdcufin", "rdcuin64",
                      "rdcuwz64", "rdcusc64", "rdcufn64", "rdcuwz31")}
        files = {**dict.fromkeys(required, b"fixture"), **pinned}
        files.update({name: (root / template).read_bytes()
                      for name, (template, _) in f6["F6_TEMPLATES"].items()})
        files.update({"nt-x86/rdcuxhci.sys": b"x86 driver",
                      "nt-x86/rdcuhlpr.sys": b"helper",
                      "nt-x86/rdcuxhci.inf": b"[Version]\r\n",
                      "integrate.txt": (root / "docs/using/integrate.txt").read_bytes(),
                      "settings.txt": (root / verify["SETTINGS_SOURCE"]).read_bytes()})
        # Keep the published signature and catalog valid while exercising the
        # return checks. The separate stale case uses the current cut stamp.
        driver_name = "nt-x64/rdcuxhci.sys"
        catalog_name = "nt-x64/rdcuxhci.cat"
        cert_name = "nt-x64/rdcutest.cer"
        inf_name = "nt-x64/rdcuxhci.inf"
        for name in (driver_name, catalog_name, cert_name, inf_name):
            files[name] = (root / "releases/0.1.1.0" / name).read_bytes()
        signed_driver = files[driver_name]
        pe, = struct.unpack_from("<I", signed_driver, 60)
        directory = pe + 24 + 112 + 4 * 8
        cert_offset, = struct.unpack_from("<I", signed_driver, directory)
        unsigned_driver = bytearray(signed_driver[:cert_offset])
        unsigned_driver[directory:directory + 8] = bytes(8)
        additions = {catalog_name, cert_name}
        baseline = {name: data for name, data in files.items() if name not in additions}
        baseline[driver_name] = bytes(unsigned_driver)
        unsigned = cut / "downloads" / archive.name
        unsigned.parent.mkdir()

        def write(path, members, change_hash=False):
            hashes = {name: sha256(data).hexdigest() for name, data in members.items()}
            if change_hash:
                hashes["setup.exe"] = "0" * 64
            with ZipFile(path, "w") as zipped:
                for name, data in members.items():
                    zipped.writestr(name, data)
                zipped.writestr("SHA256.TXT", pack["manifest"](hashes))

        def record_baseline(members):
            write(unsigned, members)
            CUT["save_meta"](cut, dict(meta, final_zip_sha256=pack["zip_digest"](unsigned)))

        approved = sha1(files[cert_name]).hexdigest()

        def run(make_images=False, path=archive, *, current_stamp=False, signer=approved):
            audit = script["AUDIT"]
            stamp = audit["check_inf_stamp"]
            def fixture_stamp(name, data, day, version, *, required=False):
                stamp(name, data, date(2026, 11, 30), "0.1.1.0", required=required)

            with patch.dict(script["RUN"], inventory_at=Mock(return_value=pins)), \
                    patch.dict(check.__globals__, ADDITIONS=additions,
                               CATALOG_MEMBERS={catalog_name: ("rdcuxhci.inf", "rdcuxhci.sys")}), \
                    patch.dict(audit, check_inf_stamp=stamp if current_stamp else fixture_stamp):
                options = {} if signer is None else {"signer_thumbprint": signer}
                check(path, cut, make_images=make_images, **options)

        record_baseline({**baseline, inf_name: b"[Version]\r\nDriverVer=01/02/2027,0.1.9.0\r\n"})
        write(archive, files)
        with self.assertRaisesRegex(ValueError, "DriverVer"):
            run(True, current_stamp=True)
        with self.assertRaisesRegex(ValueError, "Signing changed bytes"):
            run(True)
        self.assertFalse(any((archive.parent / name).exists() for name in images.values()))

        record_baseline(baseline)
        for path, members, change_hash, error in (
                (archive.with_name("signed.zip"), files, False, "ZIP name"),
                (archive, {k: v for k, v in files.items() if k != "install.bat"}, False, "Incomplete release base"),
                (archive, files, True, "SHA-256 mismatch"),
                (archive, dict(files, **{"cm/TXTSETUP.OEM.": b"stray"}), False, "Unsafe archive path"),
                (archive, dict(files, **{"cm/txtsetup.oem": b"stray"}), False, "cm/txtsetup.oem"),
                (archive, dict(files, **{"USBD.SY_": b"stray"}), False, "USBD.SY_"),
                (archive, dict(files, **{"BOOT/IMAGES/stray.img": b"stray"}), False, "BOOT/IMAGES/stray.img"),
                (archive, dict(files, **{"nt-x64/txtsetup.oem": b"changed OEM\r\n"}), False, "nt-x64/txtsetup.oem"),
                (archive, dict(files, **{"setup.exe": b"substituted"}), False, "Signing changed bytes"),
                (archive, dict(files, **{driver_name: b"placeholder"}), False, "signed driver differs"),
                (archive, dict(files, **{catalog_name: b"placeholder"}), False, "rdcuxhci.cat")):
            with self.subTest(error=error):
                write(path, members, change_hash)
                for make_images in (False, True):
                    with self.assertRaisesRegex(ValueError, error):
                        run(make_images, path)
                self.assertFalse(any((path.parent / name).exists() for name in images.values()))

        multiple = bytearray(signed_driver + signed_driver[cert_offset:])
        struct.pack_into("<I", multiple, directory + 4, len(multiple) - cert_offset)
        write(archive, {**files, driver_name: multiple})
        for make_images in (False, True):
            with self.assertRaisesRegex(ValueError, "expected one embedded signature"):
                run(make_images)
        self.assertFalse(any((archive.parent / name).exists() for name in images.values()))

        audit = script["AUDIT"]
        catalog = bytearray(files[catalog_name])

        def children(field):
            _, start, end = field
            return audit["DER"](catalog, start, end)

        # Damage the signature value while keeping the signed message and
        # its catalog membership readable by the old checks.
        outer = audit["DER"](catalog, 0, len(catalog))[0]
        message = children(children(outer)[1])[0]
        signer = children(children(message)[-1])[0]
        signature = next(field for field in children(signer) if field[0] == 4)
        catalog[signature[1]] ^= 1
        invalid = self.put(work, "invalid.cat", catalog)
        self.assertEqual(audit["BOOT"]["signer_count"](invalid), 1)
        write(archive, {**files, catalog_name: catalog})
        for make_images in (False, True):
            with self.assertRaisesRegex(ValueError, "failed Authenticode verification"):
                run(make_images)
        self.assertFalse(any((archive.parent / name).exists() for name in images.values()))

        other_cert = root / "releases/0.1.1.0/USBDRV/rdc-usb-function-drivers.cer"
        write(archive, {**files, cert_name: other_cert.read_bytes()})
        with self.assertRaisesRegex(ValueError, "certificate.*thumbprint"):
            run(True)
        self.assertFalse(any((archive.parent / name).exists() for name in images.values()))

        write(archive, files)
        other_thumbprint = sha1(other_cert.read_bytes()).hexdigest()
        for make_images in (False, True):
            with self.assertRaisesRegex(ValueError, "certificate.*thumbprint"):
                run(make_images, signer=other_thumbprint)
        self.assertFalse(any((archive.parent / name).exists() for name in images.values()))

        with self.assertRaisesRegex(OSError, images["nt-x86"]):
            run()

        without_cert = {name: data for name, data in files.items() if name != cert_name}
        write(archive, without_cert)
        for make_images in (False, True):
            with self.assertRaisesRegex(ValueError, "nt-x64/rdcutest.cer"):
                run(make_images)
        self.assertFalse(any((archive.parent / name).exists() for name in images.values()))

        write(archive, files)
        run(True)
        for name in images.values():
            image = archive.parent / name
            self.assertEqual(f6["hash_path"](image).read_bytes(), f6["image_manifest"](image))
        x64 = archive.parent / images["nt-x64"]
        members, _, _ = f6["read_floppy"](x64.read_bytes(), x64.name)
        self.assertEqual(members["rdcuxhci.sys"], files["nt-x64/rdcuxhci.sys"])
        self.assertEqual(members["rdcuxhci.cat"], files["nt-x64/rdcuxhci.cat"])
        members["rdcuxhci.sys"] = b"unsigned x64 driver"
        x64.write_bytes(f6["fixture_floppy"](members))
        with self.assertRaisesRegex(ValueError, "SHA-256 differs"):
            run()
        f6["hash_path"](x64).write_bytes(f6["image_manifest"](x64))
        with self.assertRaisesRegex(ValueError, "FAT12 bytes differ for rdcuxhci.sys"):
            run()
        run(True)
        run(signer=None)
        # A release before 0.2.1.0 carries nt-x64\txtsetup.oem with its comment
        # naming rdc-usb-f6-2kxp-x64: its signed images are made and checked at
        # that version, as the ZIP check takes them.
        preserved_oem = (root / f"releases/{version}/nt-x64/txtsetup.oem").read_bytes()
        self.assertNotEqual(preserved_oem, files["nt-x64/txtsetup.oem"])
        record_baseline({**baseline, "nt-x64/txtsetup.oem": preserved_oem})
        write(archive, {**files, "nt-x64/txtsetup.oem": preserved_oem})
        run(True)
        run()
        record_baseline(baseline)
        write(archive, files)
        run(True)

        # Reuse the signed audio set to exercise a complete return signed
        # with another key without using a signing key in the test.
        # Use a pre-F6 layout so its original INF and catalog can stay together.
        version = "0.1.8.0"
        meta["version"] = version
        archive = work / pack["downloads"](version)[0]
        unsigned = cut / "downloads" / archive.name
        alternate = {name: data for name, data in files.items() if not name.endswith("/txtsetup.oem")}
        older_root = work / "older-source"
        guide = older_root / "docs/using/integrate.txt"
        guide.parent.mkdir(parents=True)
        alternate["integrate.txt"] = (root / "releases/0.1.8.0/INTEGRATE.TXT").read_bytes()
        guide.write_bytes(alternate["integrate.txt"])
        meta["root"] = str(older_root)
        audio = root / "releases/0.1.1.0/USBDRV/audio/nt-x64"
        for name in (driver_name, catalog_name, inf_name):
            alternate[name] = (audio / f"rdcuaud{Path(name).suffix}").read_bytes()
        alternate[cert_name] = other_cert.read_bytes()
        image = alternate[driver_name]
        pe, = struct.unpack_from("<I", image, 60)
        directory = pe + 24 + 112 + 4 * 8
        cert_offset, = struct.unpack_from("<I", image, directory)
        unsigned_image = bytearray(image[:cert_offset])
        unsigned_image[directory:directory + 8] = bytes(8)
        original = {name: data for name, data in alternate.items() if name not in additions}
        record_baseline({**original, driver_name: unsigned_image})
        write(archive, alternate)
        run(path=archive, signer=other_thumbprint)
        with self.assertRaisesRegex(ValueError, "certificate.*thumbprint"):
            run(path=archive, signer=None)

    def test_bump_records_old_pins_and_checks_written_pins(self):
        (windows, core, fd), candidate, old_core, old_fd = self.cut_inputs()
        rebuilt = self.put(fd, "releases/uas/nt-x64/rdcuas.cat", b"rebuilt UAS catalog")
        new_hash = sha256(rebuilt.read_bytes()).hexdigest()
        manifest = fd / "releases/MANIFEST.md"
        manifest.write_text(manifest.read_text().replace(
            f'7 | `{sha256(b"uas cat").hexdigest()}`',
            f'{rebuilt.stat().st_size} | `{new_hash}`'), encoding="ascii")
        heads = dict(windows=candidate, core=self.commit(core, "new core"),
                     function=self.save(fd, "new class release"))
        args = SimpleNamespace(windows=windows, core=core, function=fd, branch="fixture",
                               bump_class_pin=True, bump_core_pins=True, dry_run=True, readme=None,
                               cache=self.work / "cache")
        cut_run = RUN["cut_run"]
        for corrupt in (False, True):
            run = RUN["Run"](self.work / f"bump-{corrupt}")
            work = self.work / f"work-{corrupt}"
            work.mkdir()

            def bump(*values):
                RUN["bump"](*values)
                if corrupt:
                    self.put(values[0], RUN["PIN_PATHS"]["core"], old_core + "\n")

            with patch.dict(cut_run.__globals__, bump=bump, xhci_host=Mock(return_value=0),
                            command=Mock(return_value=0), CUT=dict(CUT, host_lock=lambda *_: nullcontext())):
                cut_run(args, run, work, heads, candidate)
            report = run.report.read_text(encoding="ascii")
            self.assertIn(" | INFO | ", report)
            self.assertIn(f"pin {old_core} is 1 commit(s) behind", (run.logs / "pins.log").read_text())
            self.assertIn("matches head", (run.logs / "verify-edited-pins.log").read_text())
            self.assertEqual(run.failed, corrupt)
            self.assertIn("release-cut | 0.000 | SKIP", report)
            self.assertEqual(CUT["read_pin"](windows, "function"), old_fd)
            self.assertEqual(CUT["read_pin"](windows, "core"), old_core)
            updated = work / "windows"
            self.assertEqual(CUT["read_pin"](updated, "function"), heads["function"])
            source = (updated / RUN["INSTALLER_SOURCE"]).read_bytes()
            self.assertIn(f'#define FN_TRUST_UAS_CAT_SHA256 "{new_hash}"'.encode("ascii"), source)
            self.assertIn(sha256(source).hexdigest(), (updated / RUN["INSTALLER_ARRIVAL"]).read_text())
            self.assertNotIn(new_hash, (windows / RUN["INSTALLER_SOURCE"]).read_text())

    def test_dry_run_clones_stay_unregistered_and_child_rows_set_exit(self):
        self.run_fixture_cut(("gate PASS 1.0s", "gate FAIL 1.0s", "gate WARN (UNDECIDED) 1.0s",
                              "gate UNKNOWN 1.0s"))

    def test_keep_candidate_retains_unsigned_zip_after_final_version_failure(self):
        self.run_fixture_cut(("final-version FAIL 1.0s",), keep_candidate=True)

    def run_fixture_cut(self, rows, *, keep_candidate=False):
        repos, candidate, core_pin, class_pin = self.cut_inputs(version=(0, 1, 9, 0))
        windows, core, fd = repos
        for repo in repos:
            GIT(repo, "branch", "-M", "fixture")
        before = {repo: GIT(repo, "worktree", "list", "--porcelain") for repo in repos}
        fixture = self.put(self.work, "child.py", """
from argparse import ArgumentParser
from hashlib import sha1, sha256
from pathlib import Path
import runpy, sys
from zipfile import ZipFile
cut = runpy.run_path(sys.argv[1])
out = Path(sys.argv[2])
assert sys.argv[3:6] == ['-DryRun', '-Commit', sys.argv[8]]
assert sys.argv[6:8] == ['-Sign', 'None']
parser = ArgumentParser()
parser.add_argument('-ReleaseScope', dest='scope', default='98-up')
args, _ = parser.parse_known_args(sys.argv[13:])
for name, source in zip(('windows', 'core', 'function'), sys.argv[10:13]):
    tree = cut['checkout'](source, out / 'src' / name, cut['git'](source, 'rev-parse', 'HEAD'))
    assert (tree / '.git').is_dir()
    if name == 'windows':
        version = cut['version_at'](tree)
        cut['check_scope_guard'](version, args)
        loose = tree / '.git/objects/0e/fixture'
        loose.parent.mkdir()
        loose.write_bytes(b'loose object fixture')
        loose.chmod(0o444)
    assert str(tree).replace('\\\\', '/') not in cut['git'](source, 'worktree', 'list', '--porcelain')
data = b'unsigned fixture'
manifest = (sha256(data).hexdigest() + '  README.TXT\\r\\n').encode('ascii')
archive = out / 'src/windows/out/dl/rdcu-release.zip'
archive.parent.mkdir(parents=True)
with ZipFile(archive, 'w') as payload:
    payload.writestr('README.TXT', data)
    payload.writestr('SHA256.TXT', manifest)
cut['save_meta'](out, {'version': version})
zip_name, *image_names = cut['PACK']['downloads'](version)
def with_sidecar(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    path.with_suffix(path.suffix + '.sha256').write_bytes(
        cut['PACK']['manifest']({path.name: sha256(data).hexdigest()}))
for name in image_names:
    with_sidecar(archive.parent / 'f6/release' / name, b'unsigned image')
if sys.argv[9].startswith('gate PASS'):
    for name in (zip_name, *image_names):
        with_sidecar(out / 'downloads' / name, b'final download')
(out / 'CUT-REPORT.txt').write_text(
    'shipped-build PASS 12.3s build.log\\n' + sys.argv[9] + ' fixture.log\\n', encoding='ascii')
if sys.argv[9].startswith('final-version FAIL'):
    sys.exit(7)
""")
        parent = self.work / "preflight"
        parent.mkdir()
        main = RUN["main"]
        for i, row in enumerate(rows):
            with self.subTest(row=row):
                out = self.work / f"run-{i}"
                relative_out = os.path.relpath(out, self.work)
                argv = [str(SCRIPTS / "cut-run.py"), "--windows", str(windows), "--core", str(core),
                        "--function", str(fd), "--out", relative_out, "--worktree-parent", str(parent),
                        "--cache", str(self.work / "cache"), "--heavy-lock", str(fixture), "--lane", "fixture",
                        "--branch", "fixture", "--date", DAY.isoformat(), "--dry-run"]
                if keep_candidate:
                    argv.append("--keep-candidate")
                child_exit = 7 if keep_candidate else 0
                expected_failure = int(row != "gate PASS 1.0s")

                def ps(script, *flags):
                    if script.name == "release-cut.ps1":
                        return [sys.executable, fixture, SCRIPTS / "release-cut.py", out / "cut",
                                *flags[:5], candidate, row, *repos, *flags[5:]]
                    return PS(script, *flags)

                cwd = Path.cwd()
                try:
                    os.chdir(self.work)
                    with patch.object(sys, "argv", argv), patch.dict(
                            main.__globals__, PS=ps, heavy_slot=lambda *_: nullcontext(),
                            command=Mock(return_value=0), xhci_host=Mock(return_value=0),
                            CUT=dict(CUT, host_lock=lambda *_: nullcontext())):
                        self.assertEqual(main(), expected_failure)
                finally:
                    os.chdir(cwd)
                report = (out / "CUT-RUN-REPORT.txt").read_text(encoding="ascii")
                self.assertRegex(report, rf"release-cut \| [\d.]+ \| {child_exit} \|")
                self.assertRegex(report, r"cut-cleanup \| [\d.]+ \| 0 \|")
                self.assertIn(f"Result | exit {expected_failure}", report)
                version = CUT["version_at"](windows)
                details = (out / "logs/zip-sha256.log").read_text(encoding="ascii")
                for name in CUT["PACK"]["download_files"](version)[2:]:
                    self.assertIn(str(out / "cut/src/windows/out/dl/f6/release" / name), details)
                if not expected_failure:
                    for name in CUT["PACK"]["download_files"](version):
                        self.assertIn(str(out / "cut/downloads" / name), details)
                if keep_candidate:
                    self.assertIn("cut/final-version | 1.0 | 1 |", report)
                    self.assertLess(report.index("keep-candidate |"), report.index("cut-cleanup |"))
                    self.assertFalse((out / "cut/downloads").exists())
                    saved = out / "candidate"
                    archive = saved / "rdcu-release.zip"
                    digest = sha256(archive.read_bytes()).hexdigest()
                    with ZipFile(archive) as payload:
                        self.assertEqual(payload.read("README.TXT"), b"unsigned fixture")
                        self.assertEqual(payload.read("SHA256.TXT"), (saved / "SHA256.TXT").read_bytes())
                    self.assertEqual((saved / "rdcu-release.zip.sha256").read_bytes(),
                                     f"{digest}  rdcu-release.zip\r\n".encode("ascii"))
                    image_rows = []
                    for name in CUT["PACK"]["downloads"](version)[1:]:
                        self.assertEqual((saved / name).read_bytes(), b"unsigned image")
                        image_digest = sha256(b"unsigned image").hexdigest()
                        self.assertEqual((saved / (name + ".sha256")).read_bytes(),
                                         CUT["PACK"]["manifest"]({name: image_digest}))
                        image_rows.append(f"{image_digest}  14 bytes  {name}")
                    self.assertEqual((saved / "CANDIDATE.txt").read_text(encoding="ascii").splitlines(), [
                        f"Windows commit: {candidate}", f"Core head: {core_pin}", f"FD head: {class_pin}",
                        f"class.commit: {class_pin}", f"core.commit: {core_pin}",
                        f"ZIP SHA-256: {digest}", f"ZIP size bytes: {archive.stat().st_size}",
                        "Build seconds: 12.3", "Build timing source: shipped-build",
                        *image_rows,
                    ])
                else:
                    self.assertIn("cut/report-line-2" if i == 3 else "cut/gate", report)
                    self.assertFalse((out / "candidate").exists())
                self.assertFalse((out / "cut/src").exists())
                self.assertEqual(list(parent.iterdir()), [])
                for repo in repos:
                    self.assertEqual(before[repo], GIT(repo, "worktree", "list", "--porcelain"))
                    self.assertFalse((repo / ".git/worktrees").exists())

    def test_xhci_inputs_use_published_ancestor_and_cmd_fallback(self):
        root, core = self.repo("windows"), self.work / "core"
        self.put(core, "tests/xhci98/run-host-tests.cmd", "@echo fixture xHCI suite\r\n")
        self.put(root, "releases/1.2.2.4/SHA256.TXT", "fixture")
        self.version(root, 2)
        base = self.save(root, "previous release")
        refs = root / ".git/refs/tags"
        self.put(refs, "v1.2.2.4", base + "\n")
        self.put(root, "src/wdm/net/rdcu_n5_main.c", "network")
        self.put(root, "src/vxd/pfw/rdcu_pfw.c", "power filter")
        self.put(root, "src/wdm/README.md", "documentation")
        unrelated = self.save(root, "unrelated changes")
        self.put(refs, "v9.9.9.9", unrelated + "\n")
        log = self.work / "xhci.log"
        cmd = RUN["xhci_host"]
        env = {key: value for key, value in os.environ.items() if key.upper() != "COMSPEC"}
        self.assertEqual(cmd(root, core, unrelated, log, env), 0)
        self.assertNotIn("fixture xHCI suite", log.read_text())
        for path in ("src/wdm/rdcu_hcd.c", "src/wdm/hlpr/rdcu_hlpr.c", "src/wdm/core.commit",
                     "src/include/rdcu_xfer.h"):
            self.put(root, path, "driver change")
        candidate = self.save(root, "xhci changes")
        self.put(refs, "v9.9.9.9", candidate + "\n")
        self.assertEqual(cmd(root, core, candidate, log, env), 0)
        for path in ("src/wdm/rdcu_hcd.c", "src/wdm/hlpr/rdcu_hlpr.c", "src/wdm/core.commit",
                     "src/include/rdcu_xfer.h"):
            self.assertIn(path, log.read_text())
        self.assertIn("fixture xHCI suite", log.read_text())
        # A matching release tag outside the candidate ancestry cannot be used.
        other = self.commit(root, "wrong release ref")
        self.put(refs, "v1.2.2.4", other + "\n")
        self.assertEqual(cmd(root, core, candidate, log, env), 0)
        self.assertIn("No published release commit in the candidate ancestry", log.read_text())

    def test_launcher_refuses_fill_with_dry_run_and_checks_python_executable(self):
        launcher = SCRIPTS / "cut-run.ps1"
        args = [flag for name in ("WindowsDir", "CoreDir", "ClassDir", "Out", "CacheDir",
                                  "WorktreeParent", "HeavyLock")
                for flag in ("-" + name, str(self.work / name))]
        env = dict(os.environ, RDCU_PYTHON=sys.executable)
        result = subprocess.run(PS(launcher, *args, "-FillSignWin", self.work / "copy.ps1", "-DryRun"),
                                env=env, capture_output=True, text=True)
        self.assertEqual(result.returncode, 2, result.stderr)
        self.assertIn("-FillSignWin requires retaining the source tree", result.stderr)
        self.assertFalse((self.work / "Out").exists())
        result = subprocess.run(PS(launcher, *args), env=dict(env, RDCU_PYTHON=sys.executable + " -X"),
                                capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Get-Command", result.stderr)

    def test_heavy_slot_wait_is_bounded_and_release_preserves_body_error(self):
        script = self.put(self.work, "lock.ps1", """
param($Action, $Lane, $What)
if ($Action -eq 'take' -and $Lane -eq 'busy') { Write-Output 'no slot free'; exit 1 }
if ($Action -eq 'take') { Write-Output 'TOOK fixture'; exit 0 }
Write-Output 'fixture release failure'
exit 1
""")
        slot = RUN["heavy_slot"]
        args = SimpleNamespace(heavy_lock=script, lane="busy")
        log = self.work / "lock.log"
        with patch.dict(slot.__wrapped__.__globals__, HEAVY_WAIT_SECONDS=10,
                        monotonic=iter((0, 1, 8, 11)).__next__, sleep=Mock()) as scopes:
            with self.assertRaisesRegex(ValueError, "Timed out waiting"):
                with slot(args, log):
                    self.fail("busy lock granted")
            scopes["sleep"].assert_called_once_with(2)
        args.lane = "fixture"
        with self.assertRaisesRegex(RuntimeError, "fixture body error"):
            with slot(args, log):
                raise RuntimeError("fixture body error")
        self.assertIn("LOCALHEAVY release failed", log.read_text())
        with self.assertRaisesRegex(ValueError, "Could not release"):
            with slot(args, log):
                pass

    def test_dry_run_output_checks_keep_package_inventory_guards(self):
        baseline, staged = self.work / "baseline", self.work / "signed-base"
        verify = CUT["PACK"]["VERIFY"]
        names = verify["REQUIRED"] | verify["TREE_REQUIRED"]
        manifest = CUT["PACK"]["manifest"]({name: "a" * 64 for name in names})
        self.put(baseline, "base/release/SHA256.TXT", manifest)
        self.put(baseline, "rdcu-release.zip", b"fixture")
        for name in names:
            self.put(staged, name, b"fixture")
        meta = {key: str(self.work / key) for key in ("root", "tooling", "core", "ehci", "function", "readme")}
        meta.update(dry_run=True, scope="98-up", version="0.1.8.0")
        (self.work / "logs").mkdir()
        checks = CUT["check_outputs"]
        launched = []

        def command(argv, _cwd, log, _env):
            launched.append(log.stem)
            if log.stem == "check-imports":
                self.put(staged, "extra.sys", b"changed staged inventory")

        with patch.dict(checks.__globals__, command=command, check_version=Mock()):
            missing_version = {key: value for key, value in meta.items() if key != "version"}
            with self.assertRaisesRegex(ValueError, "cut.json must contain a release version"):
                checks(self.work, missing_version, {}, staged, baseline)
            checks(self.work, meta, {}, staged, baseline)
        self.assertIn("check-driverver", launched)
        for name in ("check-98me", "verify-unsigned-downloads"):
            self.assertNotIn(name, launched)
            self.assertIn("payload inventory differs", (self.work / "logs" / f"{name}.log").read_text())
        (staged / "extra.sys").unlink()
        leaf = min(names)
        self.put(staged, leaf, b"same name, changed bytes")
        original = {name: sha256(b"fixture").hexdigest() for name in names}
        with self.assertRaisesRegex(ValueError, "Unsigned payload changed"):
            CUT["verify_sign_changes"](staged, {"sign": "None", "unsigned": original}, None)

    def test_pins(self):
        repo = self.work
        RUN["git"](repo, "init", "-q")
        base = self.commit(repo, "base")
        first = self.commit(repo, "first")
        head = self.commit(repo, "second")
        check = RUN["pin_problem"]
        self.assertEqual(check(repo, head, head), "")
        self.assertEqual(check(repo, base, head), f"pin {base} is 2 commit(s) behind head {head}")
        RUN["git"](repo, "checkout", "-q", "--detach", first)
        competing = self.commit(repo, "competing")
        self.assertIn("1 pin-only, 1 head-only commits", check(repo, competing, head))

    def test_inventory_allows_two_destinations_for_one_source(self):
        path = self.work / RUN["INVENTORY"]
        path.parent.mkdir()
        pin = "a" * 40
        data = b"class driver"
        digest = sha256(data).hexdigest()
        key = "storage/98-me/sample.sys"
        rows = f"# Pin {pin}, releases/MANIFEST.md.\n"
        rows += "".join(f"{digest}  {dest}  {key}\n" for dest in ("98-me/a.sys", "USBDRV/storage/98-me/a.sys"))
        path.write_text(rows, encoding="ascii")
        manifest = f"| `{key}` | {len(data)} | `{digest}` |\n".encode("ascii")
        reader = RUN["inventory_at"]
        with patch.dict(reader.__globals__, blob=lambda _repo, _pin, path:
                        manifest if path.endswith("MANIFEST.md") else data):
            self.assertEqual(len(reader(self.work, self.work, pin)), 2)
            path.write_text(rows.replace(digest, "b" * 64), encoding="ascii")
            with self.assertRaisesRegex(ValueError, "differs from the pinned manifest"):
                reader(self.work, self.work, pin)

    def test_inventory_adds_serial_companions_when_the_pin_first_supplies_them(self):
        path = self.work / RUN["INVENTORY"]
        path.parent.mkdir()
        pin, next_pin = "a" * 40, "b" * 40
        base = "serial/nt-x86/rdcuser2.inf"
        names = ("serial/98-me/rdcusrpd.vxd", "serial/nt-x86/rdcuserc.inf")
        data = {name: name.encode("ascii") for name in (base, *names)}
        hashes = {name: sha256(blob).hexdigest() for name, blob in data.items()}
        header = (f"# Pin {pin}, releases/MANIFEST.md.\n"
                  f"# Function-driver release 0.1.9.0, DriverVer={DAY:%m/%d/%Y},0.1.9.0.\n")
        path.write_text(header + f"{hashes[base]}  USBDRV/{base}  {base}\n", encoding="ascii")
        reader = RUN["inventory_at"]
        for supplied in (names[:1], names[1:], names):
            with self.subTest(supplied=supplied):
                manifest = f"## Release fixture (0.2.0.0), {DAY}\n" + "".join(
                    f"| `{name}` | {len(data[name])} | `{hashes[name]}` |\n"
                    for name in (base, *supplied))
                def blob(_repo, _pin, source):
                    name = source.removeprefix("releases/")
                    return manifest.encode("ascii") if name == "MANIFEST.md" else data[name]

                with patch.dict(reader.__globals__, blob=blob):
                    updated, _, checked = reader(self.work, self.work, next_pin, refresh=True)
                    self.assertEqual(checked, {f"usbdrv/{name}": hashes[name] for name in (base, *supplied)})
                    for name in supplied:
                        self.assertIn(f"{hashes[name]}  USBDRV/{name}  {name}\n", updated)
                    for name in set(names) - set(supplied):
                        self.assertNotIn(name, updated)
                    self.assertIn(f"# Pin {next_pin}, releases/MANIFEST.md.", updated)

    def test_inventory_adds_the_64_bit_serial_set_when_the_pin_first_supplies_it(self):
        path = self.work / RUN["INVENTORY"]
        path.parent.mkdir()
        pin, next_pin = "a" * 40, "b" * 40
        base = "serial/nt-x86/rdcuser2.inf"
        names = tuple(f"serial/nt-x64/{name}"
                      for name in ("rdcuser2.inf", "rdcuser.sys", "rdcuserc.inf", "rdcuser.cat"))
        data = {name: name.encode("ascii") for name in (base, *names)}
        hashes = {name: sha256(blob).hexdigest() for name, blob in data.items()}
        header = (f"# Pin {pin}, releases/MANIFEST.md.\n"
                  f"# Function-driver release 0.2.0.0, DriverVer={DAY:%m/%d/%Y},0.2.0.0.\n")
        path.write_text(header + f"{hashes[base]}  USBDRV/{base}  {base}\n", encoding="ascii")
        manifest = f"## Release fixture (0.2.1.0), {DAY}\n" + "".join(
            f"| `{name}` | {len(data[name])} | `{hashes[name]}` |\n" for name in (base, *names))
        reader = RUN["inventory_at"]

        def blob(_repo, _pin, source):
            name = source.removeprefix("releases/")
            return manifest.encode("ascii") if name == "MANIFEST.md" else data[name]

        with patch.dict(reader.__globals__, blob=blob):
            updated, _, checked = reader(self.work, self.work, next_pin, refresh=True)
        self.assertEqual(checked, {f"usbdrv/{name}": hashes[name] for name in (base, *names)})
        for name in names:
            self.assertIn(f"{hashes[name]}  USBDRV/{name}  {name}\n", updated)
        whole = manifest
        for missing in names:
            manifest = whole.replace(f"| `{missing}` | {len(data[missing])} | `{hashes[missing]}` |\n", "")
            with self.subTest(missing=missing), patch.dict(reader.__globals__, blob=blob), \
                    self.assertRaisesRegex(ValueError, "serial/nt-x64: incomplete"):
                reader(self.work, self.work, next_pin, refresh=True)

    def test_installer_trust_sets_the_serial_catalog_only_once_the_release_has_it(self):
        root = self.work / "trust"
        source = root / RUN["INSTALLER_SOURCE"]
        source.parent.mkdir(parents=True)
        zero, serial = "0" * 64, "FN_TRUST_SERIAL_CAT_SHA256"
        text = "".join(f'#define {macro} "{"1" * 64}"\n' for macro in RUN["INSTALLER_CLASS_TRUST"])
        text += f'#define {serial} "{zero}"\n'
        source.write_bytes(RUN["ascii_crlf"](text))
        arrival = root / RUN["INSTALLER_ARRIVAL"]
        arrival.write_text(f"path\tsha256_here\n{RUN['INSTALLER_SOURCE']}\t"
                           f"{sha256(RUN['ascii_crlf'](text)).hexdigest()}\n", encoding="ascii")
        hashes = {destination: "2" * 64 for destination in RUN["INSTALLER_CLASS_TRUST"].values()}
        edited = RUN["installer_trust_edits"](root, hashes)[source]
        self.assertIn(f'#define {serial} "{zero}"', edited)
        hashes["usbdrv/serial/nt-x64/rdcuser.cat"] = "3" * 64
        edited = RUN["installer_trust_edits"](root, hashes)[source]
        self.assertIn(f'#define {serial} "{"3" * 64}"', edited)

    def test_steps_preserve_exit_and_continue_after_an_exception(self):
        run = RUN["Run"](self.work / "out")

        def raises(_log):
            raise ValueError("a fixture failure")

        with patch.dict(run.step.__globals__, monotonic=iter((0, .125, 10, 11, 20, 22)).__next__):
            self.assertEqual(run.step("native-failure", lambda _log: 7), 7)
            self.assertEqual(run.step("exception", raises), 1)
            self.assertEqual(run.step("independent", lambda _log: 0), 0)
        run.skip("dependent", "missing input")
        self.assertTrue(run.failed)
        report = run.report.read_bytes()
        self.assertTrue(report.endswith(b"dependent | 0.000 | SKIP | missing input\r\n"))
        for row in (b"native-failure | 0.125 | 7", b"exception | 1.000 | 1", b"independent | 2.000 | 0"):
            self.assertIn(row, report)
        self.assertIn(b"a fixture failure", (run.logs / "exception.log").read_bytes())
        with self.assertRaisesRegex(ValueError, "absent or empty"):
            RUN["Run"](self.work / "out")

    def test_steps_running_side_by_side_each_record_one_whole_row(self):
        import threading
        run = RUN["Run"](self.work / "out")
        gate = threading.Barrier(2)

        def waits(_log):
            gate.wait(timeout=10)       # both steps are inside their action at the same time
            return 0

        threads = [threading.Thread(target=run.step, args=("side-%d" % n, waits)) for n in range(2)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        rows = run.report.read_bytes().split(b"\r\n")
        self.assertEqual(sorted(r.split(b" | ")[0] for r in rows[1:] if r), [b"side-0", b"side-1"])
        self.assertFalse(run.failed)

    def test_live_cut_report_preserves_native_exit_and_warn(self):
        run = RUN["Run"](self.work / "out")
        cut = self.work / "cut"
        cut.mkdir()
        log = cut / "step.log"
        log.write_text("Child exited 3, see log\n", encoding="ascii")
        report = cut / "CUT-REPORT.txt"
        report.write_text("ENV dosbox-x on worker PATH: missing\nKIT DEFAULT -x (fixture)\n"
                          f"build FAIL 2.5s {log}\ngates WARN (UNDECIDED) 1.0s", encoding="ascii")
        first = RUN["record_cut_steps"](run, cut, 0)
        self.assertEqual(first, 3)
        with report.open("a", encoding="ascii") as stream:
            stream.write(f" {log}\nTOTAL FAIL 3,5s {report} FAIL 1 WARN 1\n")
        self.assertEqual(RUN["record_cut_steps"](run, cut, first), 5)
        result = run.report.read_text(encoding="ascii")
        self.assertEqual(result.count("cut/build | 2.5 | 3"), 1)
        self.assertIn("cut/gates | 1.0 | WARN", result)
        self.assertNotIn("Unparsable", result)


if __name__ == "__main__":
    unittest.main(testRunner=unittest.TextTestRunner(stream=sys.stdout, verbosity=2))
