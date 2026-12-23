"""rig-bundle.py - build the shared, versioned rig and tools bundle from the head (roadmap task 11.50).

  python -B -I scripts/rig-bundle.py [--root TREE] [--out DIR] [--tools NAME=DIR]... [--sync] [--keep N]
                                     [--no-replay] [--print-current]

Built once per round from a clean head and used by every lane: no lane keeps a private copy of the rigs. The
bundle is a folder `<out>/<version>` (default out: E:/rdc-usb-scratch/rigbundle) holding

  tests/guests/        the rigs (rigcore, screens, matrix, installer, upgrade, ...) without caches
  tools/<NAME>/        each --tools folder (built guest tools such as E0CM.EXE), as given
  RIGBUNDLE.json       version, the head, files and their SHA-256, the corpus replay and rig self-tests' result
  MANIFEST.sha256      every file's SHA-256 (the stage folder hash-check stagesync.py makes on the boxes)

`version` is `<head short>-<first 8 of the bundle's content hash>`; the same head and tools give the same
version, so a second build for the same round is a no-op. A dirty tree is refused (the version would name a
head the bundle is not). Before a bundle is published the screenshot corpus replay and the rigcore self-tests
must pass (`--no-replay` records `replay: skipped` and guestq's preflight warns); a failing replay writes no
bundle. `CURRENT.json` in the out folder names the round's bundle; guestq's preflight warns when a job's stage
carries another one.

--sync copies the bundle to box 3 (and to box 2 unless guestq's OFF-remote file says it is off) with
guestq's stagesync.py as one zip (scp of 886 small files took 11 minutes), unpacked on the box and every file
hash-checked there against the local manifest. Wrappers locate it as scratch/rigbundle/<version> under the
box's root, the same relative place as here. The last --keep versions (default 4) stay; older ones this tool
built are removed (only folders that hold a RIGBUNDLE.json).
"""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_OUT = "E:/rdc-usb-scratch/rigbundle"
GUESTQ = "E:/rdc-usb-scratch/guestq"
SKIP_DIRS = {"__pycache__", ".git"}
SKIP_SUFFIX = (".pyc", ".pyo", ".part")


def git(root, *args):
    return subprocess.run(["git", "-C", str(root), *args], capture_output=True, text=True, check=True).stdout


def file_hash(p):
    h = sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def collect(src_dir, prefix):
    out = {}
    for dp, dn, fn in os.walk(src_dir):
        dn[:] = sorted(d for d in dn if d not in SKIP_DIRS)
        for f in sorted(fn):
            if f.endswith(SKIP_SUFFIX):
                continue
            a = Path(dp) / f
            rel = prefix + "/" + a.relative_to(src_dir).as_posix()
            out[rel] = a
    return out


def tree_hash(files):
    h = sha256()
    for rel in sorted(files):
        h.update(("%s %s\n" % (rel, files[rel])).encode("ascii"))
    return h.hexdigest()


def run_checks(root):
    """The corpus replay and the rigcore self-tests (host only, a few seconds). -> (state, detail)."""
    guests = root / "tests" / "guests"
    detail = []
    for test in ("rigcore/test_catalogue.py", "rigcore/test_stuck.py",
                 "rigcore/test_stalldump.py", "rigcore/test_screen_pin.py"):
        p = subprocess.run([sys.executable, "-B", "-I", str(guests / test)], capture_output=True, text=True,
                           cwd=str(guests))
        detail.append("%s: %s" % (test, "ok" if p.returncode == 0 else "FAIL"))
        if p.returncode != 0:
            detail.append((p.stdout + p.stderr)[-1500:])
            return "fail", detail
    p = subprocess.run([sys.executable, "-B", "-I", str(guests / "rigcore" / "corpus.py"), "replay"],
                       capture_output=True, text=True, cwd=str(guests))
    detail.append(p.stdout.strip().splitlines()[-1] if p.stdout.strip() else "corpus replay: no output")
    if p.returncode != 0:
        detail.append(p.stdout[-1500:])
        return "fail", detail
    return "pass", detail


