
"""Queue-owned cold and snapshot controller shakedowns."""
import argparse
from contextlib import contextmanager
from dataclasses import asdict
from hashlib import sha256
from io import BytesIO
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
import zipfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import qemuguest as q
from rigcore import boot, dialogs, gate, judge, pins, result, shutdown, snapbase, volprobe, wizard9x
from rigcore.templates import matches, screens


INSTALLER_MEMBER = "tools/rdcuinst/RDCUINST.EXE"
INSTALLER = "PKG\\" + INSTALLER_MEMBER.replace("/", "\\").upper()
SWITCHES = ["/yes", "/nopause", "/notray", "/usb", "/nouas",
            "/to", r"C:\USBTEST", "/log", r"C:\E0\INSTALL.LOG"]
DRIVER = "rdcuxhci.sys"
# The relrig 98 SE and XP serial install logs report D: and E: respectively.
MEDIA = {"98se": "D:", "xp": "E:"}
# Ink masks for the fixed Run commands. TextOutW with a non-antialiased
# 11-pixel character height (MS Sans Serif on 98 SE, Tahoma on XP) gives
# exact matches for the two shutdown captures in stress/fixtures/keyguard.
# Windows OCR misreads the backslashes, zeroes and punctuation in this field.
RUN_MASKS = {
    "98se": {
        r"D:\INSTALL.BAT": "4e4e7dd66403b609bbb7537f40813a0c2b8da27f8ea3a12bd837a807bb036ad3",
        r"D:\PROBE.BAT": "74f6a98bf83e2ffc9ae0e3c065cb6bb9a67fc0db9ced81e48317861f822cd2da",
        r"D:\E0HELP.EXE": "48255daf15edfe2ac4554d17a0b837192afda6f1f752b8592fc6bcdea55c40ea",
        "rundll32.exe shell32.dll,SHExitWindowsEx 5":
            "e7f8705f007e88fd6ed60fabaeed6f58915e82e09b6834ba036de41e7cab1eee",
    },
    "xp": {
        r"E:\INSTALL.BAT": "1d7344ff99cd80bd1a130a54e407c36932f54e99f195ee2b5c551dc374046c19",
        r"E:\PROBE.BAT": "eac284322151ba47841b9d830ba31fbf2cf6ff8605c22ecc107ab821c50ea82e",
        r"E:\E0HELP.EXE": "fde4d7228d8007e5197605ffcfab7c7b86a57b192a2a1b713223ef1f8025cbcf",
        "shutdown -s -f -t 0":
            "c9c234aea795443598c6127f9d7de318f79b638f2cd744867af3ad94004ceaef",
    },
}
PROFILES = {"98se": ("98-me", 256, "qwerty", "e9", "9x"),
            "xp": ("nt-x86", 512, "dvorak", "com1", "nt")}
QUEUE_MACHINE = {"remote-tcg": "box3"}
SUBJECTS = ("PCI Universal Serial Bus", "PCl Universal Serial Bus",
            "Universal Serial Bus (USB) Controller", "USB 3 Root Hub (RDC)", "USB Root Hub",
            "USB 3 Controller (Red Hat QEMU) (RDC)",
            # Relrig's hubs-w001-controller.png OCR reads this literal heading.
            "USB 3 Controller [Red Hat QEMU")
XP_TITLES = {"xp-new-connection": "New Connection Wizard",
             "xp-fnh": "Found New Hardware Wizard", "xp-fnh-finish": "Found New Hardware Wizard",
             "xp-fnh-internet": "Found New Hardware Wizard", "xp-fnh-next": "Found New Hardware Wizard",
             "xp-fnh-no-driver": "Found New Hardware Wizard", "run": "Run"}
INSTALL_ERROR = (r"SHAKE INSTALL SCRIPT ERROR -?\d+(?: .*)?"
                 r"|(?i:[D-E]:\\INSTALL\.VBS.*: Microsoft VBScript (?:runtime|compilation) error:.*)")
INSTALL_END = rf"SHAKE INSTALL EXIT \d+|{INSTALL_ERROR}"
INITIAL_98_READY_S = 900
UNKNOWN_98_READY_S = 120
READY_S = 480
INSTALL_S = 720
BINDING_S = 90
MEASUREMENT_S = 720
SHUTDOWN_S = 180


class RigError(RuntimeError):
    pass


INPUT_ERRORS = (OSError, RuntimeError, ValueError, KeyError, EOFError,
                subprocess.SubprocessError, q.QmpError, zipfile.BadZipFile)


def load_run_pins(path):
    try:
        manifest = json.loads(path.read_text(encoding="ascii"))
        if not isinstance(manifest, dict) or not isinstance(manifest.get("drivers"), dict):
            raise ValueError("expected a run pin object with a driver inventory")
    except (OSError, ValueError) as error:
        raise RigError(f"cannot read run pins {path}: {error}") from error
    return manifest


def progress_line(path, event, record):
    line = f"RIG-{event} {json.dumps(record, sort_keys=True)}"
    print(line, flush=True)
    with path.open("a", encoding="ascii") as log:
        log.write(line + "\n")


@contextmanager
def stage(reading, name, deadline_s=None):
    path = reading.get("_progress_log")
    if path is None:
        yield {}
        return
    start = time.monotonic()
    row = {"stage": name, "elapsed_s": 0, "deadline_s": deadline_s, "outcome": "START"}
    reading["stages"].append(row)
    progress_line(path, "STAGE", row)
    try:
        yield row
    except BaseException as error:
        reading.setdefault("failed_stage", name)
        row.update(outcome="ERROR", reason=str(error))
        raise
    else:
        if row["outcome"] == "START":
            row["outcome"] = "DONE"
    finally:
        row["elapsed_s"] = round(time.monotonic() - start, 3)
        progress_line(path, "STAGE", row)


def line_value(lines, pattern):
    found = [m.groups() for line in lines if (m := re.fullmatch(pattern, line))]
    if len(found) != 1:
        raise RigError(f"expected exactly one receipt for {pattern}")
    return found[0]


def probe_receipt(lines):
    if line_value(lines, r"SHAKE BIND (\d+) (\d+) (\d+)") != ("1", "1", "1"):
        raise RigError("controller is not uniquely started with the pinned driver")
    bitmap = int(line_value(lines, r"SHAKE VOLUMES (\d+)")[0])
    records = {}
    for line in lines:
        if match := re.fullmatch(r"SHAKE VOL ([C-Z]) (\d+) ([01])", line):
            letter, kind, ready = match.groups()
            if letter in records:
                raise RigError("duplicate volume receipt")
            records[letter] = int(kind), int(ready)
    errors = {}
    volumes = volprobe.probe_volumes(bitmap, lambda root: records.get(root[0], (0, 0))[0],
                                    lambda root: True if records.get(root[0], (0, 0))[1] else None,
                                    errors=errors)
    expected = {chr(ord("A") + index) for index in range(2, 26) if bitmap & (1 << index)}
    if set(records) != expected or errors or "C" not in volumes:
        raise RigError("incomplete volume receipts or system volume unavailable")
    return volumes


