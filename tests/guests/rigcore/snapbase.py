"""Opt-in post-install qcow2 cache for caller-owned guest workflows."""
import argparse
from contextlib import contextmanager
from dataclasses import dataclass
import errno
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import tempfile
import time
from uuid import uuid4

from .boot import Readiness
from .gate import InstallGate, install_gate
from .pins import PINS, check_hash, current_helper_pin, repo_digest
from .result import digest
from .shutdown import Shutdown, clean_guest
from .wizard9x import Step


GIB = 1024 ** 3
DEFAULT_BUDGET = 60 * GIB
DEFAULT_BASE_MAX = 8 * GIB
HEADER_BYTES = 65536
ENTRY_NAME = re.compile(r"[0-9a-f]{64}\.[0-9a-f]{32}")
SENSITIVE_FIELDS = {"key", "pid", "productid", "productkey", "cdkey", "serialnumber",
                    "password", "credential", "credentials"}
PRODUCT_KEY = re.compile(
    r"(?<![a-z0-9])(?:[a-z0-9]{5}(?:\s*[-._\u2010-\u2015]\s*"
    r"(?:[a-z0-9]{5}|[0-9]{3,7}|OEM))+|[0-9]{3}-[0-9]{7}|"
    r"[0-9]{5}(?:\s+(?:[0-9]{5,7}|OEM)){1,}|"
    r"[a-z0-9]{5}(?:\s+[a-z0-9]{5}){4}|"
    r"[0-9]{17}|[0-9]{5}OEM[0-9]{12}|[a-z0-9]{25})(?![a-z0-9])", re.I | re.ASCII)
RIGCORE = Path(__file__).resolve().parent
SHARED_SOURCES = ("helper_stream.py", "qemuguest.py", "screens.py", "rig98/rig98_plan.py")
WRITE_BITS = stat.S_IWUSR | stat.S_IWGRP | stat.S_IWOTH

KEY_FIELDS = {
    "os_image_sha256", "os_format", "package_sha256", "driver_sha256", "installer_argv",
    "installer_options", "e0help_pin", "guest_helper_sha256", "builder_sha256",
    "guest_hardware", "answers_sha256", "inf_sha256", "install_inputs", "wizard_sha256",
}
BOUND_FIELDS = {"os_path_sha256", "library_sha256", "pins_sha256", "image_tool_sha256"}
HARDWARE_FIELDS = {
    "machine_type", "cpu", "ram_mib", "display_devices", "net_devices",
    "controller_models", "qemu_build_id",
}


class SnapshotError(RuntimeError):
    pass


@dataclass(frozen=True)
class BuildResult:
    """Receipts from the caller's boot, gate, first-boot wizard and shutdown.

    For a workflow with no wizard, use Step("NOT-REQUIRED") only after
    observing the expected first-boot state. A multi-wizard workflow must
    confirm completion of all required steps before returning FINISHED.
    """

    readiness: Readiness
    gate: InstallGate
    wizard: Step
    shutdown: Shutdown

    def require_clean(self):
        if self.readiness.status not in ("SERIAL", "SCREEN"):
            raise SnapshotError("snapshot build did not reach guest readiness")
        gate = self.gate
        observed = install_gate(gate.exit_code, gate.changes)
        if gate.verdict is not None or observed.verdict is not None:
            raise SnapshotError("snapshot build did not pass the install gate")
        if self.wizard.status not in ("FINISHED", "NOT-REQUIRED") or self.wizard.restart_pending:
            raise SnapshotError("snapshot build did not complete first boot")
        if self.shutdown.status != "GUEST-SHUTDOWN" or not clean_guest(
                self.shutdown.exit_code, self.shutdown.event):
            raise SnapshotError("snapshot build did not shut down cleanly")


def default_root():
    if override := os.environ.get("RDCU_SNAPSHOT_ROOT"):
        return Path(override)
    if os.name != "nt":
        raise ValueError("a snapshot root is required on this platform")
    deployed = Path("C:/remote-usage/vm")
    return deployed / "rigcore" if deployed.is_dir() else Path("E:/rdc-usb-vm/rigcore")


def _json_bytes(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"),
                      ensure_ascii=True, allow_nan=False).encode("ascii")


