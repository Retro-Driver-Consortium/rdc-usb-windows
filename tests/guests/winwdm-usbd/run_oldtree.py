"""Tree readings under rdc-winwdm; no guest is started by selftest.

Reuses run_oldinf's installation and machines. NT 3.1 and 3.5 are report
legs (nt31-report and nt35-report); --leg still selects ich9 or ohci.
"""
import argparse
import json
import os
import sys
import time
import unittest
from pathlib import Path

import oldtree as T
import run_oldinf as I

W, O = I.W, I.O


def get_files(image):
    out = {}
    for name in T.OUTPUTS:
        try:
            out[name] = I.floppy.get(image, name)
        except (KeyError, OSError, ValueError):
            pass
    return out


def update(image, changes):
    fs = W.Fat12(Path(image).read_bytes())
    for name, data in changes.items():
        fs.delete(name)
        if data is not None:
            fs.add(name, data)
    with open(image, "wb") as f:
        f.write(fs.img)


def guest_system(system):
    return system + "-report" if system in ("nt31", "nt35") else system


class Media:
    def __init__(self, a):
        self.a = a

    def payload(self):
        return {"RDCUTR32.EXE": Path(self.a.tree).read_bytes(),
                "RDCUTRUN.EXE": Path(self.a.runner).read_bytes()}

    def nt(self, pkg, system, leg, inf, name, image, out, work):
        if leg == "ohci":
            I.make_stick(work)
        I.nt_floppy(pkg, system, leg, inf, name, image, out, work)
        # Keep the installation's start and initial host tree; omit the
        # old INF leg's restart/eject, which would remove our controllers.
        cmd = I.nt_run_cmd(system, leg, inf, name, image).split("a:\\hostctl restart 0")[0]
        cmd += "a:\\rdcutrun.exe %s\n" % guest_system(system)
        data = self.payload()
        data["RUN.CMD"] = W.crlf(cmd)
        update(out, data)

    def w95(self, pkg, boot, inf, image, work):
        if self.a.leg == "ohci":
            I.make_stick(work)
        fa, fb, fc = I.w95_media(pkg, boot, inf, image, work)
        cmd = I.w95_collect_bat(image).replace("echo DONE > A:\\DONE.TXT",
            "IF EXIST A:\\TREEGO.TXT A:\\RDCUTRUN.EXE osr2\n"
            "IF NOT EXIST A:\\TREEGO.TXT echo DONE > A:\\DONE.TXT")
        data = self.payload()
        data["COLLECT.BAT"] = W.crlf(cmd)
        update(fc, data)
        return fa, fb, fc

    def recollect(self, fc):
        done = I.w95_recollect(fc)
        data = dict((n, None) for n in T.OUTPUTS)
        data["TREEGO.TXT"] = b"GO\r\n"
        # The wizard never runs the Tree, so the executable is still here.
        update(fc, data)
        return done


class GuestStopped(Exception):
    pass


class Monitor:
    """Called only on the run's live guest. Never writes its mounted floppy."""
    def __init__(self, a):
        self.a = a
        self.phase = None
        self.since = 0
        self.closed = set()
        self.screens = []

    def poll(self, g, image):
        if self.a.op == "w95":
            if g.p.poll() is not None or g.status() != "running":
                raise GuestStopped("guest stopped during collection")
            rows = g.q.text(os.path.join(self.a.run, "tree-vram.bin"))
            text = "\n".join(rows)
            if "STOP" in text and ("0x" in text or "***" in text):
                g.shot(os.path.join(self.a.run, "tree-stop.png"))
                raise GuestStopped(text)
        try:
            phase = I.floppy.get(image, "PHASE.TXT").decode("ascii").strip()
        except (KeyError, OSError, ValueError):
            return False
        if phase != self.phase:
            self.phase, self.since = phase, time.monotonic()
            g.shot(os.path.join(self.a.run, "tree-%s-start.png" % phase))
        if phase.startswith("gui") and phase not in self.closed and time.monotonic() - self.since >= 40:
            g.shot(os.path.join(self.a.run, "tree-%s-40s.png" % phase))
            self.screens.append(phase)
            g.q.key("ret" if self.a.system in ("nt31", "nt35") else "alt-f4")
            self.closed.add(phase)
        if phase == "eject" and phase not in self.closed and time.monotonic() - self.since >= 40:
            g.shot(os.path.join(self.a.run, "tree-eject-confirm.png"))
            # usb_confirm uses MB_OKCANCEL with OK as the default.
            g.q.key("ret")
            self.closed.add(phase)
        return True


class TreeNtRun(I.OldNtRun):
    def dead(self, label):
        self.a.monitor.poll(self.g, os.path.join(self.run, "floppy.img"))
        return super().dead(label)


