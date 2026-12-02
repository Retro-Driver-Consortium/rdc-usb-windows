"""Replay archived Windows 98 SE shakedown inputs through the leg adapter.

The manifest supplies SHA-256 pins, frame/OCR pairs, run directories, and
ordered routes with expected key lists. Replay replaces guest I/O and
elapsed time. Earlier routes stop at the live binding boundary. The
restart route uses simulated guest receipts through cache publication.
"""
import argparse
from dataclasses import dataclass, replace
from hashlib import sha256
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import leg_shake as leg


def expect(actual, expected, context):
    if actual != expected:
        raise ValueError(f"{context}: expected {expected!r}, got {actual!r}")


@dataclass
class Frame:
    screen: object
    title: str
    text: str

    @classmethod
    def load(cls, path, title, text):
        reader = leg.q.read_ppm if path.suffix == ".ppm" else leg.q.read_rig_png
        return cls(reader(str(path)), title, text)


class ReplayGuest(leg.Guest):
    def __init__(self, work, tag, serial, reading):
        super().__init__(SimpleNamespace(work=work, port=46000, accel="tcg", os="98se",
                                         bios="", cdrom=""), "", "", tag, reading)
        self.proc = SimpleNamespace(poll=lambda: None)
        self.serial = serial
        self.keys = []

    def grab(self):
        return self.frame.screen

    def ocr(self, frame):
        if frame.h == 18:
            return self.frame.title
        return self.frame.text

    def press(self, key):
        self.keys.append(key)

    def present(self, frame, phase):
        self.frame = frame
        snapshot = len(self.keys)
        expect(self.observe().title, frame.title, "captured title")
        self.act_on_dialog(frame.screen, phase)
        return self.keys[snapshot:]


def archive(root, manifest):
    def pinned(name):
        path = root / name
        if name not in manifest["sha256"]:
            raise ValueError(f"missing SHA-256 pin for {name}")
        expect(sha256(path.read_bytes()).hexdigest(), manifest["sha256"][name], name)
        return path

    frames = {}
    for name, record in manifest["frames"].items():
        title = pinned(record["title"]).read_text(encoding="utf-8").strip() if "title" in record else ""
        if title == "foreground title unavailable":
            title = ""
        copy = pinned(record["ocr"]).read_text(encoding="utf-8").strip() if "ocr" in record else ""
        frames[name] = Frame.load(pinned(name), title, copy)
    return frames, pinned


def check_desktop(name, frame, expected):
    desktop = leg.shake_98_desktop(frame.screen)
    expect(desktop, expected, name)
    print(f"{name}: {'DESKTOP' if desktop else 'NOT desktop'}")


def audit_runs(root, manifest, frames, pinned, work):
    seen = set()
    for run in manifest["runs"]:
        folder = root / run["directory"]
        inputs = {p.relative_to(root).as_posix() for p in folder.rglob("*") if p.is_file()
                  and "medium" not in p.relative_to(folder).parts
                  and (p.suffix in (".png", ".ppm") or p.name in ("ocr.txt", "title.txt")
                       or p.name.startswith(("serial-", "debugcon-")))}
        expect(inputs, set(run["inputs"]), folder)
        seen.update(inputs)
        for name in sorted(inputs):
            path = pinned(name)
            if path.suffix in (".png", ".ppm"):
                guest = ReplayGuest(work, "install", None, {})
                phase = run["inputs"][name]
                frame = frames[name]
                keys = guest.present(frame, phase)
                expect(keys, run.get("keys", {}).get(name, []), name)
                check_desktop(name, frame, name in run["desktops"])
            elif path.name.startswith("serial-install"):
                lines = leg.q.serial_lines(path, prefix="")
                expected = run["install"]
                if expected is None:
                    expect(lines, [], name)
                else:
                    try:
                        result = list(leg.install_receipt(lines))
                    except leg.RigError as exc:
                        result = str(exc)
                    expect(result, expected, name)
                    print(f"{name}: {result}")
            elif path.name.startswith(("serial-", "debugcon-")):
                expect(leg.q.serial_lines(path, prefix=""), [], name)
    expect(len(seen), manifest["input_count"], "shakedown evidence inventory")
    desktop_controls = set(manifest.get("desktop_controls", ()))
    for name in sorted(frames.keys() - seen):
        check_desktop(name, frames[name], name in desktop_controls)
    return len(seen)


