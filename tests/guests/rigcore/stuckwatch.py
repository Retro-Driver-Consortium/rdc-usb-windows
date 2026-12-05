"""Stuck-leg watcher: a leg's wrapper starts it beside QEMU (roadmap task 11.51).

  python -B -I stuckwatch.py --qmp-port N --minutes 15 --evidence DIR [--progress PATH]... [--poll 20]
         [--catalogue GUEST] [--stop-qemu] [--exit-file PATH] [--max-minutes M]

Every --poll seconds it takes a screendump (QMP) and reads the progress markers (size and modification time of
each --progress file; a folder counts its files). When neither has changed for --minutes it writes
`stuck.json` (verdict "stuck"), `stuck-screen.png` and `stuck-registers.txt` (QEMU `info registers`) into the
evidence folder, and with --stop-qemu quits the guest (QMP `quit`), so the leg fails in minutes. It exits 88
(stuck), 0 when QEMU is gone or --max-minutes passed, 2 on a usage error.

With --catalogue GUEST it also runs the known-dialog catalogue over each look: an unknown dialog stops the leg
at once (verdict "unknown dialog", exit 87, screenshot kept, and also kept in RDC_RIG_CORPUS_INBOX if set); an
entry that ends a leg with its own verdict (a storage error screen) stops it with exit 86. Use it
only for a leg that is past its boot (a desktop or a known dialog is expected).
"""
import argparse
import json
import os
from pathlib import Path
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import qemuguest as q
from rigcore import stuck


def progress_value(paths, skip=None):
    """Sizes and times of the progress files (a folder counts its files, except those under `skip`, the
    watcher's own evidence folder: its screenshots are not the guest's progress)."""
    out = []
    skip = Path(skip).resolve() if skip else None
    for p in paths:
        p = Path(p)
        try:
            files = [f for f in p.rglob("*") if f.is_file()] if p.is_dir() else [p]
            for f in sorted(files):
                if skip is not None and skip in f.resolve().parents:
                    continue
                st = f.stat()
                out.append((str(f), st.st_size, int(st.st_mtime)))
        except OSError:
            out.append((str(p), -1, 0))
    return tuple(out)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--qmp-port", type=int, required=True)
    ap.add_argument("--minutes", type=float, default=15.0)
    ap.add_argument("--evidence", required=True)
    ap.add_argument("--progress", action="append", default=[])
    ap.add_argument("--poll", type=float, default=20.0)
    ap.add_argument("--catalogue", metavar="GUEST")
    ap.add_argument("--stop-qemu", action="store_true")
    ap.add_argument("--exit-file", help="also write the exit code here")
    ap.add_argument("--max-minutes", type=float, default=0.0, help="stop watching after this long (0 = until QEMU ends)")
    a = ap.parse_args(argv)
    if a.minutes <= 0 or a.poll <= 0:
        print("minutes and poll must be positive")
        return 2
    ev = Path(a.evidence)
    ev.mkdir(parents=True, exist_ok=True)
    scratchdir = tempfile.mkdtemp(prefix="stuckwatch-")     # the screendump file lives outside any progress folder
    scratch = Path(scratchdir) / "grab.ppm"
    judge = stuck.StuckJudge(a.minutes, time.monotonic)
    watch = None
    if a.catalogue:
        from rigcore import catalogue
        watch = catalogue.Watch(a.catalogue)
    t0, code = time.monotonic(), 0
    misses = 0
    while True:
        if a.max_minutes and time.monotonic() - t0 > a.max_minutes * 60:
            break
        try:
            scr = q.grab(a.qmp_port, str(scratch))
            misses = 0
        except Exception:
            misses += 1
            if misses >= 3:
                break           # QEMU is gone (or never came up): nothing to watch
            time.sleep(a.poll)
            continue
        if watch is not None:
            v = watch.look(scr)
            if v.stop:
                # an unknown dialog (exit 87), or a catalogue entry that ends the leg with its own verdict, such
                # as a storage error screen (exit 86): the product's finding, kept with its screenshot
                catalogue.stop_leg(v, ev, q.write_png, scr, a.catalogue, extra={"watcher": "stuckwatch"})
                code = catalogue.UNKNOWN_EXIT if v.state == "unknown" else catalogue.KNOWN_STOP_EXIT
                break
        d = judge.look(scr.digest(), progress_value(a.progress, skip=ev))
        if d.stop:
            q.write_png(str(ev / "stuck-screen.png"), scr)
            try:
                regs = q.hmp(a.qmp_port, "info registers", timeout=15)
                regs = regs if isinstance(regs, str) else json.dumps(regs)
            except Exception as e:
                regs = "info registers failed: %r" % (e,)
            (ev / "stuck-registers.txt").write_text(regs, encoding="ascii", errors="replace")
            (ev / "stuck.json").write_text(json.dumps(
                {"verdict": stuck.STUCK_VERDICT, "reason": d.reason, "quiet_seconds": int(d.quiet_seconds),
                 "minutes": a.minutes, "screen_sha256": scr.digest(), "screenshot": "stuck-screen.png",
                 "exit": stuck.STUCK_EXIT}, indent=1, sort_keys=True) + "\n", encoding="ascii")
            code = stuck.STUCK_EXIT
            break
        time.sleep(a.poll)
    if code and a.stop_qemu:
        try:
            q.qmp(a.qmp_port, "quit", timeout=10, allow_error=True)
        except Exception:
            pass
    try:
        scratch.unlink()
        os.rmdir(scratchdir)
    except OSError:
        pass
    if a.exit_file:
        Path(a.exit_file).write_text("%d\n" % code, encoding="ascii")
    return code


if __name__ == "__main__":
    sys.exit(main())
