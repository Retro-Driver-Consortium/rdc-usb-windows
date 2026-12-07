"""Toolchain-free fixtures for the release cut runner."""

from contextlib import nullcontext
from datetime import date
from hashlib import sha256
import os
from pathlib import Path
import runpy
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
$protectedFdPath = '^(?:USBDRV/(?:audio|gamepad|midi)/nt-x64/|nt-x64/rdcuas\.(?:inf|sys|cat)$|(?:.*/)?rdc-usb-function-drivers\.cer$)'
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

    def version(self, repo, patch_number=3):
        self.put(repo, "src/include/rdcu_version.h", "".join(
            f"#define RDCU_VERSION_{name} {number}\n"
            for name, number in zip(("MAJOR", "MINOR", "PATCH", "BUILD"), (1, 2, patch_number, 4))))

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
            rows.append(f"{digest}  {package_path(name)}  {name}\n")
        self.put(fd, "releases/MANIFEST.md", manifest)
        pin = self.save(fd, "class release")
        self.put(windows, RUN["INVENTORY"], f"# Pin {pin}, releases/MANIFEST.md.\n"
                 "# Function-driver release 1.2.3.4, DriverVer=01/02/2027,1.2.3.4.\n" + "".join(rows))
        return pin, entries

    def cut_inputs(self):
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
        self.version(windows)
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
        name, = CUT["PACK"]["downloads"](meta["version"])
        archive = downloads / name
        with ZipFile(archive, "w") as zipped:
            for path, data in entries.items():
                zipped.writestr(package_path(path), data)
        archive.with_suffix(".zip.sha256").write_bytes(CUT["PACK"]["manifest"](
            {name: CUT["PACK"]["zip_digest"](archive)}))
        templates = {"shape": SIGN_TEMPLATE.encode("ascii")}
        if os.environ.get("RDCU_CUT_SIGN_TEMPLATE"):
            templates["actual"] = Path(os.environ["RDCU_CUT_SIGN_TEMPLATE"]).read_bytes()
        for label, template in templates.items():
            with self.subTest(template=label):
                copy = self.put(self.work, label + ".ps1", template)
                subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "fill-sign-win.py", copy, cut],
                               check=True)
                digest = sha256((root / RUN["INVENTORY"]).read_bytes()).hexdigest().upper()
                text = copy.read_text(encoding="ascii")
                self.assertIn(f"if ($fdInventoryHash -cne '{digest}') {{", text)
                self.assertIn("windows'' copy", text)
                self.assertIn("$expectedFileEntries -ne 18 -or $expectedOwnedInfs -ne 4", text)
                self.assertTrue(copy.with_suffix(".ps1.diff").is_file())
        # The copy protects the UAS set at its package path and signs none of it.
        earlier = SIGN_TEMPLATE.replace("(?:audio|gamepad|midi)/nt-x64/|nt-x64/rdcuas\\.(?:inf|sys|cat)$|",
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
        def check_signed(members, label):
            signed = self.work / f"signed-{label}.zip"
            with ZipFile(signed, "w") as zipped:
                for path, data in members.items():
                    zipped.writestr(path, data)
            return subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "fill-sign-win.py",
                                   "--check-signed", signed, cut], capture_output=True, text=True)
        pinned = {package_path(path): data for path, data in entries.items()}
        result = check_signed(pinned, "exact")
        self.assertEqual(result.returncode, 0, result.stderr)
        for label, members, message in (
                ("resigned", dict(pinned, **{"nt-x64/rdcuas.cat": b"re-signed"}), "changed a pinned"),
                ("missing", {k: v for k, v in pinned.items() if k != "nt-x64/rdcuas.sys"}, "missing ['nt-x64/rdcuas.sys']"),
                ("inf-missing", {k: v for k, v in pinned.items() if k != "nt-x64/rdcuas.inf"}, "missing ['nt-x64/rdcuas.inf']"),
                ("inf-changed", dict(pinned, **{"nt-x64/rdcuas.inf": b"edited"}), "changed a pinned"),
                ("misplaced", dict(pinned, **{"nt-x86/rdcuas.cat": b"uas cat"}), "outside the family folders"),
                ("earlier", dict(pinned, **{"USBDRV/uas/nt-x64/rdcuas.cat": b"uas cat"}), "outside the family folders")):
            with self.subTest(signed=label):
                result = check_signed(members, label)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stderr)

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
        repos, candidate, core_pin, class_pin = self.cut_inputs()
        windows, core, fd = repos
        for repo in repos:
            GIT(repo, "branch", "-M", "fixture")
        before = {repo: GIT(repo, "worktree", "list", "--porcelain") for repo in repos}
        fixture = self.put(self.work, "child.py", """
from hashlib import sha256
from pathlib import Path
import runpy, sys
from zipfile import ZipFile
cut = runpy.run_path(sys.argv[1])
out = Path(sys.argv[2])
assert sys.argv[3:6] == ['-DryRun', '-Commit', sys.argv[8]]
assert sys.argv[6:8] == ['-Sign', 'None']
for name, source in zip(('windows', 'core', 'function'), sys.argv[10:13]):
    tree = cut['checkout'](source, out / 'src' / name, cut['git'](source, 'rev-parse', 'HEAD'))
    assert (tree / '.git').is_dir()
    if name == 'windows':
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
                                *flags[:5], candidate, row, *repos]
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
                    self.assertEqual((saved / "CANDIDATE.txt").read_text(encoding="ascii").splitlines(), [
                        f"Windows commit: {candidate}", f"Core head: {core_pin}", f"FD head: {class_pin}",
                        f"class.commit: {class_pin}", f"core.commit: {core_pin}",
                        f"ZIP SHA-256: {digest}", f"ZIP size bytes: {archive.stat().st_size}",
                        "Build seconds: 12.3", "Build timing source: shipped-build",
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
        meta.update(dry_run=True, scope="98-up")
        (self.work / "logs").mkdir()
        checks = CUT["check_outputs"]
        launched = []

        def command(argv, _cwd, log, _env):
            launched.append(log.stem)
            if log.stem == "check-imports":
                self.put(staged, "extra.sys", b"changed staged inventory")

        with patch.dict(checks.__globals__, command=command, check_version=Mock()):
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