def prune(out, keep, current):
    kept = sorted((d for d in Path(out).iterdir() if (d / "RIGBUNDLE.json").is_file()),
                  key=lambda d: d.stat().st_mtime, reverse=True)
    for d in kept[keep:]:
        if d.name != current:
            shutil.rmtree(d, ignore_errors=True)


def sync_box(stagesync, folder, box3):
    """One box: the bundle goes as ONE zip file (886 small files took 11 minutes by scp), is unpacked on the box
    into <version>, and every file there is hash-checked against the local manifest before the folder is
    renamed into place. A finished <version> on the box is only hash-checked again."""
    import zipfile
    folder = Path(folder)
    zpath = folder.with_name(folder.name + ".zip")
    if not zpath.is_file():
        part = zpath.with_name(zpath.name + ".part")
        with zipfile.ZipFile(part, "w", zipfile.ZIP_DEFLATED) as z:
            for f in sorted(p for p in folder.rglob("*") if p.is_file()):
                z.write(f, f.relative_to(folder).as_posix())
        os.replace(part, zpath)
    dest = stagesync.to_remote(str(folder), box3)
    rzip = stagesync.to_remote(str(zpath), box3)
    if not stagesync.sync([str(zpath)], box3=box3):
        return False
    items = stagesync.manifest(str(folder))

    def differing(where):
        got = stagesync.remote_hashes(box3, where, items)
        return [rel for rel, _, _, h in items if got.get(rel) != h]

    # A finished folder on the box is checked as it stands. Otherwise the zip is unpacked beside it, checked
    # there, and renamed into place only when every file matches: a bad unpack never becomes <version>.
    lines = ["$ErrorActionPreference='Stop'", "$d='%s'" % dest, "$z='%s'" % rzip,
             "if(Test-Path -LiteralPath (Join-Path $d 'RIGBUNDLE.json')){ 'PRESENT' } else {",
             " $p=$d+'.part'",
             " if(Test-Path -LiteralPath $p){Remove-Item -LiteralPath $p -Recurse -Force}",
             " Expand-Archive -LiteralPath $z -DestinationPath $p -Force",
             " 'UNPACKED' }"]
    rc, out = stagesync.rps(box3, chr(10).join(lines) + chr(10))
    if rc != 0 or ("UNPACKED" not in out and "PRESENT" not in out):
        print("unpack on the box failed: %s" % out.strip()[:300])
        return False
    where = dest if "PRESENT" in out else dest + ".part"
    bad = differing(where)
    if bad:
        print("%d files differ on the box after unpacking, e.g. %s" % (len(bad), bad[:3]))
        # a bad unpack is removed, so the next run unpacks from the zip again
        stagesync.rps(box3, "Remove-Item -LiteralPath '%s' -Recurse -Force" % where)
        return False
    if where != dest:
        rc, out = stagesync.rps(box3, "$ErrorActionPreference='Stop'; Move-Item -LiteralPath '%s' -Destination '%s'; 'MOVED'" % (where, dest))
        if rc != 0 or "MOVED" not in out:
            print("rename on the box failed: %s" % out.strip()[:300])
            return False
    print("%s: %d files identical on %s" % (folder.name, len(items), "box 3" if box3 else "box 2"))
    return True