class BindingReached(Exception):
    pass


def cold_route(route, frames, pinned, work, restart_case=None):
    epoch = 0
    events = []
    reading = {}
    stop_guest = leg.shutdown.shutdown
    archived_shutdown = json.loads(pinned(route["shutdown"]).read_text(encoding="ascii"))
    receipt = leg.shutdown.Shutdown(**archived_shutdown)
    reset = {"event": "SHUTDOWN", "data": {"guest": True, "reason": "guest-reset"}}
    helper_rows = [(1, "E0 BOOT 9x"), (2, "E0 HB 1000 00:00:01"), (3, "E0 HB 2000 00:00:02"),
                   (4, "E0 SD SHAKE END"), (5, "E0 POWEROFF")]
    archived_pass = None
    poweroff = receipt.event
    binding_lines = ["SHAKE BIND 1 1 1", "SHAKE VOLUMES 4", "SHAKE VOL C 3 1", "SHAKE PROBE END"]
    if "pass_receipt" in route:
        archived_pass = leg.result.read_result(pinned(route["pass_receipt"]))
        expect(archived_pass["verdict"], "PASS", "archived verdict")
        reset = archived_pass["guest_shutdowns"]["first"]["shutdown"]["event"]
        poweroff = archived_pass["shutdown"]["event"]
        helper_rows = list(leg.judge.timed_receipts(pinned(route["helper"])))
        binding_lines = leg.q.serial_lines(pinned(route["binding"]), prefix="SHAKE ")

    def clock():
        return epoch

    def sleep(seconds):
        nonlocal epoch
        epoch += seconds

    class ColdGuest(ReplayGuest):
        code = None
        exit_at = None

        def __enter__(self):
            self.proc.poll = lambda: 0 if self.exit_at is not None and epoch >= self.exit_at else self.code
            if self.tag == "first" and restart_case == "early":
                self.code = 0
            return self

        def __exit__(self, *exc):
            return None

        def press(self, key):
            super().press(key)
            if restart_case == "immediate" and key == "ret":
                observed = leg.wizard9x.match(self.observe())
                if observed and observed.name == "restart":
                    self.code = 0

        def stop(self):
            self.code = 0
            return True

        def ready(self, phase, *, settling=False):
            plan = iter(route[self.tag + "-" + phase])
            poll = leg.boot.wait_ready

            def wait(proc, _query, *, screen_ready, timeout, interval):
                def step(remaining):
                    active = next(plan, None)
                    if active is not None:
                        self.frame = frames[active[0]]
                        expect(self.observe().title, self.frame.title, active[0])
                    mark = len(self.keys)
                    ready = screen_ready(remaining)
                    keys = self.keys[mark:]
                    expect(keys, active[1] if active else [], "readiness keys")
                    if active is not None:
                        events.append((leg.wizard9x.match(self.observe()), keys))
                    return ready

                return poll(proc, lambda _: {"running": True}, screen_ready=step,
                            timeout=timeout, interval=interval, clock=clock, sleep=sleep)

            with patch.object(leg.boot, "wait_ready", wait):
                result = super().ready(phase, settling=settling)
            if restart_case != "immediate":
                expect(next(plan, None), None, "unconsumed readiness frame")
            return result

        def run_medium(self, name):
            expect(self.desktop(self.grab()), True, f"desktop at {name} launch")
            if self.tag == "install":
                expect(name, "INSTALL.BAT", "launch")
                events.append(("installer", []))
            else:
                expect(self.tag, "restart", "post-reset launch phase")
                events.append((name, []))

        def serial_until(self, end, seconds, **options):
            if self.tag == "install":
                return super().serial_until(end, seconds, **options)
            expect(self.tag, "restart", "binding phase")
            expect(end, "SHAKE PROBE END", "binding receipt")
            return binding_lines

        def shutdown(self, *, shell=False, timeout=leg.SHUTDOWN_S, cleanup=False, restart=False):
            if self.tag == "install":
                expect(shell, True, "clean shell shutdown")
                events.append(("installer-shutdown", []))
                return receipt
            if restart:
                expect(self.tag, "first", "wizard reset phase")
                expect(shell, False, "guest initiates reset")
                event = {"missing": None, "poweroff": receipt.event,
                         "forced": {"event": "SHUTDOWN",
                                    "data": {"guest": False, "reason": "host-qmp-quit"}}}.get(restart_case, reset)
                if restart_case != "forced":
                    self.exit_at = epoch + 1
            else:
                expect(self.tag, "restart", "final power-off phase")
                self.code = 0
                event = poweroff
            self.event = SimpleNamespace(
                final_event=lambda _: leg.shutdown.EventObservation("EVENT" if event else "ABSENT", event))
            with patch.object(leg.shutdown, "shutdown",
                              lambda *args, **kwargs: stop_guest(*args, clock=clock, sleep=sleep, **kwargs)):
                stopped = super().shutdown(shell=shell, timeout=timeout, cleanup=cleanup, restart=restart)
            events.append((stopped.status, []))
            return stopped

    def make_guest(args, medium, disk, tag, reading):
        serial = pinned(route["serial"]) if tag == "install" else None
        return ColdGuest(work, tag, serial, reading)

    def check_boundary(guest, result, verified):
        expect(guest.tag, "first", "binding phase")
        expect(guest.wizard.status, "FINISHED", "wizard completion")
        expect(result["package_installer"], {"exit_code": 3, "clean_before_and_changed_log": True},
               "installer receipt")
        raise BindingReached

    binding = leg.read_binding if restart_case is not None else check_boundary
    with patch.object(leg, "Guest", make_guest), patch.object(leg, "read_binding", binding), \
            patch.object(leg.time, "monotonic", clock), patch.object(leg.time, "sleep", sleep):
        if restart_case is not None:
            from selftest import SnapshotTests

            fixture = SnapshotTests()
            fixture.setUp()
            try:
                cutoff = helper_rows[-1][0]

                def drain():
                    rows = helper_rows[:]
                    helper_rows.clear()
                    return rows, cutoff

                reader = SimpleNamespace(start=lambda: None, close=lambda: None, drain=drain)
                expected = {"missing": "wizard restart lacked a clean guest reset receipt",
                            "poweroff": "wizard restart lacked a clean guest reset receipt",
                            "forced": "wizard restart lacked a clean guest reset receipt",
                            "early": "first readiness EXITED"}.get(restart_case)
                with patch.object(leg.judge, "helper_reader", return_value=reader):
                    try:
                        base = fixture.ensure(builder=lambda disk: leg.cold_build(
                            None, None, disk, reading, {"driver_shas": {"fixture.sys": "b" * 64}}))
                    except leg.RigError as exc:
                        expect(str(exc), expected, "restart rejection")
                        expect(list(fixture.cache.bases.glob("*/manifest.json")), [], "no published cache")
                        print(f'{route["name"]} ({restart_case}): {exc}')
                        return
                expect(expected, None, "unexpected cache publication")
                expect(reading["verdict"], "PASS", "helper measurement")
                expect(reading["wizard"]["restart_pending"], False, "restart transaction finished")
                expect(reading["wizard_restart"]["key"], "ret", "confirmed restart key")
                if archived_pass is not None:
                    for field in ("wizard", "wizard_restart", "measurement", "volumes"):
                        expect(json.loads(json.dumps(reading[field])), archived_pass[field], f"archived {field}")
                    expect(reading["guest_shutdowns"]["first"]["shutdown"]["event"], reset, "archived reset")
                    expect(reading["shutdown"]["event"], poweroff, "archived power-off")
                hit = fixture.ensure(builder=leg.cache_miss)
                expect(hit, base, "published cache hit")
            finally:
                fixture.doCleanups()
        else:
            try:
                leg.cold_build(None, None, None, reading, None)
            except BindingReached:
                pass
            else:
                raise ValueError("cold route did not reach live binding")
    sequence = [[page.name if hasattr(page, "name") else page, keys] for page, keys in events]
    expected_sequence = route["sequence"]
    if restart_case == "immediate":
        expected_sequence = [step for step in expected_sequence if step != ["restart", []]]
        departure = expected_sequence.index(["GUEST-RESET", []]) - 1
        expect(expected_sequence.pop(departure), [None, []], "departure frame")
    expect(sequence, expected_sequence, "cold decision sequence")
    boundary = "published cache" if restart_case else "live binding boundary reached"
    print(f'{route["name"]}: {sequence}; {boundary}')


