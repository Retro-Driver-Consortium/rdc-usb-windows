"""Verify snapshot evidence using the Windows repository's own Git objects.

The msi4nt check compares the catalog's live row, the manifest, the arrival record and the legal row with the pin, requires the historical catalog row and verifies the live mirror.
Upstream branch identity requires a separate check.
"""

import argparse
from collections import Counter
import csv
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess

TABLE = "docs/provenance/source-files.tsv"
MSI4NT_HEADER = "src/wdm/msi4nt.h"
MSI4NT_FIRST_ARRIVAL_COMMIT = "9cf07c86a61efe3e4380369954021089bed6934b"
MSI4NT_FIRST_ARRIVAL_BLOB = "a74f601cf5b8be8814275f144b5cd401250cd96a"
MSI4NT_PIN = "f7643a89c69e0505fec7b9307c9ae0fc3065a545"
MSI4NT_UNPUBLISHED = (
    "19f96a148b5dd2e3104569ea6056e425ee246be3",
    "ae42369270d85565ea6025da57eeb5837485a82d",
    "225c8aa463dca287512695ab736d39243d4dbd48",
    "a1d78601577774d061a8470c3132fb41e4e44c7b",
    "ca4c97c2552f9e14774ad7097e246a9234f9b42d",
    "700b468883dbcd79ad86b29ee87d084f8360673f",
    "5f2dc4f6f6919c8a1cfd89cfb242707d3b88aead",
)
WDM_MANIFEST = "src/wdm/ARRIVAL.tsv"
EHCI_MANIFEST = "src/wdm/ehci/ARRIVAL.tsv"
EHCI_DIFFERENCES = "docs/provenance/ehci-permitted-differences.json"
EHCI_SOURCE = "src/usbdi.c"
EHCI_DESTINATION = "src/wdm/ehci/usbdi.c"
EHCI_SNAPSHOT = "WINUSB 1.4 NT-line snapshot"
REGION_NOTE = r"permitted (?:code|text) changes: (\d+) region\(s\)"
WDM_ARRIVAL = "scripts/arrival-wdm/wdm-xhci98.json"
LEGAL = "docs/legal-provenance.md"
BLOB = re.compile(r"[0-9a-f]{40}")
SHA256 = re.compile(r"[0-9a-f]{64}")

COMMIT_ID = r"\b[0-9a-f]{7,40}\b"
COMMIT_REFERENCE = re.compile(r"\bcommit\s+(" + COMMIT_ID + ")", re.I)
PUBLICATION_LABEL = r"\b(?:published|release commit)\b"
PUBLICATION_PREFIX = re.compile(
    PUBLICATION_LABEL
    + r"(?:\s+(?:msi4nt|1\.0\.0|development|source|pin|header|release|commit|commits|"
      r"at|as|from|is|was|taken|built|the|one))*[\s:,(-]*"
    + r"(" + COMMIT_ID + r"(?:(?:,\s*(?:and\s+)?|\s+and\s+)" + COMMIT_ID + r")*)",
    re.I,
)
PUBLICATION_PREDICATE = re.compile(
    r"(" + COMMIT_ID + r")\)?\s+(?:is|was|were|has been)\s+"
    r"(?:(?:an?|the|officially)\s+)*" + PUBLICATION_LABEL,
    re.I,
)


def git_blob(data):
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()


def read_table(root):
    with (root / TABLE).open(encoding="ascii", newline="") as catalog:
        rows = list(csv.DictReader(catalog, delimiter="\t", quoting=csv.QUOTE_NONE))
    if not rows:
        raise ValueError("no arrival evidence")
    seen = set()
    for row in rows:
        path = row["destination"]
        parts = PurePosixPath(path).parts
        if (not parts or path != "/".join(parts) or parts[0] == "/" or
                ".." in parts or "\\" in path or ":" in path):
            raise ValueError(f"{path!r}: invalid Windows path")
        identity = (path, row["windows_blob_sha1"], row["upstream_path"])
        if identity in seen:
            raise ValueError(f"{path}: duplicate first-arrival record")
        seen.add(identity)
        for field in ("windows_blob_sha1", "upstream_blob_sha1"):
            if not BLOB.fullmatch(row[field]):
                raise ValueError(f"{path}: invalid {field}")
        for field in ("first_windows_sha256_crlf", "raw_upstream_sha256"):
            if not SHA256.fullmatch(row[field]):
                raise ValueError(f"{path}: invalid {field}")
        if row["source_snapshot"]:
            if row["upstream_commit"] or row["upstream_url"]:
                raise ValueError(f"{path}: snapshot row has a public upstream pin")
        elif not BLOB.fullmatch(row["upstream_commit"]) or not row["upstream_url"]:
            raise ValueError(f"{path}: missing source identity")
    return rows


