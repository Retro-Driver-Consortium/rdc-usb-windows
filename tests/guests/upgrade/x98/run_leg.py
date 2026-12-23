"""One xHCI98 upgrade leg. Execution is restricted to a queued guest."""
import argparse
from collections import deque
from contextlib import ExitStack
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import socket
import struct
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
GUESTS = HERE.parents[1]
sys.path[:0] = [str(GUESTS), str(GUESTS / "installer"), str(GUESTS / "rdcu-nt"),
                str(GUESTS / "bases"), str(HERE.parent)]
import qemuguest as q
from rigcore import resume, stalldump
from helper_stream import Dispatch, HEARTBEAT, Reader, Records, STALL_S
from keyguard import Keyguard, ocr
from screens import blue_message
import run_e0
import run_rdcu
from baseimg import Fat
from legs_x98 import (CHALLENGE_BYTES, FORCE_RB_CHECKS, PRE_RDC_BOOTS, STREAMS_OFF_UNJUDGED,
                      cold_stop_reason, valid_challenge)
from qmp_events import watch_shutdown
import single_run
from upg_eval import (gate_checks, gate_logged_exit, gate_registry_only, gate_summary,
                      gate_trigger, gate_x98_install_dir, gate_xp_signing_wait)

NINE = ("98se", "me")
X64 = ("764", "1064")
BOOT_ALLOWANCE = {"98se": 1500, "me": 1200, "2000": 900, "xp": 300,
                  "764": 420, "1064": 540}
BOOT_MARGIN = 120
LATE_WIZARD_SECONDS = 300
GIVEUP_WIZARD_SECONDS = 240
GIVEUP_CONFIRM_SECONDS = 10
GIVEUP_HOLD_SECONDS = 660
GIVEUP_TCG_MARGIN = GIVEUP_WIZARD_SECONDS + GIVEUP_CONFIRM_SECONDS + GIVEUP_HOLD_SECONDS
GIVEUP_ANSWER_SECONDS = 240
GIVEUP_BLOCK = r"exec FINBLOCK.TXT regedit /s @:\FINBLOCK.REG"
GIVEUP_CLIP_DEMAND = r"exec CLIPDEM.TXT regedit /s @:\CLIPDEM.REG"
GIVEUP_CLIP_MODE = r"exec CLIPMODE.TXT cscript.exe //nologo @:\CLIPMODE.VBS"
GIVEUP_RESTORE = r"exec FINREST.TXT regedit /s @:\FINREST.REG"

GIVEUP_SERVICES = r"HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services"
GIVEUP_FIN_KEY = f"[{GIVEUP_SERVICES}\\rdcufin]\r\n"
GIVEUP_CLIP_KEY = f"[{GIVEUP_SERVICES}\\ClipSrv]\r\n"
GIVEUP_CLIP_MANUAL = GIVEUP_CLIP_KEY + '"Start"=dword:00000003\r\n'
# REGEDIT4 imports the multi-string as ANSI, with a double NUL terminator.
GIVEUP_MEDIA = {
    # The expected boot failure must leave the hardware wizard visible.
    "FINBLOCK.REG": (
        "REGEDIT4\r\n\r\n" + GIVEUP_FIN_KEY +
        '"DependOnService"=hex(7):43,6c,69,70,53,72,76,00,00\r\n'
        '"ErrorControl"=dword:00000000\r\n\r\n' +
        GIVEUP_CLIP_KEY + '"Start"=dword:00000004\r\n'
    ),
    "CLIPDEM.REG": "REGEDIT4\r\n\r\n" + GIVEUP_CLIP_MANUAL,
    "FINREST.REG": (
        "REGEDIT4\r\n\r\n" + GIVEUP_FIN_KEY +
        '"DependOnService"=-\r\n'
        '"ErrorControl"=dword:00000001\r\n\r\n' +
        GIVEUP_CLIP_MANUAL
    ),
    # SCM loaded the disabled start mode at boot. Update its live configuration.
    "CLIPMODE.VBS": (
        "Option Explicit\r\n"
        "Dim service, result\r\n"
        r'Set service = GetObject("winmgmts:{impersonationLevel=impersonate}!\\.\root\cimv2:'
        'Win32_Service.Name=""ClipSrv""")' "\r\n"
        'result = service.ChangeStartMode("Manual")' "\r\n"
        "WScript.Echo result\r\n"
        "WScript.Quit result\r\n"
    ),
}
NO_LOGON_IDLE_SECONDS = 720
XP_AUTOLOGON_RESTORE_DELAY_SECONDS = 400
# Task 11.58. The XP base has one account, "test", with a blank password. XP's Welcome screen
# logs such a sole account on without a click, whatever AutoAdminLogon is: reading the guest,
# AutoAdminLogon 0 survived every start and the desktop still came up, and with this second
# account added the Welcome screen waited for a click (guest reading, 480 s idle start). The
# nologon leg adds the account at its last boot and deletes it at the evidence start.
NO_LOGON_ACCOUNT = "rdcnolg"
# The idle start's first look at the screen, seconds after the start (the second is at its end).
IDLE_EARLY_LOOK_SECONDS = 150
SHUTDOWN_ALLOWANCE = 135
NINE_SHUTDOWN_ALLOWANCE = 315
SHUTDOWN_TAIL_BYTES = 16384
BIOS_HANDOFF = b"Booting from 0000:7c00"
# Snapshot-resume (task 11.61): the boots after which the leg's working folder is kept. Every
# one comes before the uninstall's own boots, whose later reading code adds to its records
# and so is not run twice; the folders left out are rebuilt from the same inputs at a resume.
# Raise it when the boots of the main sequence change in a way an old snapshot cannot continue.
RESUME_SCHEMA = 1
RESUME_BOOTS = ("pnp9x", "pnp", "pnp2000", "sign", "source", "me-bot", "w2k-drives", "prime",
                "setup", "F1", "F2", "F3", "F4", "F5", "late-pnp", "final")
# x98upg.owner is the wrapper's ownership marker, held open for the whole run: never copied.
SNAPSHOT_SKIP = ("medium/PKG", "medium/X98", "medium/W98CD", "x98upg.owner")
NINE_ATTACH_DELAY = 10
WIN98_USBD_SHA256 = "0118db141d3fd7a51c72ab71d575939794fe5985caf76d7570a352c00af6f56a"
DEVICES = (
    dict(driver="usb-hub", id="hub", bus="xh.0", port="1"),
    dict(driver="usb-kbd", id="kbd", bus="xh.0", port="1.1"),
    dict(driver="usb-uas", id="uas", bus="xh.0", port="2", serial="X98UAS01"),
    dict(driver="scsi-hd", id="disk", bus="uas.0", drive="uasfile", serial="X98UAS01",
         **{"scsi-id": 0, "lun": 0}),
    dict(driver="usb-storage", id="bot", bus="xh.0", port="3", drive="botfile",
         serial="X98BOT01", removable=True),
)
STOREJET = dict(driver="usb-uas-storejet", id="uas", bus="xh.0", port="2",
                drive="uasfile", serial="X98UAS01")
USB_NAMES = ("uas", "bot")
STREAMS_OFF = (r'exec STRMOFF.TXT reg add "HKLM\System\CurrentControlSet\Services\RdcUsb" '
               r'/v RdcUsbXhciStreamsOff /t REG_DWORD /d 2 /f')
FAKE_FILTER = (r'exec FAKEFLT.TXT reg add "HKLM\SYSTEM\CurrentControlSet\Control'
               r'\CriticalDeviceDatabase\rdcu_x98_check_fail" /v LowerFilters /t REG_MULTI_SZ '
               r'/d xhcicm /f')
# Every staged INF naming xHCI98's controller service, deleted with its driver store package.
DELINF_CMD = (r'@for /f "delims=" %%i in (' + "'" + r'findstr /m /i /c:"AddService=xhci98," '
              r'%windir%\inf\oem*.inf' + "'" + r') do @pnputil -f -d %%~nxi' + "\n"
              r'@dir /b %windir%\inf\oem*.inf' + "\n"
              # The premise read, not assumed: none is left, or the step fails.
              r'@findstr /m /i /c:"AddService=xhci98," %windir%\inf\oem*.inf && exit /b 1'
              + "\n" + r'@exit /b 0' + "\n")
X98_ARP = r"Software\Microsoft\Windows\CurrentVersion\Uninstall\xhci98"
# Issue 0089 (the maintainers' decision refining Q2258): after stage 1, the UAS drive's
# device key names a filter service that does not exist, so that rdcuas does not start
# on it at the finish. The Enum key is written by SYSTEM (a one-time scheduled task); the
# premise is read back. The finish must reinstall the drive, never roll back.
UAS_KEY = r"SYSTEM\CurrentControlSet\Enum\USB\VID_46F4&PID_0003\X98UAS01"
UASFAIL_REG = ("Windows Registry Editor Version 5.00\n\n"
               f"[HKEY_LOCAL_MACHINE\\{UAS_KEY}]\n"
               '"LowerFilters"=hex(7):' +
               ",".join(f"{b:02x}" for b in "rdcunone\0\0".encode("utf-16-le")) + "\n")
UASFAIL_CMD = (  # The drive's key must exist and name rdcuas before the write: regedit
               # would create a missing key, and the premise would read as met.
               f'@reg query "HKLM\\{UAS_KEY}" /v Service | findstr /i /r "REG_SZ *rdcuas"'
               ' || exit /b 1\n'
               '@schtasks /create /f /tn rdcuuasfail /ru SYSTEM /sc once /st 23:59 '
               '/tr "regedit /s %~dp0UASFAIL.REG"\n'
               "@schtasks /run /tn rdcuuasfail\n"
               "@ping -n 31 127.0.0.1 >nul\n"
               "@schtasks /delete /f /tn rdcuuasfail\n"
               f'@reg query "HKLM\\{UAS_KEY}" /v LowerFilters\n'
               "@exit /b %errorlevel%\n")
LEGACY_NT = ("2000", "xp")
W2K_SIGNING_STEPS = (
    ("System Properties", "ctrl-tab"), ("System Properties", "ctrl-tab"),
    ("System Properties", "alt-s"), ("Driver Signing Options", "alt-i"),
    ("Driver Signing Options", "ret"), ("System Properties", "ret"),
)

PNP_SETTINGS = r"""REGEDIT4

[HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\PlugPlay\Parameters]
"SuppressUI"=dword:00000001
"""

XP_PNP_SETTINGS = r"""
[HKEY_LOCAL_MACHINE\SOFTWARE\Policies\Microsoft\Windows\DeviceInstall\Settings]
"SuppressNewHWUI"=dword:00000001
"""


def boot_seconds(guest, recipe):
    seconds = BOOT_ALLOWANCE[guest] + BOOT_MARGIN
    for line in recipe:
        op, arg = line.split(" ", 1)
        if op == "sleep":
            seconds += int(arg)
        elif op == "exec":
            # The setupapi log copies are a type of one file, over at once.
            seconds += 30 if arg.startswith("SAPI") else 420
        elif op == "treemenu":
            seconds += 420
        elif op == "rw":
            seconds += 45
        elif op == "flush-bot":
            seconds += 60
    return seconds


def device_arg(spec):
    return ",".join([spec["driver"]] + [f"{k}={'on' if v is True else v}"
                                      for k, v in spec.items() if k != "driver"])


def setup_args(mode, guest=None):
    # UAS follows the unattended default wherever Setup offers it.
    return "/unattended" + ("" if mode == "gone" else " /upgrade") + (
        " /usb" if guest == "1064" else "")


def setup_front(guest):
    # SETUP.EXE starts the window asynchronously and reports its launch
    # status. Waiting on the window process gives the engine exit.
    return "@:\\PKG\\TOOLS\\RDCUINST\\" + ("RDCUWZ64.EXE" if guest in X64 else "RDCUWIZ.EXE")


