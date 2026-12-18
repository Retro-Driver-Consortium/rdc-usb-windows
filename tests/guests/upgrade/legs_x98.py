"""Translate the xHCI98 rig's leg definitions."""
import json
from pathlib import Path
import re

from package_input import file_sha

CHECKS = json.loads(Path(__file__).with_name("x98_checks.json").read_text(encoding="ascii"))
PREMISE = ("x98-install", "x98-before", "x98-uninstall")
STATUS = {"PASS": True, "FAIL": False, "NOT-READ": None}
# Translate the standalone queue key at the catalog boundary.
LEGACY_PLACEMENT = {"box3": "remote-tcg"}
CHALLENGE_BYTES = 64 * 1024


def read_checks(checks):
    return {name: STATUS[check["status"]] for name, check in checks.items()}


def valid_challenge(path):
    return path.is_file() and path.stat().st_size == CHALLENGE_BYTES


def me_bot_control_error(root):
    timed = root / "logs" / "helper-me-bot.timed.tsv"
    rw = root / "logs" / "M0RW.TXT"
    host = root / "host.log"
    error = "me-bot: missing or inconsistent BOT flush, removal or read-back evidence"
    if not all(path.is_file() for path in (timed, rw, host)):
        return error
    rows = "\n".join(line.partition("\t")[2] for line in timed.read_text(encoding="latin-1").splitlines())
    control = re.search(
        r"^X98 begin ([0-9a-f]+-me-bot)\n.*?^X98 bot-flushed ([D-Z])\n"
        r".*?^X98 bot-unmounted \2\n.*?^X98 done \1\n.*?^E0 POWEROFF"
        r"(?:\nE0 NOTE exitwindows (?:ok|failed [0-9]+))?\Z",
        rows, re.MULTILINE | re.DOTALL)
    if control is None:
        return error
    letter = control[2]
    # The second lookup starts after the host removal record.
    host_rows = iter(host.read_text(encoding="latin-1").splitlines())
    if (f"me-bot: QMP removed flushed BOT fixture from {letter}:" not in host_rows
            or f"me-bot: guest confirmed BOT volume {letter}: absent" not in host_rows
            or rw.read_text(encoding="latin-1").splitlines() != [f"rw\tBOT\t{letter}\t1"]):
        return error
    challenge = root / "challenge.bin"
    readbacks = [root / "M0B.BIN.disk", root / "logs" / "M0B.BIN"]
    if not all(valid_challenge(path) for path in (challenge, *readbacks)):
        return error
    return error if len({file_sha(p) for p in (challenge, *readbacks)}) != 1 else None


def rig_health_error(receipt):
    error = receipt.get("uas_fixture_error") or receipt.get("rig_error")
    if isinstance(error, str) and error:
        return error
    for tag, boot in (receipt.get("boots") or {}).items():
        if boot.get("shutdown_failure") and not is_cold_stop(tag, boot):
            return f"{tag}: Windows did not shut down cleanly"
    stalls = receipt.get("stall_forensics")
    if receipt.get("heartbeat_liveness_ok") is False or (isinstance(stalls, dict) and stalls.get("episodes")):
        return "xHCI98 rig heartbeat was lost"


def standalone_failed(code, receipt):
    if code in (None, 0, 1):
        # The PowerShell wrapper uses 1 for rig errors, including exceptions.
        return False
    if code not in (2, 4):
        return True
    if receipt is None:
        # Exit 4 without a receipt is a wrapper preflight refusal.
        return code != 4
    if rig_health_error(receipt):
        return False
    reported = receipt.get("checks")
    statuses = {name: check.get("status") for name, check in reported.items()
                if isinstance(check, dict)} if isinstance(reported, dict) else {}
    if code == 2:
        # An explicit source failure invalidates the upgrade premise.
        return not any(statuses.get(name) == "FAIL" for name in PREMISE)
    return receipt.get("verdict") != "INCOMPLETE" or "NOT-READ" not in statuses.values()