def check_msi4nt_pins(root, rows):
    with (root / WDM_MANIFEST).open(encoding="ascii", newline="") as manifest:
        manifest_rows = [row for row in csv.DictReader(manifest, delimiter="\t", quoting=csv.QUOTE_NONE)
                         if row["file_here"] == MSI4NT_HEADER]
    arrival = json.loads((root / WDM_ARRIVAL).read_text(encoding="ascii"))
    origins = [row["origin"] for row in arrival["files"]
               if arrival["dest"] + "/" + row["dest"] == MSI4NT_HEADER]
    legal_rows = (root / LEGAL).read_text(encoding="ascii").splitlines()
    pins = {
        TABLE: [row["upstream_commit"] for row in rows
                if row["destination"] == MSI4NT_HEADER and row["status"] == "live"],
        WDM_MANIFEST: [row["source_snapshot_or_commit"] for row in manifest_rows],
        WDM_ARRIVAL: [origin["commit"] for origin in origins],
        LEGAL: [match[1] if match else None for match in (
            COMMIT_REFERENCE.search(line.split("|")[2].replace("`", ""))
            for line in legal_rows if line.startswith(f"| `{MSI4NT_HEADER}` |"))],
    }
    findings = [f"{source}: expected one {MSI4NT_HEADER} pin at {MSI4NT_PIN}"
                for source, commits in pins.items() if commits != [MSI4NT_PIN]]
    if findings:
        return findings

    origin, = origins
    manifest_row, = manifest_rows
    current = (root / MSI4NT_HEADER).read_bytes()
    current_lf = current.replace(b"\r\n", b"\n")
    if (git_blob(current_lf) != origin["blob"] or
            hashlib.sha256(current_lf).hexdigest() != origin["sha256_lf"] or
            hashlib.sha256(current).hexdigest() != origin["sha256_crlf"]):
        findings.append(f"{MSI4NT_HEADER}: working file differs from its source pins")
    if (manifest_row["source_blob_sha1"] != origin["blob"] or
            manifest_row["sha256_here"] != origin["sha256_crlf"]):
        findings.append(f"{WDM_MANIFEST}: {MSI4NT_HEADER} blob or checkout hash differs from its origin")
    return findings


def check_msi4nt_publication(root):
    paths = subprocess.check_output(
        ["git", "-C", str(root), "ls-files", "-z", "--cached", "--others",
         "--exclude-standard", "--deduplicate", "--", "*.md", "*.rst", "*.txt",
         "README", "scripts/arrival-*/permitted-differences.json"])
    findings = []
    for name in filter(None, os.fsdecode(paths).split("\0")):
        path = root / name
        if not path.is_file():
            continue
        prose = (path.read_text(encoding="ascii").replace("`", "").replace("*", ""))
        if not any(commit[:7] in prose.lower() for commit in MSI4NT_UNPUBLISHED):
            continue
        # Blank lines delimit prose and Markdown headings. Keep wrapped labels
        # together and associate a published source heading with its first pin.
        paragraphs = re.split(r"(\n[ \t]*\n+)", prose)
        line = 1
        for index in range(0, len(paragraphs), 2):
            paragraph = paragraphs[index]
            claims = []
            for match in PUBLICATION_PREFIX.finditer(paragraph):
                if not re.search(r"\b(?:not|never)\s+(?:been\s+)?$", paragraph[:match.start()], re.I):
                    claims.extend(re.findall(COMMIT_ID, match[1], re.I))
            claims.extend(match[1] for match in PUBLICATION_PREDICATE.finditer(paragraph))
            if (paragraph.lstrip().startswith("#") and index + 2 < len(paragraphs)
                    and re.search(r"\bpublished\s+source\s+pin\b", paragraph, re.I)):
                pin = COMMIT_REFERENCE.search(paragraphs[index + 2])
                if pin:
                    claims.append(pin[1])
            for claim in dict.fromkeys(claims):
                if any(commit.startswith(claim.lower()) for commit in MSI4NT_UNPUBLISHED):
                    findings.append(f"{name}:{line}: unpublished msi4nt commit {claim} "
                                    "is described as published")
            line += sum(part.count("\n") for part in paragraphs[index:index + 2])
    return findings


def check_region_counts(root):
    region_counts = Counter()
    line_counts = Counter()
    for area in ("installer", "wdm"):
        path = root / f"scripts/arrival-{area}/permitted-differences.json"
        differences = json.loads(path.read_text(encoding="ascii"))
        region_counts.update(region["file"] for region in differences["regions"])
        line_counts.update(source for rule in differences.get("line_rules", [])
                           for source in rule["files"])

    manifests = subprocess.check_output(
        ["git", "-C", str(root), "ls-files", "-z", "--cached", "--others",
         "--exclude-standard", "--deduplicate", "--", ":(glob)**/ARRIVAL*.tsv"])
    findings = []
    for manifest_path in filter(None, os.fsdecode(manifests).split("\0")):
        with (root / manifest_path).open(encoding="ascii", newline="") as manifest:
            rows = csv.DictReader(manifest, delimiter="\t", quoting=csv.QUOTE_NONE)
            for row in rows:
                # Other snapshots, such as EHCI's WINUSB arrival, have their
                # own evidence and can use the same upstream path names.
                if row["source_snapshot_or_commit"] != "xHCI98 3.6.0.0":
                    continue
                source = row["source_path"]
                destination = row["file_here"]
                note = row["changed_on_arrival"]
                counts = [(region_counts[source],
                           REGION_NOTE,
                           "permitted region(s)")]
                # In resources and manifests each line rule changes one line.
                if destination.endswith((".rc", ".manifest")):
                    counts.append((line_counts[source], r"permitted line changes: (\d+)",
                                   "permitted line change(s)"))
                for expected, pattern, label in counts:
                    recorded = re.findall(pattern, note)
                    if recorded != ([str(expected)] if expected else []):
                        findings.append(f"{manifest_path}: {destination}: expected "
                                        f"{expected} {label}, recorded "
                                        + (", ".join(recorded) if recorded else "none"))
    return findings