def pending_deadline(case, frames, work):
    guest = ReplayGuest(work, "first", None, {})
    welcome, ready, repaint = (frames[case[name]] for name in ("welcome", "ready", "repaint"))
    expect(guest.present(welcome, "first"), ["ret"], "owned welcome")
    elapsed = 0
    walk = guest.selected_wizard
    walk.clock = lambda: elapsed
    expect(guest.present(ready, "first"), ["ret"], "first driver-ready observation")
    expect(walk.wait_timeout, 60, "wizard progress limit")
    elapsed = 59
    ready_title, ready_position, ready_body = guest.observe().identity
    guest.frame = repaint
    title, position, body = guest.observe().identity
    expect((title, position), (ready_title, ready_position), "repainted wizard position")
    expect(leg.wizard9x.match(guest.observe()).name, "driver-ready", "repainted page")
    if body == ready_body:
        raise ValueError("repaint fixture has the same wizard body")
    expect(guest.present(repaint, "first"), [], "repainted driver-ready")
    elapsed = 60
    try:
        guest.present(ready, "first")
    except leg.RigError as exc:
        expect(str(exc), "98 SE wizard STUCK: driver-ready", "pending action timeout")
    else:
        raise ValueError("pending driver-ready action did not time out")
    expect(guest.keys, ["ret", "ret"], "no retries by the deadline")
    expect(leg.wizard9x.match(guest.observe()).name, "driver-ready", "timeout page")
    print("driver-ready repeat and repaint withheld; timeout at 60 seconds")


