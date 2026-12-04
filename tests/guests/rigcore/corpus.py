"""Screenshot replay corpus for the guest rigs (roadmap task 11.53).

Every screen that failed a leg (an unknown dialog, a stuck leg, a misjudged screen) is kept here with what the
rig must say about it. A change to a rig, to `screens.py` or to the catalogue is not tried on a guest before
`replay` passes over the corpus: a screen that reads differently now is a regression, or a deliberate change
whose expectation is then updated here (`corpus.py update ID`).

  python -B -I tests/guests/rigcore/corpus.py replay            exit 0 = every screen reads as recorded
  python -B -I tests/guests/rigcore/corpus.py add FILE.png --guest xp --expect unknown [--name N] [--id ID] [--source TEXT]
  python -B -I tests/guests/rigcore/corpus.py update ID         record what the screen reads as now
  python -B -I tests/guests/rigcore/corpus.py list
  python -B -I tests/guests/rigcore/corpus.py inbox DIR [--guest G]   list the failing screens a rig left in an inbox
                                                                (RDC_RIG_CORPUS_INBOX), classified, ready to `add`

The manifest is `corpus/manifest.json`: id, file, SHA-256 of the PNG, guest profile, expected state and name.
Screens are PNGs written by qemuguest.write_png.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
CORPUS = HERE / "corpus"
MANIFEST = CORPUS / "manifest.json"


def load():
    if not MANIFEST.exists():
        return []
    return json.loads(MANIFEST.read_text(encoding="ascii"))


def save(entries):
    CORPUS.mkdir(parents=True, exist_ok=True)
    MANIFEST.write_text(json.dumps(sorted(entries, key=lambda e: e["id"]), indent=1, sort_keys=True) + "\n",
                        encoding="ascii")


def read_screen(path):
    import qemuguest
    return qemuguest.read_rig_png(str(path))


LOOKS = 5       # the same frame shown this many looks in a row to the leg's watcher


def read_now(entry):
    """-> (what the screen reads as now, error). What it reads as: state, name, the action that answers it, and
    whether a leg's Watch stops on it when it stays for LOOKS looks (the leg-level outcome, not only the label)."""
    from rigcore import catalogue
    path = CORPUS / entry["file"]
    data = path.read_bytes()
    if sha256(data).hexdigest() != entry["sha256"]:
        return None, "file %s differs from its recorded SHA-256" % entry["file"]
    screen = read_screen(path)
    v = catalogue.classify(screen, entry["guest"])
    watch = catalogue.Watch(entry["guest"])
    stops = any(watch.look(screen).stop for _ in range(LOOKS))
    return {"state": v.state, "name": v.name, "action": v.action, "stops": stops}, None


def replay(entries=None):
    """-> (count, problems). A problem is a screen that no longer reads as recorded."""
    entries = load() if entries is None else entries
    problems = []
    for e in entries:
        try:
            v, err = read_now(e)
        except (OSError, ValueError, KeyError) as ex:
            problems.append("%s: cannot be read: %s" % (e["id"], ex))
            continue
        if err:
            problems.append("%s: %s" % (e["id"], err))
        elif v != {"state": e["expect"]["state"], "name": e["expect"].get("name", ""),
                   "action": e["expect"].get("action", ""), "stops": e["expect"].get("stops", False)}:
            problems.append("%s (%s): recorded %s, reads %s now" % (e["id"], e["guest"], e["expect"], v))
    return len(entries), problems


def add(src, guest, state, name, cid, source):
    from rigcore import catalogue
    catalogue.group_of(guest)
    src = Path(src)
    data = src.read_bytes()
    read_screen(src)            # refuses a file that is not a rig PNG
    digest = sha256(data).hexdigest()
    entries = load()
    cid = cid or "%s-%s" % (guest, digest[:10])
    if any(e["id"] == cid for e in entries):
        raise SystemExit("id %s exists" % cid)
    if any(e["sha256"] == digest and e["guest"] == guest for e in entries):
        raise SystemExit("this screen is already in the corpus for %s" % guest)
    CORPUS.mkdir(parents=True, exist_ok=True)
    fname = cid + ".png"
    shutil.copyfile(src, CORPUS / fname)
    entries.append({"id": cid, "file": fname, "sha256": digest, "guest": guest,
                    "expect": {"state": state, "name": name}, "source": source})
    save(entries)
    update(cid)         # also records the action and whether a leg's watcher stops on it
    return cid


def update(cid):
    entries = load()
    for e in entries:
        if e["id"] == cid:
            v, err = read_now(e)
            if err:
                raise SystemExit(err)
            e["expect"] = v
            save(entries)
            return v
    raise SystemExit("no such id")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("replay")
    sub.add_parser("list")
    a_ = sub.add_parser("add")
    a_.add_argument("file")
    a_.add_argument("--guest", required=True)
    a_.add_argument("--expect", required=True, choices=["idle", "known", "boot", "unknown", "blank"])
    a_.add_argument("--name", default="")
    a_.add_argument("--id")
    a_.add_argument("--source", default="")
    u = sub.add_parser("update")
    u.add_argument("id")
    ib = sub.add_parser("inbox")
    ib.add_argument("dir")
    ib.add_argument("--guest")
    a = ap.parse_args(argv)
    if a.cmd == "replay":
        n, problems = replay()
        for p in problems:
            print("FAIL " + p)
        print("corpus replay: %d screens, %d differ" % (n, len(problems)))
        return 1 if problems else 0
    if a.cmd == "list":
        for e in load():
            x = e["expect"]
            print("%-34s %-8s %-8s %-22s %-10s stops=%s" % (e["id"], e["guest"], x["state"], x.get("name", ""),
                                                            x.get("action", ""), x.get("stops", False)))
        return 0
    if a.cmd == "add":
        print("added " + add(a.file, a.guest, a.expect, a.name, a.id, a.source))
        return 0
    if a.cmd == "update":
        print("%s now records %s" % (a.id, update(a.id)))
        return 0
    from rigcore import catalogue
    for p in sorted(Path(a.dir).glob("*.png")):
        guest = a.guest or p.name.split("-")[0]
        try:
            v = catalogue.classify(read_screen(p), guest)
        except (ValueError, OSError) as ex:
            print("%s: unreadable (%s)" % (p.name, ex))
            continue
        print("%s: %s/%s" % (p.name, v.state, v.name))
    return 0


if __name__ == "__main__":
    sys.exit(main())
