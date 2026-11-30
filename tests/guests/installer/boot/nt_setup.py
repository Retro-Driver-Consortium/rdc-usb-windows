"""Read older NT text-mode Setup up to the USB disk and keyboard checks."""
import hashlib
from pathlib import Path
import re
import shutil
import sys
import time

import qemuguest as q
import run_ehci
import run_f6install as setup

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "nt"))
import ntvm
from textsetup import ANSWERS, has

FAMILIES = {"nt4": ("NT4", "RDCUNT4.IMG", "RDCUNT4X.IMG"),
            "nt35": ("NT35", "RDCUNT35.IMG", "RDCUN35X.IMG"),
            "nt351": ("NT35", "RDCUNT35.IMG", "RDCUN35X.IMG")}
CONTROLLERS = {"ehci": "ich9-usb-ehci1", "xhci": "qemu-xhci"}
DISPLAY = setup.DISPLAY
FLOPPY_BYTES = 1474560
DISK_MB = 512


def media(package, system, controller, local, sums):
    family, ehci, xhci = FAMILIES[system]
    if controller == "xhci":
        family += "X"
    ready = package / "BOOT/IMAGES" / (xhci if controller == "xhci" else ehci)
    if not ready.is_file():
        raise ValueError("packaged ready image is absent: " + str(ready))
    if ready.stat().st_size != FLOPPY_BYTES:
        raise ValueError("expected a 1.44 MB packaged NT Setup image")
    active = local or ready
    if active.stat().st_size != FLOPPY_BYTES:
        raise ValueError("expected a 1.44 MB local NT Setup image")
    files = setup.packaged_files(active)
    prefix = "BOOT/SETUP-NT/" + family + "/"
    wanted = {name[len(prefix):]: digest for name, digest in sums.items()
              if name.startswith(prefix)}
    expected = {"TXTSETUP.OEM", "RDCUBOOT.SYS", "WDMHOST.SYS", "RDCUBOOT.TAG", "RDCUBOOT.CAT"}
    if set(wanted) != expected:
        raise ValueError("packaged NT Setup inventory differs for " + family)
    if local:
        expected.add("RDCUDISK.SYS")
    hashes = {name.upper(): hashlib.sha256(data).hexdigest() for name, data in files.items()}
    if set(hashes) != expected or any(hashes[name] != digest for name, digest in wanted.items()):
        raise ValueError("NT Setup image differs from the packaged " + family + " folder")
    return local or ready, hashes


def qemu_args(a, disk, first):
    system = "nt40" if a.system == "nt4" else a.system
    args = ntvm.qemu_command(system, str(disk), a.port, floppy=first, cdrom=a.cd,
                            boot="a" if first else "d",
                            cdbus="lsi53c810" if a.system == "nt35" else "ide")
    # Keep the virtual PS/2 controller for the provider's class connection.
    # The target has no IDE/SCSI disk attachment and the USB keyboard owns DISPLAY.
    args[args.index("std")] = "none"
    args[args.index("-drive") + 1] = "file=%s,format=raw,if=none,id=usbd" % disk
    controller = a.controller
    topology = run_ehci.ICH9 if controller == "ehci" else ["-device", "qemu-xhci,id=xhci"]
    return args[1:] + topology + [
        "-device", "VGA,id=" + DISPLAY,
        "-device", f"usb-storage,bus={controller}.0,port=2,id=ustick,drive=usbd",
        "-device", f"usb-kbd,bus={controller}.0,port=1,id=ukbd,display={DISPLAY}",
    ]


def setup_action(rows, picked, usb_sent):
    screen = " ".join(rows).lower()
    if "setup did not find any hard disk" in screen or "stop:" in screen:
        return "failed", ()
    if usb_sent and ("this portion of setup has completed successfully" in screen or
                     "enter=restart computer" in screen or
                     ("must be restarted" in screen and "ctrl+alt+delete" in screen)):
        return "completed", ()
    if usb_sent and ("create partition of size" in screen or
                     ("size" in screen and ("create a partition" in screen or "partition size" in screen))):
        return "partition", ("ret",)
    if usb_sent and "the list below shows existing partitions" in screen and "enter=install" in screen:
        return "keys", ("ret",)
    if not usb_sent and picked and ("unpartitioned space" in screen or "unpartitioned disk space" in screen):
        if "create partition" in screen or "c=create" in screen:
            return "usb", ("c",)
        return None, ()
    if "rdc usb drivers under winwdm" in screen and not picked:
        return "pick", ("ret",)
    if "insert" in screen and ("manufacturer" in screen or "rdc usb driver disk" in screen):
        return "oem", ("ret",)
    if "other (requires" in screen:
        return "keys", ("end", "ret")
    if not picked and ("select the scsi adapter" in screen or "select the mass storage device" in screen):
        # Earlier NT Setup lists Other after the built-in adapter list.
        return "keys", ("end",) + ("down",) * 48 + ("ret",)
    if not picked and ("s=specify" in screen or "setup has recognized the following scsi adapters" in screen or
                       "setup has recognized the following mass storage" in screen):
        return "keys", ("s",)
    for words, keys in ANSWERS:
        if has(rows, words):
            return "keys", keys
    return None, ()