def check_ehci_region_count(root):
    with (root / EHCI_MANIFEST).open(encoding="ascii", newline="") as manifest:
        rows = [row for row in csv.DictReader(manifest, delimiter="\t", quoting=csv.QUOTE_NONE)
                if row["file_here"] == EHCI_DESTINATION and row["source_path"] == EHCI_SOURCE
                and row["source_snapshot_or_commit"] == EHCI_SNAPSHOT]
    where = f"{EHCI_MANIFEST}: {EHCI_DESTINATION}"
    if len(rows) != 1:
        return [f"{where}: expected one {EHCI_SNAPSHOT} arrival row"]
    differences = json.loads((root / EHCI_DIFFERENCES).read_text(encoding="ascii"))
    expected = sum(region["file"] == EHCI_SOURCE for region in differences["regions"])
    recorded = re.findall(REGION_NOTE, rows[0]["changed_on_arrival"])
    if recorded != [str(expected)]:
        return [f"{where}: expected {expected} permitted region(s), recorded "
                + (", ".join(recorded) if recorded else "none")]
    return []


def check(root):
    if MSI4NT_PIN in MSI4NT_UNPUBLISHED:
        raise ValueError("MSI4NT_PIN is listed in MSI4NT_UNPUBLISHED")
    rows = read_table(root)
    objects = "".join(f'{row["windows_blob_sha1"]}\n' for row in rows)
    data = io.BytesIO(subprocess.check_output(
        ["git", "-C", str(root), "cat-file", "--batch"],
        input=objects.encode("ascii"), env=dict(os.environ, GIT_NO_LAZY_FETCH="1")))
    findings = []
    first_arrival = [(row["status"], row["windows_blob_sha1"], row["upstream_blob_sha1"])
                     for row in rows if row["destination"] == MSI4NT_HEADER
                     and row["upstream_commit"] == MSI4NT_FIRST_ARRIVAL_COMMIT]
    if first_arrival != [("superseded", MSI4NT_FIRST_ARRIVAL_BLOB, MSI4NT_FIRST_ARRIVAL_BLOB)]:
        findings.append(f"{TABLE}: expected one superseded {MSI4NT_HEADER} first-arrival row")

    for row in rows:
        path = row["destination"]
        header = data.readline().decode("ascii").split()
        if len(header) != 3:
            findings.append(f"{path}: first-arrival object is missing")
            continue
        blob, kind, size = header
        raw = data.read(int(size))
        if data.read(1) != b"\n":
            raise ValueError("incomplete Git object response")
        lf = raw.replace(b"\r\n", b"\n")
        crlf = lf.replace(b"\n", b"\r\n")
        if kind != "blob" or blob != row["windows_blob_sha1"] or git_blob(raw) != blob:
            findings.append(f"{path}: first-arrival Git blob differs")
        if hashlib.sha256(crlf).hexdigest() != row["first_windows_sha256_crlf"]:
            findings.append(f"{path}: first-arrival CRLF SHA-256 differs")
        # A verbatim arrival can also confirm the raw snapshot checksum.
        for content in (raw, lf, crlf):
            if git_blob(content) == row["upstream_blob_sha1"]:
                if hashlib.sha256(content).hexdigest() != row["raw_upstream_sha256"]:
                    findings.append(f"{path}: raw snapshot SHA-256 differs")
                break
        if not row["source_snapshot"] and row["status"] == "live":
            # Compare the verbatim header with the locally recorded source hashes.
            current = (root / path).read_bytes()
            current_lf = current.replace(b"\r\n", b"\n")
            if (current != crlf or not any(
                    git_blob(content) == row["upstream_blob_sha1"] and
                    hashlib.sha256(content).hexdigest() == row["raw_upstream_sha256"]
                    for content in (current, current_lf))):
                findings.append(f"{path}: working file differs from its source pins")
    findings.extend(check_region_counts(root))
    findings.extend(check_ehci_region_count(root))
    findings.extend(check_msi4nt_pins(root, rows))
    findings.extend(check_msi4nt_publication(root))
    for finding in findings:
        print("FAIL " + finding)
    print(f"arrival evidence: {len(rows)} Windows Git objects, {len(findings)} findings")
    return bool(findings)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    try:
        return check(parser.parse_args().root)
    except (KeyError, OSError, TypeError, ValueError, subprocess.CalledProcessError) as error:
        print(f"FAIL {TABLE}: {error}")
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