def source_command(guest, uninstall=False):
    # The command interpreter can return zero when the console tool exits 4.
    exe = "XHCIIN64.EXE" if guest in X64 else "XHCIINST.EXE"
    folder = "98-me" if guest in NINE else ("nt-x64" if guest in X64 else "nt-x86")
    opts = " /uninstall" if uninstall else (" /usb" if guest == "1064" else "")
    log = "X98UNIN.LOG" if uninstall else "X98INST.LOG"
    return f"@:\\X98\\TOOLS\\XHCIINST\\{exe} /dir {folder} /yes /nopause{opts} /log C:\\{log}"


def package_manifest(package):
    for name in ("SHA256.TXT", "PACKAGE.TXT"):
        candidate = package / name
        if candidate.is_file():
            return candidate
    raise FileNotFoundError(f"no SHA256.TXT or PACKAGE.TXT in {package}")


def file_hashes(folder):
    return {path.relative_to(folder).as_posix(): q.sha256_file(path)
            for path in sorted(folder.rglob("*")) if path.is_file()}


def startup_recipe(guest):
    # The verified seed starts X98BOOT at logon. The worker has its own recipe.
    # On 2000 the seed bypasses START's shell dispatch of the medium path.
    if guest == "2000":
        return ["launch helper"]
    start = "start /m" if guest in NINE else 'start "" /min'
    return [f"exec BOOTSTRP.TXT !{start} @:\\X98HB.EXE --upgrade"]


BOOTSTRAP_SUCCESS = re.compile(r"X98\s+exit\s+BOOTSTRP\.TXT\s+0")


def upgrade_record(line):
    if line in ("E0 BOOT 9x", "E0 BOOT nt", "E0 POWEROFF") or HEARTBEAT.fullmatch(line):
        return True
    return line.startswith(("E0 NOTE ", "X98 ")) and not BOOTSTRAP_SUCCESS.fullmatch(line.strip())


class UpgradeRecords(Records):
    def read(self, max_bytes=-1):
        # Only upgrade helper records count as progress on this leg.
        for framed, raw in super().read(max_bytes):
            if self.debug and not framed or upgrade_record(raw.decode('latin-1')):
                yield framed, raw


class UpgradeReader(Reader):
    def __init__(self, serial, debug, archive, origin, debug_log, *, clock=None):
        super().__init__(serial, debug, archive, origin, debug_log, clock=clock)
        self.serial = UpgradeRecords(serial)
        self.debug = UpgradeRecords(debug, debug=True)


def heartbeat_gaps(heartbeats):
    gaps = [(b - a) & 0xffffffff for a, b in zip(heartbeats, heartbeats[1:])]
    return {"samples": len(heartbeats), "max_gap_ms": max(gaps, default=None),
            "warnings": sum(5000 <= gap < 30000 for gap in gaps),
            "failures": sum(gap >= 30000 for gap in gaps)}


def lifecycle_evidence(exit_code, receipt, resets):
    shutdown = None
    if receipt is not None:
        try:
            shutdown = receipt.result(timeout=1 if exit_code is not None else 0)
        except Exception:
            # A disconnected monitor can leave the shutdown receipt unread.
            pass
    return dict(qemu_exit=exit_code, qmp_shutdown=shutdown,
                qmp_reset=resets[-1] if resets else None)


def stall_kind(status, registers, modal_screens):
    if modal_screens == 2:
        return "MODAL-ERROR"
    samples = [re.search(r"\bEIP=([0-9A-Fa-f]+).*?\bCPL=([0-3])\b.*?\bHLT=([01])\b", row)
               for row in registers]
    if len(samples) != 8 or not all(samples) or not status.strip().startswith("VM status: "):
        return "UNKNOWN"
    if all(sample[2] == sample[3] == "0" for sample in samples) and status.strip() == "VM status: running":
        addresses = [int(sample[1], 16) for sample in samples]
        if min(addresses) >= 0xc0000000 and max(addresses) - min(addresses) < 0x40000:
            return "FREEZE"
    return "RIG"


def fat_root(image):
    """Read the root files of a private MBR FAT32 fixture once QEMU exits."""
    with image.open("rb") as f:
        v = Fat(f)
        if not v.fat32 or not 65525 <= v.nclus < 1 << 28:
            raise ValueError(f"invalid FAT32 fixture geometry: {image}")

        def read_chain(first, maximum):
            data = bytearray()
            cluster = first
            seen = set()
            while cluster < v.eoc:
                if (cluster < 2 or cluster >= v.nclus + 2 or cluster in seen
                        or len(data) >= maximum):
                    raise ValueError(f"invalid FAT32 cluster chain: {image}")
                seen.add(cluster)
                f.seek(v.datao + (cluster - 2) * v.bpc)
                block = f.read(v.bpc)
                if len(block) != v.bpc:
                    raise ValueError(f"truncated FAT32 cluster: {image}")
                data.extend(block)
                cluster = v.next(cluster)
            return bytes(data)

        root = read_chain(v.rootclus, 1 << 20)
        files = {}
        for i in range(0, len(root), 32):
            entry = root[i:i + 32]
            if not entry[0]:
                break
            if entry[0] == 0xe5 or entry[11] & 0x18:
                continue
            stem, ext = (s.decode("ascii", "replace").rstrip()
                         for s in (entry[:8], entry[8:11]))
            if not re.fullmatch(r"[A-Z0-9_]{1,8}", stem) or not re.fullmatch(r"[A-Z0-9_]{0,3}", ext):
                continue
            name = stem + ("." + ext if ext else "")
            high, = struct.unpack_from("<H", entry, 20)
            low, size = struct.unpack_from("<HI", entry, 26)
            if size > 16 << 20:
                raise ValueError(f"oversize FAT32 output: {name}")
            data = read_chain((high << 16) | low, size) if size else b""
            if len(data) < size:
                raise ValueError(f"truncated FAT32 output: {name}")
            files[name] = data[:size]
        return files


