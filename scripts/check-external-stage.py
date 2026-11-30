#!/usr/bin/env python3
"""Check external staging facts against Git objects (record 0002, section 9.7).

No maker's file is written here. --commit overrides external.commit; the table
records its own input commit, currently 18838de, independently of that pin.
"""

import argparse
import copy
import csv
import hashlib
import os
import posixpath
from pathlib import Path
import re
import struct
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
DESIGN_COMMIT = "18838de"
TOKENS = "W98SE WME W2K WXP WXP64 WVISTA WVISTA64 W7 W7X64 W8 W8X64 W10 W10X64".split()
LABELS = {
    "w98se-me": "W98SE WME", "w98se-2k": "W98SE WME W2K",
    "w98se-xp": "W98SE WME W2K WXP",
    "w98se-vista": "W98SE WME W2K WXP WXP64 WVISTA WVISTA64",
    "w2k": "W2K", "w2k-xp": "W2K WXP",
    "w2k-7": "W2K WXP WXP64 WVISTA WVISTA64 W7 W7X64",
    "wxp": "WXP WXP64", "wxp64": "WXP64", "wxpvis": "WXP WVISTA",
    "wxpvis64": "WXP64 WVISTA64", "wxp-7": "WXP WXP64 WVISTA WVISTA64 W7 W7X64",
    "wvista": "WVISTA WVISTA64", "wvista64": "WVISTA64",
    "w7": "W7 W7X64", "w7_64": "W7X64", "w8": "W8 W8X64",
}
PRIORITY = "w8 w7_64 w7 wvista64 wvista wxp64 wxp w2k wxpvis64 wxpvis w2k-xp wxp-7 w2k-7 w98se-me w98se-2k w98se-xp w98se-vista".split()
# README folder/system facts at 18838de, each independently checked for models
# and PE machine type below. A bare label outside these folders is x86 only.
MIXED = {
    "ethernet/rtl815x/wxp", "ethernet/rtl815x/wvista", "ethernet/rtl815x/w7",
    "ethernet/rtl8157/w7", "wifi/ae2500/wxp", "wifi/ae2500/wvista",
    "wifi/ae2500/w7", "wifi/rtl8187/w7",
    "ethernet/rtl8150/w98se-vista", "wifi/rtl8187/w98se-vista",
}
VERSIONS = {"W2K": (5, 0), "WXP": (5, 1), "WXP64": (5, 2),
            "WVISTA": (6, 0), "WVISTA64": (6, 0), "W7": (6, 1),
            "W7X64": (6, 1), "W8": (6, 2), "W8X64": (6, 2),
            "W10": (10, 0), "W10X64": (10, 0)}
COLUMNS = "package label path policy systems selected models dependencies system_dependencies catalogs missing exception reason".split()
# The 9x INFs refer to these Windows components; they are prerequisites,
# not files to take from the maker's folder.
SYSTEM_FILES = {"hidclass.sys", "hidparse.sys", "serialui.dll"}

# Package labels based on the pinned repository's README.md. The labels
# inventoried in roadmap question 30 are approved. A class driver is
# described by the device class; the others name the hardware.
PACKAGES = {
    "audio/us122": ("DEVICE", "TASCAM US-122 USB audio and MIDI interface"),
    "ethernet/ax88172": ("DEVICE", "ASIX AX88172 USB Ethernet adapter"),
    "ethernet/ax88172a": ("DEVICE", "ASIX AX88172A USB Ethernet adapter"),
    "ethernet/ax88178": ("DEVICE", "ASIX AX88178 USB Gigabit Ethernet adapter"),
    "ethernet/ax88179": ("DEVICE", "ASIX AX88179 and AX88178A USB Gigabit Ethernet adapters"),
    "ethernet/ax88772": ("DEVICE", "ASIX AX88772 and AX88772A USB Ethernet adapters"),
    "ethernet/ax88772b": ("DEVICE", "ASIX AX88772B and AX88772C USB Ethernet adapters"),
    "ethernet/dm96xx": ("DEVICE", "Davicom DM96xx USB Ethernet adapters"),
    "ethernet/mcs7830": ("DEVICE", "MosChip MCS7830, MCS7832 and MCS7730 USB Ethernet adapters"),
    "ethernet/rtl8150": ("DEVICE", "Realtek RTL8150 USB Ethernet adapter"),
    "ethernet/rtl8157": ("DEVICE", "Realtek RTL8157 and RTL8159 USB Ethernet adapters"),
    "ethernet/rtl815x": ("DEVICE", "Realtek RTL8152, RTL8153, RTL8155 and RTL8156 USB Ethernet adapters"),
    "hid/x360c": ("DEVICE", "Xbox 360 wired controllers"),
    "hid/x360wc": ("DEVICE", "Xbox 360 Wireless Gaming Receiver"),
    "serial/ch341": ("DEVICE", "WCH CH340 and CH341 USB serial adapters"),
    "serial/ft2232d": ("DEVICE", "FTDI FT2232D dual-port USB serial adapter"),
    "serial/ftdi": ("DEVICE", "FTDI USB serial adapters"),
    "smartcard/usbccid": ("CLASS", "USB CCID smart card readers"),
    "wifi/ae2500": ("DEVICE", "Linksys AE1200 and AE2500 USB Wi-Fi adapters"),
    "wifi/ar9170": ("DEVICE", "Atheros AR9170 USB Wi-Fi adapters"),
    "wifi/ar9271": ("DEVICE", "Atheros AR9271 USB Wi-Fi adapters"),
    "wifi/rtl8187": ("DEVICE", "Realtek RTL8187L USB Wi-Fi adapters"),
    "wifi/rtl8187b": ("DEVICE", "Realtek RTL8187B USB Wi-Fi adapters"),
    "wifi/rtl8192cu": ("DEVICE", "Realtek RTL8192CU family USB Wi-Fi adapters"),
    "wifi/rtl8192su": ("DEVICE", "Realtek RTL8192SU family USB Wi-Fi adapters"),
    "wifi/rtwlanu": ("DEVICE", "Realtek RTWLANU USB Wi-Fi adapters"),
    "wifi/rtwlanu17": ("DEVICE", "Realtek RTWLANU USB Wi-Fi adapters with Windows 7 drivers"),
}

