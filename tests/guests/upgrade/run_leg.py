"""Run one previous-release upgrade in a private guestq overlay."""
import argparse
from collections import deque
from concurrent.futures import Future, TimeoutError as FutureTimeoutError
from contextlib import ExitStack
from functools import partial
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import socket
import string
import struct
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
GUESTS = HERE.parent / "guests" if (HERE.parent / "guests").is_dir() else HERE.parent
sys.path[:0] = [str(GUESTS), str(GUESTS / "rdcu-nt"), str(GUESTS / "bases"),
                str(HERE / "guest")]
from baseimg import Fat
import qemuguest as q
import run_e0
import run_rdcu
import acmemu
import mididev
import pad_gip
import pad_xusb

from judge import (PICO_INF_DIR, PICO_INF_NAME, assess, driver_hashes, exit_for, flake_proved,
                   guest_shutdown, judge_leg, serial)
from package_input import Package, archive_matches, certificate_thumbprint, file_sha, package_problem
from profiles import (HOSTED_SERIAL_UPGRADES, INSTALL_FOLDER, NEW_MODEL, NEW_MODEL_FLAG,
                      SERIAL_UPGRADES, WIN9X_GUESTS,
                      disks, drivers, new_model_enabled, previous_bindings, previous_bind_command,
                      previous_route, serial_port_image, setup_options, xp_serial_split)
from qmp_events import shutdown_event, watch_shutdown
from wizard import XPWatcher

BOOT_WAIT = dict.fromkeys(WIN9X_GUESTS, 1100) | {"xp": 420, "764": 500, "1064": 600}
PORTS = {"serial": 4, "cdc": 4, "midi": 5, "gamepad": 6, "serial-new": 7}
FD_CERT = "USBDRV\\rdc-usb-function-drivers.cer"
HOST_CERT = "nt-x64\\rdcutest.cer"
BIOS_HANDOFF = b"Booting from 0000:7c00"
NINE_ATTACH_DELAY = 10
PROBE_PROTOCOL = "probe 2"
UAS_QOM_PATH = "/machine/peripheral/uas"
UAS_TRACE_EVENTS = ("usb_port_attach", "usb_port_detach", "usb_xhci_port_reset", "usb_xhci_port_notify",
                    "usb_xhci_slot_address", "usb_xhci_slot_configure", "usb_uas_command")


def check_probe(log, marker):
    ack = "UPG " + PROBE_PROTOCOL
    begin = f"UPG begin {marker}"
    if begin in log and ack in log and log.index(ack) < log.index(begin):
        return True
    if any(line in ("UPG recipe stopped", "UPG unsupported recipe protocol")
           or line.startswith("UPG begin ") or (line.startswith("UPG probe ") and line != ack)
           for line in log):
        raise RuntimeError("startup probe does not acknowledge the recipe protocol")
    return False


def keyboard_finished(log):
    return any(line in log for line in ("UPG keyboard-focus-lost", "UPG keyboard-probe-read",
                                        "UPG keyboard-window unavailable"))


def keyboard_target(log, index, screen):
    if not screen or "UPG keyboard-window RDC upgrade keyboard" not in log or keyboard_finished(log):
        return False
    pattern = rf"UPG key-ready {index} (-?\d+) (-?\d+)"
    points = [m.groups() for line in log if (m := re.fullmatch(pattern, line))]
    if len(points) != 1:
        return False
    x, y = map(int, points[0])
    if x < 0 or y < 0 or x + 88 > screen.w or y + 32 > screen.h:
        return False
    return all(screen.px(x + 16 + 16 * band, y + dy) == ((255 if band % 2 else 0),) * 3
               for dy in (12, 20, 28) for band in range(5))


def fixture_phase_ended(root, phase, marker):
    lines = q.serial_lines(root / f"serial-{phase}.log", "UPG ")
    try:
        if not check_probe(lines, marker):
            return False
    except RuntimeError:
        return False
    phase_lines = lines[lines.index(f"UPG begin {marker}") + 1:]
    return (f"UPG done {marker}" in phase_lines
            or "UPG shutdown request SHExitWindowsEx 5" in phase_lines
            or "UPG shutdown request ExitWindowsEx 5" in phase_lines)


def boot_budget(guest, recipe):
    return BOOT_WAIT[guest] + sum(
        int(line.split()[1]) if line.startswith("sleep ") else
        425 if line.startswith("exec ") else 65 if line.startswith("disk ") else
        120 if line.startswith(("bind ", "manual-bind ")) else
        int(line.split()[2]) + 20 if line.startswith("install-idle ") else 20
        for line in recipe)


def probe_recipe(lines):
    # The native probe reads complete lines into line[2048] and formats
    # selected operands into message[100] and MAX_PATH buffers.
    for line in lines:
        verb, _, args = line.partition(" ")
        first = args.partition(" ")[0]
        if (not line.isascii() or len(line) > 2045 or any(char in line for char in "\r\n\0")
                or (verb in ("bind", "manual-bind") and len(f"previous bind {first} 4294967295") >= 100)
                or (verb == "exec" and len(f"exit {first} 4294967295") >= 100)
                or (verb == "cwd" and len(args) + 3 >= 260)
                or (verb in ("save", "media-path") and len(first) + 3 >= 260)
                or (verb == "disk" and len(first) + len(".TAG") >= 24)
                or (verb in ("say", "off") and len(args) + 7 >= 256)):
            raise ValueError(f"probe recipe command exceeds its input bounds: {verb}")
    return ("\r\n".join(lines) + "\r\n").encode("ascii")


BS = chr(92)
# Windows XP can open the Found New Hardware wizard for each serial port
# after Setup has exited. Do not switch off or read the devices during it.
XP_INSTALL_IDLE = "install-idle 45 300"


def nt_pending(tag):
    """Recipe lines that keep what NT has queued for the next start (PendingFileRenameOperations)."""
    key = r"HKEY_LOCAL_MACHINE\System\CurrentControlSet\Control\Session Manager"
    path = rf"C:\{tag}PFRO.REG"
    return [f'exec {tag}PFRO.TXT regedit /e {path} "{key}"', f"save {tag}PFRO.REG {path}"]


class Redirect(pad_xusb.Pad):
    def __init__(self, port, trace, model):
        self.model = model
        super().__init__(port, trace)

    def session(self, conn, log):
        conn.settimeout(None)
        try:
            self.model(conn, log).run()
        except EOFError:
            pass
        except ConnectionResetError as exc:
            if not (getattr(exc, "fixture_idle", False) and self.orderly_end and self.orderly_end()):
                raise


