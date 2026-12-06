
import json
from pathlib import Path


def judge_leg(leg, evidence_dir, candidate_sha256, previous_sha256):
    result = json.loads((Path(evidence_dir) / "result.json").read_text(encoding="ascii"))
    checks = result["checks"]
    flakes = result["flakes"]
    check = checks["step"]
    verdict = {None: "INCOMPLETE", False: "FAIL", True: "PASS"}[check]
    for field, expected in (("candidate_sha256", candidate_sha256), ("previous_sha256", previous_sha256)):
        if field in result and result[field] != expected:
            verdict = "INCOMPLETE"
    if verdict == "PASS" and flakes:
        verdict = "FLAKE-PASS"
    return {"verdict": verdict, "checks": checks, "flakes": flakes, "reason": result.get("rig_error") or "synthetic"}