def install_receipt(lines):
    for line in lines:
        if re.fullmatch(INSTALL_ERROR, line):
            raise RigError(f"install script failed: {line}")
    before = int(line_value(lines, r"SHAKE BEFORE ([01])")[0])
    line_value(lines, r"SHAKE INSTALL BEGIN")
    code = int(line_value(lines, r"SHAKE INSTALL EXIT (\d+)")[0])
    changed = int(line_value(lines, r"SHAKE INSTALL LOG ([01])")[0])
    return code, bool(before and changed)


def completed_install(code, changed, *, power_cycle=False, binding=False):
    # Exit 3 is the package's restart request. Preserve it separately and
    # finish that transaction only on the next boot with the new binding.
    if code == 3 and power_cycle and changed and binding:
        code = 0
    return gate.install_gate(code, int(changed and binding))


def cache_miss(_image):
    raise RigError("snapshot cache miss; submit the matching cold leg first")


def guest_text(path, lines):
    path.write_bytes(("\r\n".join(lines) + "\r\n").encode("ascii"))


def validate_zip_members(archive, destination):
    root = destination.resolve()
    paths = {}
    members = set()
    for member in archive.infolist():
        name = member.orig_filename
        if name != member.filename:
            raise RigError(f"rewritten unsafe ZIP member: {name!r}")
        parts = tuple(name.removesuffix("/").split("/"))
        if (any(not part or part.endswith((" ", "."))
                or any(ord(c) < 32 or c in '<>:"\\|?*' for c in part)
                or re.fullmatch(r"(?i:CON|PRN|AUX|NUL|COM[1-9\xb9\xb2\xb3]|LPT[1-9\xb9\xb2\xb3]|CONIN\$|CONOUT\$)",
                                part.split(".", 1)[0].rstrip(" "))
                for part in parts)
                or stat.S_ISLNK(member.external_attr >> 16)
                or not root.joinpath(*parts).resolve().is_relative_to(root)):
            raise RigError(f"unsafe ZIP member: {name!r}")
        if parts in members:
            raise RigError(f"duplicate ZIP member: {name!r}")
        members.add(parts)
        # Windows folds case, including directory names which are implicit
        # in a file member. Reject aliases and file/directory conflicts.
        for end in range(1, len(parts) + 1):
            path = parts[:end]
            folded = tuple(part.casefold() for part in path)
            entry = path, end < len(parts) or member.is_dir()
            if paths.setdefault(folded, entry) != entry:
                raise RigError(f"conflicting ZIP member: {name!r}")


def prepare_medium(args, run_pins, medium, *, reading=None):
    family, *_ = PROFILES[args.os]
    drive = MEDIA[args.os]
    package_data = args.package.read_bytes()
    package_sha = sha256(package_data).hexdigest()
    if reading is not None:
        reading["package_sha"] = package_sha
    if run_pins is None:
        run_pins = load_run_pins(args.pins)
    expected = pins.check_hash(run_pins["package_sha"])
    if package_sha != expected:
        raise ValueError(f"{args.package}: SHA-256 {package_sha} differs from pin {expected}")
    helper_sha = result.verify_helper(args.helper)
    probe_sha = result.verify_file(args.probe, run_pins["probe_sha"])
    medium.mkdir()
    package_dir = medium / "PKG"
    with zipfile.ZipFile(BytesIO(package_data)) as archive:
        validate_zip_members(archive, package_dir)
        inventory = {}
        for row in archive.read("SHA256.TXT").decode("ascii").splitlines():
            digest, separator, name = row.partition("  ")
            if not separator or not name or name in inventory:
                raise RigError("invalid package SHA256.TXT inventory")
            inventory[name] = pins.check_hash(digest)
        archive.extractall(package_dir)
    driver = package_dir / family / DRIVER
    inf_name = driver.with_suffix(".inf").relative_to(package_dir).as_posix()
    result.verify_file(package_dir / INSTALLER_MEMBER, inventory[INSTALLER_MEMBER])
    inf_sha = result.verify_file(package_dir / inf_name, inventory[inf_name])
    verified = {"package_sha": package_sha,
                "driver_shas": {DRIVER: result.verify_file(driver, run_pins["drivers"][args.os])}}
    shutil.copyfile(driver, medium / "EXPECT.SYS")
    shutil.copyfile(args.helper, medium / "E0HELP.EXE")
    shutil.copyfile(args.probe, medium / "PROBE.EXE")
    result.verify_file(medium / "EXPECT.SYS", verified["driver_shas"][DRIVER])
    result.verify_helper(medium / "E0HELP.EXE")
    result.verify_file(medium / "PROBE.EXE", probe_sha)
    guest_text(medium / "INSTALL.BAT", [
        "@echo off", r"if not exist C:\E0\NUL md C:\E0", rf"{drive}\PROBE.EXE before >COM1",
        rf"cscript.exe //nologo {drive}\INSTALL.VBS >COM1"])
    command = drive + "\\" + INSTALLER + " " + " ".join(SWITCHES)
    guest_text(medium / "INSTALL.VBS", [
        "Option Explicit", "Dim shell, fs, code, log, changed",
        'Set shell = CreateObject("WScript.Shell")',
        'Set fs = CreateObject("Scripting.FileSystemObject")',
        # The installer locates its package from the executable path.
        # The Windows 98 SE scripting host lacks Shell.CurrentDirectory.
        'WScript.Echo "SHAKE INSTALL BEGIN"',
        "On Error Resume Next",
        f'code = shell.Run("{command}", 0, True)',
        "If Err.Number <> 0 Then",
        '    WScript.Echo "SHAKE INSTALL SCRIPT ERROR " & Err.Number & " " & Err.Description',
        "    WScript.Quit 1",
        "End If",
        "On Error GoTo 0",
        r'If fs.FileExists("C:\E0\INSTALL.LOG") Then',
        r'    Set log = fs.OpenTextFile("C:\E0\INSTALL.LOG", 1)',
        "    Do Until log.AtEndOfStream",
        "        changed = log.ReadLine",
        '        If InStr(changed, "No changes were made.") > 0 Then Exit Do',
        "    Loop",
        "    log.Close",
        '    If InStr(changed, "No changes were made.") = 0 And Len(changed) > 0 Then',
        '        WScript.Echo "SHAKE INSTALL LOG 1"',
        "    Else",
        '        WScript.Echo "SHAKE INSTALL LOG 0"',
        "    End If",
        "End If",
        'WScript.Echo "SHAKE INSTALL EXIT " & code'])
    guest_text(medium / "PROBE.BAT", [
        "@echo off", rf"{drive}\PROBE.EXE probe {drive}\EXPECT.SYS >COM1"])
    # The 98 SE script host lacks WScript.Sleep. E0HELP has already settled.
    worker = [] if args.os == "98se" else ["WScript.Sleep 2000"]
    guest_text(medium / "SDRUN.VBS", [*worker, 'WScript.Echo "E0 SD SHAKE END"'])
    (medium / "E0STRESS.FLG").touch()
    if args.os == "98se":
        (medium / "E0E9.FLG").touch()
    return verified, helper_sha, inf_sha, probe_sha