def restart_deadline(case, frames, work):
    guest = ReplayGuest(work, "first", None, {})
    final = frames[case["final"]]
    control = frames[case["control"]]
    guest.frame = final
    window = guest.observe()
    guest.frame = control
    expect(guest.observe().identity, window.identity, "restart dialog matches release control")
    expect(guest.present(final, "first"), [], "unowned restart")
    for name, keys in case["prefix"]:
        expect(guest.present(frames[name], "first"), keys, name)
    elapsed = 0
    wizard = guest.selected_wizard
    wizard.clock = lambda: elapsed
    guest.selected_wizard = None  # Use the retained Finish after a desktop observation.

    pixels = bytearray(final.screen.rgb)
    x, y = window.position
    pixels[((y + 105) * final.screen.w + x + 110) * 3] ^= 1
    unfocused = Frame(leg.q.Screen(final.screen.w, final.screen.h, bytes(pixels)),
                      final.title, final.text)
    expect(guest.present(unfocused, "first"), [], "unverified Yes focus")
    with patch.object(guest, "observe", return_value=guest.observe()):
        before = len(guest.keys)
        guest.wizard_98(window, "first")
        expect(guest.keys[before:], [], "foreground changed during guarded refresh")

    elapsed = 10
    expect(guest.present(final, "first"), ["ret"], "verified Yes on terminal frame")
    elapsed = 69
    expect(guest.present(unfocused, "first"), [], "modal reobservation after repaint")
    elapsed = 70
    try:
        guest.present(final, "first")
    except leg.RigError as exc:
        expect(str(exc), "98 SE wizard STUCK: restart", "restart deadline")
    else:
        raise ValueError("restart prompt persisted beyond the closing deadline")
    expect(guest.keys, ["ret", "ret", "ret", "ret"], "one restart answer")
    print("r8 terminal frame: focused Yes, one Enter, repaint withheld, STUCK at 60 seconds")