# Class descriptions follow inst_other_desc_ok and instBrandWords.
CLASS_BRANDS = re.compile(
    r"(?<![a-z0-9])(?:Microsoft|Xbox|Creative|Logitech|Sony|Realtek|ASIX|"
    r"FTDI|WCH|Qinheng|Morii|Prolific|Apple|Samsung|Intel|Brio|Blaster|"
    r"Mitsumi|Orico|8BitDo)(?![a-z0-9])", re.ASCII | re.IGNORECASE)


def rel_ok(rel):
    """Exact inst_other_rel_ok, rdcu_inst_core.c; REL_CHARS is 141."""
    if not 1 <= len(rel) <= 140:
        return False
    if any(ord(c) < 0x20 or ord(c) > 0x7e or c in '\\:*?"<>|;' for c in rel):
        return False
    # Only '/' separates components in the C implementation. In particular,
    # a backslash is forbidden and a single quote is printable path data.
    return all(p and p not in (".", "..") and not p.startswith(" ")
               and not p.endswith((" ", ".")) for p in rel.split("/"))


def git(repo, *args):
    return subprocess.check_output(["git", "-C", str(repo), *args], stderr=subprocess.PIPE)


class Snapshot:
    def __init__(self, repo, commit):
        self.commit = git(repo, "rev-parse", commit + "^{commit}").decode().strip()
        self.paths = git(repo, "ls-tree", "-r", "--name-only", "-z", self.commit).decode().rstrip("\0").split("\0")
        self.names = {p.lower(): p for p in self.paths}
        self.repo = repo
        self.cache = {}

    def read(self, path):
        if path not in self.cache:
            self.cache[path] = git(self.repo, "show", self.commit + ":" + path)
        return self.cache[path]