def machine_args(args, disk="{disk}", medium="{medium}", cdrom="{cdrom}"):
    _, ram, _, _, _ = PROFILES[args.os]
    controller = "qemu-xhci,id=xh,addr=0x3,p2=4,p3=4"
    if args.os == "xp":
        controller += ",x-pci-vendor-id=0x8086,x-pci-device-id=0x02ed"
    argv = [
        "-machine", "pc", "-cpu", "pentium3", "-smp", "1", "-accel", args.accel,
        "-m", str(ram), "-rtc", "base=localtime", "-nic", "none", "-vga", "none",
        "-device", "VGA,id=vga,addr=0x2", "-parallel", "none",
        "-device", "isa-debugcon,iobase=0xe9,chardev=dbg", "-action", "reboot=shutdown",
        "-drive", f"if=none,id=hd0,format=qcow2,file={disk}",
        "-device", "ide-hd,drive=hd0,bus=ide.0,unit=0",
        "-drive", f"if=none,id=md0,format=raw,snapshot=on,file=fat:16:{medium}",
        "-device", "ide-hd,drive=md0,bus=ide.0,unit=1",
        "-boot", "order=c", "-device", controller]
    if args.cdrom:
        argv += ["-cdrom", str(cdrom)]
    return argv


def qemu_data_digest(root):
    files = []
    for path in root.rglob("*"):
        if path.is_dir() and path.resolve() != path.parent.resolve() / path.name:
            raise RigError(f"QEMU data directory contains an aliased directory: {path}")
        if path.is_file():
            files.append((path.relative_to(root).as_posix(), result.digest(path)))
    if not files:
        raise RigError("QEMU data directory contains no files")
    return sha256(json.dumps(sorted(files), ensure_ascii=True).encode("ascii")).hexdigest()


def build_inputs(args, verified, helper_sha, inf_sha, probe_sha):
    _, _, layout, _, _ = PROFILES[args.os]
    hardware = machine_args(args)
    options = dict(zip(hardware[::2], hardware[1::2]))
    devices = [value for flag, value in zip(hardware[::2], hardware[1::2]) if flag == "-device"]
    return dict(os_image_sha256=result.digest(args.base), os_format="qcow2",
                package_sha256=verified["package_sha"], driver_sha256=verified["driver_shas"],
                installer_argv=[MEDIA[args.os] + "\\" + INSTALLER, *SWITCHES],
                installer_options={"layout": layout, "probe_sha256": probe_sha,
                                   "cd_sha256": result.digest(args.cdrom) if args.cdrom else None},
                e0help_pin=pins.current_helper_pin(), guest_helper_sha256=helper_sha,
                builder_sha256=pins.repo_digest(Path(__file__)),
                wizard_sha256=result.digest(args.ocr),
                guest_hardware=dict(machine_type=options["-machine"], cpu=options["-cpu"],
                                    ram_mib=int(options["-m"]), accel=options["-accel"],
                                    display_devices=[d for d in devices if d.startswith("VGA,")],
                                    net_devices=[],
                                    controller_models=[d for d in devices if d.startswith("qemu-xhci,")],
                                    argv=hardware, qemu_build_id=result.digest(args.qemu),
                                    qemu_data_sha256=qemu_data_digest(args.bios)),
                answers_sha256={}, inf_sha256={DRIVER: inf_sha},
                install_inputs=dict(locale="en-US", timezone="base-localtime", product_key_slot=None))