def wizard_routes(manifest, frames, work):
    for route in manifest["wizard_routes"]:
        guest = ReplayGuest(work, "install" if route.get("defer_restart") else "first", None, {})
        for name, keys in route["steps"]:
            frame = frames[name]
            expect(guest.present(frame, "first"), keys, name)
        expect(guest.wizard.status, "FINISHED", route["name"])
        expect(guest.wizard.restart_pending, route["restart_pending"] and not route.get("defer_restart"),
               route["name"])
        print(f'{route["name"]}: {guest.keys}')


def wizard_regressions(manifest, frames, work):
    wizard = leg.wizard9x
    route = manifest["restart_route"]["first-first"]
    guest = ReplayGuest(work, "first", None, {})
    observed = {}
    for path, _ in route:
        guest.frame = frames[path]
        window = guest.observe()
        page = wizard.match(window)
        if page is not None:
            observed.setdefault(page.name, window)
    welcome, choice, ready, progress, finish, restart = (
        observed[name] for name in ("welcome", "search-choice", "driver-ready",
                                    "wizard-progress", "finish", "restart"))
    keys = []
    elapsed = 0

    def walker(**options):
        return wizard.Wizard(subject="USB 3 Controller [Red Hat QEMU", directory=work, clock=lambda: elapsed,
                             wait_timeout=10, **options)

    def step(window, **options):
        return walk.step(window, lambda: window, keys.append, **options)

    walk = walker()
    for text in (None, "", "This wizard searches for new drivers for: USB"):
        expect(step(replace(welcome, text=text)).status, "UNKNOWN", "visually pinned unreadable heading")
    expect(step(welcome).key, "ret", "readable heading")
    expect(step(replace(choice, body=None)).status, "UNKNOWN", "missed body")
    expect(step(choice, manual_selected=wizard.radio_choice(choice, "search-choice")).key,
           "ret", "same-position ownership recovery")
    x, y = progress.position
    moved = replace(progress, position=(x + 1, y), text="Windows driver file search")
    expect(wizard.match(moved).name, "wizard-progress", "displaced progress page")
    expect(step(moved).status, "FOREIGN", "displaced keyless wizard")
    expect(step(ready).status, "FOREIGN", "displaced wizard invalidated ownership")
    expect(keys, ["ret", "ret"], "unreadable and foreign frames sent no keys")

    walk = walker(wait_after_driver_ready=True)
    expect(step(welcome).key, "ret", "driver-ready ownership")
    expect(step(ready).key, "ret", "driver-ready action")
    elapsed = 9
    expect(step(progress).status, "WAIT", "progress repaint before deadline")
    expect(step(replace(progress, body=None)).status, "UNKNOWN", "progress observation lost")
    elapsed = 10
    expect(step(progress).status, "STUCK", "progress repaint at original deadline")

    walk = walker()
    expect(step(welcome).key, "ret", "decline ownership")
    expect(step(finish).status, "FINISHED", "decline completion")
    declined = step(restart)
    expect((declined.key, declined.restart_pending), ("alt-n", False), "declined restart receipt")
    x, y = restart.position
    changed = paint(restart.screen, x + 59, y + 18 + 52, 1, 1, b"\0\0\0")
    restart_progress = leg.dialogs.observe(lambda: changed, lambda f: leg.dialogs.foreground9x(f, None),
                                           lambda _: "")
    expect(wizard.match(restart_progress).name, "restart-progress", "restart repaint alias")
    elapsed = 19
    expect(step(restart_progress).status, "WAIT", "declined modal repaint")
    elapsed = 20
    expect(step(restart).status, "STUCK", "declined modal closing deadline")

    for window, result in ((welcome, True), (replace(choice, body=None), False), (choice, True)):
        guest.observe = lambda: window
        expect(guest.wizard_98(window, "first"), result, "worker ownership recovery")
    expect(guest.keys, ["ret", "ret"], "worker retained the owned wizard")
    print("archived wizard regressions passed")


