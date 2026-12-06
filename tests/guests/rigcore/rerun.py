"""One automatic rerun of a guest leg that stalled at Windows ME's power-off (issue 0074).

Roadmap task 11.59. A leg whose only failure is a Windows ME power-off stall with the
signature recorded in docs/issues/0074-me-post-install-power-off-hang.md is run once more,
on a fresh overlay (a new queue job, so a new stage and new overlays), and both runs are
kept in the leg's record. A second stall fails the leg. Anything else is not rerun: a
failed check, a flake, another guest, another kind of rig error or a stall whose registers
do not match.

The gates call this from their run mode. The functions here read evidence and merge
records only; they start nothing.
"""
import json
from pathlib import Path
import re

ISSUE = "0074"
# The ME stall registers (issue 0074; the stock pre-RDC prime stall and the late-pnp stall):
# EBX holds the system VM key c2920074 at every sample, the processor is in ring 0 and not
# halted, and the instruction pointer sits in the low system code, in c0013xxx (c00138c1)
# at one sample at least.
SIGNATURE_EBX = 0xC2920074
LOW_CODE = (0xC0000000, 0xC00FFFFF)
SITE_CODE = (0xC0013000, 0xC0013FFF)
# The wrapper's INCOMPLETE exit, which the queue records as a failed job.
INCOMPLETE_EXIT = 4
STALL_ERROR = re.compile(r"([A-Za-z0-9-]+): Windows did not shut down cleanly")

_FIELD = re.compile(r"\b(EBX|EIP)=([0-9a-fA-F]{8})\b")
_STATE = re.compile(r"\bCPL=(\d)\b.*?\bHLT=(\d)\b")


def parse_registers(text):
    """EBX, EIP, CPL and HLT of the first CPU in a QEMU `info registers` dump, or None."""
    block = re.split(r"(?m)^CPU#\d+\s*$", text)
    block = block[1] if len(block) > 1 else text
    fields = dict((name, int(value, 16)) for name, value in _FIELD.findall(block))
    state = _STATE.search(block)
    if "EBX" not in fields or "EIP" not in fields or not state:
        return None
    return {"ebx": fields["EBX"], "eip": fields["EIP"],
            "cpl": int(state.group(1)), "hlt": int(state.group(2))}


def is_signature(dumps):
    """True when every dump parses and all carry the issue 0074 signature (see above)."""
    parsed = [parse_registers(text) for text in dumps]
    if not parsed or any(item is None for item in parsed):
        return False
    return (all(item["ebx"] == SIGNATURE_EBX and item["cpl"] == 0 and item["hlt"] == 0
                and LOW_CODE[0] <= item["eip"] <= LOW_CODE[1] for item in parsed)
            and any(SITE_CODE[0] <= item["eip"] <= SITE_CODE[1] for item in parsed))


def stall_dumps(evidence, tag):
    """The shutdown register dumps the boot "tag" kept, as text, in name order."""
    root = Path(evidence)
    paths = sorted(path for path in root.rglob(f"{tag}-shutdown-*-registers.txt") if path.is_file())
    return [path.read_text(encoding="ascii", errors="replace") for path in paths]


def hang_recorded(evidence, tag, message):
    """True when the rig's own receipt (x98-result.json) records the boot "tag" as a hang with
    the guest still running (no QEMU exit code), no error on it but the stall message, and no
    other boot with an error."""
    try:
        receipt = json.loads((Path(evidence) / "x98-result.json").read_text(encoding="utf-8-sig"))
        boots = receipt["boots"]
        failure = boots[tag]["shutdown_failure"]
    except (OSError, ValueError, KeyError, TypeError):
        return False
    if not isinstance(failure, dict) or failure.get("qemu_exit") is not None:
        return False
    if boots[tag].get("error") not in (None, message):
        return False
    return not any(boot.get("error") for name, boot in boots.items()
                   if name != tag and isinstance(boot, dict))


def _result(evidence):
    path = Path(evidence) / "result.json"
    try:
        value = json.loads(path.read_text(encoding="utf-8-sig"))
    except (OSError, ValueError):
        return {}
    return value if isinstance(value, dict) else {}


def is_stall_only(leg, verdict, evidence):
    """True when this finished leg's only failure is an ME power-off stall with the signature.

    leg is the suite's leg definition (needs "os"), verdict the judge's result for it and
    evidence the leg's evidence folder. No check may be False, no flake may be recorded, the
    judge's reason and the leg's own rig error must both be exactly the same power-off stall
    message for one boot ("<boot>: Windows did not shut down cleanly", nothing added), and
    the register dumps of that boot, and of no other, must show the signature."""
    if leg.get("os") != "me" or verdict.get("verdict") != "INCOMPLETE":
        return False
    if verdict.get("queue_state") != "failed" or verdict.get("exit") != INCOMPLETE_EXIT:
        return False
    if any(value is False for value in (verdict.get("checks") or {}).values()):
        return False
    if verdict.get("flakes"):
        return False
    result = _result(evidence)
    if any(value is False for value in (result.get("checks") or {}).values()):
        return False
    if result.get("flakes"):
        return False
    message = verdict.get("reason")
    found = STALL_ERROR.fullmatch(message) if isinstance(message, str) else None
    if not found or result.get("rig_error") != message:
        return False
    return hang_recorded(evidence, found[1], message) and is_signature(stall_dumps(evidence, found[1]))


def attempt(run, verdict, evidence, stall):
    return {"run": run, "verdict": verdict.get("verdict"), "reason": verdict.get("reason"),
            "evidence": str(evidence), "stall": stall, "issue": ISSUE if stall else None}


def merge(first, second, first_stall, second_stall):
    """The leg's final record from two runs.

    first and second are the judge's results (plus the keys the gate adds); first_stall says
    the first run was an eligible stall, second_stall the same for the second. The record
    carries both runs in "attempts". A second stall fails the leg; otherwise the second
    run's verdict stands."""
    attempts = [attempt(1, first, first.get("evidence"), first_stall),
                attempt(2, second, second.get("evidence"), second_stall)]
    merged = dict(second)
    merged["attempts"] = attempts
    if second_stall:
        merged["verdict"] = "FAIL"
        merged["reason"] = ("power-off stall again on the rerun (issue 0074, run 1 and run 2): "
                            + str(second.get("reason") or "").strip())
    else:
        merged["reason"] = ("rerun after a power-off stall in run 1 (issue 0074): "
                            + str(second.get("reason") or "").strip())
    return merged