def xp_foreground(frame, ocr):
    # Active Luna captions have a three-row blue fingerprint. Match exact
    # page templates first and use OCR only inside the active caption band.
    for template, title in XP_TITLES.items():
        at = screens.window_match(frame, template)
        if at:
            x, y = at
            if judge.xp_active_caption(frame, x + 20, y) or template == "xp-new-connection":
                return title, dialogs.crop(frame, x, y, frame.w, frame.h - 30), at
    needle = bytes((0, 85, 229)) * 32
    offset = frame.rgb.find(needle)
    while offset >= 0:
        if offset % 3 == 0:
            y, x = divmod(offset // 3, frame.w)
            top = y - 12
            if judge.xp_active_caption(frame, x, top):
                left = max(0, x - 110)
                title = " ".join(ocr(dialogs.crop(frame, left, top, frame.w, top + 27)).split())
                for known in ("Found New Hardware Wizard", "New Connection Wizard",
                              "Hardware Installation", "Software Installation", "Run"):
                    if title == known:
                        return title, dialogs.crop(frame, left, top + 25, frame.w, frame.h - 30), (x, top)
                return title or "unknown XP caption", None, (x, top)
        offset = frame.rgb.find(needle, offset + 3)
    return None


def xp_desktop_ocr_frame(frame):
    # On the 1024x768 shakedown desktop OCR read the tray clock as 10:12'.
    # Exclude that region before OCR, without excluding any window content.
    pixels = bytearray(frame.rgb)
    for y in range(frame.h - 30, frame.h):
        start = (y * frame.w + frame.w - 64) * 3
        pixels[start:start + 64 * 3] = pixels[start - 3:start] * 64
    return q.Screen(frame.w, frame.h, pixels)


def shake_98_taskbar(frame):
    if (frame.w, frame.h) != (640, 480):
        return False
    # A pointer may cover part of the highlight and adjacent taskbar face.
    return (sum(min(frame.px(x, 453)) >= 245 for x in range(640)) >= 600
            and all(sum(screens.face_colour(frame.px(x, y)) for x in range(640)) >= 600
                    for y in (452, 454, 479)))


def shake_98_desktop(frame):
    if not shake_98_taskbar(frame):
        return False
    face = screens.face_colour

    def light(x, y):
        return min(frame.px(x, y)) >= 245

    def shadow(x, y):
        color = frame.px(x, y)
        return max(color) - min(color) <= 24 and max(color) <= 160

    # Start has a raised bevel and ink inside it. Quick Launch has two
    # separator edges and three painted shortcuts. The pointer is 11x19.
    start_edge = (sum(light(x, 456) + shadow(x, 477) for x in range(3, 54))
                  + sum(light(2, y) + shadow(55, y) for y in range(457, 477)))
    quick_edges = sum(shadow(x, y) + light(x + 1, y)
                      for y in range(458, 473) for x in (58, 142))
    if start_edge < 100 or quick_edges < 26:
        return False
    if sum(not face(frame.px(x, y)) for x in range(5, 52) for y in range(459, 475)) < 100:
        return False
    if sum(not face(frame.px(x, y)) for x in range(71, 135) for y in range(459, 475)) < 320:
        return False
    # The empty task strip can contain the pointer but no task buttons.
    if sum(not face(frame.px(x, y)) for x in range(149, 550) for y in range(456, 478)) > 209:
        return False
    if screens.titlebar(frame) is not None:
        return False
    # An inactive or untitled classic window still has broad neutral
    # edges and surfaces. The archived shell spans at most 30 neutral
    # pixels in the workspace. Check for spans of about 48.
    for y in range(0, 452, 2):
        run = 0
        for x in range(0, 640, 3):
            color = frame.px(x, y)
            run = run + 1 if min(color) >= 120 and max(color) - min(color) <= 24 else 0
            if run >= 16:
                return False
    return True


def unknown_98_signature(frame):
    if not shake_98_taskbar(frame):
        return frame.w, frame.h, frame.digest()
    # The tray clock may tick while an unrelated unknown window is stuck.
    digest = sha256(frame.rgb[:458 * 640 * 3])
    for y in range(458, 477):
        start = y * 640 * 3
        digest.update(frame.rgb[start:start + 558 * 3])
        digest.update(frame.rgb[start + 636 * 3:start + 640 * 3])
    digest.update(frame.rgb[477 * 640 * 3:])
    return frame.w, frame.h, digest.hexdigest()


def run_edit(frame, os_name):
    at = screens.window_match(frame, "run")
    if at is None:
        return None
    x, y = at
    # Offsets measured from the 98-run, xp-run and xp-run-autocomplete
    # captures in stress/fixtures/keyguard. The Run template includes Open:.
    if os_name == "98se":
        if screens.titlebar(frame) != (y, x - 3, x + 337):
            return None
        if y + 97 >= frame.h or x + 308 >= frame.w:
            return None
        if frame.px(x + 52, y + 80) != (0, 0, 0) or frame.px(x + 53, y + 97) != (255, 255, 255):
            return None
        return at, dialogs.crop(frame, x + 53, y + 81, x + 308, y + 97), False
    if not judge.xp_active_caption(frame, x + 30, y - 8):
        return None
    if y + 101 >= frame.h or x + 325 >= frame.w:
        return None
    border = (127, 157, 185)
    if any(frame.px(x + dx, y + 81) != border for dx in (54, 179, 309)):
        return None
    if any(frame.px(x + dx, y + 101) != border for dx in (53, 309)):
        return None
    popup = frame.px(x + 179, y + 101) != border
    if popup and (frame.px(x + 179, y + 101) != (255, 255, 255)
                  or any(frame.px(x + dx, y + 100) != (0, 0, 0) for dx in (55, 306))):
        return None
    return at, dialogs.crop(frame, x + 53, y + 82, x + 310, y + 99), popup


def run_edit_selected(field, os_name):
    dy, color = ((1, (0, 0, 168)) if os_name == "98se" else (2, (49, 106, 197)))
    return any(field.px(x, dy) == field.px(x, dy + 11) == color for x in range(field.w))


def run_text_digest(field):
    ink = {(x, y) for y in range(field.h) for x in range(field.w)
           if max(field.px(x, y)) < 128}
    if not ink:
        return None
    left = min(x for x, _ in ink)
    right = max(x for x, _ in ink)
    top = min(y for _, y in ink)
    bottom = max(y for _, y in ink)
    shape = f"{right - left + 1}x{bottom - top + 1}:".encode("ascii")
    mask = bytes((x, y) in ink for y in range(top, bottom + 1) for x in range(left, right + 1))
    return sha256(shape + mask).hexdigest()


def without_caret(first, second):
    """Return the hidden-caret frame when only one blinking stroke changed."""
    if (first.w, first.h) != (second.w, second.h) or first.rgb == second.rgb:
        return None
    changed = [i for i in range(0, len(first.rgb), 3)
               if first.rgb[i:i + 3] != second.rgb[i:i + 3]]
    lo, hi = changed[0], changed[-1]
    stride = first.w * 3
    stroke = range(lo, hi + 1, stride)
    if not 9 <= len(stroke) <= 15 or any(i not in stroke for i in changed):
        return None
    black, white = b"\0" * 3, b"\xff" * 3
    for blank, caret in ((first, second), (second, first)):
        # Ink already in the caret column can interrupt the white-to-black
        # changes. The visible caret must still be a solid vertical stroke.
        if (all(caret.rgb[i:i + 3] == black for i in stroke)
                and all(blank.rgb[i:i + 3] == white for i in changed)):
            return blank
    return None


class Guest:
    def __init__(self, args, medium, disk, tag, reading):
        self.a, self.tag = args, tag
        self.work = args.work
        self.reading = reading
        self.proc = None
        self.event = None
        self.wizards = {}
        self.actions = set()
        self.wizard = wizard9x.Step("NOT-REQUIRED")
        self.selected_wizard = None
        self.completed_wizard = None
        self.serial = self.work / f"serial-{tag}.log"
        self.debug = self.work / f"debugcon-{tag}.log"
        self.ppm = self.work / "current.ppm"
        self.last_frame = None
        self.qmp, self.event_port = args.port + 1, args.port + 2
        self.accel = args.accel
        _, _, self.layout, _, _ = PROFILES[args.os]
        self.argv = [
            "-L", str(args.bios), "-name", "rigcore-" + args.os, "-display", "none", "-monitor", "none",
            "-qmp", f"tcp:127.0.0.1:{self.qmp},server=on,wait=off",
            "-qmp", f"tcp:127.0.0.1:{self.event_port},server=on,wait=off",
            "-serial", f"file:{self.serial}", "-chardev", f"file,id=dbg,path={self.debug}",
            *machine_args(args, disk, medium, args.cdrom)]

    def __enter__(self):
        with stage(self.reading, f"{self.tag}.launch"):
            if not all(q.port_free(p) for p in (self.qmp, self.event_port)):
                raise RigError("queue-assigned QMP port is already occupied")
            self.proc = q.start_qemu(str(self.a.qemu), self.argv, str(self.work), self.tag, self.qmp)
            try:
                if q.accelerator(self.qmp) != self.accel:
                    raise RigError(f"expected accelerator {self.accel}")
                self.event = shutdown.ShutdownEvents(self.event_port)
            except Exception:
                self.stop()
                raise
        return self

    def stop(self):
        if self.proc.poll() is not None:
            return False
        q.stop_qemu(self.proc, self.qmp)
        return True

    def __exit__(self, *exc):
        try:
            try:
                if self.proc.poll() is None:
                    self.shutdown(timeout=0, cleanup=True)
                else:
                    self.archive_end_frame()
            finally:
                self.event.__exit__(*exc)
        except Exception as error:
            if exc[0] is None:
                raise
            self.record_cleanup_error(error)

    def record_cleanup_error(self, error):
        self.reading.setdefault("cleanup_errors", []).append({"phase": self.tag, "reason": str(error)})

    def grab(self):
        self.last_frame = q.grab(self.qmp, str(self.ppm))
        return self.last_frame

    def archive_end_frame(self):
        previous = self.reading.get("end_frame") or {}
        if "_progress_log" not in self.reading or previous.get("phase") == self.tag:
            return
        frame, source = self.last_frame, "last-observation"
        if self.proc.poll() is None:
            try:
                q.qmp(self.qmp, "screendump", {"filename": str(self.ppm)}, transaction_timeout=2)
                frame, source = q.read_ppm(str(self.ppm)), "before-shutdown"
            except (OSError, EOFError, ValueError, IndexError, q.QmpError):
                pass
        if frame is not None:
            path = self.work / f"end-{self.tag}.png"
            try:
                q.write_png(path, frame)
            except OSError as error:
                self.record_cleanup_error(error)
            else:
                self.reading["end_frame"] = {"path": path.name, "phase": self.tag, "source": source}

    def ocr_rows(self, frame):
        png = self.work / "current-ocr.png"
        q.write_png(png, frame)
        data = subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass",
                               "-File", str(self.a.ocr), str(png)], timeout=15, check=True,
                              stdout=subprocess.PIPE, encoding="utf-8").stdout
        return json.loads(data)

    def ocr(self, frame):
        return " ".join(row["text"] for row in self.ocr_rows(frame))

    def observe(self, frame=None):
        foreground = dialogs.foreground9x if self.a.os == "98se" else xp_foreground
        return dialogs.observe(self.grab if frame is None else lambda: frame,
                               lambda shot: foreground(shot, self.ocr), self.ocr)

    def press(self, key):
        q.send_chord(self.qmp, key, self.layout)
        time.sleep(0.8)

    def desktop(self, frame):
        if self.a.os == "98se":
            return shake_98_desktop(frame)
        if judge.xp_has_active_caption(frame):
            return False
        if screens.run_desktop_match(frame, "desktop-xp"):
            return True
        if (frame.w, frame.h) not in ((800, 600), (1024, 768)):
            return False
        rows = self.ocr_rows(xp_desktop_ocr_frame(frame))
        for row in rows:
            if row.get("words"):
                x, y = row["words"][0]["rect"][:2]
                label = row["text"].casefold()
                if x < 100 and y > frame.h - 30 and "start" in label:
                    row["text"] = "Start"
        return judge.xp_desktop(frame, rows)

    def close(self, kind, window):
        return dialogs.keyed_close(kind, window, self.observe, self.press,
                                   dialog_gone=lambda current: current.title != window.title)

    def act(self, window, key, *, xp=False):
        action = (window.identity, key)
        if action in self.actions:
            return False
        sent = (dialogs.xp_fnh_key(window, self.observe, self.press, key) == "SENT" if xp
                else dialogs.guarded_key(window, self.observe, self.press, key))
        if sent:
            self.actions.add(action)
        return sent

    def xp_wizard(self, window, phase):
        title = window.title
        if title == "New Connection Wizard":
            # Ask the shared FNH guard about this foreground first. Cancel
            # the known network wizard on its own terms, then re-observe.
            if (dialogs.xp_fnh_key(window, self.observe, self.press, "ret") == "DEFERRED"
                    and "cancel" in window.text.casefold()):
                self.act(window, "esc")
            return
        if title in ("Hardware Installation", "Software Installation"):
            kind = "xp-hardware-install" if title == "Hardware Installation" else "xp-software-install"
            self.close(kind, window)
        if title != "Found New Hardware Wizard":
            return
        if phase == "initial":
            self.close("xp-fnh-cancel", window)
        elif matches(window.screen, "xp-fnh-no-driver"):
            self.act(window, "esc", xp=True)
        elif matches(window.screen, "xp-fnh-internet"):
            if not self.act(window, "alt-t", xp=True):
                self.act(window, "ret", xp=True)
        elif matches(window.screen, "xp-fnh-finish") and self.act(window, "ret", xp=True):
            self.wizard = wizard9x.Step("FINISHED")
        elif matches(window.screen, "xp-fnh-next"):
            self.act(window, "ret", xp=True)

    def miss_wizard_98(self):
        self.completed_wizard = None
        if self.selected_wizard is not None:
            if self.selected_wizard.finished:
                self.selected_wizard = None
            else:
                self.selected_wizard.miss_observation()

    def wizard_98(self, window, phase):
        page = wizard9x.match(window)
        if phase == "initial":
            if (page and page.key and window.title == "Add New Hardware Wizard"
                    and wizard9x.cancel_enabled(window)):
                self.act(window, "esc")
            return page is not None
        if page is None:
            self.miss_wizard_98()
            return False
        if page.name in wizard9x.SUBJECT:
            selected = None
            unreadable = False
            self.completed_wizard = None
            for subject in SUBJECTS:
                if subject not in self.wizards:
                    self.wizards[subject] = wizard9x.Wizard(
                        subject=subject, directory=self.work, evidence_ocr=self.ocr,
                        media_prompt="Windows 98|Second Edition", wait_after_driver_ready=True)
                current = self.wizards[subject]
                owns = current.owns_subject(page.name, window.text)
                if owns:
                    selected = current
                    break
                unreadable |= owns is None
            if selected is None:
                if unreadable:
                    self.miss_wizard_98()
                    return False
                raise RigError("unrecognized 98 SE wizard device")
            self.selected_wizard = selected
        wizard = self.selected_wizard
        if page.name in ("restart", "restart-progress") and wizard is None:
            wizard = self.completed_wizard
        if wizard is None:
            return True
        options = {}
        if page.name == "restart":
            if self.tag == "restart":
                raise RigError("first-boot wizard requested another restart")
            options["restart_now"] = self.tag == "first"
        if page.name in ("search-choice", "me-search-choice"):
            options["manual_selected"] = wizard9x.radio_choice(window, page.name)
        if page.name == "updated-driver":
            options["updated_selected"] = wizard9x.radio_choice(window, page.name)
        if page.name == "search-locations":
            options["configure_search"] = lambda current, _: wizard9x.default_search(current)
        step = wizard.step(window, self.observe, self.press, **options)
        if step.status == "UNKNOWN":
            return False
        if step.status in ("FOREIGN", "STUCK", "NO-DRIVER", "INSTALL-ERROR"):
            raise RigError(f"98 SE wizard {step.status}: {step.page}")
        if step.restart_pending and step.page == "restart" and step.key == "ret":
            self.wizard = wizard9x.Step("FINISHED", step.page, step.key, restart_pending=step.restart_pending)
            self.completed_wizard = wizard
            record = {"stage": f"{self.tag}.readiness", "key": step.key, "answer": "Yes"}
            self.reading["wizard_restart"] = record
            if path := self.reading.get("_progress_log"):
                progress_line(path, "WIZARD", record)
        elif step.page == "restart" and step.key == "alt-n":
            self.wizard = wizard9x.Step("FINISHED")
            self.selected_wizard = wizard
            self.completed_wizard = None
        elif step.status == "FINISHED":
            self.wizard = wizard9x.Step("FINISHED")
            # The desktop may become visible briefly between Finish and
            # the restart modal. Carry only the successful completion.
            self.completed_wizard = wizard
        return True

    @property
    def wizard_restart_requested(self):
        return self.wizard.restart_pending and self.wizard.key == "ret"

    def act_on_dialog(self, frame, phase):
        window = self.observe(frame)
        if self.a.os == "98se":
            return (wizard9x.match(window) is not None if phase == "snap"
                    else self.wizard_98(window, phase))
        if window.title:
            self.xp_wizard(window, phase)
        return False

    def ready(self, phase, *, settling=False):
        quiet_since = unknown_since = None
        unknown_signature = None
        is_98 = self.a.os == "98se"
        name = "settled-desktop" if settling else "readiness"
        stage_name = f"{self.tag}.{name}"

        def screen_ready(_remaining):
            nonlocal quiet_since, unknown_since, unknown_signature
            frame = self.grab()
            if phase == "first" and self.wizard_restart_requested:
                window = self.observe(frame)
                page = wizard9x.match(window)
                if page is None or page.name not in ("restart", "restart-progress"):
                    return True
                self.wizard_98(window, phase)
                return False
            if self.desktop(frame):
                unknown_signature = None
                self.selected_wizard = None
                if quiet_since is None:
                    quiet_since = time.monotonic()
                return time.monotonic() - quiet_since >= 5
            quiet_since = None
            known = self.act_on_dialog(frame, phase) if is_98 or phase != "snap" else False
            if not is_98 or known:
                unknown_signature = None
                return False
            signature = unknown_98_signature(frame)
            now = time.monotonic()
            if signature != unknown_signature:
                unknown_signature, unknown_since = signature, now
            elif now - unknown_since >= UNKNOWN_98_READY_S:
                try:
                    row["unknown_frame"] = dialogs.capture_unknown(
                        self.observe(frame), self.work, ocr=self.ocr)[0]
                except OSError as error:
                    self.record_cleanup_error(error)
                raise RigError(f"{stage_name} unknown stable frame for {UNKNOWN_98_READY_S} s")
            return False

        timeout = INITIAL_98_READY_S if phase == "initial" and is_98 else READY_S
        with stage(self.reading, stage_name, timeout) as row:
            receipt = boot.wait_ready(self.proc, boot.qmp_status(self.qmp), screen_ready=screen_ready,
                                      timeout=timeout, interval=2)
            if phase == "first" and self.wizard_restart_requested and receipt.status in ("SCREEN", "EXITED"):
                row["outcome"] = "RESTART"
                return boot.Readiness("RESTART", receipt.elapsed_s)
            if receipt.status != "SCREEN":
                if self.proc.poll() is None:
                    try:
                        dialogs.capture_unknown(self.observe(), self.work, ocr=self.ocr)
                    except (OSError, EOFError, ValueError, q.QmpError, subprocess.SubprocessError) as error:
                        if "_progress_log" not in self.reading:
                            raise
                        self.record_cleanup_error(error)
                raise RigError(f"{self.tag} readiness {receipt.status}")
            q.write_png(self.work / f"ready-{self.tag}.png", self.grab())
        return receipt

    def focused_run_edit(self, expected_at=None):
        deadline = time.monotonic() + 2
        previous = None
        while True:
            frame = self.grab()
            current = run_edit(frame, self.a.os)
            if current is None or (expected_at is not None and current[0] != expected_at):
                raise RigError("Run dialog foreground changed")
            at, field, popup = current
            # A full-height highlight is evidence of edit focus even
            # during XP autocomplete, which may select a suffix.
            if run_edit_selected(field, self.a.os):
                return frame, at, field, popup
            if previous and at == previous[0]:
                plain = without_caret(previous[1], field)
                if plain is not None:
                    return frame, at, plain, popup
            if time.monotonic() >= deadline:
                raise RigError("Run Open edit focus could not be confirmed")
            previous = current
            time.sleep(0.14)

    def run_command(self, command):
        if self.a.os != "98se":
            return self.enter_run_command(command)
        before = self.last_frame
        try:
            self.enter_run_command(command)
        except RigError:
            if self.last_frame is not None and self.last_frame is not before:
                try:
                    q.write_png(self.work / f"run-foreground-{self.tag}.png", self.last_frame)
                except OSError as error:
                    self.record_cleanup_error(error)
            raise

    def enter_run_command(self, command):
        os_name = self.a.os
        expected = RUN_MASKS[os_name].get(command)
        if expected is None:
            raise RigError("Run command has no verified text mask")
        if os_name == "98se":
            for _ in range(2):
                window = dialogs.open_run(os_name, self.grab, self.press, desktop=self.desktop)
                if window is not None:
                    break
            else:
                raise RigError("Run dialog did not open after desktop readiness")
            _, at, _, _ = self.focused_run_edit(window.position)
        else:
            if not self.desktop(self.grab()):
                raise RigError("desktop confirmation lost before opening Run")
            window = dialogs.open_run(os_name, self.grab, self.press, desktop=self.desktop, timeout=2)
            if window is None:
                raise RigError("Run dialog did not open after desktop readiness")
            _, at, _, _ = self.focused_run_edit(window.position)

        # Use the same observation for edit focus and foreground verification.
        def send_focused(frame, send, value):
            if not dialogs.run_input(os_name, lambda: frame, send, value):
                raise RigError("Run dialog foreground changed")

        for key in ("end", "shift-home", "backspace"):
            frame, _, _, _ = self.focused_run_edit(at)
            send_focused(frame, self.press, key)
        _, _, field, popup = self.focused_run_edit(at)
        if popup or field.rgb != b"\xff" * len(field.rgb):
            raise RigError("Run Open edit could not be cleared")

        def type_char(char):
            q.send_text(self.qmp, char, self.layout)

        for char in command:
            frame, _, _, _ = self.focused_run_edit(at)
            send_focused(frame, type_char, char)
        frame, _, field, popup = self.focused_run_edit(at)
        if popup:
            send_focused(frame, self.press, "esc")
            _, _, field, popup = self.focused_run_edit(at)
        # A clipped edit or any different glyph sequence withholds Return.
        white = (255, 255, 255)
        if (popup or run_edit_selected(field, os_name)
                or any(field.px(x, y) != white for x in (0, field.w - 1) for y in range(field.h))
                or run_text_digest(field) != expected):
            q.write_png(self.work / f"run-edit-{self.tag}.png", field)
            raise RigError("Run Open edit did not contain the complete command")
        frame, _, current, popup = self.focused_run_edit(at)
        if popup or current.rgb != field.rgb:
            q.write_png(self.work / f"run-edit-{self.tag}.png", current)
            raise RigError("Run Open edit changed before submitting command")
        send_focused(frame, self.press, "ret")

    def run_medium(self, name):
        with stage(self.reading, f"{self.tag}.run-{name.lower()}"):
            self.run_command(MEDIA[self.a.os] + "\\" + name)

    def serial_until(self, end, seconds, *, wizard=False):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline and self.proc.poll() is None:
            lines = q.serial_lines(self.serial, prefix="")
            if any(re.fullmatch(end, line) for line in lines):
                return lines
            if wizard:
                self.act_on_dialog(self.grab(), "first")
            time.sleep(1)
        lines = q.serial_lines(self.serial, prefix="")
        if any(re.fullmatch(end, line) for line in lines):
            return lines
        raise RigError(f"{self.tag} missing serial receipt: {end}")

    def shutdown(self, *, shell=False, timeout=SHUTDOWN_S, cleanup=False, restart=False):
        name = f"{self.tag}.{'cleanup' if cleanup else 'shutdown'}"
        with stage(self.reading, name, timeout) as row:
            self.archive_end_frame()
            receipt = shutdown.shutdown(self.a.os, self.proc, self.event,
                                        run_command=self.run_command if shell else None,
                                        force=self.stop, timeout=timeout, restart=restart)
            row["outcome"] = receipt.status
            clean = shutdown.clean_restart if restart else shutdown.clean_guest
            expected = "GUEST-RESET" if restart else "GUEST-SHUTDOWN"
            if (not cleanup and timeout and "_progress_log" in self.reading
                    and (receipt.status != expected or not clean(receipt.exit_code, receipt.event))):
                self.reading.setdefault("failed_stage", name)
        receipts = self.reading.setdefault("guest_shutdowns", {}).setdefault(self.tag, {})
        primary = not cleanup and "shutdown" not in receipts
        label = "shutdown" if primary else f"cleanup-{len(receipts) - int('shutdown' in receipts) + 1}"
        path = self.work / f"shutdown-{self.tag}{'' if primary else '-' + label}.json"
        record = asdict(receipt)
        with path.open("x", encoding="ascii") as output:
            json.dump(record, output, sort_keys=True)
        receipts[label] = record
        return receipt