def paint(frame, x, y, width, height, pixels):
    rgb = bytearray(frame.rgb)
    stride = width * 3
    for row in range(height):
        start = ((y + row) * frame.w + x) * 3
        rgb[start:start + stride] = pixels[row * stride:(row + 1) * stride]
    return leg.q.Screen(frame.w, frame.h, bytes(rgb))


def desktop_variations(frame, restart):
    screen = frame.screen
    for x, y in ((54, 456), (138, 456), (210, 453), (440, 200), (6, 454)):
        changed = paint(screen, x, y, 11, 19, bytes(11 * 19 * 3))
        expect(leg.shake_98_desktop(changed), True, f"pointer occlusion at {(x, y)}")
    clock = paint(screen, 580, 462, 49, 12, bytes(49 * 12 * 3))
    changed = paint(clock, 5, 38, 68, 15, bytes(68 * 15 * 3))
    expect(leg.shake_98_desktop(changed), True, "changed tray clock and icon label")

    # Keep the taskbar and wallpaper present behind the captured question.
    window = leg.dialogs.observe(lambda: restart.screen,
                                 lambda shot: leg.dialogs.foreground9x(shot, None),
                                 lambda _: "")
    x, y = window.position
    body = window.body
    dialog = leg.dialogs.crop(restart.screen, x - 3, y - 3,
                              x + body.w + 3, y + 18 + body.h + 3)
    overlay = paint(screen, x - 3, y - 3, dialog.w, dialog.h, dialog.rgb)
    expect(leg.shake_98_desktop(overlay), False, "restart dialog over shell")
    expect(leg.shake_98_desktop(paint(screen, 0, 456, 56, 22, bytes(56 * 22 * 3))),
           False, "shell without Start")
    expect(leg.shake_98_desktop(paint(screen, 70, 458, 66, 18, bytes((192, 199, 200)) * 66 * 18)),
           False, "shell without Quick Launch shortcuts")
    popup = paint(screen, 20, 90, 180, 82, bytes((192, 199, 200)) * 180 * 82)
    expect(leg.screens.titlebar(popup), None, "untitled popup")
    expect(leg.shake_98_desktop(popup), False, "untitled popup over shell")
    print("desktop accepts pointer, clock and label changes and rejects foreground overlays")
    return Frame(popup, "", "")