def decode(data):
    return data.decode("utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "cp1252", errors="replace")


def fields(text):
    return next(csv.reader([text], skipinitialspace=True))


def sections(data):
    result = {}
    current = ""
    pending = ""
    for line in decode(data).splitlines():
        # Semicolons in quoted strings are data.
        line = re.split(r';(?=(?:[^"]*"[^"]*")*[^"]*$)', line, maxsplit=1)[0].strip()
        if not line:
            continue
        line = pending + line
        if line.endswith("\\"):
            pending = line[:-1]
            continue
        pending = ""
        if line.startswith("[") and line.endswith("]"):
            current = line[1:-1].lower()
            result.setdefault(current, [])
        elif current:
            result[current].append(line)
    return result


def pairs(sec, name):
    return [(a.strip().lower(), b.strip()) for line in sec.get(name, [])
            if "=" in line for a, b in [line.split("=", 1)]]


def decorated_ok(dec, token):
    dec = dec.lower()
    if token in ("W98SE", "WME"):
        return not dec
    if not dec:
        return "64" not in token
    m = re.fullmatch(r'nt(x86|amd64)?(?:\.(\d+)\.(\d+)(?:\..*)?)?', dec)
    if not m or (m[1] == "amd64") != ("64" in token):
        return False
    return not m[2] or (int(m[2]), int(m[3])) <= VERSIONS[token]


def models_for(sec, token):
    found = []
    for _, value in pairs(sec, "manufacturer"):
        f = [x.strip().lower() for x in fields(value)]
        base = f[0]
        candidates = [((), base)] if "64" not in token and base in sec else []
        for dec in f[1:]:
            name = base + "." + dec
            if decorated_ok(dec, token) and name in sec:
                nums = tuple(int(x) for x in re.findall(r'\d+', dec.split(".", 1)[-1])) if "." in dec else ()
                candidates.append(((1,) + nums, name))
        if candidates:
            name = max(candidates)[1]
            if pairs(sec, name):
                found.append(name)
    return sorted(set(found))


def install_for(sec, base, token):
    base = base.lower()
    choices = [base]
    if token not in ("W98SE", "WME"):
        choices = [base + (".ntamd64" if "64" in token else ".ntx86"), base + ".nt", base]
    return next((n for n in choices if n in sec), None)


def file_refs(sec, model_names, token):
    """Walk local install, services, coinstaller and CopyFiles dependencies.

    Include/Needs sections belonging to Windows are not source companions.
    Source disk lists alone can contain files for another architecture/system.
    """
    queue = []
    absent = set()
    for model in model_names:
        for _, value in pairs(sec, model):
            base = fields(value)[0].strip()
            install = install_for(sec, base, token)
            if install:
                queue.extend([install, install + ".services", install + ".coinstallers", install + ".hw"])
            else:
                absent.add("section:" + base.lower())
    visited = set()
    refs = set()
    while queue:
        name = queue.pop().lower()
        if name in visited:
            continue
        visited.add(name)
        for key, value in pairs(sec, name):
            f = [x.strip() for x in fields(value)]
            if key == "copyfiles":
                for item in f:
                    if item.startswith("@"):
                        refs.add(item[1:].lower())
                    else:
                        if item.lower() not in sec:
                            absent.add("section:" + item.lower())
                        for line in sec.get(item.lower(), []):
                            cols = [x.strip() for x in fields(line)]
                            refs.add((cols[1] if len(cols) > 1 and cols[1] else cols[0]).lower())
            elif key in ("addreg", "needs"):
                queue.extend(x for x in f if x.lower() in sec)
            elif key == "addservice" and len(f) > 2:
                queue.append(f[2])
        # AddReg lines have commas before their first '=' (or no '=' at all).
        for line in sec.get(name, []):
            f = [x.strip() for x in fields(line)]
            if len(f) > 4 and f[0].lower() == "hkr" and f[2].lower() in ("coinstallers32", "ntmpdriver", "devicevxds", "enumerator", "portdriver", "configdialog"):
                for item in f[4:]:
                    if item and not item.startswith('*'):
                        refs.add(item.split(',')[0].lower())
            if len(f) > 4 and f[0].lower() == "hkr" and f[1].lower() == "ndi\\install":
                queue.extend(x.lower() for x in f[4:] if x.lower() in sec)
    return refs, absent


def source_path(sec, folder, name, token, snap):
    arch = "amd64" if "64" in token else "x86"
    files = dict(pairs(sec, "sourcedisksfiles"))
    files.update(pairs(sec, "sourcedisksfiles." + arch))
    disks = dict(pairs(sec, "sourcedisksnames"))
    disks.update(pairs(sec, "sourcedisksnames." + arch))
    value = fields(files.get(name, "")) if files.get(name) else []
    sub = value[1].strip() if len(value) > 1 else ""
    disk = fields(disks.get(value[0].strip(), "")) if value and disks.get(value[0].strip()) else []
    diskpath = disk[3].strip() if len(disk) > 3 else ""
    path = posixpath.normpath("/".join(x for x in (folder, diskpath, sub, name) if x).replace("\\", "/"))
    return snap.names.get(path.lower()), path


def machine(data):
    if len(data) >= 64 and data[:2] == b"MZ":
        offset = struct.unpack_from("<I", data, 60)[0]
        if offset + 6 <= len(data) and data[offset:offset + 4] == b"PE\0\0":
            return struct.unpack_from("<H", data, offset + 4)[0]
    return None


def path_systems(path):
    parts = path.split("/")
    package, label = "/".join(parts[:2]), parts[2]
    result = set(LABELS.get(label, "").split())
    exception = "-"
    folder = "/".join(parts[:3])
    if label in ("wxp", "wvista", "w7", "w98se-vista") and folder not in MIXED:
        result = {t for t in result if "64" not in t}
    sub = "/".join(parts[3:-1]).lower()
    if sub:
        # Actual subfolder names at the design input; never infer a new label.
        mapping = {
            "win98": "W98SE", "winme": "WME", "win2000": "W2K", "win2k": "W2K",
            "winxp2k": "W2K WXP", "winxp": "WXP WXP64", "winx64": "WXP64",
            "winvista": "WVISTA WVISTA64",
            "xp_x64": "WXP64", "vista_x86": "WVISTA", "vista_x64": "WVISTA64",
            "vistax86": "WVISTA", "vistax64": "WVISTA64",
            "win7x86": "W7", "win7x64": "W7X64", "win7_x86": "W7", "win7_x64": "W7X64",
            "windows 2000": "W2K", "windows xp 32bit": "WXP", "windows xp 64bit": "WXP64",
            "windows vista 32bit": "WVISTA", "windows vista 64bit": "WVISTA64",
            "windows 7 32bit": "W7", "windows 7 64bit": "W7X64",
        }
        for component in sub.split("/"):
            if component in mapping:
                result = set(mapping[component].split())
        if package == "ethernet/rtl8150" and sub == "winxp":
            result.add("WXP64")
        elif sub == "winxp":
            result.discard("WXP64")
        if sub.endswith("/32"):
            result = {t for t in result if "64" not in t}
        if sub.endswith("/64"):
            result = {t for t in result if "64" in t}
    if package == "ethernet/dm96xx" and label == "wxp-7" and sub == "win2k":
        result = {"W2K"}
        exception = "dm96xx-w2k"
    if package == "ethernet/rtl8150" and sub.startswith("winvista/"):
        result.add("W7X64" if sub.endswith("/64") else "W7")
        exception = "rtl8150-vista-on-7"
    return result, exception


def ordered(tokens):
    return " ".join(t for t in TOKENS if t in tokens)


def facts(snap, path):
    package, label = "/".join(path.split("/")[:2]), path.split("/")[2]
    folder = path.rsplit("/", 1)[0]
    sec = sections(snap.read(path))
    candidates, exception = path_systems(path)
    actual, model_facts, dependencies, catalogs, missing = set(), set(), set(), set(), set()
    system_dependencies = set()
    for key, cat in pairs(sec, "version"):
        if key.startswith("catalogfile") and cat:
            wanted = folder + "/" + cat.strip('"')
            catalogs.add(snap.names.get(wanted.lower(), wanted))
    for token in TOKENS:
        if token not in candidates:
            continue
        models = models_for(sec, token)
        if not models:
            continue
        refs, absent = file_refs(sec, models, token)
        paths, lost = set(), set()
        for ref in refs:
            if ref in SYSTEM_FILES and token in ("W98SE", "WME"):
                system_dependencies.add(ref)
                continue
            found, wanted = source_path(sec, folder, ref, token, snap)
            (paths if found else lost).add(found or wanted)
        # Architecture is established by files used by these install sections,
        # not by an amd64 decoration or a sibling folder alone.
        images = [machine(snap.read(p)) for p in paths if p.lower().endswith(".sys")]
        if "64" in token and 0x8664 not in images:
            continue
        if "64" not in token and images and all(m == 0x8664 for m in images):
            continue
        actual.add(token)
        model_facts.update(models)
        dependencies.update(paths)
        missing.update(lost)
        missing.update(absent)
        if token not in ("W98SE", "WME"):
            version = dict(pairs(sec, "version"))
            cat = version.get("catalogfile.ntamd64" if "64" in token else "catalogfile.ntx86",
                              version.get("catalogfile.nt", version.get("catalogfile", "")))
            if cat:
                wanted = folder + "/" + cat.strip('"')
                found = snap.names.get(wanted.lower())
                (catalogs if found else missing).add(found or wanted)
    policy = "STAGE"
    reason = "Applicable models and carried dependencies"
    low = path.lower()
    if not actual:
        policy, reason = "unsupported", "No effective models with carried architecture for the label"
    elif missing:
        policy, reason = "COPY", "Named companions absent; keep outside staging paths"
    elif "/winpe/" in low:
        policy, reason = "COPY", "WinPE variant; full-system INF is selected"
    elif "/omake/" in low or low.endswith(("ftcsmou.inf", "ftsermou.inf")):
        policy, reason = "COPY", "Optional auxiliary binding; keep outside staging paths"
    elif "/win 1x/" in low:
        policy, reason = "COPY", "Alternate setup copy; root INF is selected"
    elif package == "ethernet/rtl8157":
        reason = "Changed INF; catalog membership gate required before staging"
    if exception == "dm96xx-w2k":
        reason += "; explicit W2K subtree takes priority over w98se-2k"
    elif exception == "rtl8150-vista-on-7":
        reason += "; Vista files offered on 7 by collection README only"
    return dict(zip(COLUMNS, [package, label, path, policy, ordered(actual) if actual else ordered(TOKENS),
                              "", ";".join(sorted(model_facts)) or "-",
                              ";".join(sorted(dependencies)) or "-", ";".join(sorted(system_dependencies)) or "-",
                              ";".join(sorted(catalogs)) or "-",
                              ";".join(sorted(missing)) or "-", exception, reason]))


def apply_priority(rows):
    # A label choice is pure policy; keep per-INF intersections in systems.
    winners = {}
    for row in rows:
        if row["policy"] == "unsupported":
            continue
        for token in row["systems"].split():
            key = row["package"], token
            old = winners.get(key)
            if old is None or PRIORITY.index(row["label"]) < PRIORITY.index(old):
                winners[key] = row["label"]
    for row in rows:
        selected = [t for t in row["systems"].split()
                    if row["policy"] == "STAGE" and winners.get((row["package"], t)) == row["label"]]
        row["selected"] = ordered(selected) or "-"
        if row["policy"] == "STAGE" and not selected:
            row["policy"] = "COPY"
            row["reason"] = "Higher-priority label selected for every applicable system"


def read_table(path):
    text = path.read_text(encoding="ascii")
    commit = re.search(r'^# commit: ([0-9a-f]{40})$', text, re.M)
    if not commit:
        raise ValueError("table must name its full input commit")
    reader = csv.DictReader((s for s in text.splitlines() if not s.startswith("#")), delimiter="\t")
    if reader.fieldnames != COLUMNS:
        raise ValueError("table columns must be " + " ".join(COLUMNS))
    rows = list(reader)
    if any(None in r or any(v is None for v in r.values()) for r in rows):
        raise ValueError("table row has the wrong number of fields")
    return commit[1], rows


def validate(snap, commit, rows):
    faults = []
    if commit != snap.commit:
        faults.append("table commit " + commit + " differs from selected commit " + snap.commit)
    infs = {p for p in snap.paths if p.lower().endswith(".inf")}
    seen = set()
    for row in rows:
        path = row["path"]
        if path in seen:
            faults.append("duplicate INF: " + path)
        seen.add(path)
        if row["label"] not in LABELS:
            faults.append("unknown label: " + row["label"] + " at " + path)
        if not rel_ok("external/" + path):
            faults.append("invalid emitted path: external/" + path)
        for column in ("systems", "selected"):
            tokens = row[column].split() if row[column] != "-" else []
            if not tokens and column == "systems" or len(tokens) != len(set(tokens)) or set(tokens) - set(TOKENS):
                faults.append("invalid " + column + " tokens: " + path)
        if path not in infs:
            faults.append("absent INF or folder: " + path)
    for path in sorted(infs - seen):
        faults.append("missing INF: " + path)
    if {r["label"] for r in rows} != set(LABELS):
        faults.append("table must account for all 17 known labels")
    # Every byte delivered from the maker inventory must be acceptable too.
    # An unsafe non-INF would disable the same whole set as an unsafe INF.
    for line in decode(snap.read("SHA256.TXT")).splitlines():
        match = re.fullmatch(r'[0-9A-Fa-f]{64}  (.+)', line)
        if not match:
            faults.append("invalid maker inventory line: " + line)
        elif not rel_ok("external/" + match[1]):
            faults.append("invalid emitted inventory path: external/" + match[1])
        elif match[1] not in snap.paths:
            faults.append("absent inventory file: " + match[1])
    for control in ("STAGE.TXT", "READ.TXT", "SHA256.TXT", "NOTICE.md"):
        if not rel_ok("external/" + control):
            faults.append("invalid control path: " + control)
    expected = [facts(snap, p) for p in sorted(infs)]
    apply_priority(expected)
    by_path = {r["path"]: r for r in expected}
    for row in rows:
        if row["path"] in by_path:
            for col in COLUMNS:
                if row[col] != by_path[row["path"]][col]:
                    faults.append(row["path"] + ": " + col + " differs; expected " + by_path[row["path"]][col])
    return faults


def self_test():
    # Synthetic files exercise the same validator, without an external checkout.
    class Synthetic:
        commit = "0" * 40
        def __init__(self):
            self.cache = {}
            for label in LABELS:
                p = "ethernet/example/" + label + "/driver.inf"
                self.cache[p] = b'[Manufacturer]\n%M%=Models,NTx86,NTamd64\n[Models]\n%D%=Install,USB\\VID_1234&PID_5678\n[Models.NTx86]\n%D%=Install,USB\\VID_1234&PID_5678\n[Models.NTamd64]\n%D%=Install,USB\\VID_1234&PID_5678\n[Install]\nCopyFiles=Files\n[Files]\ndriver.sys\n'
                image = bytearray(70)
                image[:2] = b'MZ'
                struct.pack_into('<I', image, 60, 64)
                image[64:68] = b'PE\0\0'
                struct.pack_into('<H', image, 68, 0x14c)
                self.cache[p.rsplit('/', 1)[0] + '/driver.sys'] = bytes(image)
            # Missing catalogs are evidence, not an unconditional failure:
            # NT becomes COPY, 9x can still STAGE, and unsupported stays so.
            for label in ('w2k', 'w98se-me', 'wxp64'):
                self.cache['ethernet/example/' + label + '/driver.inf'] += b'\n[Version]\nCatalogFile=absent.cat\n'
            mixed = 'wifi/ae2500/wxp/'
            self.cache[mixed + 'mixed.inf'] = b'[Manufacturer]\n%M%=Models,NTamd64\n[Models]\n%D%=Install,USB\\Class_0B&SubClass_00\n[Models.NTamd64]\n%D%=Install64,USB\\Class_0B&SubClass_00\n[Install]\nCopyFiles=X86\n[Install64]\nCopyFiles=X64\n[X86]\ndriver.sys\n[X64]\ndriver64.sys\n'
            self.cache[mixed + 'driver.sys'] = bytes(image)
            struct.pack_into('<H', image, 68, 0x8664)
            self.cache[mixed + 'driver64.sys'] = bytes(image)
            self.paths = sorted(self.cache)
            self.names = {p.lower(): p for p in self.paths}
            self.cache['SHA256.TXT'] = ('\n'.join('0' * 64 + '  ' + p for p in self.paths)).encode()
        def read(self, path):
            return self.cache[path]
    snap = Synthetic()
    rows = [facts(snap, p) for p in snap.paths if p.endswith('.inf')]
    apply_priority(rows)
    assert not validate(snap, snap.commit, rows)
    assert next(r for r in rows if r['path'].endswith('mixed.inf'))['systems'] == 'WXP WXP64'
    for label, policy in [('w2k', 'COPY'), ('w98se-me', 'STAGE'),
                          ('wxp64', 'unsupported')]:
        row = next(r for r in rows if r['label'] == label)
        assert row['policy'] == policy, (label, row)
        assert row['catalogs'].endswith('/absent.cat'), row
        assert (row['missing'] != '-') == (label == 'w2k'), row
    cases = []
    bad = copy.deepcopy(rows)
    next(r for r in bad if r['label'] == 'w2k')['policy'] = 'STAGE'
    cases.append(('STAGE with missing NT catalog', bad, 'policy differs'))
    bad = copy.deepcopy(rows); bad[0]['path'] = '../bad.inf'; cases.append(('bad path', bad, 'invalid emitted path'))
    cases.append(('missing INF', rows[1:], 'missing INF'))
    cases.append(('duplicate INF', rows + [rows[0]], 'duplicate INF'))
    bad = copy.deepcopy(rows); bad[0]['label'] = 'unknown'; cases.append(('unknown label', bad, 'unknown label'))
    bad = copy.deepcopy(rows); bad[0]['systems'] = 'WXP64'; cases.append(('x64 without amd64 files', bad, 'systems differs'))
    bad = copy.deepcopy(rows); bad[0]['selected'] = 'W10'; cases.append(('precedence', bad, 'selected differs'))
    bad = copy.deepcopy(rows); bad[0]['systems'] = 'W11'; cases.append(('unknown token', bad, 'invalid systems tokens'))
    for name, altered, diagnostic in cases:
        faults = validate(snap, snap.commit, altered)
        assert any(diagnostic in f for f in faults), name
        print('PASS: altered copy rejected: ' + name)
    for name, diagnostic in [('missing catalog', 'catalogs differs'),
                             ('bad inventory path', 'invalid emitted inventory path'),
                             ('removed amd64 image', 'systems differs'),
                             ('removed amd64 models', 'systems differs')]:
        altered = copy.deepcopy(snap)
        if name == 'missing catalog':
            altered.cache[rows[0]['path']] += b'\n[Version]\nCatalogFile=absent.cat\n'
        elif name == 'bad inventory path':
            altered.cache['SHA256.TXT'] += b'\n' + b'0' * 64 + b'  a/../bad.sys\n'
        elif name == 'removed amd64 image':
            image = bytearray(altered.cache['wifi/ae2500/wxp/driver64.sys'])
            struct.pack_into('<H', image, 68, 0x14c)
            altered.cache['wifi/ae2500/wxp/driver64.sys'] = bytes(image)
        else:
            altered.cache['wifi/ae2500/wxp/mixed.inf'] = altered.cache['wifi/ae2500/wxp/mixed.inf'].replace(b'Models,NTamd64', b'Models,NTia64')
        assert any(diagnostic in f for f in validate(altered, snap.commit, rows)), name
        print('PASS: altered copy rejected: ' + name)
    for path in ('', '/a', 'a/', 'a//b', '.', '..', 'a/../b', ' a', 'a ', 'a.', 'a/ b', 'a/b.', 'a\\b', 'a:b', 'a*b', 'a?b', 'a"b', 'a<b', 'a>b', 'a|b', 'a;b', 'a\x1fb', 'a\x7fb', 'a\x80b', 'a' * 141, 'external/' + 'a' * 132):
        assert not rel_ok(path), repr(path)
    for path in ('a', 'a' * 140, 'a b/c.d', 'a/.name', 'a/b..c', "a'b", "a/'b", "a/b'", 'external/' + 'a' * 131):
        assert rel_ok(path), path
    # Check every byte value at segment boundaries and inside a segment.
    # This is the C predicate's complete character domain, including 0x27
    # (allowed) and 0x5c (forbidden); '/' is checked as a separator above.
    forbidden = {0x22, 0x2a, 0x3a, 0x3b, 0x3c, 0x3e, 0x3f, 0x5c, 0x7c}
    for value in range(256):
        c = chr(value)
        printable = 0x20 <= value <= 0x7e and value not in forbidden
        for before, after in [('a', 'b'), ('a/', 'b'), ('a', '/b')]:
            expected = printable
            if value == 0x20 and (before.endswith('/') or after.startswith('/')):
                expected = False
            if value == 0x2e and after.startswith('/'):
                expected = False
            if value == 0x2f:
                expected = not (before.endswith('/') or after.startswith('/'))
            path = before + c + after
            assert rel_ok(path) == expected, repr(path)
    control_self_test(snap, rows)
    print('PASS: baseline with absent catalogs, 12 altered copies and path boundaries')
    return 0


def control_files(snap, rows, packages=PACKAGES):
    ids = {row["package"] for row in rows}
    if ids != packages.keys():
        raise ValueError("package descriptions differ from the staging table: " +
                         ", ".join(sorted(ids ^ packages.keys())))
    stage = []
    for row in rows:
        policy = row["policy"]
        mask = row["selected"] if policy == "STAGE" else row["systems"]
        if policy not in ("STAGE", "COPY") or mask == "-":
            mask = " ".join(TOKENS)
            policy = "COPY"
        path = "external/" + row["path"]
        reason = row["reason"]
        if (not mask.split() or set(mask.split()) - set(TOKENS) or
                not rel_ok(path) or path.split("/")[1:3] != row["package"].split("/") or
                len(reason) >= 1024 or any(c == "|" or not 32 <= ord(c) <= 126 for c in reason)):
            raise ValueError("invalid STAGE.TXT fields for " + path)
        stage.append("{}|{}|{}|{}".format(policy, mask, path, reason))
    for ident, (kind, desc) in sorted(packages.items()):
        if (len(ident) >= 64 or not re.fullmatch(r"[a-z0-9_-]+/[a-z0-9_-]+", ident) or
                kind not in ("CLASS", "DEVICE") or not 1 <= len(desc) <= 80 or
                any(c == "|" or not 32 <= ord(c) <= 126 for c in desc) or
                (kind == "CLASS" and CLASS_BRANDS.search(desc))):
            raise ValueError("invalid PACKAGE metadata for " + ident)
        stage.append("PACKAGE|{}|{}|{}".format(ident, kind, desc))
    files = {
        "SHA256.TXT": snap.read("SHA256.TXT"),
        "STAGE.TXT": ("\r\n".join(stage) + "\r\n").encode("ascii"),
        "NOTICE.md": snap.read("NOTICE.md"),
    }
    files["CONTROL.TXT"] = "".join(
        "{}  {}\r\n".format(hashlib.sha256(data).hexdigest(), name)
        for name, data in files.items()
    ).encode("ascii")
    return files


def control_self_test(snap, rows):
    from contextlib import redirect_stdout
    from io import StringIO
    from unittest.mock import patch

    packages = {"ethernet/example": ("DEVICE", "Example adapter"),
                "wifi/ae2500": PACKAGES["wifi/ae2500"]}
    snap.cache["NOTICE.md"] = b"fixture notice"
    files = control_files(snap, rows, packages)
    stage = files["STAGE.TXT"].decode("ascii").splitlines()
    expected = {"PACKAGE|{}|{}|{}".format(ident, *meta)
                for ident, meta in packages.items()}
    assert set(stage[len(rows):]) == expected and len(stage) == len(rows) + len(expected)
    for line, row in zip(stage, rows):
        policy, mask, path, reason = line.split("|")
        assert rel_ok(path) and path == "external/" + row["path"]
        assert reason == row["reason"]
        if row["policy"] == "unsupported":
            assert policy == "COPY" and mask.split() == TOKENS
        elif row["policy"] == "STAGE":
            assert policy == "STAGE" and mask == row["selected"]
        else:
            assert policy == "COPY" and mask == row["systems"]
    for name in ("SHA256.TXT", "NOTICE.md", "STAGE.TXT"):
        assert "{}  {}".format(hashlib.sha256(files[name]).hexdigest(), name) in (
            files["CONTROL.TXT"].decode("ascii").splitlines())

    broken = packages.copy()
    broken["ethernet/example"] = ("CLASS", "Intel Ethernet")
    try:
        control_files(snap, rows, broken)
    except ValueError as exc:
        assert "invalid PACKAGE metadata for ethernet/example" in str(exc)
    else:
        raise AssertionError("the installer would reject branded CLASS metadata")

    def missing_notice(path):
        if path == "NOTICE.md":
            raise subprocess.CalledProcessError(128, ["git", "show", "pin:" + path])
        return snap.cache[path]

    # Exercise the CLI error boundary after successful table validation.
    # The real staged inventory keeps the production metadata in this call.
    _, pinned_rows = read_table(ROOT / "src/wdm/external-stage.tsv")
    with patch(__name__ + ".Snapshot", return_value=snap), \
            patch(__name__ + ".read_table", return_value=(snap.commit, pinned_rows)), \
            patch(__name__ + ".validate", return_value=[]), \
            patch.object(snap, "read", side_effect=missing_notice):
        for option in ("--emit-control", "--check-control", "--print-control-pin"):
            output = StringIO()
            arg = [option] if option == "--print-control-pin" else [option, "."]
            with redirect_stdout(output):
                assert main(["--commit", snap.commit, *arg]) == 1
            assert output.getvalue().startswith("FAIL: ") and "NOTICE.md" in output.getvalue()
    print("PASS: control syntax, package metadata, hashes and missing NOTICE.md")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--external-dir', type=Path, help='checkout; else RDCU_EXTERNAL_DIR or sibling')
    parser.add_argument('--commit', help='Git commit to read; else src/wdm/external.commit')
    parser.add_argument('--table', type=Path, default=ROOT / 'src/wdm/external-stage.tsv')
    parser.add_argument('--self-test', action='store_true')
    output = parser.add_mutually_exclusive_group()
    output.add_argument('--emit-control', type=Path)
    output.add_argument('--check-control', type=Path)
    output.add_argument('--print-control-pin', action='store_true')
    args = parser.parse_args(argv)
    if args.self_test:
        return self_test()
    repo = args.external_dir or Path(os.environ.get('RDCU_EXTERNAL_DIR', str(ROOT.parent / 'rdc-usb-external-drivers')))
    pin = args.commit or next(s.strip() for s in (ROOT / 'src/wdm/external.commit').read_text().splitlines() if s.strip() and not s.startswith('#'))
    try:
        snap = Snapshot(repo, pin)
        commit, rows = read_table(args.table)
        faults = validate(snap, commit, rows)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print('FAIL: ' + str(exc))
        return 1
    for fault in faults:
        print('FAIL: ' + fault)
    if faults:
        print(str(len(faults)) + ' fault(s)')
        return 1
    if args.emit_control or args.check_control or args.print_control_pin:
        try:
            files = control_files(snap, rows)
            digest = hashlib.sha256(files["CONTROL.TXT"]).hexdigest()
            if args.print_control_pin:
                print(digest)
                return 0
            header = (ROOT / "src/installer/rdcu_inst_core.h").read_text()
            if not re.search(r'#define INST_EXT_SUMS +"' + digest + '"', header):
                raise ValueError("generated CONTROL.TXT differs from the installer pin")
            for name, data in files.items():
                if args.emit_control:
                    (args.emit_control / name).write_bytes(data)
                elif (args.check_control / name).read_bytes() != data:
                    raise ValueError(name + " differs from the pinned external download")
        except (OSError, ValueError, subprocess.CalledProcessError) as exc:
            print("FAIL: " + str(exc))
            return 1
    print('PASS: ' + str(len(rows)) + ' INFs, 17 labels at ' + snap.commit)
    return 0


if __name__ == '__main__':
    sys.exit(main())