class Measurement:
    def __init__(self, os_name, tag):
        self.judge = judge.StallJudge(os_name, tag, archive=f"helper-{tag}.tsv")
        self.boot_marker = "E0 BOOT " + PROFILES[os_name][-1]
        self.booted = self.worker_end = self.ended = False
        self.error = None

    def handle(self, _at, line):
        if line == self.boot_marker:
            if self.booted:
                self.error = "helper boot repeated"
            self.booted = True
        elif line == "E0 SD SHAKE END":
            self.worker_end = self.booted
        elif line == "E0 POWEROFF":
            self.ended = self.worker_end
        elif line.startswith(("E0 SD HELPER worker ", "E0 NOTE exitwindows failed")):
            self.error = line

    def active(self):
        return not (self.ended or self.error)

    def advance(self, reader):
        rows, cutoff = reader.drain()
        selected = []
        for at, line in rows:
            if line == self.boot_marker or self.booted or selected:
                selected.append((at, line))
        state = self.judge.advance(selected, cutoff, lambda: ("shakedown", 1), self.handle, active=self.active)
        if self.ended:
            for _, line in selected:
                if line.startswith("E0 NOTE exitwindows failed"):
                    self.error = line
        return state

    def verdict(self):
        measured = "RIG" if self.error else "PASS" if self.ended else "INCOMPLETE"
        return self.judge.verdict(measured)


