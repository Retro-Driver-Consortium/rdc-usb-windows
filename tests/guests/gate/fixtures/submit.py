
"""Small stand-in for guestq's read and round submission commands."""
import argparse
import json
from pathlib import Path


parser = argparse.ArgumentParser()
parser.add_argument("--show-round")
parser.add_argument("--round")
parser.add_argument("--from", dest="batch", type=Path)
parser.add_argument("--dry-run", action="store_true")
args = parser.parse_args()
queue = Path(__file__).parent
if args.show_round:
    count = sum(
        json.loads(path.read_text(encoding="ascii")).get("round") == args.show_round
        for folder in ("inbox", "done", "failed")
        for path in (queue / folder).glob("*.json")
    )
    print(f"{count} jobs in round {args.show_round}")
    raise SystemExit(0)
jobs = [json.loads(line.removeprefix("GUESTQ ")) for line in
        args.batch.read_text(encoding="ascii").splitlines()]
with (queue / "calls.jsonl").open("a", encoding="ascii") as stream:
    stream.write(json.dumps({"dry_run": args.dry_run, "jobs": jobs}) + "\n")
if args.dry_run and (queue / "refuse").is_file():
    raise SystemExit("refused synthetic dry-run")
if not args.dry_run:
    for job in jobs:
        job["round"] = args.round
        assert job["id"].startswith(f'{args.round}.{job["owner"]}.')
        target = queue / "inbox" / (job["id"] + ".json")
        target.write_text(json.dumps(job), encoding="ascii")
