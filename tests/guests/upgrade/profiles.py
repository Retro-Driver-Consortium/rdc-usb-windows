"""Fixture IDs, shipped package paths and Setup options for each leg."""
from dataclasses import dataclass, replace
import lzma
import re
import zipfile
import zlib

from package_input import Package, inf_version

INSTALL_FOLDER = r"C:\RDCUSB"
SETUP_IMAGE_UPDATE_CONTROL = "0.1.1.0"


@dataclass(frozen=True)
class Driver:
    role: str
    instance: str
    service: str
    inf: str = ""
    image: str = ""


NEW_MODEL_FLAG = "newmodel.flag"
NEW_MODEL = Driver("serial-new", r"usb\vid_2e8a&pid_000a", "rdcuser",
                   "usbdrv/serial/98-me/rdcuser9.inf")


def lists_new_model(package):
    if NEW_MODEL.inf not in package.inventory:
        return False
    hardware_id = NEW_MODEL.instance.encode("ascii")
    for line in package.read(NEW_MODEL.inf).lower().splitlines():
        _, _, fields = line.partition(b";")[0].partition(b"=")
        if hardware_id in [field.strip().strip(b'"') for field in fields.split(b",")[1:]]:
            return True
    return False


def new_model_enabled(leg, directory):
    if leg != "98se-upg":
        return False
    try:
        if (directory / NEW_MODEL_FLAG).is_file():
            return True
        with Package(directory / "previous.zip") as previous, Package(directory / "candidate.zip") as candidate:
            return not lists_new_model(previous) and lists_new_model(candidate)
    except (OSError, ValueError, EOFError, RuntimeError, zipfile.BadZipFile, lzma.LZMAError, zlib.error):
        return False


def release_path(path, inventory):
    # Downloads moved the UAS set from USBDRV/uas to the controller folders.
    # Check each file independently, including the 9x bridge.
    family_path = path.removeprefix("usbdrv/uas/")
    family, _, name = family_path.partition("/")
    if (family in ("98-me", "nt-x86", "nt-x64") and
            name in ("rdcuas.inf", "rdcuas.sys", "rdcuasio.inf", "rdcuasio.pdr")):
        legacy = "usbdrv/uas/" + family_path
        if family_path not in inventory and legacy in inventory:
            return legacy
        return family_path
    return path


def shipped(rows, package):
    if package is None:
        return list(rows)
    inventory = package.inventory
    resolved = [replace(row, inf=release_path(row.inf, inventory),
                        image=release_path(row.image, inventory)) for row in rows]
    # A partial row stays so the gate can see the missing file.
    return [row for row in resolved if row.role in ("controller", "bot", "bot-bridge", "uas", "uas-bridge")
            or row.inf in inventory or row.image in inventory]


def drivers(leg, previous=None):
    return shipped(_drivers(leg), previous)


