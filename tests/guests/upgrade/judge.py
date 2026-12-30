"""Recompute upgrade results from retained package and guest readings."""
from dataclasses import dataclass
import json
import ntpath
from pathlib import Path
import re
import sys
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from inf_media import LINE_CHARS, SPACE, absolute_folder, projected_matches
from package_input import (Package, archive_matches, certificate_thumbprint, digest, file_sha,
                           image_version, inf_version, package_problem, unchanged_files, drops_game_pad)
from profiles import (NEW_MODEL, WIN9X_GUESTS, XP_SERIAL_CHILD, disks, drivers, lists_new_model,
                      new_model_enabled, previous_bindings, release_path, replacement_files,
                      serial_port_image, xp_serial_split)

OLD = re.compile(r"(?:xhci(?:98|uas|hlpr|msi)\w*|stor98\w*)", re.I)
DRIVER_VER_VALUE = re.compile(rb"^[ \t]*DriverVer[ \t]*=[ \t]*(.*)", re.I)
PICO_INF_DIR = r"C:\WINDOWS\INF"
PICO_INF_NAME = "Retro Driver Consortiumrdcuser9.inf"


@dataclass
class Node:
    instance: str
    present: bool
    state: int
    problem: int
    service: str
    inf_path: str
    image_path: str
    inf_blob: str
    image_blob: str

    @property
    def started(self):
        return self.present and self.state & 8 != 0 and self.problem == 0