def measure(guest, reading):
    measurement = Measurement(guest.a.os, guest.tag)
    reading["judge"] = measurement.judge
    reader = judge.helper_reader(guest.serial, guest.debug, guest.work / measurement.judge.archive,
                                 transport=PROFILES[guest.a.os][-2])
    reader.start()
    try:
        guest.run_medium("E0HELP.EXE")
        with stage(reading, f"{guest.tag}.measurement", MEASUREMENT_S) as row:
            deadline = time.monotonic() + MEASUREMENT_S
            while measurement.active() and time.monotonic() < deadline:
                if measurement.advance(reader) == "TERMINAL" or guest.proc.poll() is not None:
                    break
                time.sleep(0.15)
            else:
                if measurement.active():
                    row["outcome"] = "TIMEOUT"
        # Only a guest-initiated shutdown is counted for the measurement.
        stop = guest.shutdown() if measurement.ended else guest.shutdown(timeout=0)
        reading["shutdown"] = asdict(stop)
        if guest.proc.poll() is None:
            raise RigError("guest exit could not be confirmed before final helper scan")
    finally:
        pending_error = sys.exc_info()[0] is not None
        try:
            try:
                if guest.proc.poll() is None:
                    guest.shutdown(timeout=0, cleanup=True)
            finally:
                # close() joins a final scan; drain() remains valid afterward.
                reader.close()
                measurement.advance(reader)
        except Exception as error:
            if not pending_error:
                raise
            guest.record_cleanup_error(error)
    reading["measurement"] = measurement.judge.measurement(measurement.verdict())
    reading["heartbeat"] = {
        "transport": PROFILES[guest.a.os][-2], "warnings": measurement.judge.warnings,
        "max_guest_gap_s": measurement.judge.max_guest_s, "max_host_gap_s": measurement.judge.max_host_s}
    reading["verdict"] = measurement.verdict()
    if reading["verdict"] == "PASS" and (stop.status != "GUEST-SHUTDOWN"
                                        or not shutdown.clean_guest(stop.exit_code, stop.event)):
        reading["verdict"] = "RIG"
        reading["reason"] = "measurement lacked a clean guest shutdown"
    if measurement.error:
        reading["reason"] = measurement.error
    if "_progress_log" in reading and reading["verdict"] != "PASS":
        reading.setdefault("failed_stage", f"{guest.tag}.measurement")
    return stop