def sync(folder):
    sys.path.insert(0, GUESTQ)
    import stagesync
    if not sync_box(stagesync, folder, True):
        print("sync to box 3 FAILED")
        return False
    if os.path.exists(os.path.join(GUESTQ, "OFF-remote")):
        print("box 2 is off (guestq/OFF-remote): not synced there")
    elif not sync_box(stagesync, folder, False):
        print("sync to box 2 FAILED")
        return False
    return True


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", default=str(ROOT))
    ap.add_argument("--out", default=DEFAULT_OUT)
    ap.add_argument("--tools", action="append", default=[], metavar="NAME=DIR")
    ap.add_argument("--sync", action="store_true")
    ap.add_argument("--keep", type=int, default=4)
    ap.add_argument("--no-replay", action="store_true")
    ap.add_argument("--allow-dirty", action="store_true", help="for tests of this tool only")
    ap.add_argument("--print-current", action="store_true")
    a = ap.parse_args(argv)
    out = Path(a.out)
    if a.print_current:
        cur = json.loads((out / "CURRENT.json").read_text(encoding="ascii"))
        print(cur["path"])
        return 0
    root = Path(a.root).resolve()
    dirty = git(root, "status", "--porcelain", "--", "tests/guests", "scripts").strip()
    if dirty and not a.allow_dirty:
        print("refused: the rigs have uncommitted changes; commit first (the version names the head):")
        print(dirty)
        return 1
    head = git(root, "rev-parse", "HEAD").strip()
    files = collect(root / "tests" / "guests", "tests/guests")
    for spec in a.tools:
        name, _, d = spec.partition("=")
        if not name or not d or not Path(d).is_dir():
            print("refused: --tools wants NAME=DIR with an existing DIR: %r" % spec)
            return 1
        files.update(collect(Path(d), "tools/" + name))
    hashes = {rel: file_hash(p) for rel, p in files.items()}
    content = sha256("".join("%s %s\n" % (r, hashes[r]) for r in sorted(hashes)).encode("ascii")).hexdigest()
    version = "%s-%s" % (head[:9], content[:8])
    dest = out / version
    have = None
    if (dest / "RIGBUNDLE.json").is_file():
        have = json.loads((dest / "RIGBUNDLE.json").read_text(encoding="ascii")).get("replay")
        if have != "pass" and not a.no_replay:
            # built before without the checks (or with a failing replay): never published again as it stands
            print("bundle %s was built with replay %s: rebuilding it with the checks" % (version, have))
            shutil.rmtree(dest)
            have = None
    if have is not None:
        print("bundle %s exists (replay %s)" % (version, have))
    else:
        if a.no_replay:
            state, detail = "skipped", ["checks skipped (--no-replay)"]
        else:
            state, detail = run_checks(root)
        if state == "fail":
            print("refused: the rig self-tests or the corpus replay failed; no bundle written")
            print("\n".join(detail))
            return 1
        part = out / (version + ".part")
        shutil.rmtree(part, ignore_errors=True)
        for rel, p in files.items():
            d = part / rel
            d.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(p, d)
        (part / "MANIFEST.sha256").write_text("".join("%s *%s\n" % (hashes[r], r) for r in sorted(hashes)),
                                              encoding="ascii")
        (part / "RIGBUNDLE.json").write_text(json.dumps({
            "version": version, "head": head, "dirty": bool(dirty), "files": len(files), "content_sha256": content,
            "replay": state, "checks": detail, "tools": sorted(s.partition("=")[0] for s in a.tools),
            "built": time.strftime("%Y-%m-%d %H:%M:%S")}, indent=1, sort_keys=True) + "\n", encoding="ascii")
        os.replace(part, dest)
        print("bundle %s: %d files, replay %s" % (version, len(files), state))
    cur = {"version": version, "path": str(dest).replace("\\", "/"), "head": head}
    # CURRENT names the round's bundle only once the boxes have it: a failed sync leaves the earlier one named
    if a.sync and not sync(dest):
        return 1
    tmp = out / "CURRENT.json.tmp"
    tmp.write_text(json.dumps(cur, indent=1) + "\n", encoding="ascii")
    os.replace(tmp, out / "CURRENT.json")
    prune(out, max(a.keep, 1), version)
    print(cur["path"])
    return 0


if __name__ == "__main__":
    sys.exit(main())
