"""Re-derive install checks from the retained rig result and COM1 evidence."""
import json
from pathlib import Path
import re

SHA256 = re.compile(r"[0-9a-f]{64}")
CTRL = r"pci\ven_1b36&dev_000d"
HUB = {"rdcuxhci": r"usb\rdcuxhci_root_hub", "usbxhci": r"usb\root_hub30",
       "xhci98": r"xhci98\root_hub"}
TREE = re.compile(r"(\d+) \| status=([0-9a-f]+) \| problem=(\d+) \| ([^|]+) \| (.*)")


def rig_directory(work, leg):
    if leg["rig"] == "treefreeze":
        return work / "treefreeze"
    phase = "default" if leg["binding"] == "usbxhci" else leg["profile"]
    return work / leg["rig"] / phase


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def transcript(path):
    # Guest cscript can interleave UTF-16 ASCII receipts with the serial log.
    raw = path.read_bytes().decode("latin-1")
    raw = raw.replace("\x00", "").replace("\xff\xfe", "").replace("\xfe\xff", "")
    raw = raw.replace("\r\n", "\n").replace("\r", "\n")
    return [line.rstrip() for line in raw[:raw.rfind("\n") + 1].splitlines()]


def block(lines, prefix, name):
    body = None
    for line in lines:
        if line == f"{prefix} LOG-BEGIN {name}":
            body = []
        elif line == f"{prefix} LOG-END {name}" and body is not None:
            return body
        elif body is not None:
            body.append(line)
    return None


def check_tokens(lines, prefix, names, tokens=None):
    """PASS lines per check. With `tokens` (the rig record's challenge tokens) a keyboard
    PASS counts only when its `token` field equals the token the host sent for that check."""
    observed = {}
    typed = None
    for line in lines:
        parts = line.split()
        if len(parts) == 3 and parts[:2] == [prefix, "KBD"]:
            typed = parts[2]  # the 9x helper reports the typed token, then PASS seen
        if len(parts) >= 4 and parts[:2] == [prefix, "CHECK"] and parts[2] in names:
            state = parts[3]
            if tokens is not None and state == "PASS":
                sent = tokens.get(parts[2])
                seen = parts[5] if parts[4:5] == ["token"] and len(parts) > 5 else (
                    typed if parts[4:5] == ["seen"] else None)
                if not sent or seen != sent:
                    state = "BADTOKEN"
            observed.setdefault(parts[2], set()).add(state)
        if not (len(parts) == 3 and parts[:2] == [prefix, "KBD"]):
            typed = None  # a token counts only for the receipt on the very next line
    if any("FAIL" in values for values in observed.values()):
        return False
    if any("BADTOKEN" in values for values in observed.values()):
        return None
    if all("PASS" in observed.get(name, ()) for name in names):
        return True
    return None


def parts_check(*checks):
    if False in checks:
        return False
    return True if all(check is True for check in checks) else None


def readback(record, names):
    marker = record.get("rand_sha256")
    if not isinstance(marker, str) or not SHA256.fullmatch(marker):
        return None
    copies = record.get("stick_readback_sha256") or {}
    hashes = [copies.get(name) for name in names]
    if any(value is not None and value != marker for value in hashes):
        return False
    return True if all(value == marker for value in hashes) else None


def tree_binding(lines, driver, require_controller_name=False):
    if lines is None:
        return None
    controller = False
    controller_depth = None
    for line in lines:
        row = TREE.fullmatch(line.lower())
        if not row:
            continue
        depth, status, problem, instance, description = row.groups()
        depth = int(depth)
        if controller_depth is not None and depth <= controller_depth:
            controller_depth = None
        healthy = problem == "0" and bool(int(status, 16) & 8)
        if instance.startswith(CTRL):
            controller_depth = depth
            controller = True
            if not healthy or (require_controller_name and "(rdc)" not in description):
                return False
        if controller_depth is not None and instance.startswith(HUB[driver]):
            return healthy
    return False if controller else None


def pnp_binding(lines, instance_prefix, service):
    if not lines:
        return None
    states = []
    for line in lines:
        row = re.fullmatch(r"code=(\d+) \| service=([^|]*) \| .* \| (.*)", line.lower())
        if row and row[3].startswith(instance_prefix):
            states.append(row[1] == "0" and row[2].strip() == service)
    return all(states) if states else None


def show_binding(lines, instance_prefix, service):
    if not lines:
        return None
    states = []
    for device in re.split(r"(?m)^device ", "\n".join(lines).lower())[1:]:
        if not device.startswith(instance_prefix):
            continue
        binding = re.search(r"(?m)^\s*service\s*=\s*(\S+)", device)
        status = re.search(r"status = ([0-9a-f]+), problem = (\d+)", device)
        if binding and status:
            states.append(binding[1] == service and status[2] == "0"
                          and bool(int(status[1], 16) & 8))
    return all(states) if states else None


