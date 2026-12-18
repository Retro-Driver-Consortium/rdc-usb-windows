"""Offline evidence for the F6 install rig."""

import hashlib
import json
import ntpath
import os
from pathlib import Path
import re
import shutil
import subprocess

SEVEN_ZIP = r'C:\Program Files\7-Zip\7z.exe'
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)
DRIVERS = ('rdcuxhci.sys', 'hidclass.sys', 'hidparse.sys', 'usbd.sys')

CONTROLLER_ID = r'PCI\\VEN_1B36&DEV_000D'
CONTROLLER = re.compile(CONTROLLER_ID + r'\b|\bUSB 3 Controller \(Red Hat QEMU xHCI\)', re.I)
LOG_PREFIX = r'^\s*(?:#-?\w+\s+)?'
SEARCH_IDS = re.compile(LOG_PREFIX + r'Searching for (hardware|compatible) ID\(s\):\s*(.*)', re.I)
CONTROLLER_HARDWARE_ID = re.compile(CONTROLLER_ID + r'(?:&\S+)?', re.I)
INF_PATH = r'''(?P<path>"[^"]+\.inf"|'[^']+\.inf'|[^;"']+?\.inf)'''
SELECTED_INF = re.compile(
    LOG_PREFIX + r'Selected driver installs from section .+? in\s+' + INF_PATH + r'\.?\s*$', re.I)
RDC_FOUND = re.compile(
    LOG_PREFIX + r'''Found\s+["']?(?P<id>[^\s"']+)["']?\s+in\s+''' + INF_PATH
    + r'''\s*;\s*Device:[^;]*(?:;[^;]*)*?;\s*Provider:\s*["']?Retro Driver Consortium["']?\s*(?:;|\.?$)''',
    re.I)
SERVICE_PREFIX = LOG_PREFIX + r'(?:(?:Associated|Controller|Device) )?Service(?: name)?\s*[:=]\s*'
SERVICE = re.compile(SERVICE_PREFIX, re.I)
RDC_SERVICE = re.compile(SERVICE_PREFIX + r'''["']?rdcuxhci["']?\.?\s*$''', re.I)
CONTROLLER_INSTANCE = re.compile(CONTROLLER_ID + r'(?:[&\\][^\s")]+)?', re.I)
SUCCESS = re.compile(
    LOG_PREFIX + r'(?:Device install of "(?P<xp>[^"]+)" finished successfully'
    r'|Device install finished successfully \((?P<win2k>[^)]+)\))\.?\s*$', re.I)
INSTALL_DEVICE = re.compile(
    LOG_PREFIX + r'(?:Doing (?:copy-only|full) install of|(?P<null>Installing NULL driver for)) '
    r'(?:"(?P<quoted>[^"]+)"|(?P<bare>[^\s"]+?))\.?\s*$', re.I)
FAILURE = re.compile(r'\b(?:device install\b.*\bfailed|failed to install|exit status:\s*failure)\b', re.I)
FAILED_DEVICE = re.compile(
    LOG_PREFIX + r'(?:Device install of "(?P<xp>[^"]+)" .*?failed'
    r'|Device install failed \((?P<win2k>[^)]+)\))', re.I)
STOP_TEXT = re.compile(r'(?:\*\*\*\s*STOP\b|\bSTOP\s*:|\bSTOP\s+(?:0x)?[0-9a-f]{8}\b)', re.I)
STOP_CODE = re.compile(r'\bSTOP\s*:?\s*(?:0x)?([0-9a-f]{8})\b', re.I)


def find_seven_zip():
    """Locate the offline reader before starting a run."""
    return shutil.which('7z.exe') or (SEVEN_ZIP if os.path.isfile(SEVEN_ZIP) else None)


def stop_details(rows):
    """Report a STOP heading and its code, if readable."""
    text = '\n'.join(rows)
    if not STOP_TEXT.search(text):
        return None
    match = STOP_CODE.search(text)
    return {'code': match[1].lower() if match else None}


def ocr_rows(png):
    """Read a graphics frame without writing pixels or OCR to disk."""
    script = Path(__file__).resolve().parents[1] / 'stress' / 'screen_ocr.ps1'
    reply = subprocess.run(['powershell.exe', '-NoProfile', '-NonInteractive',
                            '-ExecutionPolicy', 'Bypass', '-File', str(script), '-FromStdin'],
                           input=png, capture_output=True, timeout=20, creationflags=NO_WINDOW)
    if reply.returncode:
        raise ValueError('Windows OCR failed')
    return [row['text'] for row in json.loads(reply.stdout)]


def binding_evidence(rows, device_id):
    """Read the binding leading up to this successful completion."""
    searched = {}
    candidates = []
    selected = {}
    services = []
    for row in rows:
        if match := INSTALL_DEVICE.search(row):
            # A NULL install completes without binding even if an INF was selected.
            if match['null'] or (match['quoted'] or match['bare']).lower() != device_id:
                return []
        if match := SEARCH_IDS.search(row):
            kind = match[1].lower()
            if kind in searched:
                return []
            searched[kind] = {item.strip().lower() for item in match[2].split(',')}
        if match := SELECTED_INF.search(row):
            selected[match['path'].strip("\"'").lower()] = row
        if match := RDC_FOUND.search(row):
            candidates.append(match)
        if SERVICE.search(row):
            services.append(row)

    # Class IDs are shared, so hardware search must identify the controller.
    hardware = searched.get('hardware', set())
    if searched and not (hardware and all(CONTROLLER_HARDWARE_ID.fullmatch(item) for item in hardware)):
        return []
    if len(selected) > 1 or any(not RDC_SERVICE.search(row) for row in services):
        return []
    binding = services
    if selected:
        path, selection = next(iter(selected.items()))
        searched_ids = hardware | searched.get('compatible', set())
        matching = [match.string for match in candidates
                    if match['path'].strip("\"'").lower() == path
                    and (match['id'].lower() in searched_ids if searched
                         else re.fullmatch(CONTROLLER_ID, match['id'], re.I))]
        # Setup renames OEM INFs, so a candidate must match the selection.
        if ntpath.basename(path) == 'rdcuxhci.inf' or matching:
            binding = [*binding, selection, *matching]
    if not binding:
        return []
    return [row for row in rows[:-1] if row in binding or CONTROLLER.search(row)] + [rows[-1]]


