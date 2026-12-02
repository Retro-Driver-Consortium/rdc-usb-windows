"""Versioned run results and exact SHA-256 verification."""
from collections.abc import Mapping
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import tempfile

from helper_stream import STALL_S

from .gate import install_gate
from .judge import POLICY, StallJudge
from .pins import PINS, check_hash, current_helper_pin
from .shutdown import clean_guest

VERSION = 2
VERDICTS = frozenset(("PASS", "FAIL", "RIG", "INCOMPLETE"))


# uasmap D/src/run_map.py:543,554; pullcopy cand/fix7/stage/installed.py:71.
def digest(path):
    hash_value = sha256()
    with Path(path).open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            hash_value.update(chunk)
    return hash_value.hexdigest()


def verify_file(path, expected):
    actual = digest(path)
    if actual != check_hash(expected):
        raise ValueError(f"{path}: SHA-256 {actual} differs from pin {expected}")
    return actual


def verify_run(package, drivers, pins):
    """Hash the package and the measured driver files or their extracted bytes.

    Driver names must match the run manifest exactly. Supply evidence of
    which drivers actually ran separately from this byte verification.
    """
    if not isinstance(pins, dict) or not isinstance(pins.get("driver_shas"), dict):
        raise ValueError("missing driver hash pins")
    driver_pins = pins["driver_shas"]
    package_pin = check_hash(pins.get("package_sha"))
    if not isinstance(drivers, Mapping) or not drivers or set(drivers) != set(driver_pins):
        raise ValueError("measured driver names differ from run pins")
    return dict(package_sha=verify_file(package, package_pin),
                driver_shas={name: verify_file(path, driver_pins[name])
                             for name, path in drivers.items()})


def verify_helper(path, pins=PINS):
    return verify_file(path, current_helper_pin(pins))


def validate(result):
    if not isinstance(result, dict) or type(result.get("schema_version")) is not int or result["schema_version"] != VERSION:
        raise ValueError("unsupported result schema version")
    if not isinstance(result.get("os"), str) or not result["os"].strip():
        raise ValueError("missing guest OS")
    verdict = result.get("verdict")
    if not isinstance(verdict, str) or verdict not in VERDICTS:
        raise ValueError("invalid run verdict")
    if not (verdict == "RIG" and "package_sha" in result and result["package_sha"] is None):
        check_hash(result.get("package_sha"))
    drivers = result.get("driver_shas")
    if not isinstance(drivers, dict) or (not drivers and verdict in ("PASS", "FAIL")):
        raise ValueError("missing driver hash inventory")
    for name, value in drivers.items():
        if not isinstance(name, str) or not name.strip():
            raise ValueError("invalid driver name")
        check_hash(value)
    evidence_list(result.get("evidence"), required=verdict in ("PASS", "FAIL"))
    episodes = result.get("stall_episodes")
    if not isinstance(episodes, list) or (episodes and verdict == "PASS"):
        raise ValueError("invalid stall ledger for verdict")
    for ep in episodes:
        if not isinstance(ep, dict) or not isinstance(ep.get("classification"), str) or not ep["classification"]:
            raise ValueError("invalid stall classification")
        if type(ep.get("recovered")) is not bool or any(k not in ep for k in ("step", "cycle")):
            raise ValueError("missing stall recovery or measured context")
        duration = ep.get("duration_s")
        if (type(duration) not in (int, float) or duration < STALL_S
                or (type(duration) is float and not math.isfinite(duration))):
            raise ValueError("invalid stall duration")
        evidence_list(ep.get("evidence"), required=True)
    shutdown = result.get("shutdown", {})
    if not isinstance(shutdown, dict):
        raise ValueError("invalid shutdown evidence")
    if verdict == "PASS" and (shutdown.get("status") != "GUEST-SHUTDOWN"
                              or not clean_guest(shutdown.get("exit_code"), shutdown.get("event"))):
        raise ValueError("PASS requires confirmed guest shutdown")
    if verdict == "PASS":
        observed = result.get("measurement")
        if (not isinstance(observed, dict) or type(observed.get("policy")) is not int
                or observed["policy"] != POLICY or observed.get("os") != result["os"]
                or observed.get("verdict") != "PASS" or observed.get("terminal") is not False
                or observed.get("closed") is not True
                or type(observed.get("heartbeats")) is not int or observed["heartbeats"] < 2
                or observed.get("archive") not in result["evidence"]):
            raise ValueError("PASS requires a successful stall judgment and its archive")
    if verdict in ("PASS", "FAIL") and "install" not in result:
        raise ValueError("measured verdict requires install evidence")
    if "install" in result:
        install = result["install"]
        if not isinstance(install, dict) or not {"exit_code", "changes"} <= install.keys():
            raise ValueError("invalid install evidence")
        decision = install_gate(install["exit_code"], install["changes"])
        for field in ("verdict", "reason"):
            if field in install and install[field] != getattr(decision, field):
                raise ValueError("stored install decision differs from observed values")
        if decision.verdict and verdict != decision.verdict:
            raise ValueError("failed install gate requires RIG")
    return result


def evidence_list(value, *, required=False):
    if (not isinstance(value, list) or (required and not value)
            or any(not isinstance(name, str) or not name.strip() for name in value)):
        raise ValueError("invalid evidence list")


def write_result(path, result, *, judge=None):
    """Flush and atomically publish after all evidence files are closed.

    The rename may be lost after power loss where directory sync is unavailable.
    """
    path = Path(path)
    if isinstance(result, dict) and result.get("verdict") == "PASS":
        if not isinstance(judge, StallJudge) or judge.episodes:
            raise ValueError("PASS publication requires the run's stall judge")
        result = dict(result, measurement=judge.measurement("PASS"))
    payload = json.dumps(validate(result), indent=2, sort_keys=True, allow_nan=False) + "\n"
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(mode="w", encoding="ascii", dir=path.parent,
                                         prefix=path.name + "-", delete=False) as stream:
            temporary = Path(stream.name)
            stream.write(payload)
            stream.flush()
            os.fsync(stream.fileno())
        temporary.replace(path)
        temporary = None
        if os.name != "nt":
            fd = os.open(path.parent, os.O_RDONLY | os.O_DIRECTORY)
            try:
                os.fsync(fd)
            finally:
                os.close(fd)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


def read_result(path):
    return validate(json.loads(Path(path).read_text(encoding="ascii")))