def readiness_deadlines(frame, known, work):
    popup = desktop_variations(frame, known)
    elapsed = 0

    def clock():
        return elapsed

    def sleep(seconds):
        nonlocal elapsed
        elapsed += seconds

    poll = leg.boot.wait_ready

    def read(guest, phase, sequence, *, settling=False, interval=2):
        def wait(proc, _query, **options):
            options["interval"] = interval
            return poll(proc, lambda _: {"running": True}, clock=clock, sleep=sleep, **options)

        def grab():
            guest.frame = sequence(elapsed)
            return guest.frame.screen

        with patch.object(leg.time, "monotonic", clock), patch.object(leg.boot, "wait_ready", wait), \
                patch.object(guest, "grab", grab):
            return guest.ready(phase, settling=settling)

    scratch = work / "deadlines"
    scratch.mkdir()
    reading = {"_progress_log": scratch / "progress.log", "stages": [], "end_frame": None}
    guest = ReplayGuest(scratch, "install", None, reading)
    black = Frame(leg.q.Screen(4, 4, bytes(48)), "", "")
    white = Frame(leg.q.Screen(4, 4, b"\xff" * 48), "", "")

    def changing(now):
        return black if int(now / 60) % 2 else white

    expect(read(guest, "initial", lambda now: changing(now) if now < 500 else frame).elapsed_s,
           506, "initial readiness after 480 seconds")
    for tag, phase, settling, deadline in (("install", "initial", False, 900),
                                           ("install", "first", True, 480), ("first", "first", False, 480),
                                           ("restart", "first", False, 480), ("snap", "snap", False, 480),
                                           ("first", "snap", True, 480)):
        elapsed = 0
        guest.tag = tag
        try:
            read(guest, phase, changing, settling=settling)
        except leg.RigError as error:
            expect(str(error), f"{tag} readiness TIMEOUT", "readiness timeout reason")
        else:
            raise ValueError(f"{tag} accepted a late frame")
        expect(elapsed, deadline, f"{tag} readiness timeout")
        expect(reading["stages"][-1]["deadline_s"], deadline, f"{tag} deadline receipt")
        expect(reading["stages"][-1]["elapsed_s"], deadline, f"{tag} elapsed receipt")
    expect(reading["failed_stage"], "install.readiness", "original timeout stage")
    print("late desktop settles at 506 simulated seconds; changing frames receive the overall stage limits")

    elapsed = 0
    reading.pop("failed_stage")
    guest.tag = "install"
    try:
        read(guest, "initial", lambda _: black)
    except leg.RigError as error:
        expect(str(error), "install.readiness unknown stable frame for 120 s", "initial stable frame reason")
    else:
        raise ValueError("initial readiness accepted a stable unknown frame")
    expect(reading["stages"][-1]["elapsed_s"], 120, "initial unknown frame expiry")
    expect(reading["failed_stage"], "install.readiness", "initial unknown frame stage")

    elapsed = 0
    reading.pop("failed_stage")
    # One known page breaks an unknown interval, even on the snap path
    # where no wizard key is authorized. The clock changes independently.
    clock_change = Frame(paint(popup.screen, 585, 465, 30, 12, bytes(30 * 12 * 3)), "", "")
    try:
        read(guest, "snap", lambda now: known if now == 60 else
             (clock_change if now >= 150 else popup), settling=True, interval=30)
    except leg.RigError as error:
        expect(str(error), "install.settled-desktop unknown stable frame for 120 s", "stable frame reason")
    else:
        raise ValueError("stable unknown frame did not fail")
    row = reading["stages"][-1]
    expect(row["elapsed_s"], 210, "known page resets the 120 s interval")
    expect(reading["failed_stage"], "install.settled-desktop", "unknown frame stage")
    expect(guest.keys, [], "unknown frame and snap wizard keys")
    saved = leg.q.read_rig_png(str(scratch / row["unknown_frame"]))
    expect(saved.rgb, clock_change.screen.rgb, "exact saved expiry frame")
    print("stable unknown frame fails at 120 simulated seconds and archives the expiring observation")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("manifest", type=Path)
    args = parser.parse_args()
    manifest = json.loads(args.manifest.read_text(encoding="ascii"))
    frames, pinned = archive(args.root, manifest)
    with TemporaryDirectory() as out:
        work = Path(out)
        count = audit_runs(args.root, manifest, frames, pinned, work)
        for route in manifest["routes"]:
            cold_route(route, frames, pinned, work)
        wizard_routes(manifest, frames, work)
        pending_deadline(manifest["pending_deadline"], frames, work)
        if "readiness_frame" in manifest:
            control = manifest["wizard_routes"][-1]["steps"][-1][0]
            known = manifest.get("restart_deadline", {}).get("final", control)
            readiness_deadlines(frames[manifest["readiness_frame"]], frames[known], work)
        if "restart_route" in manifest:
            restart_deadline(manifest["restart_deadline"], frames, work)
            wizard_regressions(manifest, frames, work)
            for case in ("settled", "immediate", "missing", "poweroff", "forced", "early"):
                phase = work / case
                phase.mkdir()
                cold_route(manifest["restart_route"], frames, pinned, phase, case)
    print(f"{count} shakedown inputs and {len(manifest['routes'])} cold routes passed")


if __name__ == "__main__":
    main()