def premise_missing(leg, checks):
    return any(checks.get(name) is not True for name in PREMISE if name in leg["required_checks"])


def premise_error(leg, checks):
    if premise_missing(leg, checks):
        # These checks compare the final state with the source installation.
        for name in (*PREMISE, "x98-leftovers", "letters-rw"):
            if name in checks and (name not in PREMISE or checks[name] is not True):
                checks[name] = None
        return "xHCI98 premise not established"


# Issue 0089: the forced-failure leg judges only its premises and the registrations
# staying out; the runner, the gate and the offline replay share this list.
FORCE_RB_CHECKS = ("setup-exit", "x98-before", "x98-tree-gone", "rollback-registrations-out")
# Issue 0089's streams-off leg: the Tree's eject reading looks for the drive's UAS
# instance, which streams off replaces with its Bulk-Only one; recorded, not judged.
STREAMS_OFF_UNJUDGED = ("tree-eject",)


def expand(path, required):
    common = dict(controller="xhci", kind="windows", wrapper="x98_bridge.ps1",
                  judge="judge_x98.py", needs=["candidate"], explicit_only=not required)
    if not path.is_file():
        return [dict(common, id="x98", required=required, placeholder=True,
                     os="98se", machine="remote-tcg", args=[], bases=[], max_minutes=1,
                     allowed_flakes=[], required_checks=["x98-legs-present"],
                     reason="x98 legs not present in this tree")]
    definitions = json.loads(path.read_text(encoding="ascii"))
    if not definitions:
        raise ValueError("x98/legs.json contains no legs")
    legs = []
    for name, spec in definitions.items():
        guest = spec["guest"]
        checks = list(CHECKS["common"])
        if guest in ("98se", "me"):
            checks.extend(CHECKS["9x"])
        if spec["mode"] == "gone":
            checks.extend(CHECKS["gone"])
        if spec.get("single"):
            checks.extend(CHECKS["single"])
        giveup = spec.get("giveup", False)
        if giveup:
            checks.extend(CHECKS["giveup"])
        if spec.get("force_rollback_fail"):
            # Issue 0089: the rollback is made to fail; only the registrations staying out
            # and the premises are judged.
            checks = list(FORCE_RB_CHECKS)
        if spec.get("streams_off"):
            checks = [name for name in checks if name not in STREAMS_OFF_UNJUDGED]
        if spec.get("force_uas_fail"):
            # Issue 0089: the drive that did not start is reinstalled by Windows, no rollback.
            checks = [*checks, "uas-reinstalled"]
        machine = spec["machine"]
        leg = dict(common, id=f"x98-{name}", required=required, os=guest,
                   machine=LEGACY_PLACEMENT.get(machine, machine), args=[name, "candidate"],
                   bases=[spec["base"]], max_minutes=spec["max_minutes"],
                   allowed_flakes=[],
                   required_checks=checks, note="xHCI98 to RDC Setup and uninstall")
        if giveup:
            leg.update(required=False, explicit_only=True)
        legs.append(leg)
    return legs


# The boots of a Windows 98 SE or ME leg whose power-off stall (issue 0074) is a cold stop,
# not a failure: they run before RDC's Setup (stock Windows, or stock plus xHCI98 3.6.0.0;
# the Setup boot is "setup" and every later boot is strict). Only a hang counts: a QEMU
# that exited with a code is a failure everywhere.
PRE_RDC_BOOTS = ("source", "prime", "me-bot")


def cold_stop_reason(tag, guest):
    return f"{tag}: stock {'ME' if guest == 'me' else '98 SE'} power-off stall before RDC, cold stop"


def is_cold_stop(tag, boot):
    """True for the recorded cold stop of a power-off hang in a boot before RDC's Setup."""
    cold = boot.get("cold_stop")
    return (tag in PRE_RDC_BOOTS and isinstance(cold, dict) and cold.get("issue") == "0074"
            and cold.get("guest") in ("98se", "me")
            and cold.get("reason") == cold_stop_reason(tag, cold.get("guest")))
