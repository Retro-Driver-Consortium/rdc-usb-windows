"""prepbase.py - make rig-ready base images from the existing bases, on overlays (roadmap task 11.49).

  python -B -I tests/guests/rigprep/prepbase.py plan  --guest xp --base BASE [--out-dir DIR]
  python -B -I tests/guests/rigprep/prepbase.py build --guest xp --base BASE --work DIR --qemu EXE
                                                      [--out-dir DIR] [--keep-new-hw-ui] [--port N] [--layout L]
  python -B -I tests/guests/rigprep/prepbase.py list  [--out-dir DIR]

A rig-ready base is an existing base after one priming boot with the settings every rig otherwise sets at its
own start: AutoRun off for every drive; on Windows 2000 and XP the unsigned-driver policy at Ignore (set through
System Properties, the only way those systems honour); on Vista and later the policy that keeps the Found New
Hardware dialog away (SuppressNewHWUI), unless `--keep-new-hw-ui` builds the variant for the legs that test that
dialog. The source base is only read: the tool boots an overlay of it (qcow2 backing file), runs RIGPREP in
the guest, waits for the guest's own switch-off, then writes a standalone image with `qemu-img convert`
(the chain flattened) to `<out-dir>/<base name>.rigready[-fnh].qcow2`, read-only, and records its SHA-256, the
source's SHA-256 and the settings in `<out-dir>/READY.tsv`.

The output folder defaults to the sibling `rigready` folder of the base. The tool refuses an output folder that
is, or lies under, a folder named xHCI98, and any output path equal to a source. Windows 9x has no supported
way to keep its Add New Hardware wizard away, so its image carries AutoRun off only.

The guest part is `guest/RIGPREP.CMD` (2000 to 10) and `guest/RIGPREP.BAT` (98 SE, ME). They find their medium by
`%~d0` (NT) or by the letter the typed command passes (9x), and the Run line the host types is a `for` over the
drive letters that runs RIGPREP from the first drive that holds it, so the letter the guest gave the medium never
decides the run. The run is driven by `run_e0.Reading` (its overlay, QEMU arguments, Run box and
signing keys), so it behaves as the reading rigs do.

Run it through the guest queue like any guest job (one wrapper, one job): it boots a guest.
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

HERE = Path(__file__).resolve().parent
GUESTS = HERE.parent
sys.path.insert(0, str(GUESTS))

READY = "READY.tsv"
GUEST_DIR = HERE / "guest"
LETTERS = ("C", "D", "E", "F", "G", "H")
TOOL_VERSION = "1"


def sha_file(p):
    h = sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 22), b""):
            h.update(b)
    return h.hexdigest()


def out_name(base, keep_new_hw_ui):
    stem = Path(base).name
    for ext in (".qcow2", ".img"):
        if stem.lower().endswith(ext):
            stem = stem[:-len(ext)]
    return "%s.rigready%s.qcow2" % (stem, "-fnh" if keep_new_hw_ui else "")


def check_paths(base, out_dir, out_file, work=None):
    """Refusals that keep a source base unwritten: nothing this tool writes (the image, the inventory, the work
    folder with its overlay, medium and logs) may be the source, lie under an xHCI98 folder, or be reached through
    a link."""
    base_p = Path(base).resolve()
    out_p = Path(out_file).resolve()
    if out_p == base_p:
        raise SystemExit("refused: the output is the source base")
    targets = [("output", out_p), ("inventory", (Path(out_dir) / READY).resolve())]
    if work:
        targets.append(("work folder", Path(work).resolve()))
    for what, p in targets:
        if p == base_p:
            raise SystemExit("refused: the %s is the source base" % what)
        for part in p.parts:
            if part.lower() == "xhci98":
                raise SystemExit("refused: the %s lies under an xHCI98 folder (its bases are never written)" % what)
    for what, p in (("inventory", Path(out_dir) / READY), ("output", Path(out_file))):
        if p.exists() and (p.is_symlink() or p.resolve() != p.absolute()):
            raise SystemExit("refused: the %s %s is a link" % (what, p))
    if not base_p.is_file():
        raise SystemExit("refused: base %s does not exist" % base)


def settings_for(guest, family, keep_new_hw_ui):
    s = ["autorun-off"]
    if guest in ("2000", "xp"):
        s.append("signing-ignore")
    if family == "nt" and guest not in ("2000", "xp") and not keep_new_hw_ui:
        s.append("suppress-new-hw-ui")
    return s


def plan(a):
    import run_e0
    p = run_e0.PROFILES[a.guest]
    out_dir = Path(a.out_dir) if a.out_dir else Path(a.base).resolve().parent / "rigready"
    out = out_dir / out_name(a.base, a.keep_new_hw_ui)
    check_paths(a.base, out_dir, out, getattr(a, "work", None))
    print("base     %s" % a.base)
    print("profile  %s (%s)" % (a.guest, p["family"]))
    print("output   %s" % out)
    print("settings %s" % ", ".join(settings_for(a.guest, p["family"], a.keep_new_hw_ui)))
    return p, out_dir, out


def build(a):
    import run_e0
    import qemuguest as q
    p, out_dir, out = plan(a)
    if out.exists():
        raise SystemExit("refused: %s exists (a rig-ready image is never overwritten; build under another name)" % out)
    t0 = time.time()
    src_sha = sha_file(a.base)

    class PrepReading(run_e0.Reading):
        def prepare(self):
            if os.path.exists(self.dir):
                raise SystemExit("%s exists already: a preparation starts from a new folder" % self.dir)
            os.makedirs(self.shots)
            fmt = q.image_format(self.qimg, self.a.base)
            self.disk = os.path.join(self.dir, "disk.qcow2")
            q.new_overlay(self.qimg, self.a.base, fmt, self.disk)
            self.note("overlay %s over %s (%s)" % (self.disk, os.path.basename(self.a.base), fmt))
            m = os.path.join(self.dir, "medium")
            os.makedirs(m)
            for f in os.listdir(GUEST_DIR):
                shutil.copy(GUEST_DIR / f, m)
            shutil.copy(GUESTS / "guest" / "E0OFF.VBS", m)     # 2000's switch-off (it has no shutdown.exe)
            self.medium = m

        def open_run(self, watcher, *, console=False, setup=False):
            """Win+R on a desktop the shared catalogue calls idle, or on one it does not know that shows no
            dialog. The inherited gate wants the exact pixels of one captured desktop and withheld the key for
            an XP desktop that differed only in its tray icons (a language bar, a new-hardware icon)."""
            from rigcore import catalogue
            screen = watcher.capture()
            if screen is None:
                self.note("Win+R withheld: screen capture unavailable")
                return False
            if self.p["family"] == "9x":
                watcher.check_fatal_exception(screen)
            v = catalogue.classify(screen, self.a.guest)
            if v.state == "idle" or (v.state == "unknown" and not catalogue.dialog_present(screen)):
                self.send_input("meta_l-r", console=console)
                return True
            watcher.unrecognised(screen)
            self.note("Win+R withheld: the screen reads as %s %s" % (v.state, v.name))
            return False

        def wait_clean_desktop(self, seconds):
            """A desktop with no dialog on it, waited for up to `seconds`: a Found New Hardware or Display Settings
            balloon (seen on a first start of XP) covers the tray for a while and Win+R opens nothing useful then."""
            from rigcore import catalogue
            t = time.time()
            while time.time() - t < seconds:
                try:
                    s = q.grab(self.qmp, os.path.join(self.dir, "g.ppm"))
                except Exception:
                    s = None
                if s is not None:
                    v = catalogue.classify(s, self.a.guest)
                    if v.state == "idle" or (v.state == "unknown" and not catalogue.dialog_present(s)):
                        return True
                time.sleep(10)
            self.note("prep: the screen shows a dialog for %d s; trying anyway" % seconds)
            return False

        def prep_boot(self):
            # The boot is tagged "setup" because the inherited elevated Run path (Vista and later) waits for
            # "E0 SETUP" lines in serial-setup.log; RIGPREP says "E0 SETUP RIGPREP OK ..." there.
            proc = self.start("setup")
            serial = os.path.join(self.dir, "serial-setup.log")
            try:
                fam = self.p["family"]
                if fam == "9x":
                    w = screens_watcher(self, "9x")
                    t = time.time()
                    while time.time() - t < 300:
                        time.sleep(10)
                        if time.time() - t > 40 and w.escape98():
                            continue
                        if time.time() - t > 120 and q.settled(self.qmp, os.path.join(self.dir, "g.ppm")):
                            break
                else:
                    self.wait_desktop(proc, 120 if self.p.get("watch") != "nt6" else 240, 900)
                    w = screens_watcher(self, "xp")
                    self.note("prep: " + w.cancel_fnh())
                self.shot("prep-desktop")
                ok = False
                good_letter = "D"
                layouts = [self.layout] + [l for l in ("qwerty", "dvorak") if l != self.layout]
                for lay in layouts:
                    self.layout = lay
                    if fam != "9x":
                        self.wait_clean_desktop(180)
                    # The command finds the medium itself: it tries every drive letter and runs RIGPREP from the
                    # first that holds it, so the letter the guest gave the medium (D: on one system, E: on
                    # another; a CD-ROM may hold D:) never decides the run. RIGPREP names the letter it ran from.
                    drives = " ".join(LETTERS)
                    if fam == "9x":
                        command = ("command /c for %d in (" + drives + ") do if exist %d:\\RIGPREP.BAT "
                                   "%d:\\RIGPREP.BAT %d")
                    else:
                        command = ("cmd /c for %d in (" + drives + ") do @if exist %d:\\RIGPREP.CMD "
                                   "call %d:\\RIGPREP.CMD" + (" keepnewhw" if a.keep_new_hw_ui else ""))
                    sent = (self.elevated_box(command, self.p["elevated"]) if self.p.get("elevated")
                            else self.run_box(command))
                    if sent is False:
                        self.note("prep: command not confirmed (%s); reading COM1" % lay)
                    t = time.time()
                    while time.time() - t < 60:
                        if q.serial_lines(serial, prefix="E0 SETUP RIGPREP "):
                            break
                        time.sleep(3)
                    # A run box the host could not confirm (sent is False) can still have run: the
                    # guest's own word on COM1 is the receipt, so it is read in both cases.
                    said = q.serial_lines(serial, prefix="E0 SETUP RIGPREP OK")
                    if said:
                        ok = True
                        good_letter = said[-1].split()[-1].rstrip(":")[:1] or "D"
                        break
                    self.shot("prep-try-%s" % lay)
                    # an error box over the Run box (a path the guest could not open) is answered and the Run
                    # box closed, so the next try starts from the desktop
                    from rigcore import catalogue
                    live = q.grab(self.qmp, os.path.join(self.dir, "g.ppm"))
                    if catalogue.dialog_present(live):
                        q.send_chord(self.qmp, "ret", self.layout)
                        time.sleep(2)
                    q.send_chord(self.qmp, "esc", self.layout)
                    time.sleep(2)
                self.shot("prep-done")
                if not ok:
                    raise RuntimeError("RIGPREP did not say OK on COM1")
                self.note("prep: settings applied (layout %s)" % self.layout)
                if self.p.get("signing_ignore"):
                    self.signing_ignore()
                if fam == "9x":
                    command = "rundll32.exe shell32.dll,SHExitWindowsEx 5"
                elif self.p.get("host_poweroff"):
                    command = "cscript //nologo %s:\\E0OFF.VBS" % good_letter
                else:
                    command = "shutdown -s -f -t 0"
                if self.run_box(command) is False:
                    raise RuntimeError("shut down command withheld after the preparation")
                if not self.wait_off(proc):
                    raise RuntimeError("the guest did not switch off after the preparation")
                self.note("prep: switched off")
            finally:
                q.stop_qemu(proc, self.qmp)

    def screens_watcher(rd, mode):
        import screens
        w = (rd.setup_watch_class or screens.Watcher)(rd.qmp, rd.layout, mode, rd.shots, rd.note)
        w.prefix = "prep-"
        return w

    ns = argparse.Namespace(guest=a.guest, base=a.base, work=a.work, port=a.port, qemu=a.qemu, layout=a.layout,
                            uac1=None, e0help=None)
    rd = PrepReading(ns)
    os.makedirs(os.path.abspath(a.work), exist_ok=True)
    rd.prepare()
    rd.prep_boot()
    out_dir.mkdir(parents=True, exist_ok=True)
    part = out.with_name(out.name + ".part")
    if part.exists():
        part.unlink()
    r = subprocess.run([rd.qimg, "convert", "-O", "qcow2", rd.disk, str(part)], capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit("qemu-img convert failed: %s" % (r.stdout + r.stderr)[-400:])
    os.replace(part, out)
    os.chmod(out, 0o444)
    out_sha = sha_file(out)
    new = not (out_dir / READY).exists()
    with open(out_dir / READY, "a", encoding="ascii") as f:
        if new:
            f.write("image\tsha256\tsource\tsource_sha256\tguest\tsettings\ttool\n")
        f.write("%s\t%s\t%s\t%s\t%s\t%s\t%s\n" % (
            out.name, out_sha, Path(a.base).name, src_sha, a.guest,
            ",".join(settings_for(a.guest, rd.p["family"], a.keep_new_hw_ui)), TOOL_VERSION))
    print("rig-ready base %s sha256 %s (%.0f s)" % (out, out_sha, time.time() - t0))
    shutil.rmtree(rd.dir, ignore_errors=True)
    return 0


def listing(a):
    for d in ([Path(a.out_dir)] if a.out_dir else []):
        f = d / READY
        if f.is_file():
            print(f.read_text(encoding="ascii"))
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("plan", "build", "list"):
        s = sub.add_parser(name)
        if name != "list":
            s.add_argument("--guest", required=True)
            s.add_argument("--base", required=True)
            s.add_argument("--keep-new-hw-ui", action="store_true")
        s.add_argument("--out-dir")
        if name == "build":
            s.add_argument("--work", required=True)
            s.add_argument("--qemu", required=True)
            s.add_argument("--port", type=int)
            s.add_argument("--layout", choices=("qwerty", "dvorak"))
    a = ap.parse_args(argv)
    if a.cmd == "plan":
        plan(a)
        return 0
    if a.cmd == "build":
        return build(a)
    return listing(a)


if __name__ == "__main__":
    sys.exit(main())