def _token(value):
    return type(value) is str and bool(value.strip())


def _check_portable_inputs(value):
    if type(value) is dict:
        for name, item in value.items():
            if type(name) is not str:
                raise ValueError("snapshot key inputs require string field names")
            if (PRODUCT_KEY.search(name)
                    or re.sub(r"[^a-z0-9]", "", name.lower()) in SENSITIVE_FIELDS):
                raise ValueError("snapshot key inputs must use a product-key slot")
            _check_portable_inputs(item)
    elif type(value) is list:
        for item in value:
            _check_portable_inputs(item)
    elif type(value) is str:
        if (PRODUCT_KEY.search(value)
                or re.match(r"^[-/]+(?:product[-_]?key|cd[-_]?key|pid|password|key)(?:[=:]|$)", value, re.I)):
            raise ValueError("snapshot key inputs must use a product-key slot")
    elif type(value) is int and PRODUCT_KEY.search(str(value)):
        raise ValueError("snapshot key inputs must use a product-key slot")
    elif value is not None and type(value) not in (int, float, bool):
        raise ValueError("snapshot key inputs must contain JSON values")


def _validate_portable_key(inputs):
    if type(inputs) is not dict or set(inputs) != KEY_FIELDS:
        raise ValueError("snapshot key fields are incomplete or unexpected")
    for name in ("os_image_sha256", "package_sha256", "e0help_pin", "guest_helper_sha256",
                 "builder_sha256", "wizard_sha256"):
        check_hash(inputs[name])
    if inputs["os_format"] not in ("raw", "qcow2"):
        raise ValueError("unsupported OS image format")
    for name in ("driver_sha256", "answers_sha256", "inf_sha256"):
        hashes = inputs[name]
        if type(hashes) is not dict or not all(_token(label) for label in hashes):
            raise ValueError("expected named SHA-256 values")
        for value in hashes.values():
            check_hash(value)
    if not inputs["driver_sha256"]:
        raise ValueError("driver hashes are required")
    argv = inputs["installer_argv"]
    if type(argv) is not list or not argv or not all(_token(arg) for arg in argv):
        raise ValueError("expected installer command arguments")
    if type(inputs["installer_options"]) is not dict:
        raise ValueError("expected installer options")
    hw = inputs["guest_hardware"]
    if type(hw) is not dict or not HARDWARE_FIELDS <= hw.keys():
        raise ValueError("guest hardware fields are incomplete")
    if not all(_token(hw[name]) for name in ("machine_type", "cpu", "qemu_build_id")):
        raise ValueError("expected machine, CPU and QEMU identifiers")
    if type(hw["ram_mib"]) is not int or hw["ram_mib"] <= 0:
        raise ValueError("expected positive guest memory")
    if not all(type(hw[name]) is list for name in ("display_devices", "net_devices", "controller_models")):
        raise ValueError("expected device lists")
    install = inputs["install_inputs"]
    if (type(install) is not dict
            or not all(_token(install.get(name)) for name in ("locale", "timezone"))
            or "product_key_slot" not in install
            or (install["product_key_slot"] is not None and not _token(install["product_key_slot"]))):
        raise ValueError("expected locale, timezone and product-key slot")
    _check_portable_inputs(inputs)


def key_bytes(inputs):
    """Canonical JSON of measured, portable inputs supplied by the adapter."""
    if type(inputs) is not dict or set(inputs) != KEY_FIELDS | BOUND_FIELDS:
        raise ValueError("snapshot key fields are incomplete or unexpected")
    _validate_portable_key({name: inputs[name] for name in KEY_FIELDS})
    for name in sorted(BOUND_FIELDS):
        check_hash(inputs[name])
    return _json_bytes(inputs)


def cache_key(inputs):
    return sha256(key_bytes(inputs)).hexdigest()


def _library_identity():
    templates = (path for path in (RIGCORE / "templates").rglob("*")
                 if path.suffix not in (".pyc", ".pyo") and path.is_file())
    paths = (list(RIGCORE.glob("*.py")) + list(templates)
             + [RIGCORE.parent / name for name in SHARED_SOURCES])
    hashes = {path.relative_to(RIGCORE.parent).as_posix(): repo_digest(path)
              for path in paths if path.name != "selftest.py"}
    return sha256(_json_bytes(hashes)).hexdigest()


