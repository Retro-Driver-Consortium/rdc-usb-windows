"""Capture the SweetLow 98 SE desktop in its Box 3 queue job."""
import argparse
from concurrent.futures import Future
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
from threading import Thread
import time

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from capture_shell_template import sweetlow_candidate
import qemuguest as q
from rigcore import adopt_shell_templates as adoption, shutdown


ROOT = Path("C:/remote-usage")
VM = ROOT / "vm/rigcore/sl98"
SCRATCH = ROOT / "scratch/rigcore/sl98"
QEMU = ROOT / "tools/qemu/qemu-system-x86_64.exe"
QIMG = QEMU.with_name("qemu-img.exe")
PROFILE = adoption.SWEETLOW_PROFILE
BASE_NAME, BASE_SHA = adoption.BASES[PROFILE]
BASE = VM.parent / "os" / BASE_NAME
JOB_ID = "rigcore-sl1.rigcore.98se-sl"
PLACEMENT = "remote-tcg"
DESKTOP_TIMEOUT = 12 * 60


def base_state():
    before = BASE.stat()
    digest = q.sha256_file(BASE)
    after = BASE.stat()
    if ((before.st_size, before.st_mtime_ns, before.st_file_attributes)
            != (after.st_size, after.st_mtime_ns, after.st_file_attributes)):
        raise ValueError("Backing image changed while being hashed")
    if not after.st_file_attributes & stat.FILE_ATTRIBUTE_READONLY:
        raise ValueError("SweetLow backing image must be read-only")
    return {"size_bytes": after.st_size, "mtime_ns": after.st_mtime_ns, "sha256": digest}


def image_info(path):
    info = subprocess.run([str(QIMG), "info", "--output=json", str(path)],
                          check=True, capture_output=True, timeout=60)
    image = json.loads(info.stdout)
    extra = image.get("format-specific", {}).get("data", {})
    if image.get("format") != "qcow2" or "data-file" in extra or extra.get("data-file-raw"):
        raise ValueError("Expected qcow2 with no external data file")
    return image


def check_base(state):
    if state["sha256"] != BASE_SHA:
        raise ValueError("SweetLow backing image differs from its SHA-256 pin")
    image = image_info(BASE)
    if "backing-filename" in image or "full-backing-filename" in image:
        raise ValueError("SweetLow backing image must be standalone qcow2")


def check_overlay(overlay, before):
    image = image_info(overlay)
    backing = image.get("full-backing-filename") or image.get("backing-filename")
    if (image.get("backing-filename-format") != "qcow2" or not isinstance(backing, str)
            or Path(backing) != BASE or Path(backing).resolve(strict=True) != BASE):
        raise ValueError("SweetLow overlay must use the pinned qcow2 backing path")
    current = base_state()
    if current["sha256"] != BASE_SHA or current != before:
        raise ValueError("SweetLow backing image changed before guest start")
    return BASE.as_posix()


def qemu_args(port, overlay):
    # win-matrix/r2/98se-sl/cmdline-setup.txt supplies the CPU, RAM and VGA.
    # The capture needs only the boot disk and the two QMP endpoints.
    return ["-S", "-machine", "pc", "-cpu", "pentium3", "-m", "256", "-accel", "tcg",
            "-no-user-config", "-name", "rigcore-sl98", "-nic", "none",
            "-vga", "none", "-device", "VGA,id=e0vga,addr=0x2", "-display", "none",
            "-qmp", f"tcp:127.0.0.1:{port},server=on,wait=off",
            "-qmp", f"tcp:127.0.0.1:{port + 1},server=on,wait=off",
            "-monitor", "none", "-parallel", "none", "-serial", "none",
            "-drive", f"if=none,id=hd0,format=qcow2,file={overlay.as_posix()}",
            "-device", "ide-hd,drive=hd0,bus=ide.0,unit=0",
            "-action", "reboot=shutdown", "-boot", "order=c"]


def grab_before(grab, deadline, clock):
    # Both QMP and the local PPM read can block. A timed-out grab is the last
    # grab of this capture, so no later sample can race its file access.
    result = Future()

    def read():
        try:
            result.set_result(grab())
        except BaseException as exc:
            result.set_exception(exc)

    Thread(target=read, daemon=True).start()
    return result.result(timeout=max(0, deadline - clock()))


