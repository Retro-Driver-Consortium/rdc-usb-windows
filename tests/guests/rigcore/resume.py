"""Snapshot-resume store for the guest release gate rigs (roadmap task 11.61).

A leg is a series of cold boots on one disk. After a boot ends and its QEMU has exited,
the disk is quiescent, so a cold copy of the leg's working folder plus the rig's own
state is the whole state of the leg at that stage. A later run, with the same inputs,
restores that copy and goes on with the next boot instead of repeating the boots before
it. This is the model of the ww51 reading rig (phases, a cold copy per stage, an input
fingerprint), made a shared library.

The store only copies, hashes and compares. What a stage is, which files hold the leg's
state and what the rig keeps in memory are the rig's decisions (see
tests/guests/upgrade/x98/run_leg.py for the upgrade rig).

Layout of a store folder:

    <root>/<seq>-<tag>/state.json   written last: its presence means the stage is complete
    <root>/<seq>-<tag>/files/...    the copied files, relative to the working folder

state.json holds the tag, the sequence number, the fingerprint inputs, the rig state and
the SHA-256 of every copied file.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil

STATE = "state.json"
NAME = re.compile(r"(\d{3,})-([A-Za-z0-9][A-Za-z0-9_-]*)$")
CHUNK = 1 << 20


class ResumeError(ValueError):
    """The snapshot cannot be used: missing, incomplete, damaged or made from other inputs."""


def sha256_file(path):
    digest = hashlib.sha256()
    with open(path, "rb") as stream:
        while block := stream.read(CHUNK):
            digest.update(block)
    return digest.hexdigest()


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True)


def fingerprint(inputs):
    """A SHA-256 over the canonical JSON of the inputs dictionary."""
    return hashlib.sha256(canonical(inputs).encode("ascii")).hexdigest()


def differing(saved, current):
    """The top-level input names that differ between two inputs dictionaries, sorted."""
    return sorted(name for name in set(saved) | set(current) if saved.get(name) != current.get(name))


def _walk(work, skip):
    """Relative POSIX names of the files under work, leaving out the skipped folders or files."""
    work = Path(work)
    for path in sorted(work.rglob("*")):
        if not path.is_file():
            continue
        name = path.relative_to(work).as_posix()
        if any(name == item or name.startswith(item.rstrip("/") + "/") for item in skip):
            continue
        yield name, path


def _inside(root, name):
    """The path of the manifest name under root, or ResumeError when it would leave root."""
    parts = name.replace("\\", "/").split("/")
    if not name or name.startswith(("/", "\\")) or ".." in parts or ":" in name:
        raise ResumeError(f"unsafe name in a snapshot: {name!r}")
    path = Path(root) / name
    if not path.resolve().is_relative_to(Path(root).resolve()):
        raise ResumeError(f"unsafe name in a snapshot: {name!r}")
    return path


def _remove(path):
    shutil.rmtree(path, ignore_errors=True)


class Store:
    """The snapshots of one run, or of an earlier one that is read for a resume."""

    def __init__(self, root, inputs, keep=3):
        if keep < 1:
            raise ValueError("a store keeps at least one snapshot")
        self.root = Path(root)
        # A copy that later changes to the caller's dictionaries cannot reach.
        self.inputs = json.loads(canonical(inputs))
        self.keep = keep

    def snapshots(self):
        """(sequence, tag, folder) of every complete snapshot, oldest first."""
        found = []
        if self.root.is_dir():
            for folder in self.root.iterdir():
                match = NAME.fullmatch(folder.name)
                if match and (folder / STATE).is_file():
                    found.append((int(match[1]), match[2], folder))
        return sorted(found)

    def save(self, tag, work, state, skip=()):
        """Copy the working folder as the snapshot of the stage "tag" and prune old ones.

        Call it only with the guest's QEMU gone. skip lists folders or files, relative to
        work, left out of the copy (rebuilt from the inputs at a resume). The new
        snapshot appears whole or not at all: it is built under a temporary name and
        renamed once state.json is written."""
        if not NAME.fullmatch("000-" + tag):
            raise ValueError(f"invalid stage tag: {tag}")
        done = self.snapshots()
        seq = done[-1][0] + 1 if done else 1
        self.root.mkdir(parents=True, exist_ok=True)
        building = self.root / f".building-{seq:03d}-{tag}"
        _remove(building)
        root = self.root.resolve()
        files = {}
        try:
            for name, source in _walk(work, skip):
                if source.resolve().is_relative_to(root):
                    continue
                target = building / "files" / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, target)
                files[name] = {"bytes": target.stat().st_size, "sha256": sha256_file(target)}
            record = {"schema": 1, "tag": tag, "seq": seq, "inputs": self.inputs,
                      "fingerprint": fingerprint(self.inputs), "state": state, "files": files}
            (building / STATE).write_text(json.dumps(record, indent=2, sort_keys=True) + "\n",
                                          encoding="ascii")
            final = self.root / f"{seq:03d}-{tag}"
            os.replace(building, final)
        except BaseException:
            _remove(building)
            raise
        self.prune()
        return final

    def prune(self):
        """Keep the newest "keep" complete snapshots; drop the rest and any unfinished copy."""
        for folder in self.root.glob(".building-*"):
            _remove(folder)
        for _seq, _tag, folder in self.snapshots()[:-self.keep]:
            _remove(folder)

    def find(self, tag=None):
        """The newest snapshot of the stage "tag" (the newest of all when tag is None)."""
        choices = [item for item in self.snapshots() if tag is None or item[1] == tag]
        if not choices:
            raise ResumeError(f"no snapshot of stage {tag or '(any)'} in {self.root}")
        return choices[-1]

    def load(self, tag=None):
        """The record of a snapshot, after its inputs are compared with this run's."""
        _seq, _tag, folder = self.find(tag)
        try:
            record = json.loads((folder / STATE).read_text(encoding="ascii"))
        except (OSError, ValueError) as exc:
            raise ResumeError(f"unreadable snapshot {folder.name}: {exc}") from exc
        if record.get("schema") != 1 or record.get("fingerprint") != fingerprint(record.get("inputs", {})):
            raise ResumeError(f"snapshot {folder.name} has a damaged record")
        if record["fingerprint"] != fingerprint(self.inputs):
            names = ", ".join(differing(record["inputs"], self.inputs)) or "inputs"
            raise ResumeError(f"snapshot {folder.name} was made from other inputs ({names})")
        record["folder"] = str(folder)
        return record

    def restore(self, record, work):
        """Copy the snapshot's files into work, over what is there, checking each hash.

        Returns the rig state saved with the snapshot."""
        folder = Path(record["folder"])
        files = record["files"]
        for name in files:
            _inside(folder / "files", name)
            _inside(work, name)
        for name, info in sorted(files.items()):
            source = folder / "files" / name
            if not source.is_file() or source.stat().st_size != info["bytes"]:
                raise ResumeError(f"snapshot {folder.name} is missing or short: {name}")
            if sha256_file(source) != info["sha256"]:
                raise ResumeError(f"snapshot {folder.name} is damaged: {name}")
        for name in sorted(files):
            target = Path(work) / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(folder / "files" / name, target)
        return record["state"]
