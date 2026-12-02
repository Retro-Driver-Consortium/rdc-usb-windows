import json
from pathlib import Path


def judge_leg(leg, evidence_dir, candidate_sha256, previous_sha256):
    result = json.loads((Path(evidence_dir) / "result.json").read_text(encoding="ascii"))
    return {"verdict": result.get("verdict", "PASS"), "checks": result["checks"],
            "flakes": result["flakes"], "reason": "synthetic"}