def wait_desktop(grab, running, retain, *, clock=time.monotonic, sleep=time.sleep):
    deadline = clock() + DESKTOP_TIMEOUT
    first = None
    while running() and clock() < deadline:
        started = clock()
        try:
            frame = grab_before(grab, deadline, clock)
        except TimeoutError:
            break
        now = clock()
        if now >= deadline:
            break
        if frame is not None:
            retain(frame)
        candidate = sweetlow_candidate(frame)
        if candidate is None:
            first = None
        elif first is None:
            first, first_at = frame, now
        # Measure between completed and requested grabs so read delays cannot
        # count toward the minimum time between the two screen exposures.
        elif started - first_at >= adoption.SWEETLOW_SETTLE_SECONDS:
            return first, frame, candidate, int((started - first_at) * 1000)
        sleep(min(3, max(0, deadline - clock())))
    raise RuntimeError("No settled SweetLow desktop before guest exit or capture deadline")


def capture(proc, port, raw, dest, state):
    ppm = raw / "desktop.ppm"
    last = None

    def grab():
        # A failed screendump must not leave an old sample eligible again.
        ppm.unlink(missing_ok=True)
        try:
            return q.grab(port, str(ppm))
        except (OSError, ValueError, IndexError, q.QmpError):
            return None

    def retain(frame):
        nonlocal last
        last = frame

    with shutdown.ShutdownEvents(port + 1) as monitor:
        try:
            q.qmp(port, "cont", timeout=10, transaction_timeout=10)
            try:
                first, second, candidate, elapsed = wait_desktop(grab, lambda: proc.poll() is None, retain)
            except RuntimeError:
                if last is not None:
                    q.write_png(dest / "last-desktop.png", last)
                if proc.poll() is None:
                    try:
                        q.qmp(port, "system_powerdown", timeout=10, transaction_timeout=10)
                        proc.wait(timeout=30)
                    except (OSError, q.QmpError, subprocess.TimeoutExpired):
                        pass
                raise
            q.write_png(dest / adoption.SWEETLOW_FIRST, first)
            q.write_png(dest / adoption.DESKTOP_FRAME, second)
            q.write_png(dest / adoption.crop_names(PROFILE)[0], candidate)
            state["elapsed_ms"] = elapsed
            print(f"SweetLow desktop matched fresh frames {elapsed} ms apart. Candidate UNVERIFIED.")
            if proc.poll() is not None:
                raise RuntimeError("Guest exited before the ACPI request")
            q.qmp(port, "system_powerdown", timeout=10, transaction_timeout=10)
            proc.wait(timeout=180)
        finally:
            code = proc.poll()
            observation = monitor.final_event(2 if code is not None else 0)
            state.update(exit_code=code, shutdown_event=observation.event, event_state=observation.state)
        if not shutdown.clean_guest(code, observation.event):
            raise RuntimeError("ACPI shutdown lacked a guest-shutdown event and zero exit")
        print("QMP confirmed guest-shutdown after ACPI powerdown.")


def capture_log(raw):
    log = []
    for name in ("accel-capture.txt", "qemu-capture.out", "qemu-capture.err"):
        path = raw / name
        if path.is_file():
            log.extend((name, path.read_text(encoding="utf-8", errors="replace")))
    return "\n".join(log) + "\n"


def save_receipt(dest, before, after, backing, state, log, errors):
    base = dict(backing_file=BASE.as_posix(), before=before, after=after)
    if backing is not None:
        base["overlay_backing_file"] = backing
    for name, data in (("base-state.json", base), (adoption.SWEETLOW_STATE, state)):
        (dest / name).write_text(json.dumps(data, indent=2) + "\n", encoding="ascii")
    (dest / "qemu.log").write_text(log, encoding="utf-8")
    names = sorted(path.name for path in dest.iterdir()) if errors else adoption.evidence_names(PROFILE)
    receipt = dict(schema=adoption.SCHEMA, profile=PROFILE, status="FAIL" if errors else "PASS",
                   base_sha256=before["sha256"] if before else None,
                   artifacts={name: q.sha256_file(dest / name) for name in names})
    if adoption.crop_names(PROFILE)[0] in names:
        receipt["desktop_candidate"] = "UNVERIFIED"
    if errors:
        receipt["error"] = "; ".join(errors)
    else:
        receipt.update(desktop_gate="matched", shutdown="guest-shutdown")
    pending = dest / "result.pending"
    pending.write_text(json.dumps(receipt, indent=2) + "\n", encoding="ascii")
    pending.replace(dest / "result.json")