def fat_files(path, pattern):
    """Read the fixture's root without mounting a guest filesystem on the host."""
    with path.open("rb") as stream:
        fat = Fat(stream)
        if not 4085 <= fat.nclus < 65525 or fat.fat32:
            raise ValueError(f"unexpected FAT16 geometry in {path.name}")
        stream.seek(fat.rooto)
        root = stream.read(fat.nroot * 32)
        for index in range(0, len(root), 32):
            item = root[index:index + 32]
            if not item[0]:
                break
            if item[0] == 0xe5 or item[11] & 0x18:
                continue
            name = item[:8].decode("ascii", "replace").rstrip()
            ext = item[8:11].decode("ascii", "replace").rstrip()
            name += "." + ext if ext else ""
            if not pattern.fullmatch(name):
                continue
            cluster, size = struct.unpack_from("<HI", item, 26)
            chain = fat.chain(cluster)
            if (size > 16 << 20 or len(chain) != len(set(chain)) or
                    any(c >= fat.nclus + 2 for c in chain) or len(chain) * fat.bpc < size):
                raise ValueError(f"invalid FAT chain for {name}")
            yield name, fat.read_chain(cluster)[:size]


def make_disk(qimg, work, role, marker, signature):
    source = work / (role + "-source")
    source.mkdir()
    (source / marker).write_bytes(b"RDC upgrade fixture\r\n")
    path = work / (role + ".img")
    subprocess.run([qimg, "convert", "-f", "vvfat", "-O", "raw",
                    "fat:16:" + str(source), str(path)], check=True, capture_output=True)
    # vvfat gives every disk the same signature, including the setup IDE
    # medium. Distinct signatures keep the writable volumes online on NT.
    with path.open("r+b") as stream:
        stream.seek(440)
        stream.write(struct.pack("<I", signature))
    return path


def tool_path(site, key):
    return Path(site["tools"][key]).resolve(strict=True)


def checked_receipt(seed, base, probe, guest):
    receipt = json.loads(seed.with_suffix(".json").read_text(encoding="ascii"))
    if receipt.get("guest") != guest:
        raise ValueError("startup seed is for a different guest")
    for key, path in (("seed", seed), ("base", base), ("probe", probe)):
        if receipt.get(key + "_sha256") != file_sha(path):
            raise ValueError(f"startup seed receipt differs from {key}")
    return receipt