def completed_installs(text):
    """Yield the device and evidence rows of each successful operation."""
    rows = []
    completed = None
    for line in text.splitlines() + ['[end]']:
        heading = line.strip()
        header = heading.startswith('[') and heading.endswith(']')
        success = SUCCESS.search(line)
        failure = FAILURE.search(line)
        if completed:
            # A failure may qualify the preceding completion when Setup
            # has not identified a separate operation.
            if failure:
                named = FAILED_DEVICE.search(line)
                if named and (named['xp'] or named['win2k']).lower() != completed[0]:
                    yield completed
                completed = None
            elif (header or success or SEARCH_IDS.search(line) or INSTALL_DEVICE.search(line)
                  or SELECTED_INF.search(line)):
                yield completed
                completed = None
        if header or failure:
            rows = []
        else:
            rows.append(line)
            if success:
                completed = ((success['xp'] or success['win2k']).lower(), rows)
                rows = []


def setupapi_evidence(text):
    """Read the most recent successful binding for each controller instance."""
    latest = {}
    for device_id, rows in completed_installs(text):
        if CONTROLLER_INSTANCE.fullmatch(device_id):
            instance = device_id if device_id.count('\\') == 2 else None
            # Without an instance, the install may supersede any matching controller.
            if instance is None:
                latest.clear()
            else:
                latest.pop(None, None)
            latest[instance] = binding_evidence(rows, device_id)
    return [row for rows in latest.values() for row in rows]


def disk_evidence(qimg, disk, folder, expected_hash, *, seven_zip, guest=None):
    """Convert the run's disk after QEMU exits. 7-Zip opens its only volume."""
    raw = Path(folder) / 'offline-system.raw'
    evidence = dict(disk=os.path.basename(disk), setupapi_lines=[], drivers={},
                    floppy_rdcuxhci_sha256=expected_hash, rdcuxhci_hash_matches=False, reasons=[])
    reasons = evidence['reasons']

    def run(args):
        return subprocess.run(args, capture_output=True, check=True, timeout=300, creationflags=NO_WINDOW).stdout

    def extract(member):
        return run([seven_zip, 'x', '-so', '-bso0', '-bsp0', '-ssc-', '-spd', str(raw), member])

    def list_paths(pattern):
        listing = run([seven_zip, 'l', '-slt', '-ba', '-sccUTF-8', '-ssc-', str(raw), pattern])
        return re.findall(r'^Path = ([^\r\n]+)\r?$', listing.decode('utf-8', 'replace'), re.M)

    try:
        run([qimg, 'convert', '-f', 'qcow2', '-O', 'raw', disk, str(raw)])
        windir = 'WINDOWS' if guest == 'xp64' else '*'
        logs = [p for p in list_paths(windir + r'\setupapi.log')
                if re.fullmatch(r'[^\\/]+[\\/]setupapi\.log', p, re.I)]
        if guest == 'xp64':
            logs = [p for p in logs if p.replace('/', '\\').lower() == r'windows\setupapi.log']
        if len(logs) != 1:
            reasons.append('expected one Windows directory with setupapi.log')
            return evidence
        log = logs[0]
        evidence['setupapi_path'] = log
        drivers_dir = re.split(r'[\\/]', log)[0] + '\\system32\\drivers\\'
        data = extract(log)
        encoding = 'utf-16' if data.startswith((b'\xff\xfe', b'\xfe\xff')) else 'cp1252'
        text = data.decode(encoding, 'replace')
        Path(folder, 'offline-setupapi.log').write_bytes(data)
        evidence['setupapi_lines'] = setupapi_evidence(text)
        if not evidence['setupapi_lines']:
            reasons.append('setupapi.log has no controller whose latest successful install binds RDC xHCI')
        members = {p.replace('/', '\\').lower(): p for p in list_paths(drivers_dir + '*.sys')}
        for name in DRIVERS:
            member = drivers_dir + name
            found = members.get(member.lower())
            content = extract(found) if found else b''
            info = {'path': member, 'present': bool(content)}
            if content and name == 'rdcuxhci.sys':
                info['sha256'] = hashlib.sha256(content).hexdigest()
                evidence['rdcuxhci_hash_matches'] = info['sha256'] == expected_hash
            evidence['drivers'][name] = info
            if not content and (guest != 'xp64' or name == 'rdcuxhci.sys'):
                reasons.append('missing or empty ' + member)
        if not evidence['rdcuxhci_hash_matches']:
            reasons.append('installed rdcuxhci.sys does not match the floppy')
    except (OSError, subprocess.SubprocessError) as exc:
        reasons.append('offline image read failed: %s' % exc)
    finally:
        try:
            raw.unlink(missing_ok=True)
        except OSError as exc:
            reasons.append('raw disk cleanup failed: %s' % exc)
    return evidence