def _require_current_helper(inputs):
    if inputs["e0help_pin"] != current_helper_pin(PINS):
        raise SnapshotError("snapshot key uses a different E0HELP pin")


def _path_identity(path):
    return os.path.normcase(os.fspath(path.resolve()))


def _fingerprint(path):
    info = path.stat()
    with path.open("rb") as stream:
        header = sha256(stream.read(HEADER_BYTES)).hexdigest()
    return dict(size=info.st_size, mtime_ns=info.st_mtime_ns, header_sha256=header)


def _sync_directory(path):
    # The Windows standard library has no directory fsync.
    if os.name != "nt":
        fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)


def _publish_bytes(path, data):
    staging = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, prefix="." + path.name + "-",
                                         suffix=".tmp", delete=False) as stream:
            staging = Path(stream.name)
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        staging.replace(path)
        staging = None
        _sync_directory(path.parent)
    finally:
        if staging is not None:
            try:
                staging.unlink(missing_ok=True)
            except OSError:
                pass


def _write_json(path, value):
    _publish_bytes(path, _json_bytes(value))


def _unique_fields(fields):
    result = dict(fields)
    if len(result) != len(fields):
        raise ValueError("duplicate JSON field in snapshot metadata")
    return result


def _read_json(path):
    return json.loads(path.read_bytes(), object_pairs_hook=_unique_fields)


def _run_img(command):
    completed = subprocess.run(command, check=True, capture_output=True, timeout=600)
    return completed.stdout


def _reparse_point(info):
    return bool(getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)


def _plain_file(path):
    info = path.lstat()
    if not stat.S_ISREG(info.st_mode) or info.st_nlink != 1 or _reparse_point(info):
        raise ValueError("expected a regular, singly linked cache file")
    return info


def _plain_directory(path):
    info = path.lstat()
    if not stat.S_ISDIR(info.st_mode) or _reparse_point(info) or path.resolve() != path:
        raise ValueError("expected a local cache directory")
    return info


@contextmanager
def _file_lock(path, timeout):
    """Keep the lock inode in place. The OS releases a dead owner's lock."""
    with path.open("a+b") as stream:
        if os.name == "nt":
            import msvcrt

            def acquire():
                stream.seek(0)
                msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)

            def release():
                stream.seek(0)
                msvcrt.locking(stream.fileno(), msvcrt.LK_UNLCK, 1)
        else:
            import fcntl

            def acquire():
                fcntl.flock(stream.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)

            def release():
                fcntl.flock(stream.fileno(), fcntl.LOCK_UN)

        deadline = time.monotonic() + timeout
        while True:
            try:
                acquire()
                break
            except OSError as exc:
                if exc.errno not in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                    raise
                if time.monotonic() >= deadline:
                    raise SnapshotError("timed out waiting for the snapshot cache lock") from exc
                time.sleep(min(0.1, max(0, deadline - time.monotonic())))
        try:
            yield
        finally:
            release()