def run(port):
    evidence = SCRATCH / "evidence"
    for path in (VM, evidence):
        if path.resolve() != path:
            raise ValueError("Capture directory resolves outside its configured path")
        path.mkdir(exist_ok=True)
    dest = Path(tempfile.mkdtemp(prefix=JOB_ID + "-", dir=evidence))
    print("Evidence: " + dest.as_posix())
    before = after = backing = temporary = proc = None
    state = {"placement": PLACEMENT, "queue_job": JOB_ID}
    errors = []
    log = ""
    try:
        temporary = tempfile.TemporaryDirectory(prefix=dest.name + "-", dir=VM)
        raw = Path(temporary.name)
        before = base_state()
        state["read_only_base"] = True
        check_base(before)
        if not all(q.port_free(p) for p in (port, port + 1)):
            raise ValueError("An assigned QMP port is already in use")
        overlay = raw / "disk.qcow2"
        q.new_overlay(str(QIMG), str(BASE), "qcow2", str(overlay))
        backing = check_overlay(overlay, before)
        proc = q.start_qemu(str(QEMU), qemu_args(port, overlay), str(raw), "capture", port, guest=PROFILE)
        capture(proc, port, raw, dest, state)
    except Exception as exc:
        errors.append(str(exc) or type(exc).__name__)
    finally:
        if proc is not None:
            try:
                q.stop_qemu(proc, port)
            except Exception as exc:
                errors.append("Guest cleanup failed: " + (str(exc) or type(exc).__name__))
        if before is not None:
            try:
                after = base_state()
                if after != before:
                    raise ValueError("Backing image changed")
            except Exception as exc:
                errors.append(str(exc) or type(exc).__name__)
        if temporary is not None:
            try:
                log = capture_log(raw)
            except OSError as exc:
                errors.append("Capture log failed: " + (str(exc) or type(exc).__name__))
            finally:
                try:
                    temporary.cleanup()
                except OSError as exc:
                    errors.append("Temporary cleanup failed: " + (str(exc) or type(exc).__name__))
    save_receipt(dest, before, after, backing, state, log, errors)
    if errors:
        raise RuntimeError("; ".join(errors))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--no-qemu", action="store_true")
    args = parser.parse_args()
    if not args.no_qemu and not (os.environ.get("GUESTQ_ID") == JOB_ID
                                 and os.environ.get("GUESTQ_OWNER") == "rigcore"
                                 and os.environ.get("GUESTQ_MACHINE") == "box3"
                                 and Path(__file__).resolve().is_relative_to(ROOT / "wt/rigcore/sl98")):
        parser.error("Requires the matching Box 3 queue job and staged code")
    try:
        port = 48990 if args.no_qemu else int(os.environ["GUESTQ_PORTBASE"])
        if not 1024 <= port <= 65516:
            raise ValueError("Port outside the usable queue range")
        accel = q.placement_accel(PLACEMENT, "98se", "SweetLow desktop capture")
        if accel != "tcg" or BASE.resolve() != BASE or not QEMU.is_file():
            raise ValueError("Expected the TCG placement, canonical backing path and Box 3 executable")
        os.environ[q.ACCEL_VAR] = accel
        if args.no_qemu:
            state = base_state()
            check_base(state)
            print(f"Read-only standalone backing: {BASE.as_posix()} SHA-256 {state['sha256']}")
            print(f"Placement: {PLACEMENT}, forced accelerator: {accel}")
            print(subprocess.list2cmdline(qemu_args(port, VM / "<job>/disk.qcow2")))
        else:
            run(port)
    except (KeyError, ValueError, OSError, RuntimeError, subprocess.SubprocessError) as error:
        print(f"Capture job failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
