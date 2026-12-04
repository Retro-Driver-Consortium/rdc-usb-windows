"""Fixture IDs, shipped package paths and Setup options for each leg."""
from dataclasses import dataclass

INSTALL_FOLDER = r"C:\RDCUSB"


@dataclass(frozen=True)
class Driver:
    role: str
    instance: str
    service: str
    inf: str = ""
    image: str = ""


def shipped(rows, previous):
    """The rows a previous release ships: a function-driver row whose INF or image its own
    manifest does not list is not expected to bind (the release decides, not this table)."""
    if previous is None:
        return list(rows)
    names = set(previous.inventory)  # the previous release's own SHA256.TXT

    def listed(path):
        return not path or path.lower() in names

    # A row is dropped only when the release lists none of its files. One file listed and the other not
    # is a damaged package: the row stays, so its bind fails where the gate can see it.
    return [row for row in rows if row.role in ("controller", "bot", "bot-bridge", "uas", "uas-bridge")
            or any(path and path.lower() in names for path in (row.inf, row.image))]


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
        rows.append(fd("uas", r"usb\vid_46f4&pid_0003", "rdcuas", "uas", "rdcuas", "rdcuas.sys"))
    if leg == "98se-uas":
        rows.append(fd("uas-bridge", r"rdcuuas\iosdisk", "rdcuasio", "uas", "rdcuasio", "rdcuasio.pdr"))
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


def setup_options(leg, previous):
    common = f"/yes /nopause /usb /notray /nomfr /noclass /to {INSTALL_FOLDER}"
    choices = {
        "98se-upg": "/storage /nouas /drv:rdcuser /drv:rdcumidi /drv:rdcupad",
        "98se-uas": "/uas",
        "xp-upg": "/uas /drv:rdcumidi /drv:rdcucdc /drv:rdcupad",
        "7x64-uas": "/uas",
        "10x64-restage": "",
    }
    if leg == "98se-upg" and previous:
        # 0.1.1.0's image-apply regression can make Setup exit 2 when
        # these rows are selected. Establish the previous FD bindings
        # separately from its media once the core and BOT Setup succeeds.
        return common + " /storage /nouas"
    return common + " " + choices[leg]