def require_clean(receipt):
    if receipt.status != "GUEST-SHUTDOWN" or not shutdown.clean_guest(receipt.exit_code, receipt.event):
        raise RigError("guest did not leave a clean shutdown receipt")


def read_binding(guest, reading, verified):
    guest.run_medium("PROBE.BAT")
    with stage(reading, f"{guest.tag}.binding", BINDING_S):
        lines = guest.serial_until(r"SHAKE PROBE END", BINDING_S)
        reading["volumes"] = probe_receipt(lines)
        reading["driver_shas"] = verified["driver_shas"]
    guest.ready("snap", settling=True)


def cold_build(args, medium, disk, reading, verified):
    with Guest(args, medium, disk, "install", reading) as guest:
        guest.ready("initial")
        guest.run_medium("INSTALL.BAT")
        with stage(reading, "install.installer-receipt", INSTALL_S):
            lines = guest.serial_until(INSTALL_END, INSTALL_S, wizard=True)
            code, changed = install_receipt(lines)
            reading["package_installer"] = {"exit_code": code, "clean_before_and_changed_log": changed}
            if code not in (0, 3) or not changed:
                reading["install"] = asdict(gate.install_gate(code, 0))
                raise RigError("package installer did not report a fresh install or required restart")
        guest.ready("first", settling=True)
        stopped = guest.shutdown(shell=True)
        reading["installer_shutdown"] = asdict(stopped)
        require_clean(stopped)

    wizard_receipt = wizard9x.Step("FINISHED") if guest.wizard.restart_pending else guest.wizard
    for tag in ("first", "restart"):
        with Guest(args, medium, disk, tag, reading) as guest:
            readiness = guest.ready("first")
            if readiness.status == "RESTART":
                stop = guest.shutdown(restart=True)
                if stop.status != "GUEST-RESET" or not shutdown.clean_restart(stop.exit_code, stop.event):
                    raise RigError("wizard restart lacked a clean guest reset receipt")
                wizard_receipt = wizard9x.Step("FINISHED")
                continue
            if guest.wizard.status != "NOT-REQUIRED":
                wizard_receipt = wizard9x.Step("FINISHED") if guest.wizard.restart_pending else guest.wizard
            if guest.wizard.restart_pending:
                if tag == "restart":
                    raise RigError("first-boot wizard requested another restart")
                stop = guest.shutdown(shell=True)
                require_clean(stop)
                wizard_receipt = wizard9x.Step("FINISHED")
                continue
            read_binding(guest, reading, verified)
            decision = completed_install(code, changed, power_cycle=True, binding=True)
            reading["install"] = asdict(decision)
            if decision.verdict:
                raise RigError(decision.reason)
            reading["readiness"] = asdict(readiness)
            reading["wizard"] = asdict(wizard_receipt)
            stop = measure(guest, reading)
            if reading["verdict"] != "PASS":
                raise RigError(reading.get("reason", "cold liveness or shutdown did not pass"))
            return snapbase.BuildResult(readiness, decision, wizard_receipt, stop)
    raise RigError("cold first boot did not converge")


def snapshot_receipt(path, verified):
    cold = result.read_result(path)
    if (cold["verdict"] != "PASS" or cold.get("mode") != "cold"
            or cold["package_sha"] != verified["package_sha"] or cold["driver_shas"] != verified["driver_shas"]):
        raise RigError("snap requires the matching passing cold result")
    return cold


def base_identity(manifest):
    return {"key": pins.check_hash(manifest["key_sha256"]),
            "sha256": pins.check_hash(manifest["image_sha256"])}