class Reading:
    def __init__(self, args, leg, site, result, accel=None):
        self.a, self.leg, self.site, self.result = args, leg, site, result
        self.work, self.guest = args.work, leg["os"]
        self.nine, self.wide = self.guest in WIN9X_GUESTS, self.guest in ("764", "1064")
        self.hosted = leg["id"] in HOSTED_SERIAL_UPGRADES
        self.family = "95" if self.hosted else "98-me" if self.nine else "nt-x64" if self.wide else "nt-x86"
        self.cd_source = "WIN9X" if self.guest == "me" else "WIN98"
        if self.hosted:
            self.profile = dict(run_e0.PROFILES["98se"],
                                hw=["-machine", "pc,acpi=off", "-cpu", "pentium", "-m", "64"])
        elif self.guest == "98fe":
            self.profile = dict(run_e0.PROFILES["98se"],
                                hw=["-machine", "pc,acpi=off", "-cpu", "pentium3", "-m", "256",
                                    # NDIS stops the start on a faster guest clock.
                                    "-icount", "shift=1"])
        else:
            self.profile = (run_e0 if self.nine else run_rdcu).PROFILES[self.guest]
        self.qemu = site["qemu"]
        if self.guest == "1064":
            model = site.get("qemu_storejet")
            if not model:
                raise ValueError("site.json requires qemu_storejet for Windows 10 UASPStor")
            self.qemu = str(Path(model).resolve(strict=True))
            self.firmware = Path(self.qemu).with_name("pc-bios").resolve(strict=True)
        self.qimg = str(Path(self.qemu).with_name("qemu-img.exe"))
        self.port = args.port
        self.logs = self.work / "logs"
        self.logs.mkdir()
        self.media = self.work / "media"
        self.media.mkdir()
        self.volumes = {}
        self.last_input = None
        self.scratch_files = []
        self.token = "".join(secrets.choice(string.ascii_lowercase) for _ in range(12))
        self.session = secrets.token_hex(8)
        self.acceleration = accel or q.placement_accel(leg["machine"], self.guest, leg["id"], site)

    def prepare(self):
        bases = Path(self.site["bases"])
        self.cd = None
        if self.nine and not self.hosted:
            isos = self.site.get("isos")
            iso = isos.get(self.guest) if isinstance(isos, dict) else None
            if not isinstance(iso, str) or not iso.strip():
                raise ValueError(f"site.json requires isos.{self.guest}")
            self.cd = (bases / iso).resolve(strict=True)
        self.base = (bases / self.leg["bases"][0]).resolve(strict=True)
        seed = tool_path(self.site, "upgrade-seed-" + self.guest) / "startup.qcow2"
        probe = tool_path(self.site, "upgrade-probe-" + ("amd64" if self.wide else "x86"))
        self.result["startup"] = checked_receipt(seed, self.base, probe, self.guest)
        self.overlay = self.work / "system.qcow2"
        self.scratch_files.append(self.overlay)
        shutil.copyfile(seed, self.overlay)
        base_format = "raw" if self.base.suffix.lower() == ".img" else "qcow2"
        subprocess.run([self.qimg, "rebase", "-u", "-f", "qcow2", "-F", base_format,
                        "-b", str(self.base), str(self.overlay)], check=True)
        for index, (role, marker) in enumerate([("evidence", "UPGOUT.TAG")] + [
                (r, r.upper() + ".TAG") for r in disks(self.leg["id"])]):
            self.volumes[role] = make_disk(self.qimg, self.work, role, marker, 0x52444340 + index)
            self.scratch_files.append(self.volumes[role])
        challenge = secrets.token_bytes(65536)
        (self.work / "challenge.bin").write_bytes(challenge)
        (self.media / "RAND.BIN").write_bytes(challenge)
        if self.nine and self.cd:
            # Windows 98 SE keeps its install source in SourcePath; the unattended device install of a
            # class not yet installed (Ports, HID) reads its Windows files from there. The bind boot sets
            # it to the CD the rig already answers Insert Disk from.
            (self.media / "SRC.REG").write_bytes(
                ("REGEDIT4" + chr(13) + chr(10) + chr(13) + chr(10) +
                 "[HKEY_LOCAL_MACHINE" + chr(92) + "Software" + chr(92) + "Microsoft" + chr(92) + "Windows" + chr(92) +
                 "CurrentVersion" + chr(92) + "Setup]" + chr(13) + chr(10) +
                 '"SourcePath"="F:' + chr(92) + chr(92) + self.cd_source + chr(92) + chr(92) + '"' + chr(13) + chr(10)).encode("ascii"))
        with Package(self.work / "previous.zip") as package:
            rows = previous_bindings(self.leg["id"], package)
        if self.nine and self.cd:
            for number, row in enumerate(rows):
                if row.role in ("serial", "gamepad"):
                    folder = "D:" + chr(92) + "PREV" + chr(92) + row.inf.replace("/", chr(92)).rpartition(chr(92))[0]
                    (self.media / f"SRC{number}.REG").write_bytes(
                        ("REGEDIT4" + chr(13) + chr(10) + chr(13) + chr(10) +
                         "[HKEY_LOCAL_MACHINE" + chr(92) + "Software" + chr(92) + "Microsoft" + chr(92) + "Windows" + chr(92) +
                         "CurrentVersion" + chr(92) + "Setup]" + chr(13) + chr(10) +
                         '"SourcePath"="' + folder.replace(chr(92), chr(92) * 2) + chr(92) * 2 + '"' + chr(13) + chr(10)).encode("ascii"))
        (self.work / "keyboard.txt").write_text(self.token + "\n", encoding="ascii")
        for name, label in (("previous", "PREV"), ("candidate", "CAND")):
            with Package(self.work / (name + ".zip")) as package:
                package.extract(self.media / label)
        if self.nine and (self.a.inputs / "wizard-control.flag").is_file():
            merged = self.media / "W"
            merged.mkdir()
            for row in rows:
                if row.role in ("serial", "gamepad"):
                    folder = (self.media / "PREV").joinpath(*row.inf.split("/")[:-1])
                    for source in folder.iterdir():
                        if source.is_file():
                            shutil.copyfile(source, merged / source.name)

    def qemu_args(self, phase, controller, fixtures):
        hw = self.profile["hw"]
        if self.nine:
            hw = hw + ["-smp", "1"]
        if self.guest == "1064":
            # The restage reading uses the IDE i440FX profile.
            hw = ["-machine", "pc", "-cpu", "qemu64", "-smp", "2", "-m", "4096",
                  "-rtc", "base=localtime"]
        args = hw + ["-name", "rdcu-upgrade-" + self.leg["id"], "-nic", "none",
                     "-vga", "none", "-device", self.profile["vga"] + ",id=rvga,addr=0x2",
                     "-display", "none", "-vnc", f"127.0.0.1:{self.port + 1 - 5900}",
                     "-qmp", f"tcp:127.0.0.1:{self.port},server=on,wait=off",
                     "-monitor", "none", "-parallel", "none",
                     "-serial", "file:" + str(self.work / f"serial-{phase}.log"),
                     "-action", "reboot=shutdown", "-boot", "order=c,strict=on"]
        if self.nine:
            args += ["-qmp", f"tcp:127.0.0.1:{self.port + 2},server=on,wait=off"]
        for name, bus, prop in (
            ("system", "ide.0,unit=0", f"format=qcow2,file={self.overlay}"),
            ("medium", "ide.0,unit=1", f"format=raw,snapshot=on,file=fat:16:{self.media}"),
            ("evidence", "ide.1,unit=0", f"format=raw,file={self.volumes['evidence']}"),
        ):
            args += ["-drive", f"if=none,id={name},{prop}", "-device", f"ide-hd,drive={name},bus={bus}"]
        if self.cd:
            args += ["-drive", f"if=none,id=cd,media=cdrom,readonly=on,file={self.cd}",
                     "-device", "ide-cd,drive=cd,bus=ide.1,unit=1"]
        if self.guest == "1064":
            args += ["-L", str(self.firmware)]
        if not controller:
            return args
        ports = {"98se": (8, 4), "1064": (4, 4)}
        p2, p3 = ports.get(self.guest, (8, 8))
        args += ["-device", f"qemu-xhci,id=xh,p2={p2},p3={p3}"]
        if self.nine:
            args += ["-chardev", f"file,id=bios,path={self.bios_log(phase)}",
                     "-device", "isa-debugcon,iobase=0x402,chardev=bios"]
        if "bot" in self.volumes:
            args += ["-drive", f"if=none,id=bot,format=raw,file={self.volumes['bot']}"]
        if "uas" in self.volumes:
            path = self.volumes["uas"]
            if self.guest == "1064" or self.nine:
                # Keep the 9x backing node alive while its SCSI device is removed.
                block = {"driver": "raw", "node-name": "uasdisk",
                         "file": {"driver": "file", "filename": str(path)}}
                args += ["-blockdev", json.dumps(block)]
            else:
                args += ["-drive", f"if=none,id=uasdisk,format=raw,file={path}"]
            trace = "usb_uas_command"
            if self.nine:
                events = self.work / "uas-trace-events.txt"
                if "," in str(events):
                    raise ValueError("comma in QEMU UAS trace path")
                events.write_text("\n".join(UAS_TRACE_EVENTS) + "\n", encoding="ascii")
                trace = "events=" + str(events)
            args += ["-trace", trace, "-D", str(self.work / (phase + "-uas.log"))]
        for role in fixtures:
            if role == "serial" and self.guest == "xp":
                args += ["-chardev", "null,id=serial"]
                continue
            index = PORTS[role]
            args += ["-chardev", f"socket,id={role},host=127.0.0.1,port={self.port + index}"]
        if not self.nine:
            for spec in self.usb_devices(fixtures):
                args += ["-device", ",".join([spec["driver"], *(
                    f"{key}={value}" for key, value in spec.items() if key != "driver")])]
        return args

    def bios_log(self, phase):
        return self.work / f"{phase}-bios.log"

    def usb_devices(self, fixtures):
        devices = [dict(driver="usb-kbd", id="kbd", display="rvga", bus="xh.0", port="1")]
        if "bot" in self.volumes:
            devices.append(dict(driver="usb-storage", id="botdev", drive="bot", bus="xh.0",
                                port="2", removable="on", serial="RDCUPGBOT"))
        if "uas" in self.volumes:
            if self.guest == "1064":
                devices.append(dict(driver="usb-uas-storejet", id="uas", bus="xh.0", port="3",
                                    drive="uasdisk", serial="RDCUPGUAS"))
            else:
                devices.extend(self.uas_devices())
        for role in fixtures:
            if role == "serial" and self.guest == "xp":
                devices.append(dict(driver="usb-serial", id="serialdev", chardev="serial",
                                    bus="xh.0", port="8", **{"always-plugged": "on"}))
                continue
            devices.append(dict(driver="usb-redir", id=role + "dev", chardev=role, bus="xh.0",
                                port=str(PORTS[role])))
        return devices

    def uas_devices(self):
        lun = {"driver": "scsi-hd", "bus": "uas.0", "drive": "uasdisk",
               "scsi-id": 0, "lun": 0, "serial": "RDCUPGUAS"}
        if self.nine:
            lun["id"] = "uas-lun"
        return [dict(driver="usb-uas", id="uas", bus="xh.0", port="3", serial="RDCUPGUAS"), lun]

    def uas_receipt(self, phase, event, **fields):
        with (self.work / f"{phase}-uas-qmp.jsonl").open("a", encoding="ascii") as out:
            out.write(json.dumps(dict(event=event, **fields)) + "\n")

    def uas_attached(self):
        return q.qmp(self.port, "qom-get", {"path": UAS_QOM_PATH, "property": "attached"}, timeout=5)

    def uas_readback(self, phase, event, **fields):
        try:
            fields["attached"] = self.uas_attached()
        except (OSError, ValueError, q.QmpError) as exc:
            fields["attached"] = {"error": str(exc)}
        for command in ("info usb", "info qtree"):
            try:
                fields[command] = q.hmp(self.port, command, timeout=5)
            except (OSError, ValueError, q.QmpError) as exc:
                fields[command] = {"error": str(exc)}
        self.uas_receipt(phase, event, **fields)

    def reattach_uas(self, phase):
        self.uas_receipt(phase, "reattach-requested")
        try:
            for device in reversed(self.uas_devices()):
                ident = device["id"]
                q.qmp(self.port, "device_del", {"id": ident}, timeout=5)
                deadline = time.monotonic() + 5
                while True:
                    entries = q.qmp(self.port, "qom-list", {"path": "/machine/peripheral"}, timeout=5)
                    if not any(entry["name"] == ident for entry in entries):
                        break
                    if time.monotonic() >= deadline:
                        raise q.QmpError(f"device {ident} still present after device_del")
                    time.sleep(0.2)
            for spec in self.uas_devices():
                q.qmp(self.port, "device_add", spec, timeout=5)
            # A hot-added UAS adapter can claim a port without connecting
            # electrically. Connect it only once its LUN is in place.
            if self.uas_attached() is False:
                q.qmp(self.port, "qom-set", {"path": UAS_QOM_PATH, "property": "attached",
                                             "value": True}, timeout=5)
            if self.uas_attached() is not True:
                raise q.QmpError("UAS fixture is not electrically attached")
        except (OSError, ValueError, q.QmpError) as exc:
            self.uas_receipt(phase, "reattach-failed", error=str(exc))
        else:
            self.uas_receipt(phase, "reattach-complete")
        self.uas_readback(phase, "after-reattach")

    def observe_uas(self, phase, log):
        """Receipt one observation so the recipe can collect guest proof."""
        states = [line.removeprefix("UPG uas-state ") for line in log
                  if line.startswith("UPG uas-state ")]
        if not states:
            return False
        if len(states) == 1 and states[0] in ("parent-present", "parent-absent"):
            state = states[0]
            self.uas_readback(phase, "controller-started", parent=state)
            if state == "parent-absent":
                self.reattach_uas(phase)
        else:
            self.uas_receipt(phase, "state-unread", probe=states)
        # Consumed even on an unread state or failed reattach. The
        # baseline still has to prove the live bindings and disk I/O.
        return True

    def uas_recipe(self, phase, recipe):
        # Sample after the existing startup grace, before the disk wait.
        # The first Setup can leave its controller pending a cold boot.
        if not recipe:
            raise ValueError(f"{phase}: empty UAS recipe")
        if phase == "previous":
            return [*recipe, "uas-state read", "sleep 15"]
        return [recipe[0], "uas-state wait", *recipe[1:]]

    def attach_after_handoff(self, phase, started, fixtures):
        # Cold USB endpoints can stop 9x before Windows starts, as in
        # the matrix and standalone xHCI98 rigs.
        bios = self.bios_log(phase)
        if (time.monotonic() < started + NINE_ATTACH_DELAY or not bios.is_file() or
                BIOS_HANDOFF not in bios.read_bytes().splitlines()):
            return False
        for spec in self.usb_devices(fixtures):
            if spec.get("removable") == "on":
                spec["removable"] = True
            q.qmp(self.port, "device_add", spec)
        print(f"{phase}: QMP USB attach after SeaBIOS disk handoff", flush=True)
        if self.leg["id"] == "98se-uas":
            self.uas_readback(phase, "after-attach")
        return True

    def watcher(self, phase):
        layout = self.profile["layout"]

        def log(message):
            print(f"{phase}: {message}", flush=True)
            if (message.startswith("XP Found New Hardware wizard: ") or
                    message.startswith("Found New Hardware offers an Internet search: Escape sent ")):
                after_setup = exit_for(serial(self.work, phase), "CAND.OUT") is not None
                timing = "after-setup" if after_setup else "before-setup-exit"
                with (self.work / "xp-wizard.log").open("a", encoding="ascii") as out:
                    out.write(f"{phase}\t{timing}\t{message}\n")

        if self.nine:
            watcher = run_e0.screens.Watcher(self.port, layout, "9x", self.work, log,
                                             require_ready_wizard=True, input_sender=self.send_input)
            watcher.restart_key = "alt-n"
            watcher.copy_dirs = [rf"F:\{self.cd_source}", rf"E:\{self.cd_source}", r"C:\WINDOWS\OPTIONS\CABS"]
        elif self.guest == "xp":
            watcher = XPWatcher(self.port, layout, "xp", self.work, log, any_size_logo=True)
        else:
            return None
        watcher.prefix = phase + "-"
        return watcher

    def watch_dialog(self, watcher, screen):
        if not self.nine:
            watcher.lookxp(screen)
            return
        watcher.check_fatal_exception(screen)
        kind = run_e0.screens.legacy_dialog98(screen)
        watcher.observe_copy_prompt(screen, kind, count=False)
        if self.wizard_mode and kind == "wizard":
            if time.monotonic() >= self.wizard_next and self.wizard_folder_ready():
                self.wizard_walk(watcher)
            return
        if kind in ("wizard", "insert-disk", "restart") or (
                kind in run_e0.screens.COPY_DIALOG_KINDS
                and watcher.copy_prompt is not None
                and watcher.copy_typed < len(watcher.copy_paths(kind))):
            watcher.look9x(screen)
        else:
            watcher.clear_9x_history()

    def send_input(self, frame, value, send, *args):
        # A closed QMP connection can leave the dispatch unacknowledged.
        # An acknowledgement establishes host dispatch, not guest delivery.
        self.last_input = dict(frame=frame, value=value, sent_at_ns=time.time_ns(),
                               acknowledged=False)
        send(*args)
        self.last_input["acknowledged"] = True

    def fixtures(self, phase, controller):
        if not controller:
            return []
        roles = [row.role for row in drivers(self.leg["id"]) if row.role in PORTS]
        if phase == "final" and new_model_enabled(self.leg["id"], self.work):
            roles.append(NEW_MODEL.role)
        return roles

    def start_fixtures(self, stage, phase, roles, orderly_end):
        for role in roles:
            if role == "serial" and self.guest == "xp":
                continue
            log = self.logs / f"{phase}-{role}.jsonl"
            port = self.port + PORTS[role]
            if role == "gamepad":
                helper = (pad_xusb if self.nine else pad_gip).Pad(port, log)
                helper.attach.set()
            else:
                model = mididev.Model if role == "midi" else acmemu.Model
                if role == NEW_MODEL.role:
                    model = partial(acmemu.Model, profile="pico")
                helper = Redirect(port, log, model)
            helper.orderly_end = orderly_end
            stage.callback(self.close_fixture, helper, phase, role, partial(self.guest_switched_off, phase))

    def guest_switched_off(self, phase, error_at):
        # The phase's probe ended, the guest switched itself off (its own SHUTDOWN
        # event, QEMU exit 0), and the reset came after that event: QEMU closes a
        # fixture's socket as it exits.
        if error_at is None or self.result["steps"].get(phase) != "complete" or not guest_shutdown(self.work, phase):
            return False
        event = json.loads((self.work / (phase + "-qmp-shutdown.json")).read_text(encoding="ascii"))["event"]
        stamp = event["timestamp"]
        return error_at >= stamp["seconds"] + stamp["microseconds"] / 1e6

    @staticmethod
    def close_fixture(helper, phase, role, guest_off=None):
        helper.close()
        if helper.error is None:
            return
        if (isinstance(helper.error, ConnectionResetError) and guest_off is not None
                and guest_off(getattr(helper, "error_at", None))):
            return
        raise RuntimeError(f"{phase}: {role} fixture failed: {helper.error}")

    def screenshot(self, name):
        return q.shot(self.port, str(self.work / (name + ".png")), str(self.work / "screen.ppm"))

    def shutdown(self, phase, proc, shutdown_receipt):
        try:
            code = proc.wait(timeout=135 if self.nine else 90)
            if shutdown_receipt is not None:
                try:
                    event = shutdown_receipt.result(timeout=5)
                except (TimeoutError, FutureTimeoutError):
                    event = None
                receipt = self.work / (phase + "-qmp-shutdown.json")
                receipt.write_text(json.dumps({"exit": code, "event": event}) + "\n", encoding="ascii")
                if not guest_shutdown(self.work, phase):
                    raise RuntimeError(f"{phase}: missing guest-shutdown receipt")
            elif code != 0:
                raise RuntimeError(f"{phase}: QEMU exited with an error")
        except subprocess.TimeoutExpired:
            if any(line.startswith("UPG shutdown failed") for line in serial(self.work, phase)):
                raise RuntimeError(f"{phase}: guest shutdown request failed") from None
            if not self.nine:
                raise RuntimeError(f"{phase}: guest did not switch off") from None
            self.screenshot(phase + "-shutdown")
            samples = []
            for index in range(3):
                raw = q.hmp(self.port, "info registers")
                (self.work / f"{phase}-regs-{index}.txt").write_text(raw, encoding="ascii")
                samples.append(" ".join(s.split("=")[1].lower() for s in q.cpu_summary(raw).split()))
                if index < 2:
                    time.sleep(2)
            (self.work / (phase + "-shutdown.txt")).write_text("\n".join(samples) + "\n", encoding="ascii")
            flake = f"FLAKE-0031 {phase} shutdown stall"
            if not flake_proved(self.work, flake):
                raise RuntimeError(f"{phase}: shutdown stopped outside the recorded flake conditions") from None
            self.result["flakes"].append(flake)

    def record_premature_exit(self, phase, proc, exit_before_cleanup, shutdown_receipt, resets):
        try:
            exit_after_cleanup = proc.poll()
            event = None
            if shutdown_receipt is not None:
                try:
                    event = shutdown_receipt.result(timeout=1 if exit_after_cleanup is not None else 0)
                except Exception:
                    # The diagnostic reader may have gone away with QEMU.
                    pass
            receipt = dict(exit_before_cleanup=exit_before_cleanup, exit_after_cleanup=exit_after_cleanup,
                           shutdown=event, reset=resets[-1] if resets else None, last_input=self.last_input)
            (self.work / f"{phase}-premature-exit.json").write_text(
                json.dumps(receipt) + "\n", encoding="ascii")
        except Exception as exc:
            # Preserve the phase failure while reporting the missing diagnostic.
            print(f"{phase}: could not retain premature-exit diagnostics: {exc}", flush=True)

    def send_keyboard_char(self, log, index):
        if (not any(line.startswith(f"UPG key-ready {index} ") for line in log)
                or keyboard_finished(log)):
            return False
        name = "keyboard-window" if index == 0 else f"keyboard-{index}"
        screen = self.screenshot(name)
        if not keyboard_target(log, index, screen):
            return False
        args = (self.port, "rvga", self.token[index], self.profile["layout"])
        if self.nine:
            self.send_input(name + ".png", f"keyboard index {index}", q.console_text, *args)
        else:
            q.console_text(*args)
        with (self.work / "keyboard-input.txt").open("a", encoding="ascii") as receipt:
            receipt.write(f"{index}\n")
        return True

    def boot(self, phase, recipe, controller=True):
        marker = self.session + "-" + phase
        uas_observation_pending = controller and self.leg["id"] == "98se-uas"
        if uas_observation_pending:
            recipe = self.uas_recipe(phase, recipe)
        lines = [PROBE_PROTOCOL, f"say begin {marker}", *recipe, f"off done {marker}"]
        (self.media / "UPGRADE.INI").write_bytes(probe_recipe(lines))
        fixtures = self.fixtures(phase, controller)
        offsets = [*range(3 if self.nine else 2), *(PORTS[role] for role in fixtures)]
        for offset in offsets:
            port = self.port + offset
            if not q.port_free(port):
                raise RuntimeError(f"port {port} is occupied")
        print(f"{phase}: cold start ({boot_budget(self.guest, recipe)} s allowance)", flush=True)
        tearing_down = False

        def orderly_end():
            return tearing_down or fixture_phase_ended(self.work, phase, marker)

        with ExitStack() as stage:
            self.start_fixtures(stage, phase, fixtures, orderly_end)
            proc = q.start_qemu(self.qemu, self.qemu_args(phase, controller, fixtures),
                                self.work, phase, self.port, self.guest)
            started = time.monotonic()
            deadline = started + boot_budget(self.guest, recipe)
            attached = not (self.nine and controller)
            watcher = self.watcher(phase) if controller else None
            next_watch = started
            next_still = started + 300
            grab_note = started
            log = []
            typed = 0
            self.last_input = None
            shutdown_receipt = None
            resets = deque(maxlen=1)
            try:
                if self.nine:
                    sock = stage.enter_context(socket.create_connection(("127.0.0.1", self.port + 2), 5))
                    monitor = stage.enter_context(sock.makefile("rwb"))
                    monitor.readline()
                    monitor.write(b'{"execute":"qmp_capabilities"}\n')
                    monitor.flush()
                    q._answer(monitor, "qmp_capabilities", False)
                    shutdown_receipt = watch_shutdown(sock, monitor, stage, resets)
                if q.accelerator(self.port) != self.acceleration:
                    raise RuntimeError(f"{phase}: could not verify {self.acceleration}")
                while time.monotonic() < deadline:
                    if not attached:
                        attached = self.attach_after_handoff(phase, started, fixtures)
                    log = serial(self.work, phase)
                    if check_probe(log, marker):
                        if uas_observation_pending and attached and proc.poll() is None:
                            uas_observation_pending = not self.observe_uas(phase, log)
                        if typed < len(self.token) and self.send_keyboard_char(log, typed):
                            typed += 1
                        if f"UPG done {marker}" in log:
                            if not attached:
                                raise RuntimeError(f"{phase}: no SeaBIOS disk handoff for USB attach")
                            if "UPG keyboard-window unavailable" in log:
                                self.screenshot("keyboard-unavailable")
                            self.shutdown(phase, proc, shutdown_receipt)
                            self.result["steps"][phase] = "complete"
                            return
                    if proc.poll() is not None or "UPG recipe stopped" in log:
                        break
                    if watcher and attached and "UPG keyboard-pending" not in log and time.monotonic() >= next_watch:
                        try:
                            screen = q.grab(self.port, watcher.scratch)
                        except (OSError, ValueError, q.QmpError) as exc:
                            if self.nine:
                                watcher.clear_9x_history()
                            elif time.monotonic() >= grab_note:
                                # XP's wizards are only answered from a grab: say when it fails.
                                print(f"{phase}: screen grab failed: {exc}", flush=True)
                                grab_note = time.monotonic() + 30
                        else:
                            self.watch_dialog(watcher, screen)
                        next_watch = time.monotonic() + 1
                    if self.nine and controller and time.monotonic() >= next_still:
                        # A still of the screen every 5 minutes, so a stall is explained (rh-r29 kept none).
                        next_still = time.monotonic() + 300
                        try:
                            self.screenshot(f"{phase}-still{int((time.monotonic() - started) // 60):03d}")
                        except (OSError, ValueError, q.QmpError):
                            pass
                    time.sleep(0.2)
                if not attached:
                    raise RuntimeError(f"{phase}: no SeaBIOS disk handoff for USB attach")
                if not log:
                    raise RuntimeError(f"{phase}: startup probe sent no serial evidence")
                raise RuntimeError(f"{phase}: guest recipe ended before shutdown")
            finally:
                incomplete = self.result["steps"].get(phase) != "complete"
                if incomplete and proc.poll() is None:
                    try:
                        self.screenshot(phase + "-stopped")
                    except (OSError, ValueError, q.QmpError):
                        pass
                    if not log:
                        try:
                            registers = q.hmp(self.port, "info registers", timeout=5)
                            (self.work / f"{phase}-stopped-regs.txt").write_text(registers, encoding="ascii")
                        except (OSError, ValueError, q.QmpError):
                            pass
                exit_before_cleanup = proc.poll() if self.nine and incomplete else None
                tearing_down = True
                try:
                    q.stop_qemu(proc, self.port)
                finally:
                    if self.nine and incomplete:
                        self.record_premature_exit(phase, proc, exit_before_cleanup, shutdown_receipt, resets)
                for name, data in fat_files(self.volumes["evidence"],
                                            re.compile(r"[A-Z0-9_]{1,8}(?:\.[A-Z0-9]{1,3})?")):
                    (self.logs / name).write_bytes(data)
                if phase in ("baseline", "final"):
                    tag = "A" if phase == "baseline" else "B"
                    for role in disks(self.leg["id"]):
                        for _, data in fat_files(self.volumes[role], re.compile(r"UPGRADE\.BIN")):
                            (self.work / f"{tag}-{role}-disk.bin").write_bytes(data)

    def setup(self, phase):
        previous = phase == "previous"
        label = "PREV" if previous else "CAND"
        options = setup_options(self.leg["id"], previous)
        if previous and self.leg["id"] in SERIAL_UPGRADES and not (self.a.inputs / "wizard-control.flag").is_file():
            with Package(self.work / "previous.zip") as package:
                options = setup_options(self.leg["id"], previous, package)
        exe = "RDCUIN64.EXE" if self.wide else "RDCUINST.EXE"
        recipe = ["sleep 90" if self.guest == "xp" else "sleep 45"]
        if self.guest == "xp":
            # No AutoPlay: XP opens an Explorer window for the stick, which hides the wizard Setup waits for.
            recipe += [fr"exec {label}{hive[2:]}.TXT reg add {hive}\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer "
                       "/v NoDriveTypeAutoRun /t REG_DWORD /d 255 /f" for hive in ("HKCU", "HKLM")]
        if not previous:
            recipe += [f"disk {role} C" for role in disks(self.leg["id"])]
        if self.wide:
            recipe += [f"exec {label}{suffix}.TXT certutil -addstore -f {store} @:\\{label}\\{HOST_CERT}"
                       for store, suffix in (("Root", "R"), ("TrustedPublisher", "P"))]
        recipe += [
            f"cwd {label}",
            fr"exec {label}.OUT @:\{label}\TOOLS\RDCUINST\{exe} " +
            f"/dir {self.family} " +
            options + fr" /log C:\{label}.LOG",
            fr"save {label}.LOG C:\{label}.LOG",
        ]
        if self.guest == "xp" and not previous:
            recipe.append(XP_INSTALL_IDLE)
        if self.nine and not self.hosted:
            recipe.append(f"media-path {label}.DIR {INSTALL_FOLDER}")
        if self.nine and not previous:
            recipe.append("pending C")
        if not self.nine and not previous:
            recipe += nt_pending("C")
        self.boot(phase, recipe)

    WIZARD_KEYS = (("k", "ret", 5), ("k", "ret", 5), ("k", "alt-l", 2), ("k", "tab", 2), ("t", "D:" + BS + "W", 2),
                   ("k", "ret", 8), ("k", "alt-t", 2), ("k", "ret", 8), ("k", "ret", 15))
    wizard_mode = False
    wizard_next = 0.0
    wizard_runs = 0

    def wizard_folder_ready(self):
        """The medium's W folder holds the previous INFs once the guest has said so (the copies are the recipe's first lines)."""
        return True

    def wizard_walk(self, watcher):
        """One device's wizard, from its first page: Next, Next, Specify a location, the folder, Next, Finish."""
        self.wizard_runs += 1
        print(f"bind: wizard control: device {self.wizard_runs}, location C:{BS}W", flush=True)
        for kind, value, wait in self.WIZARD_KEYS:
            try:
                screen = q.grab(self.port, watcher.scratch)
                watcher.check_fatal_exception(screen)
                front = run_e0.screens.dialog98(screen, recognize_restart=True, recognize_insert_disk=True)
            except (OSError, ValueError, q.QmpError):
                front = None
            if front is None:
                # No frame to read: no key goes out (the next wizard screen starts the walk again).
                print("bind: wizard control: screen unreadable, walk stopped", flush=True)
                break
            if front == "restart":
                # The system's own USB audio install asks for a restart; No, so the run goes on.
                q.send_chord(self.port, "alt-n", watcher.layout)
                print("bind: wizard control: restart question answered No", flush=True)
                time.sleep(3)
                break
            if kind == "k":
                q.send_chord(self.port, value, watcher.layout)
            else:
                q.send_text(self.port, value, watcher.layout)
            time.sleep(wait)
            try:
                self.screenshot(f"bind-wiz{self.wizard_runs}-{value.replace(BS, '').replace(':', '')}")
            except (OSError, ValueError, q.QmpError):
                pass
        self.wizard_next = time.monotonic() + 45

    def wizard_control(self, rows):
        # The previous serial and gamepad INFs and images are in one medium folder, W (made by prepare), so
        # the walk can start from the first wizard page, before the probe's own recipe runs.
        recipe = ["sleep 700"]
        hklm = f"HKEY_LOCAL_MACHINE{BS}System{BS}CurrentControlSet{BS}Services{BS}Class"
        for tag, key in (("ENUMUSB", f"HKEY_LOCAL_MACHINE{BS}Enum{BS}USB"), ("CLSPORTS", f"{hklm}{BS}Ports"),
                         ("CLSHID", f"{hklm}{BS}HID"), ("CLSHIDC", f"{hklm}{BS}HIDClass")):
            recipe += [f"exec {tag}.TXT regedit /e C:{BS}{tag[:8]}.REG {key}", f"save {tag[:8]}.REG C:{BS}{tag[:8]}.REG"]
        recipe += [f"exec WDRV.TXT command.com /c dir C:{BS}WINDOWS{BS}SYSTEM32{BS}DRIVERS{BS}RDCU*.SYS",
                   f"save SETUPLOG.TXT C:{BS}WINDOWS{BS}SETUPLOG.TXT", f"save SETUPAPI.LOG C:{BS}WINDOWS{BS}SETUPAPI.LOG"]
        self.wizard_mode = True
        self.boot("bind", recipe)

    def collect(self, phase, tag, serial_port=False):
        recipe = ["sleep 75"]
        if self.guest == "xp" and tag == "B":
            recipe.append(XP_INSTALL_IDLE)
        recipe += [f"disk {role} {tag}" for role in disks(self.leg["id"])]
        pico = phase == "final" and new_model_enabled(self.leg["id"], self.work)
        if pico:
            # The new device is plugged after the handoff and Windows walks its wizard first.
            recipe.append("sleep 300")
        recipe.append(f"snapshot {tag}")
        if self.nine:
            recipe.append(f"pending {tag}")
        else:
            recipe += nt_pending(tag)
        if pico:
            other = PICO_INF_DIR + r"\OTHER"
            # Save takes the whole unquoted source path. Use DIR's short and
            # long name columns to resolve the InfPath from the Ports export.
            recipe += [rf"save SERINF.INF {other}\{PICO_INF_NAME}",
                       rf"exec SERLIST.TXT command.com /c dir /a /-b /-p /-w {other} > C:\SERDIR.TXT",
                       r"save SERDIR.TXT C:\SERDIR.TXT",
                       rf"exec MAINLIST.TXT command.com /c dir /a /-b /-p /-w {PICO_INF_DIR} > C:\MAINDIR.TXT",
                       r"save MAINDIR.TXT C:\MAINDIR.TXT"]
            for name, key in (("PICOENUM", rf"Enum\{NEW_MODEL.instance}&MI_00"),
                              ("PICOCLAS", r"System\CurrentControlSet\Services\Class\Ports")):
                path = rf"C:\{name}.REG"
                recipe += [rf"exec {name}.TXT regedit /e {path} HKEY_LOCAL_MACHINE\{key}",
                           f"save {name}.REG {path}"]
        if serial_port:
            recipe.append("serial-port open")
        if serial_port and self.nine:
            for name, key in (("SERPORT", r"Enum\RDCUSER\PORT"),
                              ("SERCLASS", r"System\CurrentControlSet\Services\Class\Ports")):
                path = rf"C:\{name}.REG"
                recipe += [rf"exec {name}.TXT regedit /e {path} HKEY_LOCAL_MACHINE\{key}",
                           f"save {name}.REG {path}"]
        if tag == "B":
            recipe.append("keyboard run")
            if self.leg["id"] == "10x64-restage":
                recipe.append("inbox uas")
            if self.leg["id"] == "7x64-uas":
                cert = (self.media / "CAND" / "USBDRV" / "rdc-usb-function-drivers.cer")
                thumbprint = certificate_thumbprint(cert.read_bytes())
                recipe += ["exec TESTMODE.TXT bcdedit /enum",
                           f"exec FDROOT.TXT certutil -store Root {thumbprint}",
                           f"exec FDPUB.TXT certutil -store TrustedPublisher {thumbprint}"]
        self.boot(phase, recipe)

    def run(self):
        self.prepare()
        if self.wide:
            self.boot("sign", ["exec BCD.TXT bcdedit /set testsigning on"], controller=False)
            if exit_for(serial(self.work, "sign"), "BCD.TXT") != 0:
                raise RuntimeError("could not enable test signing on the private startup overlay")
        self.setup("previous")
        if exit_for(serial(self.work, "previous"), "PREV.OUT") not in (0, 3):
            return
        with Package(self.work / "previous.zip") as previous:
            # What the previous release ships decides what is expected to bind.
            rows = previous_bindings(self.leg["id"], previous)
            route = previous_route(self.leg["id"], previous)
        self.result["previous_route"] = route
        if rows and self.nine and (self.a.inputs / "wizard-control.flag").is_file():
            # Control for the bind errors: the same devices through the system's own Add New Hardware
            # wizard, pointed at one folder holding the previous INFs and images (no probe bind).
            self.wizard_control(rows)
            return
        if rows and route != "setup-binds":
            recipe = ["sleep 60"]
            if self.nine and self.cd:
                # What SourcePath was, kept as evidence, and then the CD.
                recipe += [f"exec SRCP.TXT regedit /e C:{BS}SRCP.REG HKEY_LOCAL_MACHINE{BS}Software{BS}Microsoft{BS}Windows{BS}CurrentVersion{BS}Setup",
                           f"save SRCP.REG C:{BS}SRCP.REG",
                           f"exec SRCSET.TXT regedit /s @:{BS}SRC.REG"]
            for number, row in enumerate(rows):
                if self.nine and self.cd and row.role in ("serial", "gamepad"):
                    # rh-r37: the system's own wizard bound both from their folder, the probe from SourcePath
                    # on the CD failed with 2; the class-less INFs name no source, so their files come from
                    # SourcePath. Each is bound with SourcePath on its own folder.
                    recipe.append(f"exec SRCSET{number}.TXT regedit /s @:{BS}SRC{number}.REG")
                recipe.append(previous_bind_command(self.leg["id"], row))
                if self.nine and self.cd and row.role in ("serial", "gamepad"):
                    recipe.append(f"exec SRCSET{number}B.TXT regedit /s @:{BS}SRC.REG")
            if self.nine:
                # What the medium shows for each INF and image after the binds, and the set-up logs 98 SE
                # keeps. media-path and save say nothing when a file is not there, so none of it holds the
                # recipe up.
                for number, row in enumerate(rows):
                    for kind, name in (("INF", row.inf), ("IMG", row.image)):
                        if name:
                            recipe.append(f"media-path BIND{kind}{number}.TXT D:{BS}PREV{BS}{name.replace('/', BS)}")
                # DIF_INSTALLDEVICE answered 2 for the Ports and HID class INFs and not for the Media one:
                # what each class has on the guest, and the same bind from a copy on C: (media against INF).
                hklm = f"HKEY_LOCAL_MACHINE{BS}System{BS}CurrentControlSet{BS}Services{BS}Class"
                recipe += [f"exec DLLS.TXT command.com /c dir C:{BS}WINDOWS{BS}SYSTEM{BS}MSPORTS.DLL C:{BS}WINDOWS{BS}SYSTEM{BS}SERIALUI.DLL C:{BS}WINDOWS{BS}SYSTEM{BS}HID.DLL",
                           f"exec INFS.TXT command.com /c dir /a C:{BS}WINDOWS{BS}INF{BS}MSPORTS.INF C:{BS}WINDOWS{BS}INF{BS}HID.INF C:{BS}WINDOWS{BS}INF{BS}MACHINE.INF"]
                for cls in ("Ports", "HIDClass", "Media"):
                    recipe += [f"exec CLS{cls}.TXT regedit /e C:{BS}CLS{cls[:3]}.REG {hklm}{BS}{cls}",
                               f"save CLS{cls[:3]}.REG C:{BS}CLS{cls[:3]}.REG"]
                for number, row in enumerate(rows):
                    if row.role in ("serial", "gamepad"):
                        folder = row.inf.replace("/", BS).rpartition(BS)[0]
                        name = row.inf.replace("/", BS).rpartition(BS)[2]
                        recipe += [f"exec COPY{number}.TXT command.com /c xcopy @:{BS}PREV{BS}{folder} C:{BS}T{number}{BS} /s /e /y",
                                   previous_bind_command(self.leg["id"], row).replace(f"@:{BS}PREV{BS}{row.inf.replace('/', BS)}", f"C:{BS}T{number}{BS}{name}")]
                recipe += [f"save SETUPLOG.TXT C:{BS}WINDOWS{BS}SETUPLOG.TXT",
                           f"save SETUPLOG2.TXT C:{BS}SETUPLOG.TXT",
                           f"save SETUPAPI.LOG C:{BS}WINDOWS{BS}SETUPAPI.LOG",
                           f"save SETUPAPI2.LOG C:{BS}WINDOWS{BS}INF{BS}SETUPAPI.LOG"]
            self.boot("bind", recipe)
        self.collect("baseline", "A")
        with Package(self.work / "previous.zip") as previous, Package(self.work / "candidate.zip") as candidate:
            if assess(self.leg, self.work, previous, candidate)["previous-installed"] is not True:
                return
        self.setup("candidate")
        if exit_for(serial(self.work, "candidate"), "CAND.OUT") not in (0, 3):
            return
        with Package(self.work / "candidate.zip") as candidate:
            serial_port = serial_port_image(self.leg["id"], candidate)
            xp_serial = xp_serial_split(self.leg["id"], candidate)
        self.collect("final", "B", serial_port=bool(serial_port or xp_serial))
        if not (serial_port or xp_serial):
            return
        self.boot("uninstall", [
            "sleep 75",
            "cwd CAND",
            rf"exec REMOVE.OUT @:\CAND\TOOLS\RDCUINST\RDCUINST.EXE /dir {self.family} "
            r"/uninstall /yes /nopause /log C:\REMOVE.LOG",
            r"save REMOVE.LOG C:\REMOVE.LOG",
        ])
        if serial_port and exit_for(serial(self.work, "uninstall"), "REMOVE.OUT") in (0, 3):
            self.boot("uninstalled", [
                "serial-port removed",
            ], controller=False)

    def cleanup(self):
        # Base images and templates are outside this list.
        for path in self.scratch_files:
            path.unlink(missing_ok=True)
        shutil.rmtree(self.media)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("leg")
    for key in ("site", "inputs", "work"):
        p.add_argument("--" + key, required=True, type=Path)
    p.add_argument("--port", required=True, type=int)
    args = p.parse_args()
    suite = json.loads((HERE / "suite.json").read_text(encoding="ascii"))
    leg = next((l for l in suite["legs"] if l["id"] == args.leg), None)
    run_id = os.environ.get("GUESTQ_ID")
    if (not leg or not run_id or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]*", run_id)
            or run_id.endswith(".") or args.work.name != run_id
            or os.environ.get("GUESTQ_PORTBASE") != str(args.port) or not 5900 <= args.port <= 65516):
        p.error("the selected leg must run through guestq")
    args.work = args.work.resolve(strict=True)
    result = dict(leg=leg["id"], schema=1, steps={}, checks=dict.fromkeys(leg["required_checks"]),
                  candidate_sha256=None, previous_sha256=None, flakes=[], rig_error=None)
    outcome_file = args.work / "result.json"
    try:
        if leg["id"] == "98se-upg" and (args.inputs / NEW_MODEL_FLAG).is_file():
            (args.work / NEW_MODEL_FLAG).touch()
        site = json.loads(args.site.read_text(encoding="utf-8-sig"))
        placement = (site.get("placement") if leg["id"] in site.get("placement_overrides", [])
                     else leg["machine"])
        if (site.get("placement") != placement or not site.get("queue_machine")
                or os.environ.get("GUESTQ_MACHINE") != site["queue_machine"]):
            raise ValueError("site.json must match the leg placement and queue machine")
        accel = q.placement_accel(placement, leg["os"], leg["id"], site)
        inputs = json.loads((args.inputs / "inputs.json").read_text(encoding="utf-8-sig"))
        for name in ("candidate", "previous"):
            record = inputs[name]
            path = args.inputs / (name + ".zip")
            if not archive_matches(path, record["sha256"]) or file_sha(path) != record["zip_sha256"]:
                raise ValueError(f"staged {name} archive differs from inputs.json")
            result[name + "_sha256"] = record["zip_sha256"]
            shutil.copyfile(path, args.work / path.name)
        image = drivers(leg["id"])[0].image
        for name in ("previous", "candidate"):
            with Package(args.work / (name + ".zip")) as package:
                problem = package_problem(package, image, name)
                if problem:
                    raise ValueError(problem)
        os.environ[q.ACCEL_VAR] = accel
        reading = Reading(args, leg, site, result, accel)
        try:
            reading.run()
        finally:
            reading.cleanup()
    except Exception as exc:
        result["rig_error"] = f"{type(exc).__name__}: {exc}"
    try:
        result["driver_sha256"] = driver_hashes(args.work)
    except (OSError, ValueError) as exc:
        result["rig_error"] = result["rig_error"] or f"driver evidence: {exc}"
    outcome_file.write_text(json.dumps(result, indent=2) + "\n", encoding="ascii")
    outcome = judge_leg(leg, args.work, result["candidate_sha256"], result["previous_sha256"])
    result["checks"] = outcome["checks"]
    outcome_file.write_text(json.dumps(result, indent=2) + "\n", encoding="ascii")
    print(f"{leg['id']} {outcome['verdict']} {outcome['reason']}")
    return {"PASS": 0, "FLAKE-PASS": 0, "FAIL": 1, "INCOMPLETE": 4}[outcome["verdict"]]


if __name__ == "__main__":
    sys.exit(main())
