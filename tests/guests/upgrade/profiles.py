"""Fixture IDs, shipped package paths and Setup options for each leg."""
from dataclasses import dataclass, replace
import lzma
import re
import zipfile
import zlib

from package_input import Package, inf_version

INSTALL_FOLDER = r"C:\RDCUSB"
SETUP_IMAGE_UPDATE_CONTROL = "0.1.1.0"
SERIAL_UPGRADES = ("98se-upg", "me-upg", "98fe-upg")
HOSTED_SERIAL_UPGRADES = ("95rtm-upg", "95osr2-upg")
WIN9X_GUESTS = ("98se", "me", "98fe", "95rtm", "95osr2")
SERIAL_PORT_IMAGE = "usbdrv/serial/98-me/rdcusrpd.vxd"
HOSTED_SERIAL_PORT_IMAGE = "usbdrv/serial/95/rdcusrpd.vxd"


def serial_port_image(leg, candidate):
    if leg in HOSTED_SERIAL_UPGRADES:
        if HOSTED_SERIAL_PORT_IMAGE in candidate.inventory:
            return HOSTED_SERIAL_PORT_IMAGE
    elif leg in SERIAL_UPGRADES and SERIAL_PORT_IMAGE in candidate.inventory:
        return SERIAL_PORT_IMAGE
    return None


@dataclass(frozen=True)
class Driver:
    role: str
    instance: str
    service: str
    inf: str = ""
    image: str = ""


XP_SERIAL_CHILD = Driver("serial-port", r"rdcuser\port", "rdcuser",
                         "usbdrv/serial/nt-x86/rdcuserc.inf")


def xp_serial_split(leg, candidate):
    if leg != "xp-upg":
        return False
    if XP_SERIAL_CHILD.inf in candidate.inventory:
        return True
    controller = _drivers(leg)[0].inf
    if controller not in candidate.inventory:
        return False
    version = inf_version(candidate.read(controller)) or ""
    match = re.fullmatch(r"\d{1,2}/\d{1,2}/\d{4},(\d+(?:\.\d+){3})", version)
    return bool(match and tuple(map(int, match[1].split("."))) >= (0, 2, 0, 0))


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
    nine = leg.startswith("98se") or leg in SERIAL_UPGRADES
    wide = leg.startswith(("7x64", "10x64"))
    arch = "98-me" if nine else "nt-x64" if wide else "nt-x86"

    def core(role, instance, name, suffix=".sys"):
        return Driver(role, instance, name, f"{arch}/{name}.inf", f"{arch}/{name}{suffix}")

    def fd(role, instance, service, family, inf, image=""):
        root = f"usbdrv/{family}/{arch}/"
        return Driver(role, instance, service, root + inf + ".inf", root + image if image else "")

    rows = [core("controller", r"pci\ven_1b36&dev_000d", "rdcuxhci")]
    if leg == "98fe-upg":
        rows[0] = replace(rows[0], inf="98-me/fe/rdcuxhci.inf")
    if leg in HOSTED_SERIAL_UPGRADES:
        return [
            Driver("controller", r"pci\ven_1b36&dev_000d", "rdcuxhci", "95/rdcuxhcw.inf", "95/rdcuxhci.sys"),
            Driver("serial", r"usb\vid_2341&pid_0043", "rdcuser",
                   "usbdrv/serial/95/rdcuserw.inf", "usbdrv/serial/95/rdcuser.sys"),
        ]
    if leg == "me-upg":
        # ME binds a Bulk-Only disk to its own driver, and Setup leaves it there.
        rows.append(Driver("bot", r"usb\vid_46f4&pid_0001", "usbstor"))
    elif leg in SERIAL_UPGRADES:
        rows += [
            core("bot", r"usb\vid_46f4&pid_0001", "rdcumsc"),
            core("bot-bridge", r"rdcums\gendisk", "rdcumsio", ".pdr"),
        ]
    if leg in SERIAL_UPGRADES:
        rows += [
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
            fd("serial", r"usb\vid_0403&pid_6001", "rdcuser", "serial", "rdcuser2", "rdcuser.sys"),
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
    roles = (("serial", "midi", "gamepad") if leg in SERIAL_UPGRADES else
             ("serial",) if leg in HOSTED_SERIAL_UPGRADES else
             ("midi", "cdc", "gamepad", "serial") if leg == "xp-upg" else ())
    return [row for row in drivers(leg, previous) if row.role in roles]


def previous_bind_command(leg, row):
    verb = "manual-bind" if leg == "xp-upg" and row.role in ("midi", "serial") else "bind"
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
    XP uses separate binds for its published MIDI, CDC, gamepad and serial INFs.
    """
    if not previous_bindings(leg):
        # 98se-uas, 7x64-uas and 10x64-restage list no previous binds.
        return "none"
    if leg == "xp-upg" or leg in HOSTED_SERIAL_UPGRADES:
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
    if leg in HOSTED_SERIAL_UPGRADES:
        return "/yes /nopause /xhci"
    common = f"/yes /nopause /usb /notray /nomfr /noclass /to {INSTALL_FOLDER}"
    choices = {
        **dict.fromkeys(SERIAL_UPGRADES, "/storage /nouas /drv:rdcuser /drv:rdcumidi /drv:rdcupad"),
        "98se-uas": "/uas",
        "xp-upg": "/uas /drv:rdcumidi /drv:rdcucdc /drv:rdcupad",
        "7x64-uas": "/uas",
        "10x64-restage": "",
    }
    if leg in SERIAL_UPGRADES and previous:
        options = common + " /storage /nouas"
        if previous_route(leg, package) == "setup-binds":
            options += "".join(f" /drv:{row.service}" for row in previous_bindings(leg, package))
        return options
    options = choices[leg]
    if leg == "xp-upg" and not previous:
        options += " /drv:rdcuser"
    return common + " " + options