def cold_binding(leg, boots):
    matrix = leg["rig"] == "matrix"
    prefix, phase = ("E0", "cold") if matrix else ("R", "boot")
    driver = leg["binding"]
    cold = [lines for lines in boots if block(lines, prefix, "tree-" + phase) is not None
            and any(line.startswith("E0 PHASE 4 cold" if matrix else "R PHASE 2 ")
                    for line in lines)]
    if not cold:
        return None
    lines = cold[-1]
    tree = tree_binding(block(lines, prefix, "tree-" + phase), driver,
                        require_controller_name=matrix and leg["os"] == "me" and driver == "rdcuxhci")
    if matrix:
        if leg["os"] == "me":
            return tree
        pnp = block(lines, prefix, "pnp-cold")
        return parts_check(tree, pnp_binding(pnp, CTRL, driver),
                           pnp_binding(pnp, HUB[driver], driver))
    ctrl = show_binding(block(lines, prefix, "ctrl-boot"), CTRL, driver)
    if driver == "usbxhci":
        before = next((block(boot, prefix, "ctrl-before") for boot in boots
                       if block(boot, prefix, "ctrl-before") is not None), None)
        return parts_check(tree, ctrl, show_binding(before, CTRL, driver))
    hub = show_binding(block(lines, prefix, "roothub-boot"), HUB[driver], driver)
    return parts_check(tree, ctrl, hub)


def setup_exit(lines, prefix, allowed):
    exits = [parts[3] for line in lines if len(parts := line.split()) == 4
             and parts[:3] == [prefix, "EXIT", "install"]]
    return all(code in allowed for code in exits) if exits else None


def inventory(leg, lines, prefix):
    """The installed-file inventory the leg's rig recorded: the matrix rigs' driver-file check,
    or the installer rigs' files-install listing held to the leg's expected names per section."""
    spec = leg.get("inventory") or {}
    if "check" in spec:
        states = {parts[3] for line in lines if (parts := line.split())[:3] == [prefix, "CHECK", spec["check"]]
                  and len(parts) >= 4}
        if "FAIL" in states:
            return False
        return True if states == {"PASS"} else None
    body = block(lines, prefix, spec.get("block", "files-install"))
    if body is None:
        return None
    sections, name = {}, None
    for line in body:
        if line.startswith("--- "):
            name = line[4:].strip().lower()
            sections.setdefault(name, set())
        elif name is not None and line.strip():
            sections[name].add(line.strip().lower())
    for section, names in spec.get("sections", {}).items():
        have = sections.get(section.lower())
        if not have:
            return False
        for expected in names:
            expected = expected.lower()
            # A folder section lists full paths (dir /s /b): the file must sit under the folder.
            ok = any(entry.startswith(section.lower() + chr(92)) and entry.endswith(chr(92) + expected)
                     for entry in have) if ":" in section else expected in have
            if not ok:
                return False
    for section, names in spec.get("absent", {}).items():
        have = sections.get(section.lower())
        # The listing must be there (even as "File Not Found") and unreadable is not absent.
        if have is None or any("denied" in entry for entry in have):
            return None
        if any(n.lower() in have for n in names):
            return False
    return True


