"""Hashes for repository text and the staged helper artifact."""
from hashlib import sha256
import json
from pathlib import Path
import re


PINS = Path(__file__).with_name("pins.json")
SHA256 = re.compile(r"[0-9a-f]{64}")
HELPER_RECEIPT_PREFIX = "E0 HELPER SHA256 "
# The stress judge also reads this receipt from runs staged before design 0153.
OLD_HELPER_RECEIPT = HELPER_RECEIPT_PREFIX + "7e17892c629111e71251bab59337fc267b9d314be89b4e80f8cc1cfa881735ff"


def repo_bytes(path):
    """Hash and load repository text independently of checkout line endings."""
    data = path.read_bytes()
    if path.suffix in (".py", ".txt", ".json"):
        return data.replace(b"\r\n", b"\n")
    return data


def repo_digest(path):
    return sha256(repo_bytes(path)).hexdigest()


def check_hash(value):
    if not isinstance(value, str) or SHA256.fullmatch(value) is None:
        raise ValueError("expected a lowercase SHA-256")
    return value


def current_helper_pin(pins=PINS):
    manifest = json.loads(repo_bytes(Path(pins)))
    entry = manifest.get("e0help") if isinstance(manifest, dict) else None
    if not isinstance(entry, dict):
        raise ValueError("missing E0HELP pin")
    expected = check_hash(entry.get("sha256"))
    if HELPER_RECEIPT_PREFIX + expected == OLD_HELPER_RECEIPT:
        raise ValueError("OLD E0HELP receipt cannot pin a new run")
    return expected