def finish(a, rc, hashes):
    image = os.path.join(a.run, "floppy.img" if a.op == "nt" else "inf-c.img")
    files = get_files(image)
    os.makedirs(os.path.join(a.run, "floppy"), exist_ok=True)
    for name, data in files.items():
        with open(os.path.join(a.run, "floppy", name), "wb") as f:
            f.write(data)
    checks = T.checks(a.system, a.leg, files, a.monitor.screens)
    if a.op == "w95":
        I.w95_collect_files(a.run)
        checks += O.w95_checks(a.leg, a.inf_text, I.w95_texts(a.run), a.system)
        # The upstream collector reports timeouts on an unexpectedly exited
        # emulator too. Preserve this engine's guest-stopped exit contract.
        if any(n.endswith("-exited.txt") for n in os.listdir(a.run)):
            rc = 3
    else:
        texts = I.nt_texts(a.run, a.system, a.leg)
        # No stop/remove assertions: the Tree needs those nodes still live.
        checks += O.model_checks(a.leg, a.inf_text)
        for ctl in O.LEGS[a.leg]["ctl"]:
            pci = O.CTL[ctl]["pci"]
            nodes = O.parse_tree(texts["tree"])
            started = [n for n in nodes if pci.upper() in n[4].upper() and n[2] == "started" and n[3] == a.name]
            checks.append((ctl + " host started", T.PASS if started else T.FAIL if texts["tree"] else T.NOT_READ,
                           "HOSTCTL tree before the Tree"))
            below = O.tree_under(nodes, nodes.index(started[0])) if started else []
            hub = O.CTL[ctl]["hub"]
            checks.append((ctl + " host root hub", T.NOT_READ if not texts["tree"] else
                           T.PASS if any(n[4] == hub and n[2] == "started" and n[3] == a.name for n in below) else T.FAIL,
                           hub))
    if rc == 0 and "DONE.TXT" not in files:
        rc = 2
    if rc == 0 and any(v == T.FAIL for _, v, _ in checks):
        rc = 1
    result = {"kind": a.op, "system": a.system, "leg": a.leg, "reading": "emulator",
              "package": hashes, "harness_exit": rc, "exit": rc,
              "verdict": O.verdict(checks), "screens": a.monitor.screens,
              "checks": [dict(what=w, verdict=v, detail=d) for w, v, d in checks]}
    with open(os.path.join(a.run, "result.json"), "w") as f:
        json.dump(result, f, indent=1)
    for w, v, d in checks:
        W.say(a.run, "%s  %s  %s" % (v, w, d))
    return rc


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="op", required=True)
    sub.add_parser("selftest")
    for kind in ("nt", "w95"):
        p = sub.add_parser(kind)
        p.add_argument("--system", required=True,
                       choices=sorted(W.NT_SCALE) + ["nt31-report", "nt35-report"] if kind == "nt" else ["osr2"])
        p.add_argument("--leg", required=True, choices=["ich9", "ohci"])
        for arg in ("base", "pkg", "run", "runner"):
            p.add_argument("--" + arg, required=True)
        p.add_argument("--tree")
        p.add_argument("--qemu", default="qemu-system-i386")
        p.add_argument("--port", type=int, default=0)
        p.add_argument("--timeout", type=int, default=1200)
        if kind == "w95":
            p.add_argument("--boot", required=True)
            p.add_argument("--keys", required=True)
            p.add_argument("--seconds", type=int, default=1800)
            p.add_argument("--collect", type=int, default=1200)
            p.add_argument("--shot", type=int, default=40)
    a = ap.parse_args()
    if a.op == "selftest":
        suite = unittest.defaultTestLoader.discover(I.HERE, pattern="test_oldtree.py")
        return 0 if unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful() else 1
    a.system = a.system.replace("-report", "")
    a.run = os.path.abspath(a.run)
    if os.path.exists(a.run) and os.listdir(a.run):
        ap.error("--run must be empty")
    a.inf = "rdcuehcw.inf"
    try:
        a.inf_text, a.name, a.image, hashes = I.package(a.pkg, a.inf, w95=a.op == "w95")
    except SystemExit as e:
        ap.error(str(e))
    a.tree = a.tree or os.path.join(a.pkg, "RDCUTR32.EXE")
    for name, path in (("RDCUTR32.EXE", a.tree), ("RDCUTRUN.EXE", a.runner)):
        if not os.path.isfile(path):
            ap.error("missing " + name)
        hashes[name] = W.sha256(path)
    os.makedirs(a.run, exist_ok=True)
    a.port = a.port or int(os.environ.get("GUESTQ_PORTBASE") or 0) or 45000 + os.getpid() % 1000
    a.monitor = Monitor(a)
    media = Media(a)
    a.nt_media, a.w95_media, a.recollect = media.nt, media.w95, media.recollect
    a.collect_poll = a.monitor.poll
    a.extra_machine = []
    if a.leg == "ohci":
        stick = os.path.join(a.run, "stick.img").replace("\\", "/")
        a.extra_machine = ["-drive", "if=none,id=st0,format=raw,file=" + stick,
                           "-device", "usb-storage,id=stk1,drive=st0,bus=oh.0,port=2"]
    try:
        rc = TreeNtRun(a).go() if a.op == "nt" else I.w95_go(a)
    except GuestStopped as e:
        W.say(a.run, "guest stopped: %s" % e)
        rc = 3
    except Exception as e:
        W.say(a.run, "harness error: %r" % e)
        rc = 2
    return finish(a, rc, hashes)


if __name__ == "__main__":
    sys.exit(main())