def rig_checks(leg, folder, record):
    if leg["rig"] == "treefreeze":
        lines = transcript(folder / "98se/serial-install.log")
        status = record.get("fresh_uas", {}).get("status")
        return {"setup-exit": setup_exit(lines, "E0", {"3"}),
                "fresh-uas": {"PASS": True, "FAIL": False}.get(status)}
    matrix = leg["rig"] == "matrix"
    names = record.get("boots", [])
    if not isinstance(names, list) or not all(re.fullmatch(r"[a-zA-Z0-9_-]+", n) for n in names):
        raise ValueError("invalid rig boot names")
    absent = [tag for tag in names if not (folder / f"serial-{tag}.log").is_file()]
    if absent:
        raise ValueError("retained boot transcript missing: " + ", ".join(absent))
    boots = [transcript(folder / f"serial-{tag}.log") for tag in names]
    lines = [line for boot in boots for line in boot]
    prefix = "E0" if matrix else "R"
    inbox = leg["binding"] == "usbxhci"
    checks = {
        "setup-exit": setup_exit(lines, prefix, {"0"} if inbox else {"0", "3"}),
        "bound-after-cold-boot": cold_binding(leg, boots),
        "inventory": inventory(leg, lines, prefix),
    }
    if matrix and checks["setup-exit"] is True:
        if not any(line.startswith("E0 SETUP OK") for line in lines):
            checks["setup-exit"] = None
    if inbox:
        return checks
    kbd = ("kbd", "ckbd") if matrix else ("kbd", "kbd-updated", "kbd-restart")
    if record.get("kbd_withheld"):
        kbd_state = None
    else:
        kbd_state = check_tokens(lines, prefix, kbd, record.get("kbd_tokens") or {})
    names = ("RAND1.BIN", "RAND7.BIN") if matrix else ("RAND1.BIN", "RAND2.BIN", "RAND3.BIN")
    copies = () if matrix else tuple(f"stick{i}-{op}" for i in (1, 2, 3) for op in ("write", "read"))
    checks["kbd"] = kbd_state
    checks["stick-readback"] = parts_check(check_tokens(lines, prefix, copies), readback(record, names))
    if leg.get("uas_copy"):
        phase = "E0 PHASE 4 cold" if matrix else "R PHASE 2 "
        cold = [tag for tag, boot in zip(record["boots"], boots)
                if any(line.startswith(phase) for line in boot)]
        receipt = record.get("uas_copy") or {}
        attached = folder / "uas-usb.txt"
        attached_boot = folder / "uas-boot.txt"
        hashed = readback(receipt, ("UAS64.BIN",))
        passed = [tag for tag, boot in zip(record["boots"], boots)
                  if tag in cold and f"{prefix} CHECK uas-copy PASS 67108864" in boot]
        failed = any(line.startswith(f"{prefix} CHECK uas-copy FAIL ") for line in lines)
        if failed:
            checks["uas-copy"] = False
        elif not any(line.startswith(f"{prefix} CHECK uas-copy PASS ") for line in lines):
            checks["uas-copy"] = None
        elif (passed and receipt.get("bytes") == 64 << 20 and hashed is True
              and attached_boot.is_file() and attached_boot.read_text(encoding="ascii").strip() in passed
              and attached.is_file() and any(
                  re.search(r"\bspeed\s*:?\s*5000(?:\.0+)?\s*mb", row, re.I)
                  and row.rstrip().endswith("ID: installuas") for row in transcript(attached))):
            checks["uas-copy"] = True
        else:
            checks["uas-copy"] = False
    return checks


def rig_ended(leg, folder, record):
    """The guest wrote its END line: a removed final transcript cannot leave a passing leg."""
    prefix = "E0" if leg["rig"] == "matrix" else "R"
    for tag in record.get("boots", []):
        if any(len(parts := line.split()) >= 2 and parts[:2] == [prefix, "END"]
               and "already" not in parts[2:] and "failed" not in parts[2:]
               for line in transcript(folder / f"serial-{tag}.log")):
            return True
    return False


def judge_leg(leg, evidence_dir, candidate_sha256, previous_sha256):
    def verdict(state, reason, checks=None):
        return dict(verdict=state, reason=reason, checks=checks or {}, flakes=[])

    root = Path(evidence_dir)
    folder = rig_directory(root, leg)
    try:
        result = read_json(root / "result.json")
        if (result.get("schema") != 1 or result.get("leg") != leg["id"]
                or result.get("guest_os") != leg["guest_os"]
                or result.get("guest_arch") != leg["guest_arch"]
                or result.get("install_path") != leg["note"]):
            return verdict("INCOMPLETE", "install record does not match the leg")
        if (not result.get("archive") or not candidate_sha256
                or result.get("candidate_sha256") != candidate_sha256
                or result.get("archive_sha256") != candidate_sha256
                or result.get("previous_sha256") != previous_sha256
                or result.get("steps", {}).get("candidate", {}).get("sha256") != candidate_sha256):
            return verdict("INCOMPLETE", "candidate ZIP identity is unconfirmed")
        raw = read_json(folder / "result.json")
        identity = "profile" if leg["rig"] == "matrix" else "leg" if leg["rig"] == "treefreeze" else "guest"
        if raw.get(identity) != leg["profile"]:
            return verdict("INCOMPLETE", "raw evidence is for a different guest profile")
        checks = rig_checks(leg, folder, raw)
        failed = [name for name, value in checks.items() if value is False]
        if failed:
            return verdict("FAIL", "failed " + ", ".join(failed), checks)
        missing = [name for name in leg["required_checks"] if checks.get(name) is not True]
        if not missing and leg["rig"] != "treefreeze" and not rig_ended(leg, folder, raw):
            return verdict("INCOMPLETE", "the rig transcript does not reach its END line", checks)
        if missing:
            return verdict("INCOMPLETE", "unconfirmed " + ", ".join(missing), checks)
        exit_code = result.get("steps", {}).get("rig", {}).get("exit")
        if exit_code == 2 and leg["rig"] == "matrix":
            return verdict("FAIL", "matrix reported additional failed checks", checks)
        if exit_code != 0:
            return verdict("INCOMPLETE", f"rig exit {exit_code}", checks)
        return verdict("PASS", "fresh install checks passed", checks)
    except (OSError, ValueError, TypeError, AttributeError, KeyError) as error:
        return verdict("INCOMPLETE", f"missing or malformed rig evidence ({type(error).__name__})")