def _drivers(leg):
    nine = leg.startswith("98se")
    wide = leg.startswith(("7x64", "10x64"))
    arch = "98-me" if nine else "nt-x64" if wide else "nt-x86"

    def core(role, instance, name, suffix=".sys"):
        return Driver(role, instance, name, f"{arch}/{name}.inf", f"{arch}/{name}{suffix}")

    def fd(role, instance, service, family, inf, image=""):
        root = f"usbdrv/{family}/{arch}/"
        return Driver(role, instance, service, root + inf + ".inf", root + image if image else "")

    rows = [core("controller", r"pci\ven_1b36&dev_000d", "rdcuxhci")]
    if leg == "98se-upg":
        rows += [
            core("bot", r"usb\vid_46f4&pid_0001", "rdcumsc"),
            core("bot-bridge", r"rdcums\gendisk", "rdcumsio", ".pdr"),
            fd("serial", r"usb\vid_2341&pid_0043", "rdcuser", "serial", "rdcuser9", "rdcuser.sys"),
            fd("midi", r"usb\vid_1209&pid_0001", "rdcumidi", "midi", "rdcumidi", "rdcumidi.sys"),
            fd("gamepad", r"usb\vid_045e&pid_028e", "rdcupad", "gamepad", "rdcupad9", "rdcupad.sys"),
        ]
    if leg == "xp-upg":
        rows += [
            Driver("bot", r"usb\vid_46f4&pid_0001", "usbstor"),
            fd("midi", r"usb\vid_1209&pid_0001", "rdcumidi", "midi", "rdcumidi", "rdcumidi.sys"),
            fd("cdc", r"usb\vid_2341&pid_0043", "usbser", "cdc", "rdcucdc"),
            fd("gamepad", r"usb\vid_045e&pid_02d1", "rdcupad", "gamepad", "rdcupadx", "rdcupad.sys"),
        ]
    if leg in ("98se-uas", "xp-upg", "7x64-uas"):
        rows.append(core("uas", r"usb\vid_46f4&pid_0003", "rdcuas"))
    if leg == "98se-uas":
        rows.append(core("uas-bridge", r"rdcuuas\iosdisk", "rdcuasio", ".pdr"))
    if leg == "10x64-restage":
        rows.append(Driver("uas", r"usb\vid_174c&pid_5106", "uaspstor"))
    return rows


def disks(leg):
    return tuple(role for role in ("bot", "uas") if any(row.role == role for row in drivers(leg)))


def previous_bindings(leg, previous=None):
    roles = {"98se-upg": ("serial", "midi", "gamepad"),
             "xp-upg": ("midi", "cdc", "gamepad")}.get(leg, ())
    return [row for row in drivers(leg, previous) if row.role in roles]


def previous_bind_command(leg, row):
    verb = "manual-bind" if leg == "xp-upg" and row.role == "midi" else "bind"
    inf = row.inf.replace("/", "\\")
    return f"{verb} {row.instance} @:\\PREV\\{inf}"


def replacement_files(leg, previous=None):
    roles = drivers(leg, previous)
    if leg == "10x64-restage":
        return (roles[0].image,)
    return tuple(dict.fromkeys(path for row in roles for path in (row.inf, row.image) if path))


def previous_route(leg, package):
    """Keep function-driver selection out of 0.1.1.0 Setup on 98 SE.

    That control can exit 2 while applying its own staged drivers (issue 0063).
    Use probe binds if the 98se-upg controller INF cannot identify the release.
    XP uses separate binds for its published MIDI, CDC and gamepad INFs.
    """
    if not previous_bindings(leg):
        # 98se-uas, 7x64-uas and 10x64-restage list no previous binds.
        return "none"
    if leg == "xp-upg":
        return "probe-bind"
    controller = drivers(leg)[0].inf
    if package is None or controller not in package.inventory:
        return "probe-bind"
    try:
        version = inf_version(package.read(controller))
    except UnicodeError:
        return "probe-bind"
    match = re.fullmatch(r"[0-9]{1,2}/[0-9]{1,2}/[0-9]{4},([0-9]+(?:\.[0-9]+){3})", version or "")
    if match is None:
        return "probe-bind"
    if match[1] == SETUP_IMAGE_UPDATE_CONTROL:
        return "control"
    return "setup-binds"


def setup_options(leg, previous, package=None):
    common = f"/yes /nopause /usb /notray /nomfr /noclass /to {INSTALL_FOLDER}"
    choices = {
        "98se-upg": "/storage /nouas /drv:rdcuser /drv:rdcumidi /drv:rdcupad",
        "98se-uas": "/uas",
        "xp-upg": "/uas /drv:rdcumidi /drv:rdcucdc /drv:rdcupad",
        "7x64-uas": "/uas",
        "10x64-restage": "",
    }
    if leg == "98se-upg" and previous:
        options = common + " /storage /nouas"
        if previous_route(leg, package) == "setup-binds":
            options += "".join(f" /drv:{row.service}" for row in previous_bindings(leg, package))
        return options
    return common + " " + choices[leg]