class Reading:
    def __init__(self, args, leg):
        self.a, self.guest, self.mode = args, leg["guest"], leg["mode"]
        self.spec = dict(leg)
        self.nine = self.guest in NINE
        self.giveup = bool(leg.get("giveup"))
        self.empty_handback = (self.guest, self.mode) in (("me", "present"), ("98se", "gone"))
        # Single-run uninstall (design record 0002 section 9.13): on Windows 2000 and XP only.
        self.single = None if self.guest in (*NINE, "764", "1064") else leg.get("single")
        self.storejet = leg.get("uas_fixture") == "storejet"
        # Issue 0089: RdcUsbXhciStreamsOff 2 machine-wide before RDC Setup, so every controller
        # is streamless as the ASMedia ASM1042 is by its quirk, and a UAS drive with a
        # Bulk-Only alternate stays attached across the finishing start.
        self.streams_off = bool(leg.get("streams_off"))
        # Issue 0089: after RDC Setup's stage 1 and before the restart, a critical device entry
        # naming xHCI98's filter makes the finish's check fail at every start, and xHCI98's
        # controller INF deleted from the driver store makes every device restore fail, as in
        # the user's log. The Tree's value and the uninstall entry must stay removed.
        self.force_rb = bool(leg.get("force_rollback_fail"))
        self.force_uas = bool(leg.get("force_uas_fail"))
        self.devices = (*DEVICES[:2], STOREJET, DEVICES[-1]) if self.storejet else DEVICES
        if self.guest in (*NINE, "2000"):
            # The matrix binds the USB keyboard to the VGA console.
            # QMP send-key then reaches PS/2 while PnP configures USB.
            self.devices = (self.devices[0], dict(self.devices[1], display="rvga"), *self.devices[2:])
        self.work = args.work
        self.logs = self.work / "logs"
        self.screens = self.work / "screens"
        self.media = self.work / "medium"
        self.qmp, self.vnc = args.port, args.port + 1 - 5900
        self.lifecycle_port = args.port + 2
        self.writer_port = args.port + 3
        self.p = dict((run_e0 if self.nine else run_rdcu).PROFILES[self.guest])
        if self.guest == "98se":
            self.p["hw"] = self.p["hw"] + ["-smp", "1"]
        if self.guest == "1064":
            self.p["hw"] = ["-machine", "pc", "-cpu", "qemu64", "-smp", "2",
                            "-m", "4096", "-rtc", "base=localtime"]
        self.qimg = str(Path(args.qemu).with_name("qemu-img.exe"))
        self.disk = self.work / "disk.qcow2"
        self.token = secrets.token_hex(8)
        self.boots = []
        self.done = []
        self.resumed = frozenset()
        self.store = None
        self.x98_dir = ""
        self.artifacts = {}
        self.result = {"stall_forensics": {"episodes": []}, "heartbeat_liveness_ok": True,
                       "leg": args.leg, "guest": self.guest, "mode": self.mode,
                       "boots": {}, "disk_sha256": {}, "hashes": {},
                       "uas_before": leg["uas_before"], "uas_after": leg["uas_after"]}
        self.result["tree_eject_reading"] = True
        if self.giveup:
            self.result["giveup"] = True
        if self.storejet:
            self.result["uas_fixture"] = "storejet"
        if "uas_reason" in leg:
            self.result["uas_reason"] = leg["uas_reason"]
        if self.streams_off:
            self.result["streams_off"] = True
        if self.force_rb:
            self.result["force_rollback_fail"] = True
        if self.force_uas:
            self.result["force_uas_fail"] = True

    def note(self, text):
        print(text, flush=True)
        with (self.work / "host.log").open("a", encoding="ascii", errors="backslashreplace") as f:
            f.write(text + "\n")

    def stage_payload(self):
        a = self.a
        package, x98 = self.media / "PKG", self.media / "X98"
        manifest = package_manifest(a.package).name
        shutil.copytree(a.package, package)
        shutil.copytree(a.x98, x98)
        hashes = self.result["hashes"]
        hashes["package"] = file_hashes(package)
        hashes["xHCI98"] = file_hashes(x98)
        hashes["rig"] = {"X98BOOT.EXE": q.sha256_file(a.probe)}
        worker = "work64.exe" if self.guest in X64 else "work86.exe"
        for source, name in ((a.probe.with_name("x98hb.exe"), "X98HB.EXE"),
                             (a.probe.with_name(worker), "X98WORK.EXE")):
            dest = self.media / name
            shutil.copyfile(source, dest)
            hashes["rig"][name] = q.sha256_file(dest)
        observer = "x98tree64.exe" if self.guest in X64 else "x98tree.exe"
        dest = self.media / "X98TREE.EXE"
        shutil.copyfile(a.probe.with_name(observer), dest)
        hashes["rig"][dest.name] = q.sha256_file(dest)
        if self.nine:
            (self.media / "E0E9.FLG").touch()
        self.result["package_manifest_sha256"] = hashes["package"][manifest]
        self.result["setup_exe_sha256"] = hashes["package"]["SETUP.EXE"]
        if self.guest == "xp":
            console = "tools/xhciinst/XHCIINST.EXE"
            matches = [name for name in hashes["xHCI98"] if name.lower() == console.lower()]
            if len(matches) != 1:
                raise ValueError("XP source installer missing or ambiguous")
            digest = q.sha256_file(a.x98 / matches[0])
            if hashes["xHCI98"][matches[0]] != digest:
                raise ValueError("staged XP source installer differs")
            companion = self.media / "XPSIGN.EXE"
            shutil.copyfile(a.probe.with_name("xpsign.exe"), companion)
            self.result["x98_console_sha256"] = digest
            self.result["xp_sign_companion_sha256"] = hashes["rig"][companion.name] = q.sha256_file(companion)
        cd_file = a.fixtures / "win98/usbd.sys"
        if self.guest == "98se" and cd_file.is_file():
            cd_folder = self.media / "W98CD"
            cd_folder.mkdir()
            shutil.copyfile(cd_file, cd_folder / "USBD.SYS")
            digest = q.sha256_file(cd_folder / "USBD.SYS")
            if digest != WIN98_USBD_SHA256:
                raise ValueError("the private Windows 98 SE CD file differs")
            self.result["win98_cd_file_sha256"] = hashes["rig"]["W98CD/USBD.SYS"] = digest
        shutil.copyfile(a.tree, self.media / "DEVTREE.EXE")
        hashes["rig"]["DEVTREE.EXE"] = q.sha256_file(self.media / "DEVTREE.EXE")
        if self.giveup:
            for name, content in GIVEUP_MEDIA.items():
                path = self.media / name
                path.write_bytes(content.encode("ascii"))
                hashes["rig"][name] = q.sha256_file(path)
        self.result["summary"] = gate_summary(self.result)
        for line in self.result["summary"]:
            self.note(line)

    def prepare(self):
        a = self.a
        for d in (self.logs, self.screens, self.media):
            d.mkdir()
        self.stage_payload()
        receipt = json.loads(a.seed.with_suffix(".json").read_text())
        if receipt.get("guest") != self.guest:
            raise ValueError("seed guest differs")
        inputs = self.resume_inputs(receipt)
        if getattr(a, "snap_dir", None):
            self.store = resume.Store(a.snap_dir, inputs, getattr(a, "snap_keep", 3))
        # The base, seed and probe are read against the receipt on a resume too: the restored
        # overlay is put back on this base, so a changed base must stop the run here.
        for field, path in (("base", a.base), ("seed", a.seed), ("probe", a.probe)):
            sha = q.sha256_file(path)
            if receipt.get(field + "_sha256") != sha:
                raise ValueError(f"{field} differs from startup seed receipt: {path}")
            self.result[field + "_sha256"] = sha
        if getattr(a, "resume_from", None):
            self.resume(a.resume_from, inputs)
            return
        shutil.copyfile(a.seed, self.disk)
        subprocess.run([self.qimg, "rebase", "-u", "-f", "qcow2", "-F", "qcow2",
                        "-b", str(a.base.resolve()), str(self.disk)], check=True)
        for role, marker in (("uas", "UAS.TAG"), ("bot", "BOT.TAG"), ("evidence", "X98OUT.TAG")):
            target = self.work / (role + ".img")
            shutil.copyfile(a.fixtures / target.name, target)
            if marker not in fat_root(target):
                raise ValueError(f"missing {role} fixture marker")
        if self.force_rb:
            (self.media / "DELINF.CMD").write_bytes(DELINF_CMD.replace("\n", "\r\n").encode("ascii"))
        if self.force_uas:
            (self.media / "UASFAIL.CMD").write_bytes(UASFAIL_CMD.replace("\n", "\r\n").encode("ascii"))
            (self.media / "UASFAIL.REG").write_bytes(UASFAIL_REG.replace("\n", "\r\n").encode("ascii"))
        # A different challenge for each run. Distinct names keep each
        # boot's disk proof available when the next boot starts.
        self.challenge = self.media / "RAND.BIN"
        self.challenge.write_bytes(secrets.token_bytes(CHALLENGE_BYTES))
        shutil.copyfile(self.challenge, self.work / "challenge.bin")
        self.result["random_sha256"] = q.sha256_file(self.challenge)
        if self.guest in LEGACY_NT:
            policy = PNP_SETTINGS + (XP_PNP_SETTINGS if self.guest == "xp" else "")
            (self.media / "QUIETPNP.REG").write_bytes(policy.replace("\n", "\r\n").encode("ascii"))
            # Shift does not stop the XP base's logon (task 11.58): its Welcome screen logs the
            # only account on by itself, and AutoAdminLogon is not what does it; see NO_LOGON_ACCOUNT.
            noshift = ("Windows Registry Editor Version 5.00\n\n"
                       "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon]\n"
                       '"IgnoreShiftOverride"=-\n')
            if self.guest == "xp":
                # Only XP: 2000 honours Shift, and its leg reads the evidence at a logon.
                noshift += '"AutoAdminLogon"="0"\n'
            (self.media / "NOSHIFT.REG").write_bytes(noshift.replace("\n", "\r\n").encode("ascii"))
        if self.guest == "xp" and self.single == "nologon":
            # Ping sends the first request immediately. Keep the shell syntax
            # in a batch file on the IDE media, which is also present at resume1.
            restore = (f"@ping -n {XP_AUTOLOGON_RESTORE_DELAY_SECONDS + 1} 127.0.0.1 >nul\r\n"
                       r'@reg add "HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Winlogon"'
                       " /v AutoAdminLogon /t REG_SZ /d 1 /f\r\n")
            (self.media / "NOLGRST.CMD").write_bytes(restore.encode("ascii"))

    def resume_inputs(self, receipt):
        """What a snapshot must have been made from for this run to go on from it: the leg, the
        package, xHCI98's files and the rig's guest-side tools (all hashed by stage_payload), the
        seed receipt (which carries the base's hash) and the three fixture images."""
        fixtures = {name: q.sha256_file(self.a.fixtures / name)
                    for name in ("uas.img", "bot.img", "evidence.img")}
        cd = getattr(self.a, "cd", None)
        return {"schema": RESUME_SCHEMA, "spec": self.spec,
                "leg": self.a.leg, "guest": self.guest, "mode": self.mode, "single": self.single,
                "hashes": self.result["hashes"], "receipt": receipt, "fixtures": fixtures,
                "cd": q.sha256_file(cd) if cd else None}

    def resume(self, tag, inputs):
        """Go on from the snapshot of a boot an earlier run kept (the ww51 rig's model: the
        working folder as it was when that boot's QEMU had exited). The boots up to it are not
        run again; their records and the guest's disk come from the snapshot."""
        old = resume.Store(self.a.resume_store, inputs)
        record = old.load(None if tag == "latest" else tag)
        state = old.restore(record, self.work)
        subprocess.run([self.qimg, "rebase", "-u", "-f", "qcow2", "-F", "qcow2",
                        "-b", str(self.a.base.resolve()), str(self.disk)], check=True)
        self.result = state["result"]
        self.boots = state["boots"]
        self.x98_dir = state["x98_dir"]
        self.token = state["token"]
        self.done = list(state["done"])
        self.resumed = frozenset(self.done)
        self.challenge = self.media / "RAND.BIN"
        self.extract()
        self.result["resumed_from"] = {"tag": record["tag"], "snapshot": Path(record["folder"]).name,
                                       "fingerprint": record["fingerprint"],
                                       "boots_kept": list(self.done)}
        self.note(f"resumed from the snapshot of boot {record['tag']} "
                  f"({', '.join(self.done)} are not run again)")

    def checkpoint(self, tag):
        """Keep the working folder after a clean boot, for a later run to resume from."""
        boot = self.result["boots"].get(tag, {})
        # A boot that ended in a stall, cold stop or forced stop is not a stage to resume after.
        if (self.store is None or tag not in RESUME_BOOTS or boot.get("verdict") != "PASS"
                or "cold_stop" in boot or "shutdown_failure" in boot or "power_cut" in boot):
            return
        state = {"result": self.result, "boots": self.boots, "x98_dir": self.x98_dir,
                 "token": self.token, "done": self.done}
        try:
            self.store.save(tag, self.work, state, SNAPSHOT_SKIP)
        except OSError as exc:
            # A full disk must not fail a leg that is otherwise reading.
            self.note(f"{tag}: snapshot not kept: {exc}")
        else:
            self.note(f"{tag}: snapshot kept")

    def qemu_args(self, tag, xhci, storage):
        args = self.p["hw"] + [
            "-name", "rdcu-x98-" + self.a.leg, "-nic", "none",
            "-vga", "none", "-device", self.p["vga"] + ",id=rvga,addr=0x2",
            "-display", "none", "-vnc", f"127.0.0.1:{self.vnc}",
            "-qmp", f"tcp:127.0.0.1:{self.qmp},server=on,wait=off",
            "-qmp", f"tcp:127.0.0.1:{self.lifecycle_port},server=on,wait=off",
            "-monitor", "none", "-parallel", "none",
            "-serial", "file:" + str(self.work / f"serial-{tag}.log"),
            "-action", "reboot=shutdown", "-boot", "order=c,strict=on",
        ]
        for device, bus, properties in (
                ("hd0", "ide.0,unit=0", f"format=qcow2,file={self.disk}"),
                ("md0", "ide.0,unit=1", f"format=raw,snapshot=on,file=fat:16:{self.media}"),
                ("ev0", "ide.1,unit=0", f"format=raw,file={self.work / 'evidence.img'}")):
            args += ["-drive", f"if=none,id={device},{properties}",
                     "-device", f"ide-hd,drive={device},bus={bus}"]
        if self.a.cd:
            args += ["-drive", f"if=none,id=cd0,media=cdrom,readonly=on,file={self.a.cd}",
                     "-device", "ide-cd,drive=cd0,bus=ide.1,unit=1"]
        if self.nine:
            args += ["-debugcon", "file:" + str(self.work / f"debugcon-{tag}.log"),
                     "-chardev", f"file,id=bios,path={self.logs / (tag + '-bios.log')}",
                     "-device", "isa-debugcon,iobase=0x402,chardev=bios"]
        if xhci:
            legacy_ports = self.nine and tag in ("pnp9x", "source") or (
                self.empty_handback and tag == "uninstalled")
            p2 = 8 if self.guest == "me" and legacy_ports else 4
            p3 = 0 if legacy_ports else 4
            args += ["-device", f"qemu-xhci,id=xh,p2={p2},p3={p3}"]
            if self.storejet:
                args += ["-L", str(Path(self.a.qemu).with_name("pc-bios"))]
            for role in USB_NAMES:
                args += ["-blockdev", json.dumps(dict(driver="raw", **{"node-name": role + "file"},
                                                     file=dict(driver="file", filename=str(
                                                         self.work / (role + ".img")))))]
            if not self.nine and not (self.guest == "2000" and tag in ("pnp2000", "source")):
                for dev in self.devices if storage else self.devices[:2]:
                    args += ["-device", device_arg(dev)]
            args += ["-trace", "usb_uas_command", "-D", str(self.logs / f"{tag}-uas.log")]
            mode = self.writer_trace_mode(tag, xhci)
            if mode:
                events = ("usb_xhci_oper_write", "usb_xhci_runtime_write", "usb_xhci_reset",
                          "usb_xhci_run", "usb_xhci_stop", "pci_cfg_write")
                if mode == "trb":
                    events += ("usb_xhci_fetch_trb", "usb_xhci_queue_event")
                for event in events:
                    args += ["-trace", event]
                args += ["-qmp", f"tcp:127.0.0.1:{self.writer_port},server=on,wait=off"]
        return args

    @staticmethod
    def writer_trace_mode(tag, xhci):
        mode = os.environ.get("RDCU_X98_WRITER_TRACE", "0")
        return mode if tag == "F1" and xhci and mode in ("1", "trb") else None

    def shot(self, label, **kwargs):
        return q.shot(self.qmp, str(self.screens / (label + ".png")),
                      str(self.work / "g.ppm"), **kwargs)

    def watch_lifecycle(self, stage, resets):
        with ExitStack() as connection:
            try:
                sock = connection.enter_context(
                    socket.create_connection(("127.0.0.1", self.lifecycle_port), timeout=5))
                monitor = connection.enter_context(sock.makefile("rwb"))
                monitor.readline()
                monitor.write(b'{"execute":"qmp_capabilities"}\n')
                monitor.flush()
                q._answer(monitor, "qmp_capabilities", False)
                receipt = watch_shutdown(sock, monitor, connection, resets)
            except (OSError, q.QmpError, ValueError) as exc:
                self.note(f"QMP lifecycle monitor unavailable: {exc}")
                return None
            stage.enter_context(connection.pop_all())
        return receipt

    def verify_uas(self, tag):
        prop = {"path": "/machine/peripheral/uas", "property": "attached"}
        proof = {"expected_mbps": 5000}
        try:
            proof["initial_attached"] = q.qmp(self.qmp, "qom-get", prop, timeout=5)
            if proof["initial_attached"] is False:
                q.qmp(self.qmp, "qom-set", dict(prop, value=True), timeout=5)
            proof["attached"] = q.qmp(self.qmp, "qom-get", prop, timeout=5)
            devices = q.hmp(self.qmp, "info usb", timeout=5)
            (self.logs / f"{tag}-usb.txt").write_text(devices, encoding="ascii", errors="backslashreplace")
            if proof["attached"] is not True:
                raise RuntimeError("attached did not read back true")
            if not re.search(r"(?m)\bSpeed 5000 Mb/s,.*\bID: uas[ \t\r]*$", devices):
                raise RuntimeError("info usb did not show UAS at 5000 Mb/s")
        except (OSError, q.QmpError, RuntimeError, ValueError) as exc:
            proof["error"] = str(exc)
            error = f"{tag}: UAS fixture: {exc}"
            self.result["uas_fixture_error"] = error
            raise RuntimeError(error) from exc
        finally:
            (self.logs / f"{tag}-uas-attach.json").write_text(
                json.dumps(proof, indent=2) + "\n", encoding="ascii")

    def hotplug(self, devs, tag):
        has_uas = any(dev["id"] == "uas" for dev in devs)
        try:
            for dev in devs:
                q.qmp(self.qmp, "device_add", dev, timeout=5)
        except (OSError, q.QmpError) as exc:
            if has_uas:
                self.result["uas_fixture_error"] = f"{tag}: UAS fixture device_add: {exc}"
            raise
        # Plain usb-uas needs its LUN before connecting electrically.
        if has_uas:
            self.verify_uas(tag)

    def remove_bot(self):
        q.qmp(self.qmp, "device_del", {"id": "bot"})
        until = time.monotonic() + 30
        while time.monotonic() < until:
            members = q.qmp(self.qmp, "qom-list", {"path": "/machine/peripheral"})
            if not any(m["name"] == "bot" for m in members):
                return
            time.sleep(1)
        raise RuntimeError("QMP did not remove the BOT device")

    def replug(self, tag):
        self.remove_bot()
        time.sleep(3)
        self.hotplug(DEVICES[-1:], tag)
        self.verify_uas(tag)

    def snapshot(self, tag):
        state = f"state {tag}REG.TXT"
        if self.x98_dir:
            state += " " + self.x98_dir
        return [state, f"exec {tag}TREE.TXT @:\\DEVTREE.EXE tree"]

    def setupapi(self, phase):
        # Windows Vista and later keep the driver store's work in setupapi.dev.log and
        # setupapi.app.log; a failed SetupCopyOEMInf is read from them (XP's is
        # PNPSET.TXT). Each phase has its own file names.
        if self.nine or self.guest in ("2000", "xp"):
            return []
        return [f"exec SAPIDEV{phase}.TXT !type %windir%\\inf\\setupapi.dev.log",
                f"exec SAPIAPP{phase}.TXT !type %windir%\\inf\\setupapi.app.log"]

    @staticmethod
    def rw(tag):
        return [f"rw UAS {tag}", f"rw BOT {tag}"]

    def extract(self):
        self.artifacts = fat_root(self.work / "evidence.img")
        for name, data in self.artifacts.items():
            if name == "RDTREE.EXE":
                arch = "64" if self.guest in X64 else "32"
                self.result["hashes"]["rig"][f"installed/RDCUTR{arch}.EXE"] = sha256(data).hexdigest()
            else:
                (self.logs / name).write_bytes(data)

    def wait_off(self, proc):
        if self.nine:
            tag = self.boots[-1]
            start = time.monotonic()
            cutoff = start + NINE_SHUTDOWN_ALLOWANCE
            for at in (60, 300, NINE_SHUTDOWN_ALLOWANCE):
                try:
                    return proc.wait(timeout=max(0, start + at - time.monotonic())) == 0
                except subprocess.TimeoutExpired:
                    if at == NINE_SHUTDOWN_ALLOWANCE:
                        break
                    try:
                        deadline = min(cutoff, start + at + 10)
                        self.shot(f"{tag}-shutdown-{at}", deadline=min(deadline, time.monotonic() + 3))
                        for query in ("registers", "irq"):
                            value = q.hmp(self.qmp, "info " + query, timeout=5,
                                          transaction_timeout=stalldump.remaining(deadline))
                            (self.logs / f"{tag}-shutdown-{at}-{query}.txt").write_text(
                                value, encoding="ascii", errors="backslashreplace")
                    except (OSError, q.QmpError, ValueError, RuntimeError):
                        pass
            return False
        if self.guest == "2000":
            # Match the already used Standard PC HAL power-off path.
            return run_e0.Reading.wait_off(self, proc, seconds=SHUTDOWN_ALLOWANCE)
        try:
            return proc.wait(timeout=SHUTDOWN_ALLOWANCE) == 0
        except subprocess.TimeoutExpired:
            return False

    def shutdown_failure(self, tag, proc, lines, receipt, resets):
        evidence = {"tails": {}}
        if proc.poll() is None:
            try:
                if self.shot(tag + "-shutdown-failed",
                             deadline=time.monotonic() + stalldump.CAPTURE_SECONDS) is not None:
                    evidence["screen"] = f"{tag}-shutdown-failed.png"
            except (OSError, q.QmpError, ValueError, RuntimeError) as exc:
                self.note(f"{tag}: shutdown screenshot unavailable: {exc}")
        for channel in ("debugcon", "serial"):
            source = self.work / f"{channel}-{tag}.log"
            if source.is_file():
                name = f"{tag}-shutdown-{channel}-tail.log"
                try:
                    with source.open("rb") as f:
                        f.seek(max(0, source.stat().st_size - SHUTDOWN_TAIL_BYTES))
                        tail = f.read(SHUTDOWN_TAIL_BYTES)
                    if tail:
                        (self.logs / name).write_bytes(tail)
                        evidence["tails"][channel] = name
                except OSError as exc:
                    self.note(f"{tag}: shutdown {channel} tail unavailable: {exc}")
        if self.guest == "98se" and tag == "final" and "X98 exit REMOVE.TXT 3" in lines:
            evidence["uninstall_restart_required"] = True
            self.note(f"{tag}: shutdown failed after uninstall requested restart; retaining incomplete verdict")
        evidence.update(lifecycle_evidence(proc.poll(), receipt, resets))
        return evidence

    def low_memory_watch(self, tag, proc):
        return stalldump.LowMemoryWatch(self.writer_port, proc, self.logs, tag)

    def dump_code(self, tag, registers, *, deadline):
        stalldump.dump_code(self.qmp, self.logs, tag, registers, deadline=deadline)

    def diagnose_stall(self, tag, *, deadline=None):
        start = time.monotonic()
        limit = start + stalldump.CAPTURE_SECONDS
        deadline = limit if deadline is None else min(deadline, limit)
        scale = max(0, deadline - start) / stalldump.CAPTURE_SECONDS

        def hmp_evidence(query, suffix, until):
            try:
                value = q.hmp(self.qmp, "info " + query, timeout=5,
                              transaction_timeout=stalldump.remaining(until))
            except stalldump.MONITOR_ERRORS:
                return ""
            (self.logs / f"{tag}-{suffix}.txt").write_text(
                value, encoding="ascii", errors="backslashreplace")
            return value

        def pause(until):
            delay = until - time.monotonic()
            if delay > 0:
                time.sleep(delay)

        modal = []
        visual_end = start + 6 * scale
        for i in (1, 2):
            if time.monotonic() >= visual_end:
                break
            frame = self.shot(f"{tag}-stall-{i}",
                              deadline=min(visual_end, time.monotonic() + 2 * scale))
            if self.nine and blue_message(frame):
                left = min(scale, visual_end - time.monotonic())
                text = ""
                if left > 0:
                    text = ocr(frame, self.work / f"{tag}-stall-{i}.ppm", timeout=left)
                modal.append(text or "ocr unavailable or empty")
            if i == 1:
                pause(min(start + 3 * scale, time.monotonic() + 2 * scale))
        status = hmp_evidence("status", "stall-status", min(start + 7 * scale, time.monotonic() + scale))
        hmp_evidence("irq", "stall-irq", min(start + 8 * scale, time.monotonic() + scale))
        registers = []
        register_start = time.monotonic()
        register_end = start + 23 * scale
        for i in range(1, 9):
            if i != 8:
                slot_end = min(register_end, register_start + (2 * i - 1) * scale)
            else:
                slot_end = register_end
            registers.append(hmp_evidence("registers", f"regs-{i}", min(slot_end, time.monotonic() + scale)))
            if i != 8:
                pause(min(register_end, register_start + 2 * i * scale))
        kind = stall_kind(status, registers, len(modal))
        if kind == "UNKNOWN":
            self.note(f"{tag}: insufficient stall classification evidence")
        self.dump_code(tag, next((sample for sample in reversed(registers) if sample), ""), deadline=deadline)
        return dict(kind=kind, modal=modal)

    def capture_stall(self, tag, stream, proc, gap, started, timed, *, deadline=None, capture_deadline=None):
        last_at, resumed_at = gap
        prefix = f"{tag}-episode-{len(self.result['stall_forensics']['episodes']) + 1}"
        episode = dict(boot=tag, step=tag, classification="UNKNOWN", recovered=False,
                       detected_host_s=round(last_at + STALL_S - started, 3),
                       forensics=[timed.relative_to(self.work).as_posix()])
        self.result["stall_forensics"]["episodes"].append(episode)
        self.result["heartbeat_liveness_ok"] = False
        try:
            if resumed_at is None:
                resumed_at = stream.resume_at()
            if resumed_at is None and proc.poll() is None:
                details = self.diagnose_stall(prefix, deadline=capture_deadline)
                episode.update(classification=details["kind"], modal=details["modal"])
                cutoff = last_at + (300 if self.nine else STALL_S)
                if deadline is not None:
                    cutoff = min(cutoff, deadline)
                while True:
                    resumed_at = stream.resume_at()
                    if (resumed_at is not None or proc.poll() is not None
                            or time.monotonic() >= cutoff):
                        break
                    time.sleep(max(0, min(1, cutoff - time.monotonic())))
        finally:
            episode["duration_s"] = round((resumed_at if resumed_at is not None
                                          else time.monotonic()) - last_at, 3)
            episode["recovered"] = resumed_at is not None
            episode["forensics"].extend(
                path.relative_to(self.work).as_posix()
                for folder in (self.logs, self.screens) for path in sorted(folder.glob(prefix + "-*"))
                if path.is_file() and path.suffix != ".part")
        if resumed_at is not None:
            self.note(f"{tag}: helper resumed after {episode['duration_s']} s (STALL-RECOVERED)")
            # Recheck later gaps while dispatching the resumed marker exactly once.
            stream.last_at = None
        return episode

    def boot(self, tag, body, storage=True, xhci=True, cut_after=None):
        if tag in self.resumed:
            self.note(f"{tag}: kept from the resumed snapshot, not run again")
            return
        self.boot_once(tag, body, storage, xhci, cut_after)
        self.done.append(tag)
        self.checkpoint(tag)

    def boot_budget(self, tag, body):
        seconds = boot_seconds(self.guest, body)
        if self.giveup and tag == "uninstalled":
            seconds += GIVEUP_TCG_MARGIN
        return seconds

    def boot_once(self, tag, body, storage=True, xhci=True, cut_after=None):
        seconds = self.boot_budget(tag, body)
        giveup_hold = self.giveup and tag == "uninstalled"
        empty_handback = self.empty_handback and tag == "uninstalled"
        firmware_attach = self.nine and xhci and tag not in ("pnp9x", "source") and not empty_handback
        copy_dirs = (r"F:\WIN98", r"G:\WIN98", r"E:\WIN98",
                     r"C:\WINDOWS\OPTIONS\CABS") if self.a.cd else ()
        # After an uninstall's restart Windows finds the driverless controller again and
        # opens its wizard; the uninstall refuses until it is finished (Next to Finish).
        wizard_boots = (("pnp9x", "source", "prime", "setup", "remove-retry", "uninstalled") if self.nine
                        else ("pnp2000", "source", "w2k-drives", "remove-retry", "remove-retry2",
                              "resume1", "resume2", "resume3", "reinstall", "uninstalled", "uninstalled2"))
        late = self.nine and tag == "late-pnp"
        policy = self.guest == "2000" and tag == "pnp"
        watch = late or policy or xhci and (self.nine or self.guest == "2000") and (
            tag in wizard_boots or empty_handback and self.guest == "98se")
        guard = (Keyguard(self.qmp, self.work / "guard.ppm", self.guest == "2000", copy_dirs,
                          W2K_SIGNING_STEPS if policy else (),
                          wizard_key="ret" if tag in ("w2k-drives", "remove-retry", "remove-retry2",
                                                      "resume1", "resume2", "resume3", "reinstall",
                                                      "uninstalled", "uninstalled2")
                          else "esc",
                          layout=self.p["layout"], late=late)
                 if watch else None)
        check_fault = None
        if guard and self.nine:
            fatal_watcher = run_e0.screens.Watcher(self.qmp, self.p["layout"], "9x", self.screens, self.note)
            fatal_watcher.prefix = tag + "-"
            check_fault = fatal_watcher.check_fatal_exception
        wizard_actions = []

        def wizard_note(text):
            wizard_actions.append(text)
            self.note(f"{tag}: {text}")

        def keep_dialog(screen, number):
            path = self.screens / f"{tag}-wizard-{number:02}.png"
            q.write_png(str(path), screen)
            return path.name
        disk_state = "attached" if storage else "detached"
        if storage and firmware_attach:
            disk_state = "scheduled after handoff"
        self.note(f"{tag}: {seconds} s recipe budget, cold boot, storage {disk_state}")
        session = f"{self.token}-{tag}"
        lines = []
        recipe = [f"say begin {session}", *body, f"off done {session}"]
        for name, steps in (("X98LEG.INI", startup_recipe(self.guest)), ("X98RUN.INI", recipe)):
            (self.media / name).write_bytes(("\r\n".join(steps) + "\r\n").encode("cp1252"))
        writer_trace = self.writer_trace_mode(tag, xhci)
        ports = (self.qmp, self.vnc + 5900, self.lifecycle_port)
        if writer_trace:
            ports += (self.writer_port,)
        for port in ports:
            if not q.port_free(port):
                raise RuntimeError(f"port {port} is in use")
        proc = q.start_qemu(self.a.qemu, self.qemu_args(tag, xhci, storage), self.work, tag,
                            self.qmp, guest=self.guest)
        serial = self.work / f"serial-{tag}.log"
        timed = self.logs / f"helper-{tag}.timed.tsv"
        active = poweroff = worker_failed = False
        done_samples = None
        shutdown_notes = []
        shutdown_failure = None
        cold_stop = None
        recipe_failure = None
        pre_exit_screen = None
        bootstrap = []
        bootstrap_error = None
        bot_flushed = bot_unmounted = None
        tree_attempted = set()
        cut_at = None
        cut_fired = False
        bios = self.logs / f"{tag}-bios.log"
        self.boots.append(tag)
        self.dir = str(self.work)
        seen = set()
        handoff = False
        started = time.monotonic()
        deadline = started + seconds
        reader = UpgradeReader(serial, self.work / f"debugcon-{tag}.log", timed,
                               started, lambda *_: None)
        stream = Dispatch(reader)
        begin, done = (f"X98 {word} {session}" for word in ("begin", "done"))

        def measuring():
            return active and not poweroff

        def handle(_at, line, *, live=True):
            nonlocal active, poweroff, done_samples, worker_failed, bootstrap_error
            nonlocal bot_flushed, bot_unmounted, pre_exit_screen, cut_at
            if BOOTSTRAP_SUCCESS.fullmatch(line.strip()):
                return
            if not active and line.startswith(("X98 bootstrap ", "X98 exit BOOTSTRP.TXT ")):
                bootstrap.append(line)
                if (line.startswith("X98 bootstrap launch failed ") or
                        (bootstrap_error is None and line.startswith("X98 exit BOOTSTRP.TXT "))):
                    bootstrap_error = line
                if live:
                    self.note(f"{tag}: {line}")
            elif (not active and bootstrap_error is None and self.guest == "2000"
                  and line == "X98 recipe stopped"):
                bootstrap_error = "X98 bootstrap stopped before launch; check the seed probe version"
            elif line.startswith("E0 NOTE exitwindows"):
                shutdown_notes.append(line)
            elif line.startswith("E0 BOOT "):
                active = True
            elif line == "E0 POWEROFF":
                poweroff = True
            elif line == "E0 NOTE upgrade-worker-failed":
                worker_failed = True
            elif active and line.startswith("X98 medium ") and guard:
                if (self.media / "W98CD/USBD.SYS").is_file():
                    guard.setup_medium = rf"{line[-1]}:\W98CD"
            elif active and line.startswith("X98 CD ") and guard:
                guard.setup_cd = line.removeprefix("X98 CD ")
                guard.copy_dirs = iter((guard.setup_cd, *copy_dirs))
            elif active and line.startswith("X98 ") and (line == begin or begin in lines):
                if line == "X98 recipe stopped":
                    worker_failed = True
                    return
                if live and line == begin and begin not in lines:
                    # A fast exit can take the display with it before the final dump.
                    try:
                        if self.shot(tag + "-pre-exit") is not None:
                            pre_exit_screen = f"{tag}-pre-exit.png"
                    except (OSError, q.QmpError, ValueError, RuntimeError) as exc:
                        self.note(f"{tag}: pre-exit screenshot unavailable: {exc}")
                lines.append(line)
                if line == begin and cut_after is not None and cut_at is None and live:
                    cut_at = time.monotonic() + cut_after
                if line == done:
                    done_samples = len(stream.heartbeats)
                if tag == "me-bot" and done_samples is None and not poweroff:
                    flushed = re.fullmatch(r"X98 bot-flushed ([D-Z])", line)
                    unmounted = re.fullmatch(r"X98 bot-unmounted ([D-Z])", line)
                    if flushed and live and bot_flushed is None:
                        if "firmware-attach" not in seen:
                            raise RuntimeError(f"{tag}: BOT flush without a fixture attach")
                        bot_flushed = flushed[1]
                        self.remove_bot()
                        seen.add("bot-remove")
                        self.note(f"{tag}: QMP removed flushed BOT fixture from {bot_flushed}:")
                    elif unmounted and "bot-remove" in seen and unmounted[1] == bot_flushed:
                        bot_unmounted = unmounted[1]
                        self.note(f"{tag}: guest confirmed BOT volume {bot_unmounted}: absent")
                if not live:
                    return
                if line == "X98 request attach" and "attach" not in seen:
                    # The empty handback has USB2 only. Its check needs the keyboard.
                    self.hotplug(self.devices[:2] if empty_handback else self.devices[2:], tag + "-attach")
                    self.note(f"{tag}: QMP attach completed")
                    seen.add("attach")
                elif line == "X98 request replug" and "replug" not in seen:
                    self.replug(tag + "-replug")
                    self.note(f"{tag}: QMP replug completed")
                    seen.add("replug")
                for marker, suffix in (("screen", "-desktop"), ("screen-end", "-after")):
                    if line == f"X98 {marker} {session}" and marker not in seen:
                        self.shot(tag + suffix)
                        seen.add(marker)
                for role in ("disk", "device"):
                    marker = f"tree-{role}"
                    if line == f"X98 {marker}" and marker not in tree_attempted:
                        tree_attempted.add(marker)
                        if self.shot(f"{tag}-{marker}") is not None:
                            seen.add(marker)
                            self.note(f"{tag}: {marker} screenshot retained")
                        else:
                            self.note(f"{tag}: {marker} screenshot unavailable")
                if giveup_hold and line == f"X98 giveup-ready {session}" and "giveup-ready" not in seen:
                    screen = guard.wizard_screen()
                    if screen is None:
                        raise RuntimeError(f"{tag}: Found New Hardware wizard absent before net start")
                    q.write_png(str(self.screens / "uninstalled-before-net-start.png"), screen)
                    seen.add("giveup-ready")
                if giveup_hold and line == "X98 exit NETSTART.TXT 0" and "giveup-ready" not in seen:
                    raise RuntimeError(f"{tag}: net start ran without a confirmed wizard")
                if giveup_hold and line == f"X98 giveup-read {session}" and "giveup-read" not in seen:
                    for name in ("CLIPDEM.TXT", "CLIPMODE.TXT", "NETSTART.TXT", "FINREST.TXT"):
                        if f"X98 exit {name} 0" not in lines:
                            raise RuntimeError(f"{tag}: missing successful {name} exit")
                    try:
                        screen = guard.wizard_screen()
                        if screen is not None:
                            q.write_png(str(self.screens / "uninstalled-unanswered-wizard.png"), screen)
                            seen.add("giveup-wizard")
                            self.note(f"{tag}: unanswered wizard screenshot retained")
                    except (OSError, q.QmpError, ValueError) as exc:
                        self.note(f"{tag}: unanswered wizard screenshot unavailable: {exc}")
                    seen.add("giveup-read")
                if late and line == f"X98 wizard-end {session}" and "wizard-end" not in seen:
                    self.shot(tag + "-wizard-end")
                    seen.add("wizard-end")

        first_episode = len(self.result["stall_forensics"]["episodes"])
        error = None
        stage = ExitStack()
        resets = deque(maxlen=1)
        sampler = None
        boot_ready = False
        exit_capture_deadline = None
        try:
            if writer_trace:
                sampler = self.low_memory_watch(tag, proc)
                sampler.start()
            reader.start()
            boot_ready = True
            receipt = self.watch_lifecycle(stage, resets)
            if (not self.nine and xhci and storage
                    and not (self.guest == "2000" and tag in ("pnp2000", "source"))):
                self.verify_uas(tag)
            while True:
                now = time.monotonic()
                if firmware_attach and not handoff and bios.is_file():
                    handoff = BIOS_HANDOFF in bios.read_bytes().splitlines()
                if handoff and now >= started + NINE_ATTACH_DELAY and "firmware-attach" not in seen:
                    if tag == "me-bot":
                        self.hotplug((*self.devices[:2], self.devices[-1]), tag)
                    else:
                        self.hotplug(self.devices if storage else self.devices[:2], tag)
                    self.note(f"{tag}: QMP USB attach after SeaBIOS disk handoff")
                    seen.add("firmware-attach")
                exit_code = proc.poll()
                exited = exit_code is not None
                if exited:
                    reader.close()
                deliver = (lambda at, line: handle(at, line, live=False)) if exited else handle
                gap = stream.advance(deliver, active=measuring)
                if gap is not None:
                    capture_deadline = min(deadline, time.monotonic() + stalldump.CAPTURE_SECONDS)
                    episode = self.capture_stall(tag, stream, proc, gap, started, timed,
                                                 deadline=deadline, capture_deadline=capture_deadline)
                    if not episode["recovered"] and not exited:
                        exit_capture_deadline = capture_deadline
                        raise RuntimeError(f"{tag}: Win32 helper silent for {STALL_S} s")
                    if episode["recovered"]:
                        deadline = max(deadline, now) + episode["duration_s"]
                        continue
                if bootstrap_error:
                    raise RuntimeError(f"{tag}: {bootstrap_error}")
                if cut_at is not None and now >= cut_at:
                    # Power loss: QEMU is stopped with no shutdown (the finally block), the
                    # guest's caches are lost, the disk overlay keeps what reached it.
                    if proc.poll() is not None:
                        raise RuntimeError(f"{tag}: QEMU had already exited when the power cut was due")
                    cut_fired = True
                    self.note(f"{tag}: power cut {cut_after} s after the recipe began")
                    break
                if done_samples is not None and poweroff:
                    if firmware_attach and "firmware-attach" not in seen:
                        raise RuntimeError(f"{tag}: no SeaBIOS disk handoff for USB attach")
                    if not self.wait_off(proc):
                        shutdown_failure = self.shutdown_failure(tag, proc, lines, receipt, resets)
                        if not (self.nine and tag in PRE_RDC_BOOTS and shutdown_failure.get("qemu_exit") is None):
                            raise RuntimeError(f"{tag}: Windows did not shut down cleanly")
                        # These boots run before any RDC file is installed (stock Windows, or
                        # stock plus xHCI98 3.6.0.0): a power-off stall there (issue 0074, seen
                        # on ME and 98 SE) says nothing about this package. The guest is
                        # cold-stopped (the boot's finally block stops QEMU) and the leg goes
                        # on; every boot after the install still needs a clean power-off.
                        cold_stop = dict(reason=cold_stop_reason(tag, self.guest),
                                         issue="0074", guest=self.guest,
                                         screen=shutdown_failure.get("screen"),
                                         registers=sorted(path.name for path in
                                                          self.logs.glob(f"{tag}-shutdown-*-registers.txt")))
                        self.note(f"{cold_stop['reason']} (issue 0074)")
                    if tag == "me-bot" and bot_unmounted is None:
                        raise RuntimeError(f"{tag}: missing guest BOT unmount receipt")
                    if policy and guard.answers != len(W2K_SIGNING_STEPS):
                        raise RuntimeError(f"{tag}: Windows 2000 signing settings were not confirmed")
                    if done_samples < 2:
                        raise RuntimeError(f"{tag}: helper has {done_samples} heartbeat samples at done (need two)")
                    heartbeat = heartbeat_gaps(stream.heartbeats)
                    if heartbeat["failures"]:
                        raise RuntimeError(f"{tag}: helper guest-tick gap {heartbeat['max_gap_ms']} ms")
                    break
                if worker_failed or exited or now > deadline:
                    if firmware_attach and not handoff:
                        raise RuntimeError(f"{tag}: no SeaBIOS disk handoff for USB attach")
                    # Collect evidence before the host can generate its own quit event.
                    if not exited:
                        exit_code = proc.poll()
                    recipe_failure = lifecycle_evidence(exit_code, receipt, resets)
                    events = [event for event in (recipe_failure["qmp_reset"], recipe_failure["qmp_shutdown"])
                              if event is not None]
                    if exit_code is not None:
                        cause, detail = "qemu-exit", f"QEMU process exit {exit_code}"
                    elif worker_failed:
                        cause, detail = "helper-failure", "helper failure"
                    elif events:
                        cause, detail = "qmp-lifecycle", "QMP lifecycle event"
                    else:
                        cause, detail = "recipe-timeout", "recipe timeout"
                    event_details = [f"QMP {event['event']} ({event.get('data', {}).get('reason', 'reason unavailable')})"
                                     for event in events]
                    last_marker = next((line for line in reversed(lines) if not line.startswith("X98 request ")),
                                       None)
                    begin_seen = begin in lines
                    recipe_failure.update(cause=cause, begin_seen=begin_seen, last_marker=last_marker,
                                          pre_exit_screen=pre_exit_screen)
                    details = [detail, *event_details, "begin seen" if begin_seen else "begin missing",
                               f"last completed marker {last_marker or 'none'}"]
                    raise RuntimeError(f"{tag}: guest recipe did not reach {session} ({', '.join(details)})")
                setup_started = f"X98 setup-start {session}" in lines
                if (guard and (not giveup_hold or "giveup-read" in seen)
                        and (not late or "attach" in seen)
                        and (not empty_handback or begin not in lines)
                        and (not setup_started or self.guest == "98se")
                        and (not policy or f"X98 policy {session}" in lines)):
                    try:
                        guard.answer(keep_dialog, wizard_note, disk_only=setup_started,
                                     check_fault=check_fault)
                    except (OSError, q.QmpError, ValueError):
                        pass
                time.sleep(1)
        except Exception as exc:
            error = str(exc)
            if boot_ready and proc.poll() is None:
                capture_deadline = exit_capture_deadline
                if capture_deadline is None:
                    capture_deadline = time.monotonic() + stalldump.CAPTURE_SECONDS
                try:
                    self.shot(tag + "-stopped", deadline=capture_deadline)
                except (OSError, q.QmpError, ValueError, RuntimeError):
                    pass
                if (not lines or done in lines) and len(self.result["stall_forensics"]["episodes"]) == first_episode:
                    try:
                        for sample in (1, 2):
                            status = q.hmp(self.qmp, "info registers", timeout=5,
                                           transaction_timeout=stalldump.remaining(capture_deadline))
                            (self.logs / f"{tag}-regs-{sample}.txt").write_text(
                                status, encoding="ascii", errors="backslashreplace")
                            if sample == 1:
                                time.sleep(min(2, stalldump.remaining(capture_deadline)))
                        self.dump_code(tag, status, deadline=capture_deadline)
                    except (OSError, q.QmpError, ValueError, RuntimeError):
                        pass
            raise
        finally:
            if sampler is not None:
                sampler.stop.set()
            try:
                with stage:
                    q.stop_qemu(proc, self.qmp)
            finally:
                try:
                    if sampler is not None:
                        sampler.join()
                    if proc.poll() is not None:
                        stalldump.clear_pending(self.logs, tag)
                finally:
                    if boot_ready:
                        reader.close()
            try:
                # After exit, save receipts without sending commands to the guest.
                # A terminal stall was already charged on the live path.
                episodes = self.result["stall_forensics"]["episodes"]
                terminal = len(episodes) > first_episode and not episodes[-1]["recovered"]
                while (gap := stream.advance(lambda at, line: handle(at, line, live=False),
                                             active=lambda: not terminal and measuring())) is not None:
                    self.capture_stall(tag, stream, proc, gap, started, timed)
                    if gap[1] is None and not episodes[-1]["recovered"]:
                        terminal = True
            except RuntimeError as exc:
                if error is None:
                    error = str(exc)
                    raise
            finally:
                heartbeat = heartbeat_gaps(stream.heartbeats)
                episodes = self.result["stall_forensics"]["episodes"][first_episode:]
                liveness = not episodes and not heartbeat["failures"] and (
                    cut_fired or done_samples is not None and done_samples >= 2)
                self.result["heartbeat_liveness_ok"] &= liveness
                boot = dict(lines=lines, helper_boot=active, actions=sorted(seen), storage=storage,
                            heartbeat=heartbeat, heartbeat_liveness_ok=liveness,
                            helper_poweroff=poweroff, helper_shutdown=shutdown_notes,
                            verdict=("STALL-RECOVERED" if episodes and all(e["recovered"] for e in episodes)
                                     else "FAIL" if error or not liveness else "PASS"))
                if bootstrap:
                    boot["bootstrap"] = bootstrap
                if bot_flushed is not None:
                    boot["bot_control"] = {"flushed": bot_flushed, "unmounted": bot_unmounted}
                if shutdown_failure is not None:
                    boot["shutdown_failure"] = shutdown_failure
                if cold_stop is not None:
                    boot["cold_stop"] = cold_stop
                if cut_fired:
                    boot["power_cut"] = cut_after
                if recipe_failure is not None:
                    boot["recipe_failure"] = recipe_failure
                if episodes:
                    boot["stall_forensics"] = {"episodes": episodes}
                if error:
                    boot["error"] = error
                if wizard_actions:
                    boot["wizard_actions"] = wizard_actions
                self.result["boots"][tag] = boot
                self.extract()

    def text(self, name):
        data = self.artifacts.get(name, b"")
        return data.decode("utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff"))
                           else "cp1252", "replace")

    def status(self, boot, name):
        lines = self.result["boots"].get(boot, {}).get("lines", [])
        matches = [l.removeprefix(f"X98 exit {name} ") for l in lines if l.startswith(f"X98 exit {name} ")]
        return int(matches[0]) if len(matches) == 1 and matches[0].isdigit() else None

    def require_success(self, boot, *names):
        for name in names:
            code = self.status(boot, name)
            if code not in (0, 3):
                raise RuntimeError(f"{boot}: prerequisite {name} exit {code}")
            console_log = {"SOURCE.TXT": "X98INST.LOG", "SOURCU.TXT": "X98UNIN.LOG"}.get(name)
            if console_log:
                logged = gate_logged_exit(self.text(console_log))
                if logged not in (0, 3) or (not self.nine and logged != code):
                    raise RuntimeError(f"{boot}: prerequisite {name} exit {code}, {console_log} exit {logged}")

    def install_x98(self):
        # The pinned 98 SE base already has NUSB 3.3.
        command = r"@:\XPSIGN.EXE" if self.guest == "xp" else source_command(self.guest)
        settle = 75 if self.guest == "2000" else 35
        recipe = [f"sleep {settle}", f"say screen {self.token}-source", "sleep 5", "cwd X98",
                  f"exec SOURCE.TXT {command}", f"say screen-end {self.token}-source", "sleep 5",
                  "x98log X98INST.LOG"]
        if self.nine:
            recipe += ["state X98SRC.TXT"]
        if self.guest in LEGACY_NT:
            recipe += [r"exec PNPSRC.TXT !type %windir%\setupapi.log"]
        self.boot("source", recipe, storage=self.guest not in (*NINE, "2000"))
        self.require_success("source", "SOURCE.TXT")
        if self.nine:
            self.x98_dir = gate_x98_install_dir(self.text("X98SRC.TXT"))

    def signing(self):
        body = ["sleep 20", "exec BCD.TXT bcdedit /set testsigning on"]
        native = self.guest == "1064"
        if native:
            body = ["sleep 20", *self.snapshot("N0"), *self.rw("N0"), *body[1:]]
        names = ["BCD.TXT"]
        for i, cert in enumerate((r"X98\nt-x64\xhci98-test.cer", r"PKG\nt-x64\rdcutest.cer",
                                  r"PKG\USBDRV\rdc-usb-function-drivers.cer")):
            if not (self.media / cert.replace("\\", "/")).is_file():
                if i < 2:
                    raise FileNotFoundError(cert)
                continue
            for store, suffix in (("Root", "R"), ("TrustedPublisher", "P")):
                name = f"CERT{i}{suffix}.TXT"
                body.append(f"exec {name} certutil -addstore -f {store} @:\\{cert}")
                names.append(name)
        self.boot("sign", body, storage=native, xhci=native)
        self.require_success("sign", *names)

    def read_leg(self):
        if self.nine:
            self.boot("pnp9x", ["sleep 65", f"say screen {self.token}-pnp9x", "sleep 5"],
                      storage=False)
        if self.guest in X64:
            self.signing()
        if self.guest in LEGACY_NT:
            pnp = [r"exec PNP.TXT regedit /s @:\QUIETPNP.REG"]
            if self.guest == "2000":
                pnp += ["sleep 30", f"say policy {self.token}-pnp",
                        "exec SIG.TXT rundll32.exe shell32.dll,Control_RunDLL sysdm.cpl",
                        "sleep 125", f"say screen-end {self.token}-pnp"]
            else:
                # A quick registry import can finish before the second heartbeat.
                pnp.append("sleep 3")
            self.boot("pnp", pnp, storage=False, xhci=False)
            self.require_success("pnp", "PNP.TXT")
        if self.guest == "2000":
            self.boot("pnp2000", ["sleep 90", f"say screen {self.token}-pnp2000"], storage=False)
        self.install_x98()
        if self.guest == "me":
            self.boot("me-bot", ["sleep 75", *self.snapshot("M0"), "rw BOT M0", "flush-bot remove"])
            self.verify_bot_control()
        if self.guest == "2000":
            self.boot("w2k-drives", ["sleep 120", *self.snapshot("W0")])
        pre = ["sleep 75", *self.snapshot("P0"), *self.rw("P0")]
        if self.streams_off:
            pre.append(STREAMS_OFF)
        front = setup_front(self.guest)
        command = (r"@:\XPSIGN.EXE --setup @" if self.guest == "xp"
                   else f"{front} {setup_args(self.mode, self.guest)}")
        self.result["setup_command"] = command
        setup = ["cwd PKG"]
        if self.nine or self.guest == "xp":
            setup.append(f"say setup-start {self.token}-setup")
        setup.append(f"exec SETUP.TXT {command}")
        if self.guest == "xp":
            setup += [f"say screen-end {self.token}-setup",
                      r"exec PNPSET.TXT !type %windir%\setupapi.log"]
        setup += ["log SETUP.LOG", *self.setupapi("S")]
        if self.force_rb:
            setup += [FAKE_FILTER, r"exec DELINF.TXT cmd.exe /d /c @:\DELINF.CMD"]
        if self.force_uas:
            setup.append(r"exec UASFAIL.TXT cmd.exe /d /c @:\UASFAIL.CMD")
        setup += ["sleep 20", *self.snapshot("S1")]
        if self.mode == "present":
            self.boot("setup", pre + setup)
        else:
            if self.mode == "gone":
                pre += ["cwd X98",
                        f"exec SOURCU.TXT {source_command(self.guest, uninstall=True)}",
                        "x98log X98UNIN.LOG"]
            self.boot("prime", pre)
            if self.mode == "gone":
                self.require_success("prime", "SOURCU.TXT")
            if self.nine:
                self.x98_dir = gate_x98_install_dir(self.text("P0REG.TXT")) or self.x98_dir
            self.boot("setup", ["sleep 75", *self.snapshot("P1"), *setup], storage=False)
        if self.nine:
            self.x98_dir = gate_x98_install_dir(self.text("P0REG.TXT")) or self.x98_dir
        if self.guest == "xp":
            prompts = re.findall(r"(?m)^XP signing subject: ([^\r\n]+)\r?\nXP signing click sent",
                                 self.text("SETUP.TXT"))
            self.result["xp_setup_prompt_answers"] = prompts
        if self.streams_off:
            self.require_success("setup", "STRMOFF.TXT")
        if self.force_rb:
            self.require_success("setup", "FAKEFLT.TXT", "DELINF.TXT")
        if self.force_uas:
            self.require_success("setup", "UASFAIL.TXT")
        setup_exit = self.status("setup", "SETUP.TXT")
        if self.guest == "xp" and gate_xp_signing_wait(
                setup_exit, self.text("SETUP.TXT"), self.text("SETUP.LOG")):
            self.result["setup_companion_exit"] = setup_exit
            raise RuntimeError(f"setup: XP companion exit {setup_exit}")
        self.result["setup_exit"] = setup_exit
        for n in range(1, 6):
            tag = f"F{n}"
            self.boot(tag, ["sleep 80", *self.snapshot(tag), f"log {tag}SETUP.LOG",
                            *([f"regdump {tag}ARP.TXT {X98_ARP}"]
                              if self.force_rb or self.force_uas else [])],
                      storage=self.mode == "present")
            trigger = gate_trigger(self.text(tag + "REG.TXT"))
            self.result["finish"] = {"boot": tag, "trigger": trigger}
            if trigger is not True:
                break
        session = self.token + "-final"
        may_attach = self.mode == "present" or trigger is False
        actions = (["say request attach", "sleep 80"]
                   if may_attach and self.mode != "present" else [])
        final_storage = self.mode == "present"
        if self.nine and self.mode != "present" and may_attach and setup_exit in (0, 3):
            self.boot("late-pnp", ["sleep 75", "say request attach",
                                   f"sleep {LATE_WIZARD_SECONDS}",
                                   f"say wizard-end {self.token}-late-pnp", "sleep 5"],
                      storage=False)
            actions = []
            final_storage = True
        replug = ["say request replug", "sleep 75"] if may_attach else []
        menus = []
        if setup_exit in (0, 3) and trigger is False:
            for role in ("disk", "device"):
                menus.append(f"treemenu {role}")
        uninstall = f"{front} /unattended /uninstall /yes"
        capture = self.guest == "2000" and self.mode == "late"
        before = self.snapshot("UB") if capture else []
        after = self.snapshot("UR") if capture else []
        no_logon = []
        if self.single == "nologon":
            no_logon.append(r"exec NOSHIFT.TXT regedit /s @:\NOSHIFT.REG")
            if self.guest == "xp":
                no_logon.append(f"exec NOLGUSR.TXT net user {NO_LOGON_ACCOUNT} /add")
                no_logon.append(r'exec NOLGRST.TXT schtasks /create /tn RDCURST /sc ONSTART '
                                r'/ru SYSTEM /tr "cmd.exe /d /c @:\NOLGRST.CMD"')
        self.boot("final", ["sleep 75", *actions, *self.snapshot("A0"),
                            *([f"regdump A0ARP.TXT {X98_ARP}"]
                              if self.force_rb or self.force_uas else []),
                            *replug, *self.snapshot("A1"), *menus,
                            *self.rw("A1"), f"say screen {session}", "sleep 5",
                            *before, "cwd PKG", f"exec REMOVE.TXT {uninstall}",
                            *([GIVEUP_BLOCK] if self.giveup else []),
                            "log REMOVE.LOG", *self.setupapi("U"), *after,
                            *([f"exec SETEARLY.TXT {front} /unattended", "log SETEARLY.LOG"]
                              if self.single == "setup" else []),
                            *no_logon],
                   storage=final_storage)
        self.result["uninstall_exit"] = self.status("final", "REMOVE.TXT")
        if self.giveup:
            if self.result["uninstall_exit"] != 3:
                raise RuntimeError("final: give-up reading needs an armed uninstall journal (exit 3)")
            if self.status("final", "FINBLOCK.TXT") != 0:
                raise RuntimeError("final: could not block rdcufin startup with the ClipSrv dependency")
        if self.guest == "xp" and self.single == "nologon":
            self.require_success("final", "NOSHIFT.TXT", "NOLGUSR.TXT", "NOLGRST.TXT")
        if self.single:
            self.single_run(uninstall)
        elif not self.nine and self.result["uninstall_exit"] == 4:
            # The wizards Windows opens for the removed devices must be finished first (keyguard).
            self.boot("remove-retry", ["sleep 240", "cwd PKG", f"exec REMOVE2.TXT {uninstall}",
                                       "log REMOVE2.LOG", *(self.snapshot("UR2") if capture else [])])
            self.result["uninstall_retry_exit"] = self.status("remove-retry", "REMOVE2.TXT")
            if self.result["uninstall_retry_exit"] == 4:
                # Windows 2000 keeps a cancelled install pending until the next
                # start: the first run then only asks for a restart, the second
                # removes and may ask for one more (a service marked for deletion).
                self.boot("remove-retry2", ["sleep 240", "cwd PKG", f"exec REMOVE3.TXT {uninstall}",
                                            "log REMOVE3.LOG"])
                self.result["uninstall_retry2_exit"] = self.status("remove-retry2", "REMOVE3.TXT")
        final_boot = "uninstalled2" if self.giveup else "uninstalled"
        session = f"{self.token}-{final_boot}"
        handback = ["say request attach", "sleep 50"] if self.empty_handback else ["sleep 70"]
        finish_read = []
        last_exit = self.result.get("uninstall_retry2_exit",
                                    self.result.get("uninstall_retry_exit", self.result["uninstall_exit"]))
        if self.guest in LEGACY_NT and not self.single and last_exit == 3:
            finish_read = ["sleep 480", r"regdump U0JRN.TXT Software\RdcUsb", "log U0RUN.LOG"]
        if self.giveup:
            self.read_giveup()
            finish_read = ["sleep 480", r"regdump U0JRN.TXT Software\RdcUsb\Uninstall", "log U0RUN.LOG"]
        self.boot(final_boot, [*handback, *finish_read, *self.snapshot("U0"),
                              f"say screen {session}", "sleep 5"],
                  storage=not self.empty_handback)
        if self.single == "setup" and self.result.get("single", {}).get("closed"):
            self.reinstall()

    def read_giveup(self):
        session = f"{self.token}-uninstalled"
        self.boot("uninstalled", [f"sleep {GIVEUP_WIZARD_SECONDS}", f"say giveup-ready {session}",
                                  f"sleep {GIVEUP_CONFIRM_SECONDS}", GIVEUP_CLIP_DEMAND,
                                  GIVEUP_CLIP_MODE, "exec NETSTART.TXT net start rdcufin",
                                  f"sleep {GIVEUP_HOLD_SECONDS}", *self.snapshot("U1"),
                                  r"regdump U1JRN.TXT Software\RdcUsb\Uninstall",
                                  r"regdump U1NODE.TXT SYSTEM\CurrentControlSet\Enum\Root\LEGACY_RDCUFIN",
                                  "log U1RUN.LOG", GIVEUP_RESTORE, f"say giveup-read {session}",
                                  f"sleep {GIVEUP_ANSWER_SECONDS}"])

    # ---- the single-run uninstall (design record 0002 section 9.13) ----------------------

    def resume_body(self, label):
        """What one start after an armed uninstall records: the logon time, the journal and the
        result under Software\\RdcUsb, the system folder's resume files, the services and the
        finisher's own log, after a wait long enough for the service to finish (TCG)."""
        return [f"regdump {label}ERL.TXT Software\\RdcUsb", f"exec {label}LGN.TXT !echo %date% %time%",
                "sleep 480",
                f"regdump {label}JRN.TXT Software\\RdcUsb",
                f"exec {label}FIL.TXT !dir /b %windir%\\system32\\rdcufin.exe %windir%\\rdcuuni.bot",
                f"regdump {label}SMG.TXT SYSTEM\\CurrentControlSet\\Control\\Session Manager",
                f"log {label}RUN.LOG", *self.snapshot(label)]

    def journal_state(self, name):
        """The uninstall journal's State from a regdump file: None when the journal is absent,
        'unread' when the dump is empty (a missing dump never reads as an absent journal)."""
        return single_run.journal_state(self.text(name))

    def idle_boot(self, tag, seconds):
        """A start at which nobody logs on (Shift held against the autologon), left idle for the
        finishing service, then powered down: the resume must not depend on a logon."""
        self.boots.append(tag)
        self.dir = str(self.work)
        # A recipe left from the boot before must not run if the autologon is not stopped.
        session = f"{self.token}-{tag}"
        for name, steps in (("X98LEG.INI", startup_recipe(self.guest)),
                            ("X98RUN.INI", [f"say begin {session}", *self.resume_body("R1"),
                                            f"off done {session}"])):
            (self.media / name).write_bytes(("\r\n".join(steps) + "\r\n").encode("cp1252"))
        self.note(f"{tag}: idle start, Shift held, {seconds} s")
        proc = q.start_qemu(self.a.qemu, self.qemu_args(tag, True, True), self.work, tag, self.qmp,
                            guest=self.guest)
        shots = []
        early = []
        shift_errors = 0
        started = time.monotonic()
        try:
            try:
                reply = q.qmp(self.qmp, "send-key", {"keys": [{"type": "qcode", "data": "shift"}],
                                                      "hold-time": seconds * 1000}, allow_error=True)
                shift_errors += 1 if isinstance(reply, dict) and "error" in reply else 0
            except (OSError, q.QmpError, ValueError, RuntimeError):
                shift_errors += 1
            end = time.monotonic() + seconds
            while time.monotonic() < end and proc.poll() is None:
                try:
                    reply = q.qmp(self.qmp, "input-send-event", {"events": [
                        {"type": "key", "data": {"down": True, "key": {"type": "qcode", "data": "shift"}}}]},
                                  allow_error=True)
                    shift_errors += 1 if isinstance(reply, dict) and "error" in reply else 0
                except (OSError, q.QmpError, ValueError, RuntimeError):
                    shift_errors += 1
                time.sleep(2)
                # A look once the start has settled (the finishing service may restart the guest
                # before the last look), so the screen the leg waited at is on record.
                if not early and time.monotonic() > started + IDLE_EARLY_LOOK_SECONDS and seconds > 2 * IDLE_EARLY_LOOK_SECONDS:
                    early.append(self.shot(tag + "-logon-screen-early"))
                if not shots and time.monotonic() > end - 15:
                    shots.append(self.shot(tag + "-logon-screen"))
            if proc.poll() is None:
                q.qmp(self.qmp, "system_powerdown", allow_error=True)
                for _ in range(90):
                    if proc.poll() is not None:
                        break
                    time.sleep(2)
        finally:
            q.stop_qemu(proc, self.qmp)
        serial = self.work / f"serial-{tag}.log"
        helper_lines = sum(1 for line in (serial.read_text(errors="replace").splitlines()
                                          if serial.is_file() else []) if "X98 " in line)
        self.result["boots"][tag] = dict(lines=[], helper_boot=False, actions=["idle-no-logon"],
                                         storage=True, heartbeat={}, heartbeat_liveness_ok=True,
                                         helper_poweroff=False, helper_shutdown=[], verdict="PASS",
                                         idle_seconds=seconds, shift_errors=shift_errors,
                                         helper_lines=helper_lines,
                                         screens=[*([tag + "-logon-screen-early"] if early else []),
                                                  *([tag + "-logon-screen"] if shots else [])])
        return shift_errors, helper_lines

    def single_run(self, uninstall):
        """After the first uninstall run armed the resume (exit 3): no second run by the user.
        The service finishes at the next start (or, after a power cut or no logon, at the one
        after); a Setup run before the restart is refused (variant setup)."""
        variant = self.single
        restore_autologon = self.guest == "xp" and variant == "nologon"
        code = self.result["uninstall_exit"]
        record = self.result.setdefault("single", {"variant": variant, "first_exit": code,
                                                    "resume": []})
        if variant == "setup":
            record["early_setup_exit"] = self.status("final", "SETEARLY.TXT")
        # XP still needs the idle boot and task cleanup if uninstall did not arm.
        if code not in (3, 0) and not restore_autologon:
            return
        closed = code == 0 and not restore_autologon
        for n in (1, 2, 3):
            if closed:
                break
            tag = f"resume{n}"
            label = f"R{n}"
            if variant == "nologon" and n == 1:
                errors, helper = self.idle_boot(tag, NO_LOGON_IDLE_SECONDS) or (0, 0)
                record["resume"].append({"boot": tag, "state": "idle (no logon)",
                                         "shift_errors": errors, "helper_lines": helper})
                continue
            cut = 60 if variant == "powerloss" and n == 1 else None
            body = self.resume_body(label)
            delete_task = restore_autologon and n == 2
            if delete_task:
                body[:0] = ["exec NOLGDEL.TXT schtasks /delete /tn RDCURST /f",
                            f"exec NOLGUSD.TXT net user {NO_LOGON_ACCOUNT} /delete"]
            self.boot(tag, body, cut_after=cut)
            if delete_task:
                self.require_success(tag, "NOLGDEL.TXT", "NOLGUSD.TXT")
            if cut is not None:
                record["resume"].append({"boot": tag, "state": "power cut", "cut_after": cut,
                                         "qemu_alive": self.result["boots"].get(tag, {}).get("power_cut") is not None,
                                         "early_state": self.journal_state(f"{label}ERL.TXT")})
                continue
            state = self.journal_state(f"{label}JRN.TXT")
            record["resume"].append({"boot": tag, "state": state,
                                     "early_state": self.journal_state(f"{label}ERL.TXT")})
            closed = state is None
            if code != 3:
                break
        record["closed"] = closed

    def reinstall(self):
        """Variant setup, after the removal was read clean: Setup installs again."""
        front = setup_front(self.guest)
        # On XP the signing prompts need the rig's answerer, as the first Setup does.
        command = r"@:\XPSIGN.EXE --setup @ --install" if self.guest == "xp" else f"{front} /unattended"
        self.boot("reinstall", ["sleep 60", "cwd PKG", f"exec REINST.TXT {command}",
                                "log REINST.LOG", "sleep 20", *self.snapshot("RI"),
                                "regdump RIJRN.TXT Software\\RdcUsb"])
        self.result["single"]["reinstall_exit"] = self.status("reinstall", "REINST.TXT")

    def verify_bot_control(self):
        boot = self.result["boots"]["me-bot"]
        letter = boot.get("bot_control", {}).get("unmounted")
        try:
            if not valid_challenge(self.challenge):
                raise ValueError(f"expected a {CHALLENGE_BYTES}-byte challenge")
            challenge = self.challenge.read_bytes()
            disk = fat_root(self.work / "bot.img").get("M0B.BIN")
        except (OSError, ValueError) as exc:
            raise RuntimeError(f"me-bot: cannot read BOT control fixture: {exc}") from exc
        if (not letter or self.text("M0RW.TXT").splitlines() != [f"rw\tBOT\t{letter}\t1"]
                or self.artifacts.get("M0B.BIN") != challenge or disk != challenge):
            raise RuntimeError("me-bot: BOT challenge write or retained readback missing or different")
        (self.work / "M0B.BIN.disk").write_bytes(disk)
        boot["bot_control"]["sha256"] = sha256(disk).hexdigest()
        self.note(f"me-bot: detached BOT challenge verified on {letter}:")

    def evaluate(self, error):
        for role, suffix in (("uas", "U"), ("bot", "B")):
            image = self.work / f"{role}.img"
            if not image.exists():
                continue
            for name, data in fat_root(image).items():
                if name in ("P0" + suffix + ".BIN", "A1" + suffix + ".BIN"):
                    (self.work / (name + ".disk")).write_bytes(data)
                    self.result["disk_sha256"][name] = sha256(data).hexdigest()
        self.result["readback_sha256"] = {name: q.sha256_file(self.logs / name)
                                         for name in self.artifacts if name.endswith(".BIN")}
        uas_trace = self.logs / "final-uas.log"
        self.result["uas_trace"] = next(
            (line for line in uas_trace.read_text(errors="replace").splitlines()
             if "usb_uas_command " in line), None) if uas_trace.exists() else None
        for phase, boot in self.result["boots"].items():
            for line in boot["lines"]:
                if line.startswith("X98 exit ") and line.endswith(" 0"):
                    name = line.split()[2]
                    if name.endswith("TREE.TXT") and (
                            not self.giveup or name != "U0TREE.TXT" or phase == "uninstalled2"):
                        self.result.setdefault("tree_reads", []).append(name)
                        tag = name.removesuffix("TREE.TXT")
                        absent = gate_registry_only(self.text(tag + "REG.TXT"), self.text(name))
                        if self.text(name) and self.text(tag + "REG.TXT"):
                            (self.logs / (tag + "-registry-only.txt")).write_text(
                                "\n".join(absent) + "\n", encoding="utf-8")
        actions = self.result["boots"].get("final", {}).get("actions", ())
        self.result["tree_screenshots"] = [role for role in ("disk", "device")
                                           if f"tree-{role}" in actions]
        if self.giveup:
            actions = self.result["boots"].get("uninstalled", {}).get("actions", ())
            self.result["giveup_wizard"] = ("giveup-wizard" in actions and
                                            (self.screens / "uninstalled-unanswered-wizard.png").is_file())
        checks = gate_checks(self.result, self.text)
        if self.single:
            status, evidence = single_run.check(
                self.result.get("single"), self.result, self.text,
                lambda name: (self.screens / name).is_file())
            checks["single-run"] = {"status": {True: "PASS", False: "FAIL", None: "NOT-READ"}[status],
                                    "evidence": evidence}
        self.result["checks"] = checks
        rig_error = self.result.get("uas_fixture_error") or error
        if rig_error:
            self.result["rig_error"] = str(rig_error)
        # Issue 0089: the forced-failure leg is decided by its own checks only; the others
        # stay recorded.
        decide = ({name: checks.get(name, {"status": "NOT-READ"}) for name in FORCE_RB_CHECKS}
                  if self.force_rb else checks)
        if self.streams_off:
            decide = {name: check for name, check in decide.items()
                      if name not in STREAMS_OFF_UNJUDGED}
        statuses = {check["status"] for check in decide.values()}
        self.result["verdict"] = (
            "RIG" if rig_error else "FAIL" if not self.result.get("heartbeat_liveness_ok", True)
            or self.result.get("stall_forensics", {}).get("episodes") or "FAIL" in statuses
            else "PASS" if statuses == {"PASS"} else "INCOMPLETE")
        for name, check in checks.items():
            self.note(f"{name} {check['status']} {check['evidence']}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("leg")
    for flag in ("base", "cd", "package", "x98", "probe", "tree", "seed", "fixtures", "work"):
        p.add_argument("--" + flag, type=Path, required=flag != "cd")
    p.add_argument("--qemu", required=True)
    p.add_argument("--port", type=int, required=True)
    p.add_argument("--snap-dir", type=Path, help="keep a snapshot of the working folder after each clean boot")
    p.add_argument("--snap-keep", type=int, default=3, help="snapshots kept (default 3)")
    p.add_argument("--resume-store", type=Path, help="the snapshot folder of an earlier run")
    p.add_argument("--resume-from", help="boot tag to resume after, or latest")
    a = p.parse_args()
    if bool(a.resume_store) != bool(a.resume_from):
        p.error("--resume-store and --resume-from go together")
    if a.snap_keep < 1:
        p.error("--snap-keep must be at least 1")
    if a.snap_dir and (a.work.resolve() in (a.snap_dir.resolve(), *a.snap_dir.resolve().parents)
                       or a.snap_dir.resolve() in a.work.resolve().parents):
        p.error("--snap-dir must lie outside the work folder")
    legs = json.loads((HERE / "legs.json").read_text())
    leg = legs.get(a.leg)
    if leg is None or not os.environ.get("GUESTQ_ID") or not os.environ.get("GUESTQ_MACHINE"):
        p.error("a matching guest queue job is required")
    a.work.mkdir(parents=True, exist_ok=True)
    required = ("machine", "guest", "mode", "uas_before", "uas_after")
    missing = [name for name in required if not isinstance(leg.get(name), str) or not leg[name]]
    result_path = a.work / "result.json"
    if missing:
        result = {"leg": a.leg, "verdict": "RIG", "rig_error": "missing or invalid leg fields: " + ", ".join(missing)}
        result_path.write_text(json.dumps(result, indent=2) + "\n", encoding="ascii")
        print("RIG " + result["rig_error"], flush=True)
        return 1
    queue_machine = leg["machine"]
    site_file = os.environ.get("RDCU_X98_SITE")
    if site_file:
        try:
            site = json.loads(Path(site_file).read_text(encoding="utf-8-sig"))
            if site.get("placement"):
                queue_machine = site["queue_machine"]
        except (OSError, ValueError, KeyError, AttributeError) as exc:
            p.error(f"cannot read xHCI98 queue placement from site: {exc}")
    if os.environ["GUESTQ_MACHINE"] != queue_machine:
        p.error("a matching guest queue job is required")
    r = Reading(a, leg)
    error = None
    try:
        r.prepare()
        r.read_leg()
    except Exception as exc:
        error = exc
        r.note(f"RIG {exc}")
    try:
        r.evaluate(error)
    except Exception as exc:
        r.result.update(verdict="RIG", rig_error=str(exc),
                        checks=gate_checks(r.result, lambda _name: ""))
        r.note(f"RIG collecting evidence: {exc}")
    result_path.write_text(json.dumps(r.result, indent=2) + "\n", encoding="ascii")
    return {"PASS": 0, "FAIL": 2, "RIG": 1, "INCOMPLETE": 4}[r.result["verdict"]]


if __name__ == "__main__":
    sys.exit(main())