class SnapshotCache:
    """A private local cache. Guest and qemu-img adapters own their processes."""

    def __init__(self, root=None, *, os_image=None, os_format="qcow2",
                 budget=DEFAULT_BUDGET, per_base_max=DEFAULT_BASE_MAX,
                 verify_interval=86400, lock_timeout=7200,
                 qemu_img="qemu-img", run_img=_run_img, image_tool_sha256=None):
        if not 0 < per_base_max <= budget or verify_interval < 0 or lock_timeout < 0:
            raise ValueError("invalid snapshot cache limits")
        if os_format not in ("raw", "qcow2"):
            raise ValueError("unsupported OS image format")
        self.root = (Path(root) if root is not None else default_root()).resolve()
        self.bases = self.root / "bases"
        self.legs = self.root / "legs"
        self.os_image = Path(os_image).resolve() if os_image is not None else None
        if self.os_image is not None and (self.bases in self.os_image.parents
                                          or self.legs in self.os_image.parents):
            raise ValueError("OS image must be separate from snapshot outputs")
        self.os_format = os_format
        self._verified_os = None
        self.budget = budget
        self.per_base_max = per_base_max
        self.verify_interval_ns = int(verify_interval * 10 ** 9)
        self.lock_timeout = lock_timeout
        self.qemu_img = os.fspath(qemu_img)
        self.run_img = run_img
        if image_tool_sha256 is not None and run_img is _run_img:
            raise ValueError("a tool identity override requires an injected image adapter")
        self.image_tool_sha256 = check_hash(image_tool_sha256) if image_tool_sha256 is not None else None

    def _identities(self):
        if self.os_image is None:
            raise SnapshotError("a read-only OS image is required")
        if self.image_tool_sha256 is None:
            tool_hash = digest(self._image_executable())
        else:
            tool_hash = self.image_tool_sha256
        return dict(os_path_sha256=self._backing_identity(), library_sha256=_library_identity(),
                    pins_sha256=repo_digest(PINS), image_tool_sha256=tool_hash)

    def bind_inputs(self, inputs):
        """Add measured cache identity fields to the caller's portable inputs."""
        _validate_portable_key(inputs)
        _require_current_helper(inputs)
        return dict(inputs, **self._identities())

    @contextmanager
    def _locked(self):
        self.root.mkdir(parents=True, exist_ok=True)
        lock = self.root / "cache.lock"
        for directory in (self.root, self.bases, self.legs):
            try:
                _plain_directory(directory)
            except FileNotFoundError:
                pass
        try:
            _plain_file(lock)
        except FileNotFoundError:
            pass
        with _file_lock(lock, self.lock_timeout):
            self.bases.mkdir(exist_ok=True)
            for path in self.bases.glob(".build-*"):
                self._discard_stage(path)
            yield

    def _entries(self):
        entries = []
        for path in self.bases.iterdir():
            if ENTRY_NAME.fullmatch(path.name):
                try:
                    _plain_directory(path)
                except (FileNotFoundError, ValueError):
                    continue
                entries.append(path)
        return sorted(entries)

    @staticmethod
    def _remove(entry):
        _plain_directory(entry)
        image = entry / "base.qcow2"
        try:
            info = _plain_file(image)
        except (FileNotFoundError, ValueError):
            pass
        else:
            image.chmod(stat.S_IMODE(info.st_mode) | stat.S_IWUSR)
        shutil.rmtree(entry)

    def _discard_stage(self, path):
        try:
            self._remove(path)
        except (OSError, ValueError):
            # A later lock holder can retry local debris left by a closed builder.
            pass

    def _image_executable(self):
        if self.image_tool_sha256 is not None:
            return self.qemu_img
        executable = shutil.which(self.qemu_img)
        if executable is None:
            raise SnapshotError("configured image tool was not found")
        self.qemu_img = os.fspath(Path(executable).resolve())
        return self.qemu_img

    def _image_command(self, *args):
        return self.run_img([self._image_executable(), *map(os.fspath, args)])

    def _check_chain(self, image, *, backing=None, backing_format=None, image_format):
        try:
            info = json.loads(self._image_command("info", "--output=json", "-f", image_format, image),
                              object_pairs_hook=_unique_fields)
        except ValueError as exc:
            raise SnapshotError("invalid image information") from exc
        if type(info) is not dict:
            raise SnapshotError("invalid image information")
        if info.get("format") != image_format:
            raise SnapshotError("unexpected image format")
        # A qcow2 external data file adds an untracked dependency.
        details = info.get("format-specific", {})
        data = details.get("data", {}) if type(details) is dict else None
        if type(data) is not dict:
            raise SnapshotError("invalid image format details")
        if "data-file" in data:
            raise SnapshotError("external image data is unsupported")
        actual = info.get("full-backing-filename") or info.get("backing-filename")
        if backing is None:
            if actual is not None:
                raise SnapshotError("OS image must have no backing file")
        elif (type(actual) is not str or not Path(actual).is_absolute()
              or _path_identity(Path(actual)) != _path_identity(backing)
              or info.get("backing-filename-format") != backing_format):
            raise SnapshotError("unexpected image backing file or format")

    def _create(self, image, backing, backing_format):
        self._image_command("create", "-f", "qcow2", "-F", backing_format, "-b", backing, image)

    def _os_fingerprint(self):
        if self.os_image is None or not self.os_image.is_file():
            raise SnapshotError("a read-only OS image is required")
        info = self.os_image.stat()
        if info.st_mode & WRITE_BITS:
            raise SnapshotError("the OS image must be read-only")
        return dict(_fingerprint(self.os_image), inode=info.st_ino, ctime_ns=info.st_ctime_ns)

    def _validate_os(self, inputs, *, full=False):
        if inputs["os_format"] != self.os_format:
            raise SnapshotError("configured OS image format differs from the snapshot key")
        current = self._os_fingerprint()
        expected = inputs["os_image_sha256"]
        if (not full and self._verified_os is not None
                and self._verified_os[:2] == (expected, current)
                and time.monotonic_ns() - self._verified_os[2] < self.verify_interval_ns):
            return current
        if digest(self.os_image) != expected or self._os_fingerprint() != current:
            raise SnapshotError("the OS image differs from the snapshot key")
        self._verified_os = (expected, current, time.monotonic_ns())
        return current

    def _verify(self, entry, *, full=False):
        _plain_directory(entry)
        image = entry / "base.qcow2"
        info = _plain_file(image)
        if info.st_mode & WRITE_BITS:
            raise ValueError("cached image is writable")
        key_path = entry / "key.json"
        manifest_path = entry / "manifest.json"
        _plain_file(key_path)
        _plain_file(manifest_path)
        data = key_path.read_bytes()
        inputs = json.loads(data, object_pairs_hook=_unique_fields)
        key = sha256(data).hexdigest()
        manifest = _read_json(manifest_path)
        if (type(manifest) is not dict or key != entry.name.split(".")[0]
                or data != key_bytes(inputs) or manifest.get("key_sha256") != key):
            raise ValueError("cached key differs from its manifest")
        check_hash(manifest.get("image_sha256"))
        check_hash(manifest.get("backing_path_sha256"))
        if (manifest["backing_path_sha256"] != inputs["os_path_sha256"]
                or manifest.get("backing_format") != inputs["os_format"]):
            raise ValueError("recorded backing format differs from the snapshot key")
        if not all(type(manifest.get(name)) is int for name in ("verified_ns", "last_used_ns", "mtime_ns")):
            raise ValueError("invalid cache timestamps")
        current = _fingerprint(image)
        if manifest.get("size") != current["size"] or manifest.get("header_sha256") != current["header_sha256"]:
            raise ValueError("cached image size or header changed")
        now = time.time_ns()
        age = now - manifest["verified_ns"]
        if full or not 0 <= age < self.verify_interval_ns or manifest["mtime_ns"] != current["mtime_ns"]:
            if digest(image) != manifest["image_sha256"] or _fingerprint(image) != current:
                raise ValueError("cached image SHA-256 changed")
            manifest.update(current, verified_ns=now)
            _write_json(manifest_path, manifest)
        return inputs, manifest

    def _checked_entry(self, entry, *, full=False):
        _plain_directory(entry)
        quarantine = entry / "quarantined"
        if os.path.lexists(quarantine):
            return None
        try:
            return self._verify(entry, full=full)
        except (FileNotFoundError, ValueError, TypeError):
            # Preserve unique backing paths for legs already made from here.
            try:
                with quarantine.open("xb"):
                    pass
            except OSError:
                # A read-only or inaccessible marker cannot make this entry valid.
                pass
            return None

    def _backing_identity(self):
        return sha256(os.fsencode(_path_identity(self.os_image))).hexdigest()

    def _matches_backing(self, manifest):
        return (manifest["backing_format"] == self.os_format
                and manifest["backing_path_sha256"] == self._backing_identity())

    def _leg_ref(self, ref):
        _plain_file(ref)
        data = _read_json(ref)
        # Earlier generations stored only the relative path.
        relative = Path(data["path"] if type(data) is dict else data)
        leg = self.legs / relative
        if (relative.is_absolute() or self.legs not in leg.resolve().parents
                or leg.resolve() != leg or leg.name != "disk.qcow2"):
            raise ValueError("invalid snapshot leg reference")
        info = _plain_file(leg)
        if type(data) is dict and (info.st_dev, info.st_ino) != (data["device"], data["inode"]):
            raise ValueError("snapshot leg has been replaced")
        return leg, type(data) is dict

    @staticmethod
    def _discard_ref(ref):
        try:
            ref.unlink(missing_ok=True)
        except OSError:
            pass

    def _live_entries(self, entries):
        active, registered, uncertain = set(), set(), []
        for entry in entries:
            for ref in entry.glob("leg-*.json"):
                try:
                    leg, identified = self._leg_ref(ref)
                except FileNotFoundError:
                    self._discard_ref(ref)
                except (KeyError, OSError, TypeError, ValueError):
                    uncertain.append(ref)
                else:
                    active.add(entry)
                    # A path-only ref cannot identify a replacement disk.
                    if identified:
                        registered.add(leg)
        # If any leg lacks a usable ref, it could back onto any generation.
        # Once every disk is accounted for, discard unreadable refs.
        if self._unregistered_leg(registered):
            return set(entries)
        for ref in uncertain:
            self._discard_ref(ref)
        return active

    def _unregistered_leg(self, registered):
        def failed(exc):
            raise exc

        try:
            for directory, dirs, files in os.walk(self.legs, onerror=failed):
                parent = Path(directory)
                for name in dirs:
                    _plain_directory(parent / name)
                for name in files:
                    path = parent / name
                    if path == parent / "disk.qcow2" and path not in registered:
                        return True
        except FileNotFoundError:
            return self.legs.exists()
        except (OSError, ValueError):
            return True
        return False

    def _prune(self, budget, *, package=None, os_sha=None, backing=None, keep=None):
        total = 0
        candidates = []
        entries = self._entries()
        active = self._live_entries(entries)
        for entry in entries:
            try:
                info = (entry / "base.qcow2").lstat()
                size = info.st_size if stat.S_ISREG(info.st_mode) else 0
            except FileNotFoundError:
                size = 0
            total += size
            if entry == keep or entry in active:
                continue
            try:
                checked = self._checked_entry(entry)
                access = _plain_directory(entry).st_mtime_ns
            except FileNotFoundError:
                total -= size
                continue
            except (OSError, ValueError):
                # Retry after the sharing violation clears. Keep counting its bytes.
                continue
            stale = True
            if checked is not None:
                inputs, manifest = checked
                stale_package = (package is not None
                                 and (os_sha is None or inputs["os_image_sha256"] == os_sha)
                                 and (backing is None or manifest["backing_path_sha256"] == backing)
                                 and inputs["package_sha256"] != package)
                duplicate = keep is not None and entry.name.split(".")[0] == keep.name.split(".")[0]
                stale = stale_package or duplicate or size > self.per_base_max
                access = manifest["last_used_ns"]
            candidates.append((not stale, access, entry, size))
        removed = []
        for current, _, entry, size in sorted(candidates, key=lambda item: (item[0], item[1], item[2].name)):
            if current and total <= budget:
                break
            try:
                self._remove(entry)
            except (OSError, ValueError):
                continue
            total -= size
            removed.append(entry.name)
        return total, removed

    @contextmanager
    def _stage(self):
        path = Path(tempfile.mkdtemp(prefix=".build-", dir=self.bases))
        try:
            yield path
        finally:
            self._discard_stage(path)

    def _build(self, data, key, inputs, fingerprint, builder):
        with self._stage() as staging:
            image = staging / "base.qcow2"
            self._check_chain(self.os_image, image_format=self.os_format)
            self._create(image, self.os_image, self.os_format)
            receipt = builder(image)
            if not isinstance(receipt, BuildResult):
                raise SnapshotError("snapshot builder must return build receipts")
            receipt.require_clean()
            _plain_directory(staging)
            if set(staging.iterdir()) != {image}:
                raise SnapshotError("snapshot builder must keep evidence outside the build directory")
            if self._os_fingerprint() != fingerprint:
                raise SnapshotError("the OS image changed during the build")
            info = _plain_file(image)
            if info.st_size > min(self.budget, self.per_base_max):
                raise SnapshotError("snapshot base exceeds its size limit")
            self._check_chain(image, backing=self.os_image, backing_format=self.os_format, image_format="qcow2")
            self._image_command("check", "-f", "qcow2", image)
            with image.open("r+b") as stream:
                os.fsync(stream.fileno())
            image.chmod(stat.S_IMODE(info.st_mode) & ~WRITE_BITS)
            image_state = _fingerprint(image)
            image_sha = digest(image)
            if _fingerprint(image) != image_state:
                raise SnapshotError("snapshot image changed while hashing")
            _publish_bytes(staging / "key.json", data)
            now = time.time_ns()
            _write_json(staging / "manifest.json", dict(
                image_state, image_sha256=image_sha, key_sha256=key, verified_ns=now,
                last_used_ns=now, backing_path_sha256=self._backing_identity(),
                backing_format=self.os_format))
            if self._validate_os(inputs, full=True) != fingerprint:
                raise SnapshotError("the OS image changed during the build")
            if self._identities() != {name: inputs[name] for name in BOUND_FIELDS}:
                raise SnapshotError("snapshot build dependencies changed during the build")
            entry = self.bases / (key + "." + uuid4().hex)
            staging.rename(entry)
            _sync_directory(self.bases)
            checked = self._checked_entry(entry, full=True)
            if checked is None:
                self._discard_stage(entry)
                raise SnapshotError("published snapshot failed verification")
            return entry / "base.qcow2", checked[1]

    def ensure_base(self, key_inputs, builder_callback, *, full_path=True,
                    install_verdict=False, full_verify=True, with_manifest=False):
        """Return a checked writable-leg backing, or None for a full-path leg.

        The builder receives the only writable build disk, already backed
        by the OS image. Write evidence elsewhere under the configured root.
        Finish the guest process before returning or raising. The callback
        runs under the root's lock and cannot reenter this cache.
        With with_manifest, return the path and the manifest checked
        under that same lock.
        """
        if full_path:
            return None
        if install_verdict:
            raise SnapshotError("install-verdict legs require the full path")
        _validate_portable_key(key_inputs)
        portable = json.loads(_json_bytes(key_inputs))
        with self._locked():
            inputs = self.bind_inputs(portable)
            data = key_bytes(inputs)
            key = sha256(data).hexdigest()
            fingerprint = self._validate_os(inputs, full=full_verify)
            current = dict(package=inputs["package_sha256"], os_sha=inputs["os_image_sha256"],
                           backing=inputs["os_path_sha256"])
            read_error = None
            for entry in reversed(self._entries()):
                if not entry.name.startswith(key + "."):
                    continue
                try:
                    checked = self._checked_entry(entry, full=full_verify)
                except (FileNotFoundError, ValueError):
                    continue
                except OSError as exc:
                    read_error = exc
                    continue
                if checked is not None and self._matches_backing(checked[1]):
                    _, manifest = checked
                    if manifest["size"] <= min(self.budget, self.per_base_max):
                        total, _ = self._prune(self.budget, keep=entry, **current)
                        if total > self.budget:
                            raise SnapshotError(f"published base bytes {total} exceed budget {self.budget}")
                        manifest["last_used_ns"] = time.time_ns()
                        _write_json(entry / "manifest.json", manifest)
                        base = entry / "base.qcow2"
                        return (base, manifest) if with_manifest else base
            if read_error is not None:
                raise read_error
            reserve = min(self.budget, self.per_base_max)
            total, _ = self._prune(self.budget - reserve, **current)
            if total + reserve > self.budget:
                raise SnapshotError(f"published base bytes {total} plus reserve {reserve} exceed budget {self.budget}")
            base, manifest = self._build(data, key, inputs, fingerprint, builder_callback)
            return (base, manifest) if with_manifest else base

    def make_leg_overlay(self, base, leg_dir, *, full_path=False, install_verdict=False,
                         full_verify=True):
        """Create leg_dir/disk.qcow2 under root/legs, with a fixed backing path.

        Keep a leg at its original path until it is finished, then remove
        its disk to release the base. On corruption or intervening pruning,
        call ensure_base again before retrying overlay creation.
        """
        if full_path:
            return None
        if install_verdict:
            raise SnapshotError("install-verdict legs require the full path")
        base = Path(base).resolve()
        leg_dir = Path(leg_dir).resolve()
        if base.name != "base.qcow2" or base.parent.parent != self.bases or not ENTRY_NAME.fullmatch(base.parent.name):
            raise ValueError("base must be a published snapshot in this cache")
        if self.legs not in leg_dir.parents or self.legs.resolve() != self.legs:
            raise ValueError("leg directory must be below the cache's legs directory")
        entry = base.parent
        with self._locked():
            if not entry.is_dir():
                raise SnapshotError("snapshot base was pruned before overlay creation")
            if leg_dir.resolve() != leg_dir:
                raise ValueError("leg directory changed while waiting for the cache lock")
            checked = self._checked_entry(entry, full=full_verify)
            if checked is None:
                raise SnapshotError("snapshot base failed verification; request a new base")
            inputs, manifest = checked
            _require_current_helper(inputs)
            self._validate_os(inputs, full=full_verify)
            if not self._matches_backing(manifest):
                raise SnapshotError("configured OS image differs from the cached backing")
            leg_dir.mkdir(parents=True, exist_ok=True)
            image = leg_dir / "disk.qcow2"
            if os.path.lexists(image):
                raise FileExistsError("leg disk already exists")
            with self._stage() as staging_dir:
                staging = staging_dir / "disk.qcow2"
                ref = entry / ("leg-" + uuid4().hex + ".json")
                self._create(staging, base, "qcow2")
                manifest["last_used_ns"] = time.time_ns()
                _write_json(entry / "manifest.json", manifest)
                info = _plain_file(staging)
                _write_json(ref, dict(path=image.relative_to(self.legs).as_posix(),
                                      device=info.st_dev, inode=info.st_ino))
                # Publish the ref first. A crash here leaves a harmless missing target.
                try:
                    staging.rename(image)
                except OSError:
                    self._discard_ref(ref)
                    raise
                _sync_directory(leg_dir)
            return image

    def prune(self, budget=None, *, current_package=None):
        if budget is None:
            budget = self.budget
        if budget < 0:
            raise ValueError("prune budget must be nonnegative")
        if current_package is not None:
            check_hash(current_package)
        with self._locked():
            size, removed = self._prune(budget, package=current_package)
            return dict(size=size, removed=removed, within_budget=size <= budget)

    def list(self, *, verify=False, key=None):
        if key is not None:
            check_hash(key)
        with self._locked():
            rows = []
            entries = self._entries()
            active = self._live_entries(entries)
            for entry in entries:
                if key is not None and not entry.name.startswith(key + "."):
                    continue
                try:
                    checked = self._checked_entry(entry, full=verify)
                except (OSError, ValueError) as exc:
                    rows.append(dict(entry=entry.name, status="unavailable", active=entry in active,
                                     size=None, error=str(exc)))
                    continue
                rows.append(dict(entry=entry.name, status="valid" if checked else "quarantined",
                                 active=entry in active,
                                 size=checked[1]["size"] if checked else None))
            return rows


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, help="cache root")
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("list")
    prune = sub.add_parser("prune")
    prune.add_argument("--budget", type=int, default=DEFAULT_BUDGET, help="total budget in bytes")
    prune.add_argument("--current-package", help="SHA-256 of the current package")
    verify = sub.add_parser("verify")
    verify.add_argument("key", nargs="?", help="verify only this key")
    key = sub.add_parser("key")
    key.add_argument("json", type=Path)
    args = parser.parse_args(argv)
    try:
        if args.command == "key":
            print(cache_key(_read_json(args.json)))
            return 0
        cache = SnapshotCache(args.root)
        if args.command == "prune":
            values = cache.prune(args.budget, current_package=args.current_package)
            status = not values["within_budget"]
        else:
            values = cache.list(verify=args.command == "verify", key=getattr(args, "key", None))
            status = args.command == "verify" and (
                not values or any(row["status"] != "valid" for row in values))
        print(json.dumps(values, indent=2))
        return int(status)
    except (OSError, ValueError, SnapshotError) as exc:
        parser.exit(1, f"snapshot cache: {exc}\n")


if __name__ == "__main__":
    raise SystemExit(main())