def check_cold_base(cold, identity):
    base = cold.get("base")
    if (not isinstance(base, dict) or base.get("cache") != "built"
            or any(base.get(name) != digest for name, digest in identity.items())):
        raise RigError("cached backing does not match the passing cold receipt")


def run(args, run_pins=None):
    args.work.mkdir(parents=True)
    started = time.monotonic()
    reading = {"schema_version": result.VERSION, "os": args.os, "mode": args.mode,
               "verdict": "RIG", "evidence": [], "stall_episodes": [],
               "package_sha": None, "driver_shas": {}}
    if args.os == "98se":
        reading.update(stages=[], end_frame=None, _progress_log=args.work / "progress.log")
    medium = args.work / "medium"
    try:
        with stage(reading, "prepare-inputs"):
            verified, helper_sha, inf_sha, probe_sha = prepare_medium(args, run_pins, medium, reading=reading)
            reading["helper_sha256"] = helper_sha
            key = build_inputs(args, verified, helper_sha, inf_sha, probe_sha)
            cache = snapbase.SnapshotCache(args.cache, os_image=args.base, qemu_img=args.qemu_img)
        if args.mode == "cold":
            def build(disk):
                return cold_build(args, medium, disk, reading, verified)

            with stage(reading, "cold-cache-build"):
                _, manifest = cache.ensure_base(key, build, full_path=False, full_verify=True, with_manifest=True)
                if reading["verdict"] != "PASS":
                    raise RigError("this cold leg did not build the cache entry because it already exists")
                reading["base"] = dict(base_identity(manifest), cache="built")
        else:
            with stage(reading, "snap-cache-open"):
                cold = snapshot_receipt(args.cold_result, verified)
                if cold["os"] != args.os:
                    raise RigError("snapshot cold receipt is for a different OS")
                base, manifest = cache.ensure_base(key, cache_miss, full_path=False,
                                                   full_verify=True, with_manifest=True)
                identity = base_identity(manifest)
                check_cold_base(cold, identity)
                reading["base"] = dict(identity, cache="hit")
                reading["cold_wall_seconds"] = cold["wall_seconds"]
                reading["install"] = cold["install"]
                reading["package_installer"] = cold["package_installer"]
                disk = cache.make_leg_overlay(base, cache.legs / args.work.name, full_verify=True)
            try:
                with Guest(args, medium, disk, "snap", reading) as guest:
                    reading["readiness"] = asdict(guest.ready("snap"))
                    read_binding(guest, reading, verified)
                    measure(guest, reading)
            finally:
                pending_error = sys.exc_info()[0] is not None
                try:
                    disk.unlink(missing_ok=True)
                except OSError as error:
                    reading.setdefault("cleanup_errors", []).append(
                        {"phase": "snap", "reason": str(error)})
                    if not pending_error and reading["verdict"] == "PASS":
                        raise
    except INPUT_ERRORS as error:
        if reading["verdict"] not in ("FAIL", "INCOMPLETE"):
            reading.update(verdict="RIG", reason=str(error))
        elif "reason" not in reading:
            reading["reason"] = str(error)
        elif reading["reason"] != str(error):
            reading["run_error"] = str(error)
    shutil.rmtree(medium, ignore_errors=True)
    measurement = reading.pop("judge", None)
    if measurement:
        reading["stall_episodes"] = measurement.episodes
    reading["wall_seconds"] = round(time.monotonic() - started, 3)
    reading["evidence"] = sorted(path.relative_to(args.work).as_posix()
                                 for path in args.work.rglob("*")
                                 if path.is_file() and medium not in path.parents
                                 and path.suffix != ".ppm")
    receipt = args.work / "result.json"
    progress = reading.pop("_progress_log", None)
    published = False
    try:
        result.write_result(receipt, reading, judge=measurement)
        published = True
    except (OSError, TypeError, ValueError) as error:
        reading["publish_error"] = str(error)
        if reading["verdict"] == "PASS":
            reading.update(verdict="RIG", reason=str(error))
        reading.setdefault("failed_stage", "publish-result")
        print(f'{reading["verdict"]}: {reading.get("reason")}; '
              f'could not publish {receipt}: {error}', file=sys.stderr, flush=True)
    if progress is not None:
        end = {"verdict": reading["verdict"], "stage": reading.get("failed_stage"),
               "elapsed_s": reading["wall_seconds"], "reason": reading.get("reason"),
               "frame": reading["end_frame"]}
        if not published:
            end["publish_error"] = reading["publish_error"]
        try:
            progress_line(progress, "END", end)
        except OSError as error:
            print(f"could not append {progress}: {error}", file=sys.stderr, flush=True)
    if published:
        print(f'{reading["verdict"]} {receipt} ({reading["wall_seconds"]} s)', flush=True)
    return 0 if published and reading["verdict"] == "PASS" else 4


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--os", choices=PROFILES, required=True)
    parser.add_argument("--mode", choices=("cold", "snap"), required=True)
    parser.add_argument("--port", type=int, required=True)
    for name in ("base", "package", "probe", "helper", "ocr", "qemu", "qemu-img", "bios", "cache", "work", "pins"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--place", help="placement of this leg, as named in placement.json")
    parser.add_argument("--cdrom", type=Path)
    parser.add_argument("--cold-result", type=Path)
    parser.add_argument("--check-inputs", action="store_true")
    args = parser.parse_args(argv)
    placement = args.place or ("remote-tcg" if args.os == "98se" else "local")
    try:
        args.accel = q.placement_accel(placement, args.os, f"{args.os}-{args.mode}")
    except ValueError as error:
        parser.error(str(error))
    if not 5900 <= args.port <= 65516:
        parser.error("port block is out of range")
    if (args.os == "98se") != bool(args.cdrom) or (args.mode == "snap") != bool(args.cold_result):
        parser.error("98 SE needs its CD and snap needs the matching cold receipt path")
    if not args.check_inputs:
        wanted = {"GUESTQ_OWNER": "rigcore", "GUESTQ_PORTBASE": str(args.port),
                  "GUESTQ_MACHINE": QUEUE_MACHINE.get(placement, placement),
                  "GUESTQ_ID": args.work.name}
        if any(os.environ.get(name) != value for name, value in wanted.items()):
            parser.error("launch through the corresponding queue job")
    # q.start_qemu accepts an environment override for other callers.
    # This cache key binds one accelerator, so disable that override here.
    os.environ.pop(q.ACCEL_VAR, None)
    if args.check_inputs:
        try:
            with TemporaryDirectory() as temporary:
                verified, helper_sha, inf_sha, probe_sha = prepare_medium(args, None, Path(temporary) / "medium")
                key = build_inputs(args, verified, helper_sha, inf_sha, probe_sha)
                cache = snapbase.SnapshotCache(args.cache, os_image=args.base, qemu_img=args.qemu_img)
                print(json.dumps({"cache_key": snapbase.cache_key(cache.bind_inputs(key)),
                                  "os": args.os, "mode": args.mode, "pins": verified,
                                  "placement": placement, "accelerator": args.accel,
                                  "base_sha256": key["os_image_sha256"], "helper_sha256": helper_sha},
                                 sort_keys=True))
        except INPUT_ERRORS as error:
            parser.error(str(error))
        return 0
    return run(args)


if __name__ == "__main__":
    sys.exit(main())