def read_text(path):
    data = path.read_bytes()
    return data.decode("utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "cp1252")


def serial(root, phase):
    path = root / ("serial-" + phase + ".log")
    return read_text(path).splitlines() if path.is_file() else []


def exit_for(lines, name, *, allow_999=False):
    codes = [m[1] for line in lines
             if (m := re.fullmatch(r"UPG exit " + re.escape(name) + r" (\d+)", line))]
    return int(codes[0]) if len(codes) == 1 and (allow_999 or codes[0] != "999") else None


def setup_read(root, phase, name):
    code = exit_for(serial(root, phase), name + ".OUT")
    if code is None:
        return None
    if code not in (0, 3):
        return False
    path = root / "logs" / (name + ".LOG")
    if not path.is_file():
        return None
    logged = setup_log_exit(read_text(path))
    return logged == code if logged is not None else None


def setup_log_exit(log):
    exits = re.findall(r"(?im)^(?:\[[^\]\r\n]+\][ \t]*)?exit (\d+)[ \t]*\r?$", log)
    return int(exits[-1]) if exits else None


def setup_rejected_qemu(root):
    path = root / "logs" / "CAND.LOG"
    if exit_for(serial(root, "candidate"), "CAND.OUT") != 1 or not path.is_file():
        return False
    log = read_text(path)
    return (setup_log_exit(log) == 1 and
            "rdcuxhci.sys has 1 build marker(s), the first QEMU; this folder is RELEASE." in log and
            "A driver from another build is in the folder." in log and "No changes were made." in log)


def snapshot(root, tag):
    path = root / "logs" / (tag + "NODE.TXT")
    if not path.is_file():
        return None
    lines = read_text(path).splitlines()
    if not lines or lines[-1] != "complete":
        return None
    nodes = {}
    for line in lines[:-1]:
        fields = line.lower().split("\t")
        if len(fields) != 10 or fields[0] != "node" or fields[2] not in ("0", "1"):
            raise ValueError("malformed device row")
        _, instance, present, state, problem, service, inf, image, inf_blob, image_blob = fields
        if instance in nodes:
            raise ValueError(f"duplicate device row {instance}")
        nodes[instance] = Node(instance, present == "1", int(state, 16), int(problem),
                               service, inf, image, inf_blob, image_blob)
    return nodes


def blob(root, name):
    if not name:
        return None
    if not re.fullmatch(r"[ab][0-9a-f]{6}\.[is]", name):
        raise ValueError("invalid evidence file name")
    path = root / "logs" / name.upper()
    return path.read_bytes() if path.is_file() else None


def driver_hashes(root):
    measurements = {}
    for tag in ("A", "B"):
        nodes = snapshot(root, tag)
        if nodes is None:
            continue
        measurements[tag] = {}
        for node in nodes.values():
            if node.started and node.image_blob:
                image = blob(root, node.image_blob)
                if image is not None:
                    measurements[tag][node.instance] = {
                        "image": node.image_path, "sha256": digest(image)}
    return measurements


def role_nodes(nodes, role):
    return [n for n in nodes.values() if n.present and
            (n.instance == role.instance or n.instance.startswith((role.instance + "\\", role.instance + "&")))]


def required_checks(leg, root):
    checks = list(leg["required_checks"])
    if new_model_enabled(leg["id"], root):
        checks.append("new-model-binds")
    return checks


def registry_strings(path):
    if not path.is_file():
        return None
    lines = read_text(path).lower().splitlines()
    if not lines or lines[0] != "regedit4":
        return None
    keys = {}
    current = None
    for line in lines[1:]:
        if line.startswith("[") and line.endswith("]"):
            current = keys.setdefault(line[1:-1], {})
        elif current is not None and (match := re.fullmatch(r'"([^"]+)"="(.*)"', line)):
            current[match[1]] = match[2].replace("\\\\", "\\")
    return keys


def inf_directory(path, folder):
    if not path.is_file():
        return None
    lines = read_text(path).lower().splitlines()
    if (f"directory of {folder.lower()}" not in (line.strip() for line in lines)
            or not any(re.match(r"\s*\d[\d,.]* file\(s\)", line) for line in lines)):
        return None
    # Win98 DIR puts the stem and extension in separate columns, then the
    # size, date and time. The long name is the last column when present.
    files = {}
    for line in lines:
        match = re.fullmatch(
            r"(\S{1,8})[ \t]+inf[ \t]+(?:[\d,.]+|<dir>)[ \t]+\S+[ \t]+"
            r"\d{1,2}:\d{2}[ap]?(?:[ \t]+(.+?))?[ \t]*", line)
        if match:
            short_name = match[1] + ".inf"
            files[short_name] = match[2] or short_name
    return files


def setupx_source_path_removed(data):
    # SETUPX records the media path it installed from on the source-disk line
    # (1=%Disk%,,,"C:\RDCUSB\USBDRV\98-ME"); nothing else of the INF changes.
    return re.sub(rb'(?m)^(\d+=[^,\r\n]*,[^,\r\n]*,[^,\r\n]*,)"[^"\r\n]*"(?=\r?$)', rb'\1', data)


def new_model_binds(root, nodes, candidate_inf):
    # The prebuilt probe's snapshot supplies the live status.
    # The registry export identifies the Ports binding of the Pico's serial child.
    child = NEW_MODEL.instance + "&mi_00"
    present = [node for node in nodes.values()
               if node.started and node.instance.startswith(child + "\\")]
    if not present:
        return False
    enum = registry_strings(root / "logs" / "PICOENUM.REG")
    if enum is None:
        return None
    bindings = [enum.get("hkey_local_machine\\enum\\" + node.instance, {}).get("driver", "")
                for node in present]
    bindings = [binding for binding in bindings if re.fullmatch(r"ports\\\d+", binding)]
    if not bindings:
        return False
    classes = registry_strings(root / "logs" / "PICOCLAS.REG")
    if classes is None:
        return None
    prefix = r"hkey_local_machine\system\currentcontrolset\services\class" + "\\"
    logs = root / "logs"
    other_folder = PICO_INF_DIR.lower() + r"\other"
    other = inf_directory(logs / "SERDIR.TXT", other_folder)
    main = inf_directory(logs / "MAINDIR.TXT", PICO_INF_DIR)
    saved = logs / "SERINF.INF"
    expected = PICO_INF_NAME.lower()
    missing = False
    for binding in bindings:
        values = classes.get(prefix + binding, {})
        driver = values.get("ntmpdriver") or values.get("portdriver") or values.get("service", "")
        if ntpath.basename(driver) not in (NEW_MODEL.service, NEW_MODEL.service + ".sys"):
            continue
        folder, name = ntpath.split(values.get("infpath", ""))
        if not name or (folder and folder != other_folder):
            continue
        if other is None or (not folder and main is None):
            missing = True
            continue
        names = {alias for alias, long_name in other.items() if long_name == expected}
        if not names or name not in names | {expected}:
            continue
        # Win9x resolves a bare InfPath in the main INF directory first.
        if not folder and (name in main or name in main.values()):
            continue
        if saved.is_file():
            return setupx_source_path_removed(saved.read_bytes()) == candidate_inf
        missing = True
    return None if missing else False


def install_folders(root, label, notes):
    path = root / "logs" / (label + ".LOG")
    if not path.is_file():
        notes.append(f"{label}.LOG missing. INF comparison uses exact package bytes")
        return ()
    rows = re.findall(r"(?im)^(?:\[[^\]\r\n]+\][ \t]*)?Install folder: "
                      r"([A-Z]:\\[^\r\n]*?)(?: \(/to\)| \(current\)| \(the default\)|"
                      r" \(chosen on the Components page\))?\r?$", read_text(path))
    folders = {row.encode("cp1252").lower(): row.encode("cp1252") for row in rows}
    if len(folders) != 1:
        reason = "names no install folder" if not folders else "names conflicting install folders"
        notes.append(f"{label}.LOG {reason}. INF comparison uses exact package bytes")
        return ()
    long_path = next(iter(folders.values()))
    if not absolute_folder(long_path):
        notes.append(f"{label}.LOG names an invalid install folder. INF comparison uses exact package bytes")
        return ()
    alias = root / "logs" / (label + ".DIR")
    if alias.is_file():
        lines = alias.read_bytes().splitlines()
        if (len(lines) == 2 and lines[0].lower() == long_path.lower() and
                lines[1][:2].lower() == long_path[:2].lower() and absolute_folder(lines[1])):
            return long_path, lines[1]
    return (long_path,)


def late_inf(original, section, copy):
    # late_inf_read scans the first matching section and requires exactly one
    # CopyFiles directive. Only the physical line is removed from the source.
    if b"\0" in original:
        return None
    rows = original.split(b"\n")
    inside = False
    copy_line = None
    for index, row in enumerate(rows):
        plain = row.partition(b";")[0][:LINE_CHARS - 1].strip(SPACE).lower()
        if not inside:
            header = re.match(rb"\[([^]]*)\]", plain)
            inside = header is not None and header[1].strip(SPACE) == section
            continue
        if plain.startswith(b"["):
            break
        key, equals, value = plain.partition(b"=")
        if equals and key.rstrip(SPACE) == b"copyfiles":
            if copy_line is not None or value.lstrip(SPACE) != copy:
                return None
            copy_line = index
    if copy_line is None:
        return None
    return b"\n".join(rows[:copy_line]) + b"\n" + b"\n".join(rows[copy_line + 1:])


def late_uas_bridge_inf(original):
    return late_inf(original, b"child", b"child.copy")


def inf_without_driver_ver_value(data):
    """Keep all INF bytes except the single [Version] DriverVer value."""
    rows = data.split(b"\n")
    in_version = False
    found = False
    for index, row in enumerate(rows):
        plain = row.partition(b";")[0].rstrip(SPACE)
        header = re.fullmatch(rb"[ \t]*\[([^]]*)\]", plain)
        if header:
            in_version = header[1].strip(SPACE).lower() == b"version"
        value = DRIVER_VER_VALUE.match(plain)
        if value:
            if not in_version or found or not value[1] or value[1].endswith(b"\\"):
                return None
            rows[index] = row[:value.start(1)] + row[value.end(1):]
            found = True
    return b"\n".join(rows) if found else None


def inf_matches(package, path, got, folders, *, previous=None):
    if got is None or path not in package.inventory:
        return False
    expected = package.read(path)
    parent = path.rpartition("/")[0].replace("/", "\\").encode("ascii")
    projections = [folder.rstrip(b"\\") + b"\\" + parent if parent else folder
                   for folder in folders]
    # Setup copies either controller INF to the install folder itself.
    if path in ("98-me/rdcuxhci.inf", "98-me/fe/rdcuxhci.inf"):
        projections.extend(folders)
    # The 9x offer list stages function drivers in INST_9X_OFFER_DIR.
    family_path = path.removeprefix("usbdrv/uas/")
    uas_9x = family_path in ("98-me/rdcuas.inf", "98-me/rdcuasio.inf")
    if uas_9x or re.fullmatch(r"usbdrv/(?!bot/|storage/)[^/]+/98-me/(?!readme\.)[^/]+\.inf", path):
        projections.extend(folder.rstrip(b"\\") + b"\\USBDRV\\98-ME" for folder in folders)
    if uas_9x and path == family_path:
        # Setup's per-kind UAS offer is USBDRV\uas\98-me even for files from 98-me in the ZIP.
        projections.extend(folder.rstrip(b"\\") + b"\\USBDRV\\uas\\98-me" for folder in folders)
    matches = (got == expected or
               any(projected_matches(expected, got, folder) for folder in projections) or
               (family_path == "98-me/rdcuasio.inf" and got == late_uas_bridge_inf(expected)) or
               (family_path == "98-me/rdcuas.inf" and
                got == late_inf(expected, b"uas.dev", b"uas.copyfiles")))
    if matches:
        version = inf_version(expected)
        return version is not None and inf_version(got) == version
    if previous is None:
        return False
    old_path = release_path(path, previous.inventory)
    if old_path not in previous.inventory:
        return False
    candidate_inf = inf_without_driver_ver_value(expected)
    return (candidate_inf is not None and
            candidate_inf == inf_without_driver_ver_value(previous.read(old_path)) and
            inf_matches(previous, old_path, got, folders))


def identity(root, package, role, node, folders, *, previous=None):
    if not node.started or node.service != role.service:
        return False
    if any(path and path not in package.inventory for path in (role.inf, role.image)):
        return False
    if role.inf:
        inf = blob(root, node.inf_blob)
        if not inf:
            return None
        if not inf_matches(package, role.inf, inf, folders, previous=previous):
            return False
    if role.image:
        expected = package.read(role.image)
        got = blob(root, node.image_blob)
        if not got:
            return None
        leaf = role.image.rsplit("/", 1)[-1]
        if ntpath.basename(node.image_path) != leaf or digest(got) != package.inventory[role.image]:
            return False
        if leaf.endswith(".pdr") and ntpath.basename(ntpath.dirname(node.image_path)) != "iosubsys":
            return False
        return image_version(got) == image_version(expected)
    return True


def readings(root, phase, tag):
    path = root / "logs" / (tag + "DISK.TXT")
    if not path.is_file() or not any(line.startswith("UPG done ") for line in serial(root, phase)):
        return None
    rows = {}
    for line in read_text(path).splitlines():
        role, letter, status = line.split("\t")
        if role in rows or not re.fullmatch(r"[D-Z-]", letter) or status not in ("0", "1"):
            raise ValueError("malformed disk reading")
        rows[role] = (letter, status == "1")
    return rows


def disk_proof(root, data, tag, role):
    if role not in data:
        return None
    if data[role][0] == '-' or not data[role][1]:
        return False
    challenge = root / "challenge.bin"
    guest = root / "logs" / (tag + role[0].upper() + ".BIN")
    host = root / (tag + "-" + role + "-disk.bin")
    if not all(p.is_file() for p in (challenge, guest, host)):
        return None
    return challenge.stat().st_size == 65536 and file_sha(challenge) == file_sha(guest) == file_sha(host)


def keyboard_proof(root):
    lines = serial(root, "final")
    token = root / "keyboard.txt"
    value = token.read_text(encoding="ascii").strip() if token.is_file() else ""
    if not re.fullmatch(r"[a-z]{12}", value):
        return None
    expected = "UPG keyboard " + value
    measured = [line for line in lines if line.startswith("UPG keyboard ")]
    if any(line.startswith("UPG probe ") for line in lines):
        if "UPG probe 2" not in lines:
            return None
        receipt = root / "keyboard-input.txt"
        sent = receipt.read_text(encoding="ascii").splitlines() if receipt.is_file() else []
        if not sent or len(sent) > 12 or sent != [str(i) for i in range(len(sent))]:
            return None
        if "UPG keyboard-probe-read" not in lines:
            return None
        if expected and measured == [expected]:
            return True if len(sent) == 12 else None
        # An unsent readiness receipt leaves the remainder unread. A
        # character already received in error is independent evidence.
        if (expected and len(measured) == 1 and expected.startswith(measured[0])
                and any(line.startswith(f"UPG key-ready {len(sent)} ") for line in lines)):
            return None
    elif expected and measured == [expected]:
        return True
    if (not expected or "UPG keyboard-window unavailable" in lines or "UPG keyboard-focus-lost" in lines):
        return None
    # Legacy probes could announce a focused window that was still minimized
    # by the elevation launch. An empty token without a focus receipt is unread.
    if "UPG keyboard-probe-read" not in lines and measured in ([], ["UPG keyboard "]):
        return None
    return False


def all_read(checks):
    checks = list(checks)
    if False in checks:
        return False
    return None if None in checks else True


def consumed(root, roles):
    names = {ntpath.basename(r.image) for r in roles if r.image}
    path = root / "logs" / "BWIN.TXT"
    if not path.is_file():
        return None
    active = False
    for line in read_text(path).lower().splitlines():
        if line.strip().startswith("["):
            active = line.strip() == "[rename]"
        elif active and "=" in line:
            destination = line.split("=", 1)[0].strip().strip('"')
            if ntpath.basename(destination) in names:
                return False
    return True


def unqueued(root, roles):
    """A kept driver's image is in no pending rename or deletion, when Setup ends or after the restart."""
    names = {ntpath.basename(r.image).lower() for r in roles if r.image}
    if not names:
        return True
    reads = []
    for log in ("CWIN.TXT", "BWIN.TXT"):
        path = root / "logs" / log
        if not path.is_file():
            reads.append(None)
            continue
        active, clean = False, True
        for line in read_text(path).lower().splitlines():
            line = line.strip()
            if line.startswith("["):
                active = line == "[rename]"
            elif active and "=" in line and not line.startswith(";"):
                if any(ntpath.basename(side.strip().strip('"')) in names for side in line.split("=", 1)):
                    clean = False
        reads.append(clean)
    return all_read(reads)


def nt_pending(path):
    """The (source, destination) pairs queued in an export of the Session Manager key, lower case;
    None where it was not read whole."""
    if not path.is_file():
        return None
    try:
        text = read_text(path).replace("\r\n", "\n")
        encoding = "utf-16-le" if text.startswith("Windows Registry Editor") else "cp1252"
        # regedit ends an export with an empty line.
        if not text.endswith("\n\n"):
            return None
        section = re.search(r"(?im)^\[[^\n]*\\control\\session manager\]\n((?:[^\n]+\n)*)\n", text)
        if not section:
            return None
        pairs = []
        for line in re.sub(r"\\\n[ \t]*", "", section[1]).split("\n"):
            if not line.lower().startswith('"pendingfilerenameoperations'):
                continue
            value = re.fullmatch(r'"pendingfilerenameoperations2?"=hex\(7\):((?:[0-9a-f]{2},)*[0-9a-f]{2})',
                                 line, re.I)
            if not value:
                return None
            data = bytes(int(byte, 16) for byte in value[1].split(",")).decode(encoding).lower()
            # An empty queue can be written as one terminator.
            if data.strip("\0") and not data.endswith("\0\0"):
                return None
            strings = data.split("\0")
            pairs += [(source, target.lstrip("!")) for source, target in zip(strings[::2], strings[1::2]) if source]
        return pairs
    except UnicodeDecodeError:
        return None


def nt_unqueued(root, images, kept):
    """No installed driver file is queued to be removed or renamed away, a kept one for nothing, and
    none to be replaced after the restart.

    Limits: a file is known by its name under system32\\drivers, and the roles only the candidate
    ships are not watched. An export nt_pending() answers None for reads as not read: the check
    is then incomplete, unless the other export shows a violation."""
    def installed(path, names):
        # Windows' own driver folder: a staged file of the same name elsewhere is not the installed one.
        return "\\system32\\drivers\\" in path and ntpath.basename(path) in names

    reads = []
    for log, after_restart in (("CPFRO.REG", False), ("BPFRO.REG", True)):
        pairs = nt_pending(root / "logs" / log)
        if pairs is None:
            reads.append(None)
            continue
        reads.append(not any(
            installed(source, images) or installed(source, kept) or
            installed(target, images) and after_restart or installed(target, kept)
            for source, target in pairs))
    return all_read(reads)


def stale_free(root, previous, candidate, roles, nodes, folders):
    unread = False
    for node in nodes.values():
        if OLD.fullmatch(node.service):
            return False
        if node.present:
            continue
        for role in roles:
            if role.service != node.service or not role.inf:
                continue
            if (not role.service.startswith("rdcu") or
                    role == XP_SERIAL_CHILD or role.inf == "usbdrv/serial/nt-x86/rdcuser2.inf"):
                if not node.instance.startswith(role.instance):
                    continue
            got = blob(root, node.inf_blob)
            if not got:
                unread = True
            elif not inf_matches(candidate, role.inf, got, folders):
                return False
            old_image = release_path(role.image, previous.inventory)
            if role.image and previous.inventory.get(old_image) != candidate.inventory.get(role.image):
                image = blob(root, node.image_blob)
                if not image:
                    unread = True
                elif digest(image) != candidate.inventory.get(role.image):
                    return False
    return None if unread else True


def fd_trust(root, thumbprint):
    phase = serial(root, "final")
    reads = []
    for name in ("TESTMODE.TXT", "FDROOT.TXT", "FDPUB.TXT"):
        path = root / "logs" / name
        code = exit_for(phase, name)
        if code is None or not path.is_file():
            reads.append(None)
        elif code != 0:
            reads.append(False)
        elif name == "TESTMODE.TXT":
            reads.append(bool(re.search(r"(?im)^\s*testsigning\s+Yes\s*$", read_text(path))))
        else:
            reads.append(any(thumbprint in line.lower().replace(" ", "")
                             for line in read_text(path).splitlines()))
    return all_read(reads)


def serial_port_bound(root, expected_hash=None, *, candidate=None, nodes=None, parents=()):
    if candidate is not None:
        if XP_SERIAL_CHILD.inf not in candidate.inventory or not parents:
            return False
        lines = serial(root, "final")
        parent_reads = {}
        opens = set()
        for line in lines:
            if match := re.fullmatch(r"upg serial parent port-name (\S+) (absent|present)", line.lower()):
                parent_reads.setdefault(match[1], []).append(match[2])
            if match := re.fullmatch(r"upg serial opened (rdcuser\\port\\\S+) com[0-9]{1,3}", line.lower()):
                opens.add(match[1])
        parent_status = all_read(
            (parent_reads[parent.instance] == ["absent"] if parent.instance in parent_reads else None)
            for parent in parents)
        children = [node for node in role_nodes(nodes, XP_SERIAL_CHILD)
                    if node.instance.startswith(XP_SERIAL_CHILD.instance + "\\")]
        if not children:
            return False
        opened = [identity(root, candidate, XP_SERIAL_CHILD, child, ())
                  for child in children if child.instance in opens]
        return all_read((parent_status, True if True in opened else None if None in opened else False))

    logs = root / "logs"
    children = registry_strings(logs / "SERPORT.REG")
    ports = registry_strings(logs / "SERCLASS.REG")
    image = logs / "RDCUSRPD.VXD"
    if children is None or ports is None or not image.is_file():
        return None
    child_prefix = "hkey_local_machine\\enum\\rdcuser\\port\\"
    class_prefix = "hkey_local_machine\\system\\currentcontrolset\\services\\class\\"
    for key, values in children.items():
        driver = values.get("driver", "")
        port = ports.get(class_prefix + driver, {})
        if (key.startswith(child_prefix) and driver.startswith("ports\\") and
                port.get("portdriver") == "rdcusrpd.vxd" and port.get("devloader") == "*vcomm"):
            return file_sha(image) == expected_hash
    return False


def xp_serial_uninstall(root, nodes, parents):
    """Exit 2 or 4 is expected when the log says a device still uses one of the serial INFs."""
    result = setup_read(root, "uninstall", "REMOVE")
    path = root / "logs" / "REMOVE.LOG"
    code = exit_for(serial(root, "uninstall"), "REMOVE.OUT")
    if result is not False or code not in (2, 4) or not path.is_file():
        return result
    log = read_text(path)
    if setup_log_exit(log) != code or nodes is None:
        return False
    children = [node for node in role_nodes(nodes, XP_SERIAL_CHILD)
                if node.instance.startswith(XP_SERIAL_CHILD.instance + "\\")]
    expected = {
        name: {ntpath.basename(node.inf_path).lower() for node in devices if node.service == "rdcuser"}
        for name, devices in (("rdcuser2.inf", parents), ("rdcuserc.inf", children))
    }
    lines = [re.sub(r"^\[[^\]]+\][ \t]*", "", raw).strip().lower() for raw in log.splitlines()]
    # Setup's console logs the wrapped text, with a timestamp on each line.
    words = " ".join(" ".join(lines).split())
    if (re.search(r"\bcould not be\b|\bfailed\b|\bcannot be read\b|\bthe uninstall stopped\b", words)
            or any(line.startswith(("stopped:", "still there:")) or
                   re.search(r"\b(?:rdcuas|rdcuhdu)\b.*(?:\bis kept\b|: kept\b)", line) for line in lines)
            or re.search(r"\b(?:rdcuas|rdcuhdu)(?: is kept|: kept|: the installed package is kept)\b", words)):
        return False
    retained = re.findall(r"\b(oem[0-9]+\.inf) is used by a device: it is kept in the driver store, "
                          r"with (rdcuser[2c]\.inf)'s folder\.", words)
    return bool(retained) and all(oem in expected[inf] for oem, inf in retained)


def xp_serial_wizard(root, notes):
    """Windows XP opens a hardware wizard for each port of the unsigned serial set. It is a note: the
    port's INF, its started state and its open COM name in the final read decide."""
    path = root / "xp-wizard.log"
    answers = read_text(path).splitlines() if path.is_file() else []
    for phase, when in (("candidate", "during or after Setup"), ("final", "on the final boot")):
        if any(line.startswith(phase + "\t") for line in answers):
            notes.append(f"XP Found New Hardware wizard answered {when}. The wizard record has no device ID.")
        if "UPG install-dialog open" in serial(root, phase):
            notes.append(f"{phase}: an XP install dialog was still open at the end of the wait")


def serial_port_removed(root):
    removed = setup_read(root, "uninstall", "REMOVE")
    status = exit_for(serial(root, "uninstalled"), "SERGONE.TXT")
    return all_read((removed, None if status is None else status == 0))


def assess(leg, root, previous, candidate, checks=None, notes=None):
    name = leg["id"]
    nine = leg["os"] in WIN9X_GUESTS
    if notes is None:
        notes = []
    native_9x = leg["os"] in ("98se", "98fe", "me")
    previous_folders = install_folders(root, "PREV", notes) if native_9x else ()
    candidate_folders = install_folders(root, "CAND", notes) if native_9x else ()
    roles = drivers(name, previous)
    xp_serial = xp_serial_split(name, candidate)
    if checks is None:
        checks = dict.fromkeys(required_checks(leg, root))
    if xp_serial and XP_SERIAL_CHILD.inf not in candidate.inventory:
        checks["old-drivers-replaced"] = False
        notes.append("candidate is missing " + XP_SERIAL_CHILD.inf)
    before = snapshot(root, "A")
    a_disk = readings(root, "baseline", "A")
    baseline = {}
    prior_setup = setup_read(root, "previous", "PREV")
    if before is not None:
        baseline = {r.role: role_nodes(before, r) for r in roles}
    a_ok = None if before is None else all(
        baseline[r.role] and all(identity(root, previous, r, n, previous_folders) for n in baseline[r.role])
        for r in roles)
    checks["previous-installed"] = all_read((prior_setup, a_ok))
    if checks["previous-installed"] is not True:
        if prior_setup is True and before is not None:
            missing = [r.role for r in roles if not baseline[r.role] or not all(
                identity(root, previous, r, n, previous_folders) for n in baseline[r.role])]
            if missing:
                notes.append("previous binding identity missing for " + ", ".join(missing))
        # Setup and identity establish the premise for comparing versions.
        checks["previous-installed"] = None
        return checks
    baseline_disk = None if a_disk is None else all_read(
        disk_proof(root, a_disk, "A", role) for role in disks(name))
    if baseline_disk is not True:
        checks["previous-installed"] = baseline_disk
        return checks

    checks["candidate-setup-exit"] = setup_read(root, "candidate", "CAND")
    if checks["candidate-setup-exit"] is not True:
        return checks
    if disks(name):
        mounted = readings(root, "candidate", "C")
        challenge = root / "challenge.bin"
        candidate_disks = []
        for role in disks(name):
            row = (mounted or {}).get(role)
            path = root / "logs" / ("C" + role[0].upper() + ".BIN")
            if row is None:
                candidate_disks.append(None)
            elif row[0] == "-" or not row[1]:
                candidate_disks.append(False)
            elif not path.is_file() or not challenge.is_file():
                candidate_disks.append(None)
            else:
                candidate_disks.append(file_sha(path) == file_sha(challenge))
        mount_proof = all_read(candidate_disks)
        if mount_proof is not True:
            checks["devices-work-after"] = mount_proof
            return checks
    b_disk = readings(root, "final", "B")
    if b_disk is not None:
        functional = [disk_proof(root, b_disk, "B", role) for role in disks(name)]
        keyboard = keyboard_proof(root)
        functional.append(keyboard)
        if keyboard is None:
            notes.append("USB keyboard probe did not establish a readable window and token")
        if "uas" in disks(name):
            trace = root / "final-uas.log"
            functional.append(any("usb_uas_command " in l for l in read_text(trace).splitlines())
                              if trace.is_file() else None)
        checks["devices-work-after"] = all_read(functional)
        if "drive-letter-returns" in checks:
            checks["drive-letter-returns"] = all_read((
                b_disk.get("uas", ("-", False))[0] == a_disk["uas"][0],
                disk_proof(root, b_disk, "B", "uas")))

    if "fd-trusted" in checks:
        thumb = certificate_thumbprint(candidate.read("usbdrv/rdc-usb-function-drivers.cer"))
        checks["fd-trusted"] = fd_trust(root, thumb)
    after = snapshot(root, "B")
    if after is None:
        return checks
    if "new-model-binds" in checks:
        if lists_new_model(previous) or not lists_new_model(candidate):
            notes.append("Pico serial model must be listed by the candidate INF alone")
        elif role_nodes(before, NEW_MODEL):
            checks["new-model-binds"] = False
        else:
            checks["new-model-binds"] = new_model_binds(root, after, candidate.read(NEW_MODEL.inf))
    candidate_roles = {row.role: row for row in drivers(name, candidate)}
    # Keep the row even when the candidate omits it, so identity fails on its missing files.
    # A driver the candidate no longer carries (design record 0288): its Setup leaves the
    # earlier one on the device, which must still be that one and still start.
    kept = {r.role for r in roles if r.role == "gamepad" and drops_game_pad(candidate.inventory)}
    final_roles = [row if row.role in kept else candidate_roles.get(row.role, row) for row in roles]
    final = {r.role: role_nodes(after, r) for r in final_roles}
    # Windows 2000 and XP can replace the image in place and retain the bound INF.
    previous_inf = previous if leg["os"] in ("xp", "2000") else None
    replaced = {}
    for role in final_roles:
        earlier = {n.instance: n for n in baseline[role.role]}
        current = {n.instance: n for n in final[role.role]}
        if role.role in kept:
            replaced[role.role] = (earlier.keys() == current.keys() and
                                   all_read(identity(root, previous, role, n, previous_folders)
                                            for n in current.values()))
            continue
        replaced[role.role] = (earlier.keys() == current.keys() and
                               all_read(identity(root, candidate, role, n, candidate_folders,
                                                 previous=None if xp_serial and role.role == "serial" else previous_inf)
                                        for n in current.values()))
        if replaced[role.role] and not role.image:
            # XP's BOT and CDC and Windows 10's UASPStor keep the in-box image.
            for instance, node in current.items():
                old_image = blob(root, earlier[instance].image_blob)
                new_image = blob(root, node.image_blob)
                if old_image is None or new_image is None:
                    replaced[role.role] = None
                elif old_image != new_image:
                    replaced[role.role] = False
                    break
    replacement = all_read(replaced.values())
    # A role only the candidate ships (the previous release's manifest does not list it) has no baseline
    # to replace: the candidate's own binding is what is checked, in the final snapshot.
    present = {r.role for r in roles}
    for row in previous_bindings(name, candidate):
        if row.role in present:
            continue
        nodes = role_nodes(after, row)
        fresh = bool(nodes) and all_read(identity(root, candidate, row, n, candidate_folders) for n in nodes)
        if fresh is not True:
            notes.append("candidate-only binding not established for " + row.role)
        replacement = all_read((replacement, fresh))
    if nine:
        replacement = all_read((replacement, consumed(root, final_roles),
                                unqueued(root, [r for r in final_roles if r.role in kept])))
    else:
        images = {ntpath.basename(n.image_path).lower()
                  for r in final_roles for n in final[r.role] if n.image_path}
        images |= {ntpath.basename(r.image) for r in final_roles if r.image}
        replacement = all_read((replacement, nt_unqueued(
            root, images, {ntpath.basename(r.image) for r in final_roles if r.role in kept})))
    if name == "10x64-restage":
        probe = root / "logs" / "BNOUS.TXT"
        no_rdc_uas = None if not probe.is_file() else read_text(probe).strip() == "0 0"
        checks["inbox-uas-retained"] = all_read((replaced["uas"], no_rdc_uas, not any(
            node.service == "rdcuas" for node in after.values())))
    stale_roles = [r for r in final_roles if r.role not in kept]
    if xp_serial:
        stale_roles.append(XP_SERIAL_CHILD)
    leftovers = stale_free(root, previous, candidate, stale_roles, after, candidate_folders)
    port_image = serial_port_image(name, candidate)
    if port_image or xp_serial:
        opened = exit_for(serial(root, "final"), "SEROPEN.TXT")
        opened = None if opened is None else opened == 0
        checks["devices-work-after"] = all_read((checks["devices-work-after"], opened))
        if opened is not True:
            notes.append("opening the serial COM port was not established")
        if xp_serial:
            bound = serial_port_bound(root, candidate=candidate, nodes=after, parents=final.get("serial", ()))
            xp_serial_wizard(root, notes)
            if bound is not True:
                notes.append("XP serial child INF, open COM name or absence of a parent PortName not established")
            # As with MIDI and gamepad, XP can retain an OEM INF that a
            # device still uses. The 9x VCOMM removal check does not apply.
            removed = xp_serial_uninstall(root, after, final.get("serial", ()))
            if removed is not True:
                notes.append("XP uninstall exit not established")
        else:
            bound = serial_port_bound(root, candidate.inventory[port_image])
            removed = serial_port_removed(root)
            if bound is not True:
                notes.append("serial Ports binding or installed VxD hash not established")
            if removed is not True:
                notes.append("serial VxD, child and Ports registration removal after uninstall not established")
        replacement = all_read((replacement, bound))
        leftovers = all_read((leftovers, removed))
    checks["old-drivers-replaced"] = replacement
    checks["no-leftover-bindings"] = leftovers
    if "uas-driver-replaced" in checks:
        checks["uas-driver-replaced"] = replaced["uas"]
    if "uas-bridge-replaced" in checks:
        checks["uas-bridge-replaced"] = replaced["uas-bridge"]
    return checks


def shutdown_requested(lines):
    if any(line.startswith("UPG shutdown failed") for line in lines):
        return False
    shell = "UPG shutdown request SHExitWindowsEx 5"
    if shell in lines:
        return "UPG shutdown shell launched" in lines[lines.index(shell) + 1:]
    return "UPG shutdown request ExitWindowsEx 5" in lines


def guest_shutdown(root, phase):
    receipt = root / (phase + "-qmp-shutdown.json")
    if not receipt.is_file() or not shutdown_requested(serial(root, phase)):
        return False
    result = json.loads(receipt.read_text(encoding="ascii"))
    event = result["event"] or {}
    return (type(result["exit"]) is int and result["exit"] == 0
            and event.get("event") == "SHUTDOWN"
            and event.get("data", {}).get("guest") is True
            and event["data"].get("reason") == "guest-shutdown")


def flake_proved(root, flake):
    match = re.fullmatch(r"FLAKE-0031 (sign|previous|bind|baseline|candidate|final|uninstall|uninstalled) shutdown stall", flake)
    if not match:
        return False
    phase = match[1]
    report = root / (phase + "-shutdown.txt")
    screenshot = root / (phase + "-shutdown.png")
    if not report.is_file() or not screenshot.is_file():
        return False
    lines = serial(root, phase)
    if not any(line.startswith("UPG done ") for line in lines):
        return False
    if "UPG probe 2" in lines and not shutdown_requested(lines):
        return False
    if not screenshot.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"):
        return False
    lines = report.read_text(encoding="ascii").splitlines()
    if len(lines) != 3:
        return False
    # Issue 0074's power-off stall reaches past the usual range. Its register
    # (EBX=c2920074) must be in every sample, or, in the baseline phase's power
    # off (the previous release installed, the candidate not yet staged), in at
    # least two of the three: the register can be missing from one sample there.
    marks = 0
    for index in range(len(lines)):
        raw = root / f"{phase}-regs-{index}.txt"
        if raw.is_file() and re.search(r"\bEBX=c2920074\b", read_text(raw), re.I):
            marks += 1
    wide = marks == len(lines) or (phase == "baseline" and marks >= 2)
    top = 0xC0100000 if wide else 0xC0040000
    for index, summary in enumerate(lines):
        raw = root / f"{phase}-regs-{index}.txt"
        if not raw.is_file():
            return False
        registers = read_text(raw)
        fields = [re.search(expression, registers, re.I) for expression in (
            r"\bCS\s*=([0-9a-f]+)", r"\bEIP=([0-9a-f]+)", r"\bCR0=([0-9a-f]+)",
            r"\bCPL=(\d)", r"\bHLT=(\d)")]
        if not all(fields):
            return False
        cs, ip, cr0, cpl, hlt = (item[1].lower() for item in fields)
        if summary != f"{cs} {ip} {int(cr0, 16) & 1} {cpl} {hlt}":
            return False
    samples = [re.fullmatch(r"([0-9a-f]+) ([0-9a-f]+) 1 0 0", line) for line in lines]
    return (all(samples) and len({m[1] for m in samples}) == 1 and
            all(0xC0000000 <= int(m[2], 16) < top for m in samples))


def verdict(leg, checks, flakes, rig_error=None):
    def answer(state, reason):
        return dict(verdict=state, reason=reason, checks=checks, flakes=flakes)

    failed = [name for name, value in checks.items() if value is False]
    if failed:
        return answer("FAIL", ", ".join(failed))
    if rig_error:
        return answer("INCOMPLETE", rig_error)
    if any(f.split()[0] not in leg["allowed_flakes"] for f in flakes):
        return answer("INCOMPLETE", "unexpected flake")
    missing = [name for name in leg["required_checks"] if checks.get(name) is not True]
    if missing:
        return answer("INCOMPLETE", "unread " + ", ".join(missing))
    return answer("FLAKE-PASS" if flakes else "PASS", "all required checks passed")


def check_reported_failures(result, checks):
    reported = result["checks"]
    if not isinstance(reported, dict) or any(
            value is not None and type(value) is not bool for value in reported.values()):
        raise ValueError("invalid result checks")
    contradicted = [name for name, value in reported.items() if value is False and checks.get(name) is True]
    if contradicted:
        checks.update(dict.fromkeys(contradicted))
        raise ValueError("runner recorded false but raw evidence reads true for " + ", ".join(contradicted))


def judge_leg(leg, evidence_dir, candidate_sha256, previous_sha256):
    root = Path(evidence_dir)
    leg = {**leg, "required_checks": required_checks(leg, root)}
    checks = dict.fromkeys(leg["required_checks"])
    flakes = []
    notes = []
    same = ()
    try:
        result = json.loads((root / "result.json").read_text(encoding="ascii"))
        if result.get("leg") != leg["id"] or result.get("schema") != 1:
            raise ValueError("result does not identify this leg")
        if result.get("candidate_sha256") != candidate_sha256 or result.get("previous_sha256") != previous_sha256:
            raise ValueError("result archive identity differs from the gate inputs")
        previous_zip, candidate_zip = (root / n for n in ("previous.zip", "candidate.zip"))
        if not archive_matches(candidate_zip, candidate_sha256) or file_sha(previous_zip) != previous_sha256:
            raise ValueError("retained archives differ from the gate inputs")
        with Package(previous_zip) as previous, Package(candidate_zip) as candidate:
            image = drivers(leg["id"])[0].image
            previous_problem = package_problem(previous, image, "previous")
            candidate_problem = package_problem(candidate, image, "candidate")
            same = unchanged_files(replacement_files(leg["id"], previous), previous.inventory, candidate.inventory)
            assess(leg, root, previous, candidate, checks, notes)
        error = result.get("rig_error") or previous_problem or candidate_problem
        if candidate_problem and setup_rejected_qemu(root):
            checks["candidate-setup-exit"] = None
            error = candidate_problem
        check_reported_failures(result, checks)
        reported_flakes = result["flakes"]
        if not isinstance(reported_flakes, list) or any(
                not isinstance(f, str) or not f.split() for f in reported_flakes):
            raise ValueError("invalid flake list")
        flakes = reported_flakes
        if any(not flake_proved(root, f) for f in flakes):
            error = error or "unverified shutdown evidence"
        if "driver_sha256" in result and result["driver_sha256"] != driver_hashes(root):
            error = error or "driver hashes differ from the retained snapshots"
        if leg["os"] in WIN9X_GUESTS:
            steps = result.get("steps", {})
            if not isinstance(steps, dict):
                raise ValueError("invalid result steps")
            # A failed native phase may leave a transcript without a step.
            phases = {"previous", "baseline", "candidate", "final"}
            if previous_bindings(leg["id"]):
                phases.add("bind")
            phases.update(steps)
            for transcript in sorted(root.glob("serial-*.log")):
                phase = transcript.stem.removeprefix("serial-")
                if (phase in phases and "UPG probe 2" in serial(root, phase)
                        and f"FLAKE-0031 {phase} shutdown stall" not in flakes
                        and not guest_shutdown(root, phase)):
                    error = error or f"{phase}: missing guest-shutdown receipt"
    except (OSError, ValueError, KeyError, TypeError, AttributeError, zipfile.BadZipFile) as exc:
        error = str(exc).splitlines()[0]
    if checks["previous-installed"] is not True:
        error = error or "previous release installation or binding premise not established"
    elif same:
        for name in ("old-drivers-replaced", "uas-driver-replaced", "uas-bridge-replaced"):
            if checks.get(name) is True:
                checks[name] = None
        error = error or "candidate does not differ from previous for " + ", ".join(same)
    outcome = verdict(leg, checks, flakes, error)
    if notes:
        outcome["reason"] = ". ".join([outcome["reason"], *notes])
    return outcome
