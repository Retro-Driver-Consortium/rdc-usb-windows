"""Exercise the offline arrival checks with a disposable local Git repository."""

import hashlib
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

REPO = Path(__file__).resolve().parents[1]
WORK = Path(sys.argv.pop(1)).resolve()
CATALOG = "docs/provenance/source-files.tsv"
HEADER = (REPO / CATALOG).read_text(encoding="ascii").splitlines()[0]
PINS = runpy.run_path(str(REPO / "scripts" / "check-arrival-evidence.py"))
MSI4NT = PINS["MSI4NT_HEADER"]
FIRST_ARRIVAL_COMMIT = "9cf07c86a61efe3e4380369954021089bed6934b"
FIRST_ARRIVAL_BLOB = "a74f601cf5b8be8814275f144b5cd401250cd96a"
PIN = PINS["MSI4NT_PIN"]
UNPUBLISHED = PINS["MSI4NT_UNPUBLISHED"]
MANIFEST = PINS["WDM_MANIFEST"]
ARRIVAL = PINS["WDM_ARRIVAL"]
LEGAL = PINS["LEGAL"]


class ArrivalChecks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.first_arrival = subprocess.check_output(
            ["git", "-C", str(REPO), "cat-file", "blob", FIRST_ARRIVAL_BLOB],
            env=dict(os.environ, GIT_NO_LAZY_FETCH="1"))

    def setUp(self):
        work = tempfile.TemporaryDirectory(dir=WORK)
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.source = b"int source;\n"
        self.windows = b"int windows;\n"
        self.git("init", "-q")
        self.source_blob = self.git("hash-object", "--stdin", data=self.source)
        self.windows_blob = self.git("hash-object", "-w", "--stdin", data=self.windows)
        self.git("hash-object", "-w", "--stdin", data=self.first_arrival)
        self.write(MSI4NT, self.windows.replace(b"\n", b"\r\n"))
        self.write_pins()
        self.write_region_counts()
        self.write_ehci_region_count()
        self.write("scripts/arrival-wdm/permitted-differences.json", b'{"regions": []}')

    def git(self, *args, data=None):
        return subprocess.check_output(["git", "-C", str(self.root), *args], input=data).decode().strip()

    def row(self, **overrides):
        row = dict(
            destination="src/arrival.c",
            status="live",
            source_snapshot="test snapshot",
            upstream_url="",
            upstream_commit="",
            upstream_path="upstream.c",
            upstream_blob_sha1=self.source_blob,
            raw_upstream_sha256=hashlib.sha256(self.source).hexdigest(),
            windows_blob_sha1=self.windows_blob,
            first_windows_sha256_crlf=hashlib.sha256(self.windows.replace(b"\n", b"\r\n")).hexdigest(),
            notices_in_source="none",
            notices_kept="none to keep",
            evidence="fixture",
        )
        row.update(overrides)
        return "\t".join(row[field] for field in HEADER.split("\t"))

    def write(self, path, data):
        path = self.root / path
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def write_pins(self, stale=None):
        def commit(path):
            return UNPUBLISHED[2] if path == stale else PIN

        self.msi4nt_row = self.row(
            destination=MSI4NT, status="superseded", source_snapshot="",
            upstream_url="https://example.invalid/msi4nt", upstream_commit=FIRST_ARRIVAL_COMMIT,
            upstream_path="src/include/msi4nt.h", upstream_blob_sha1=FIRST_ARRIVAL_BLOB,
            windows_blob_sha1=FIRST_ARRIVAL_BLOB,
            raw_upstream_sha256=hashlib.sha256(self.first_arrival).hexdigest(),
            first_windows_sha256_crlf=hashlib.sha256(
                self.first_arrival.replace(b"\n", b"\r\n")).hexdigest())
        crlf_sha = hashlib.sha256(self.windows.replace(b"\n", b"\r\n")).hexdigest()
        self.msi4nt_live_row = self.row(
            destination=MSI4NT, source_snapshot="", upstream_url="https://example.invalid/msi4nt",
            upstream_commit=commit(CATALOG), upstream_path="src/include/msi4nt.h",
            upstream_blob_sha1=self.windows_blob, windows_blob_sha1=self.windows_blob,
            raw_upstream_sha256=hashlib.sha256(self.windows).hexdigest(),
            first_windows_sha256_crlf=crlf_sha)
        self.write(MANIFEST, (
            "file_here\tsource_path\tsource_snapshot_or_commit\tsource_blob_sha1\tsha256_here\tchanged_on_arrival\r\n"
            f"{MSI4NT}\tsrc/include/msi4nt.h\t{commit(MANIFEST)}\t{self.windows_blob}\t{crlf_sha}\tverbatim\r\n"
        ).encode("ascii"))
        self.write(ARRIVAL, json.dumps({
            "dest": "src",
            "files": [{"dest": "wdm/msi4nt.h", "origin": {
                "commit": commit(ARRIVAL), "blob": self.windows_blob,
                "sha256_lf": hashlib.sha256(self.windows).hexdigest(), "sha256_crlf": crlf_sha,
            }}],
        }).encode("ascii"))
        self.write(LEGAL, f"| `{MSI4NT}` | msi4nt 1.1.1, commit `{commit(LEGAL)}` |\r\n".encode("ascii"))

    def write_region_counts(self, notice="permitted code changes: 2 region(s)", *,
                            tree_notice="permitted code changes: 1 region(s)",
                            resource_notice="permitted line changes: 2; permitted text changes: 1 region(s)",
                            manifest_notice="permitted line changes: 1; permitted text changes: 1 region(s)"):
        header = "file_here\tsource_path\tsource_snapshot_or_commit\tchanged_on_arrival\r\n"
        self.write("src/installer/ARRIVAL.tsv", (header +
            f"src/installer/arrival.c\txhciinst/arrival.c\txHCI98 3.6.0.0\t{notice}\r\n" +
            f"src/installer/rdcu_setup.manifest\txhciinst/setup.manifest\txHCI98 3.6.0.0\t{manifest_notice}\r\n").encode("ascii"))
        self.write("src/tree/ARRIVAL.tsv", (header +
            f"src/tree/rdcu_tr_snap.c\txhcitr/tr_snap.c\txHCI98 3.6.0.0\t{tree_notice}\r\n" +
            f"src/tree/rdcutree.rc\txhcitr/xhcitr.rc\txHCI98 3.6.0.0\t{resource_notice}\r\n").encode("ascii"))
        self.write("scripts/arrival-installer/permitted-differences.json", json.dumps({
            "regions": [{"file": path} for path in (
                "xhciinst/arrival.c", "xhciinst/arrival.c", "xhciinst/setup.manifest",
                "xhcitr/tr_snap.c", "xhcitr/xhcitr.rc")],
            "line_rules": [{"files": [path]} for path in (
                "xhciinst/setup.manifest", "xhcitr/xhcitr.rc", "xhcitr/xhcitr.rc")],
        }).encode("ascii"))

    def write_ehci_region_count(self, recorded=2):
        self.write(PINS["EHCI_MANIFEST"], (
            "file_here\tsource_path\tsource_snapshot_or_commit\tchanged_on_arrival\r\n"
            f'{PINS["EHCI_DESTINATION"]}\t{PINS["EHCI_SOURCE"]}\t{PINS["EHCI_SNAPSHOT"]}\t'
            f"permitted code changes: {recorded} region(s)\r\n").encode("ascii"))
        self.write(PINS["EHCI_DIFFERENCES"], json.dumps({
            "regions": [{"file": PINS["EHCI_SOURCE"]}, {"file": PINS["EHCI_SOURCE"]}],
        }).encode("ascii"))

    def run_check(self, script):
        return subprocess.run(
            [sys.executable, "-I", str(REPO / "scripts" / script), "--root", str(self.root)],
            capture_output=True, text=True, check=False)

    def evidence(self, *rows):
        rows = (self.msi4nt_live_row, *rows)
        if self.msi4nt_row:
            rows = (self.msi4nt_row, *rows)
        self.write(CATALOG, "\r\n".join((HEADER, *rows, "")).encode("ascii"))
        return self.run_check("check-arrival-evidence.py")

    def check_result(self, result, code, message):
        self.assertEqual(result.returncode, code, result.stdout + result.stderr)
        self.assertIn(message, result.stdout)

    def test_adapted_arrival_without_source_object_or_live_copy(self):
        self.check_result(self.evidence(self.row()), 0, "3 Windows Git objects, 0 findings")

    def test_missing_windows_object(self):
        result = self.evidence(self.row(windows_blob_sha1="0" * 40), self.row())
        self.check_result(result, 1, "first-arrival object is missing")
        self.assertIn("4 Windows Git objects, 1 findings", result.stdout)

    def test_bad_windows_sha256(self):
        result = self.evidence(self.row(first_windows_sha256_crlf="0" * 64))
        self.check_result(result, 1, "first-arrival CRLF SHA-256 differs")

    def test_bad_raw_sha256_on_verbatim_arrival(self):
        result = self.evidence(self.row(upstream_blob_sha1=self.windows_blob))
        self.check_result(result, 1, "raw snapshot SHA-256 differs")

    def test_public_pin_on_snapshot(self):
        result = self.evidence(self.row(upstream_commit="1" * 40))
        self.check_result(result, 1, "snapshot row has a public upstream pin")

    def test_duplicate_arrival_row(self):
        self.check_result(self.evidence(self.row(), self.row()), 1, "duplicate first-arrival record")

    def test_published_header_must_match_working_copy(self):
        path = "src/arrival.c"
        row = self.row(source_snapshot="", upstream_url="https://example.invalid/published",
                       upstream_commit="1" * 40, upstream_blob_sha1=self.windows_blob,
                       raw_upstream_sha256=hashlib.sha256(self.windows).hexdigest())
        self.write(path, self.windows.replace(b"\n", b"\r\n"))
        self.check_result(self.evidence(row), 0, "0 findings")
        self.write(path, b"changed\r\n")
        self.check_result(self.evidence(row), 1, "working file differs from its source pins")

    def test_msi4nt_requires_original_catalog_row(self):
        self.check_result(self.evidence(), 0, "0 findings")
        original = self.msi4nt_row
        for label, row in (
                ("commit", original.replace(FIRST_ARRIVAL_COMMIT, "1" * 40)),
                ("upstream blob", original.replace(FIRST_ARRIVAL_BLOB, "1" * 40, 1)),
                ("status", original.replace("\tsuperseded\t", "\tretired\t")),
                ("missing", "")):
            with self.subTest(label=label):
                self.msi4nt_row = row
                self.check_result(self.evidence(self.row()), 1,
                                  f"{CATALOG}: expected one superseded {MSI4NT} first-arrival row")

    def test_msi4nt_mirror_uses_live_hashes(self):
        self.check_result(self.evidence(), 0, "0 findings")
        self.write(MSI4NT, self.windows)
        self.check_result(self.evidence(), 1, "working file differs from its source pins")

    def test_msi4nt_pin_in_each_record(self):
        self.check_result(self.evidence(), 0, "0 findings")
        for record in (CATALOG, MANIFEST, ARRIVAL, LEGAL):
            with self.subTest(record=record):
                self.write_pins(stale=record)
                self.check_result(self.evidence(), 1, f"{record}: expected one {MSI4NT} pin at {PIN}")

    def test_permitted_region_counts(self):
        self.check_result(self.evidence(), 0, "0 findings")
        for notice, recorded in (("permitted code changes: 1 region(s)", "1"), ("", "none")):
            with self.subTest(notice=notice):
                self.write_region_counts(notice)
                self.check_result(self.evidence(), 1, f"expected 2 permitted region(s), recorded {recorded}")

        self.write_region_counts("permitted code changes: 1 region(s)")
        self.write("scripts/arrival-installer/permitted-differences.json", json.dumps({
            "regions": [],
            "line_rules": [],
        }).encode("ascii"))
        self.check_result(self.evidence(), 1,
                          "src/installer/ARRIVAL.tsv: src/installer/arrival.c: "
                          "expected 0 permitted region(s), recorded 1")

    def test_ehci_region_count(self):
        self.check_result(self.evidence(), 0, "0 findings")
        self.write_ehci_region_count(recorded=1)
        self.check_result(self.evidence(), 1,
                          "src/wdm/ehci/ARRIVAL.tsv: src/wdm/ehci/usbdi.c: "
                          "expected 2 permitted region(s), recorded 1")

    def test_tree_region_counts(self):
        self.check_result(self.evidence(), 0, "0 findings")
        for notice, recorded in (("permitted code changes: 2 region(s)", "2"), ("", "none")):
            with self.subTest(notice=notice):
                self.write_region_counts(tree_notice=notice)
                self.check_result(self.evidence(), 1,
                                  "src/tree/ARRIVAL.tsv: src/tree/rdcu_tr_snap.c: "
                                  f"expected 1 permitted region(s), recorded {recorded}")

    def test_tree_resource_requires_both_counts(self):
        for notice, message in (
                ("permitted line changes: 2", "expected 1 permitted region(s), recorded none"),
                ("permitted text changes: 1 region(s)", "expected 2 permitted line change(s), recorded none"),
                ("permitted line changes: 1; permitted text changes: 1 region(s)",
                 "expected 2 permitted line change(s), recorded 1")):
            with self.subTest(notice=notice):
                self.write_region_counts(resource_notice=notice)
                self.check_result(self.evidence(), 1,
                                  f"src/tree/ARRIVAL.tsv: src/tree/rdcutree.rc: {message}")

    def test_manifest_requires_line_count(self):
        self.check_result(self.evidence(), 0, "0 findings")
        self.write_region_counts(manifest_notice="permitted text changes: 1 region(s)")
        self.check_result(self.evidence(), 1,
                          "src/installer/ARRIVAL.tsv: src/installer/rdcu_setup.manifest: "
                          "expected 1 permitted line change(s), recorded none")

    def test_msi4nt_pin_is_not_a_superseded_unpublished_commit(self):
        check = PINS["check"]
        with patch.dict(check.__globals__, MSI4NT_UNPUBLISHED=(*UNPUBLISHED, PIN)):
            with self.assertRaisesRegex(ValueError, "MSI4NT_PIN is listed in MSI4NT_UNPUBLISHED"):
                check(self.root)

    def test_msi4nt_publication_labels(self):
        sample, refresh, prior = UNPUBLISHED[:3]
        cases = (
            (f"Earlier retake at unpublished development commit `{sample}`.\r\n", 0),
            (f"Commit `{prior}` was not published.\r\n", 0),
            (f"Commit `{prior}` was never published as the release.\r\n", 0),
            (f"The published commit `{FIRST_ARRIVAL_COMMIT}` has the same header as `{refresh}`.\r\n", 0),
            (f"### Source pin (unpublished development commit)\r\n\r\nmsi4nt at commit `{refresh}`.\r\n", 0),
        )
        for prose, code in cases:
            with self.subTest(prose=prose):
                self.write("docs/fixture.md", prose.encode("ascii"))
                self.check_result(self.evidence(), code, "0 findings")
        for commit in UNPUBLISHED:
            forms = (
                (f"Retake at published commit\r\n`{commit[:7]}`.\r\n", commit[:7]),
                (f"### Published source pin\r\n\r\nmsi4nt at commit `{commit}`.\r\n", commit),
                (f"Commit `{commit}` is the release commit.\r\n", commit),
                (f"Published development commits `{FIRST_ARRIVAL_COMMIT}` and `{commit[:8]}`.\r\n", commit[:8]),
                (f"Commit `{commit[:8]}` was published.\r\n", commit[:8]),
            )
            for prose, claim in forms:
                with self.subTest(prose=prose):
                    self.write("docs/fixture.md", prose.encode("ascii"))
                    self.check_result(self.evidence(), 1,
                                      f"unpublished msi4nt commit {claim} is described as published")

    def test_installer_guard(self):
        path = "src/installer/rdcu_inst_x98.c"
        guard = (REPO / path).read_bytes()
        self.write(path, guard)
        self.check_result(self.run_check("arrival-installer/check-guard.py"), 0, "0 differences")
        literal = b'"XHCIDI.EXE"'
        self.assertEqual(guard.count(literal), 1)
        self.write(path, guard.replace(literal, b'"rdcudi.exe"') + b'/* "XHCIDI.EXE" */\r\n')
        self.check_result(self.run_check("arrival-installer/check-guard.py"), 1, "names 'xhcidi.exe'")


if __name__ == "__main__":
    unittest.main(testRunner=unittest.TextTestRunner(stream=sys.stdout, verbosity=2))