def load_floppy(guest, image):
    name = image.as_posix()
    error = guest.hmp(f'change floppy0 "{name}" raw')
    if error.strip():
        raise RuntimeError("changing Setup media: " + error.strip())


def drive(a, guest, folder, local_floppy, result):
    scratch = str(folder / "vram.bin")
    start = changed = time.monotonic()
    last = None
    picked = usb_sent = False
    while time.monotonic() - start < a.timeout:
        if guest.cmd("query-status").get("status") != "running":
            raise RuntimeError("guest stopped in text-mode Setup")
        rows = guest.text(scratch)
        screen = "\n".join(rows)
        if screen == last:
            if time.monotonic() - changed > a.stale:
                raise RuntimeError("Setup stayed on one screen")
        else:
            last = screen
            changed = time.monotonic()
            frame = folder / "screens" / ("%03d" % (len(result["steps"]) + 1))
            frame.with_suffix(".txt").write_text(screen + "\n", encoding="ascii")
            guest.shot(str(frame.with_suffix(".png")))
            kind, keys = setup_action(rows, picked, usb_sent)
            match = re.search(r"insert the disk labeled\s+.*?#\s*(\d+)\b.*?into drive A",
                              " ".join(rows), re.I)
            if match:
                number = int(match[1])
                if not 1 <= number <= len(a.setup_disks):
                    raise RuntimeError("Setup requested missing boot floppy %d" % number)
                load_floppy(guest, a.setup_disks[number - 1])
                kind, keys = "boot-floppy", ("ret",)
            if kind == "oem":
                load_floppy(guest, local_floppy)
            elif kind == "pick":
                picked = True
            elif kind == "usb":
                usb_sent = True
            result["steps"].append({"screen": frame.name, "action": kind})
            if kind == "partition":
                result["usb_partition_prompt"] = True
            if kind in ("completed", "failed"):
                return kind == "completed"
            for key in keys:
                if usb_sent:
                    guest.cmd("input-send-event", device=DISPLAY, events=q._events([key], True))
                    time.sleep(0.08)
                    guest.cmd("input-send-event", device=DISPLAY, events=q._events([key], False))
                else:
                    guest.key(key, 0.15 if key == "down" else 0.6)
        time.sleep(1)
    raise RuntimeError("NT text-mode Setup timed out")


def attached(tree, controller):
    route = []
    wanted = {f'dev: {CONTROLLERS[controller]}, id "{controller}"', f"bus: {controller}.0"}
    disk = keyboard = False
    for line in tree.splitlines():
        item = line.lstrip()
        indent = len(line) - len(item)
        if item.startswith(("dev: ", "bus: ")):
            while route and route[-1][0] >= indent:
                route.pop()
            route.append((indent, item))
        nodes = {name for _, name in route}
        if wanted <= nodes:
            disk |= item == 'drive = "usbd"' and 'dev: usb-storage, id "ustick"' in nodes
            keyboard |= item == 'dev: usb-kbd, id "ukbd"'
    return disk and keyboard


def run(a, sums, finish):
    if not a.cd.is_file() or any(not disk.is_file() for disk in a.setup_disks):
        raise ValueError("a Windows Setup CD or boot floppy is missing")
    floppy, hashes = media(a.package, a.system, a.controller, a.floppy, sums)
    if not q.port_free(a.port):
        raise RuntimeError("QMP port is in use")
    folder = a.work / "ntsetup"
    a.work.mkdir(parents=True, exist_ok=False)
    (folder / "screens").mkdir(parents=True)
    disk = folder / "usb.raw"
    with disk.open("xb") as target:
        target.truncate(DISK_MB * 1024 * 1024)
    local_floppy = folder / "drivers.img"
    shutil.copyfile(floppy, local_floppy)
    disks = []
    for index, source in enumerate(a.setup_disks, 1):
        target = folder / f"setup-{index}.img"
        shutil.copyfile(source, target)
        disks.append(target)
    a.setup_disks = disks
    first = disks[0] if disks else None
    args = qemu_args(a, disk, first)
    result = {"os": a.system, "controller": a.controller, "steps": [],
              "media_sha256": hashes, "package_sha256": q.sha256_file(a.package / "SHA256.TXT")}
    checks = {"USB target and USB keyboard attached": False,
              "USB keyboard opened the partition prompt on the sole USB disk": False,
              "text-mode Setup completed": False}
    proc = q.start_qemu(a.qemu, args, str(folder), "run", a.port)
    try:
        guest = ntvm.Qmp(a.port, timeout=60)
        try:
            tree = guest.hmp("info qtree")
            result["qemu_qtree"] = tree
            checks["USB target and USB keyboard attached"] = attached(tree, a.controller)
            if not checks["USB target and USB keyboard attached"]:
                raise RuntimeError("the live controller tree lacks the target disk or keyboard")
            checks["text-mode Setup completed"] = drive(a, guest, folder, local_floppy, result)
        finally:
            guest.close()
    except (OSError, RuntimeError, ValueError, q.QmpError) as exc:
        result["error"] = str(exc)
    finally:
        q.stop_qemu(proc, a.port)
    checks["USB keyboard opened the partition prompt on the sole USB disk"] = result.get(
        "usb_partition_prompt", False)
    return finish(folder, result, checks)
