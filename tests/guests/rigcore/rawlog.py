"""Raw logs kept with a hash, and verdicts that name them (task 11.51, evidence: "re-judged verdicts without raw logs").

A leg's raw evidence (serial and debug logs, the host log, QEMU's output, the screens) is sealed in
`RAW.sha256` before any judge reads it. Every verdict, the first and each re-judgement, is appended to
`JUDGED.jsonl` with the SHA-256 of that seal, so a verdict names the exact raw logs it rests on. `check`
fails when a sealed file is missing or changed, when there is no seal, or when a verdict names another seal.
A re-judge calls `require_raw` first and refuses to run without the raw logs.

  python -B -I rawlog.py seal DIR        write DIR/RAW.sha256 (refuses to overwrite a different seal)
  python -B -I rawlog.py check DIR       exit 0 when the raw logs match the seal and every verdict names it
"""
from hashlib import sha256
import json
from pathlib import Path
import sys
import time

SEAL = "RAW.sha256"
JUDGED = "JUDGED.jsonl"
# Judge outputs are not raw evidence: they are rewritten by every judge.
JUDGE_OUTPUT = {"summary.txt", "result.json", "verdict.json", JUDGED, SEAL, "unknown-dialog.json", "stuck.json"}


def _hash(path):
    h = sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def raw_files(d):
    d = Path(d)
    return sorted(p for p in d.rglob("*") if p.is_file() and p.name not in JUDGE_OUTPUT and not p.name.endswith(".part"))


def seal(d):
    d = Path(d)
    lines = ["%s *%s\n" % (_hash(p), p.relative_to(d).as_posix()) for p in raw_files(d)]
    if not lines:
        raise ValueError("%s holds no raw files to seal" % d)
    text = "".join(lines)
    target = d / SEAL
    if target.exists() and target.read_text(encoding="ascii") != text:
        raise ValueError("%s already holds a different seal: the raw logs changed after they were sealed" % d)
    target.write_bytes(text.encode("ascii"))      # LF as written; read_text and the hash see these bytes
    return sha256(target.read_bytes()).hexdigest()


def seal_digest(d):
    p = Path(d) / SEAL
    return sha256(p.read_bytes()).hexdigest() if p.is_file() else None


def require_raw(d):
    """Raises unless the raw logs are present and as sealed. Call before any re-judge."""
    problems = check(d)
    if problems:
        raise ValueError("cannot judge %s: %s" % (d, "; ".join(problems)))


def record(d, verdict, judge):
    """Append a verdict naming the seal. The raw logs must be sealed and unchanged."""
    require_raw(d)
    entry = {"verdict": verdict, "judge": judge, "seal_sha256": seal_digest(d), "at": time.strftime("%H:%M:%S")}
    with open(Path(d) / JUDGED, "a", encoding="ascii") as f:
        f.write(json.dumps(entry, sort_keys=True) + "\n")


def check(d):
    d = Path(d)
    problems = []
    s = d / SEAL
    if not s.is_file():
        return ["no %s: the raw logs were never sealed" % SEAL]
    for line in s.read_text(encoding="ascii").splitlines():
        digest, _, name = line.partition(" *")
        p = d / name
        if not p.is_file():
            problems.append("raw file %s is missing" % name)
        elif _hash(p) != digest:
            problems.append("raw file %s changed after it was sealed" % name)
    sealed = {line.partition(" *")[2] for line in s.read_text(encoding="ascii").splitlines()}
    for p in raw_files(d):
        if p.relative_to(d).as_posix() not in sealed:
            problems.append("raw file %s was added after the seal" % p.relative_to(d).as_posix())
    j = d / JUDGED
    if j.is_file():
        want = seal_digest(d)
        for n, line in enumerate(j.read_text(encoding="ascii").splitlines(), 1):
            try:
                e = json.loads(line)
            except ValueError:
                problems.append("%s line %d is not JSON" % (JUDGED, n))
                continue
            if e.get("seal_sha256") != want:
                problems.append("%s line %d (%s) rests on another seal" % (JUDGED, n, e.get("judge")))
    return problems


def main(argv):
    if len(argv) != 2 or argv[0] not in ("seal", "check"):
        print(__doc__)
        return 2
    if argv[0] == "seal":
        print(seal(argv[1]))
        return 0
    problems = check(argv[1])
    for p in problems:
        print("FAIL " + p)
    print("raw logs: %s" % ("%d problem(s)" % len(problems) if problems else "as sealed"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
