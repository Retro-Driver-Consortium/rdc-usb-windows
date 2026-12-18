
"""Re-read stress results from guest serial and retained host evidence."""
from collections import defaultdict
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import struct
import zlib

import crashdump
import dialogs
from guest_stage import HELPER_RECEIPT, STALL_COMPARE_LIMIT, STALL_READ_LBAS, stall_device
from stall_console import (
    GRAPHICS, MAX_RETRIES, WINDOWS_ERRORS, WINDOWS_MESSAGES, WINDOWS_PROMPT, delivered, windows_error,
)
from stress_stream import HEARTBEAT, STALL_S, boot_records, liveness, timed_receipts


from guest_stage import VERIFIED, VERIFY_FLAGS
from pngread import read_png
from qemuguest import Screen
from run_e0 import screens

OLD_HELPER_RECEIPT = 'E0 HELPER SHA256 7e17892c629111e71251bab59337fc267b9d314be89b4e80f8cc1cfa881735ff'
LEGACY_HELPER_RECEIPT = 'E0 HELPER SHA256 f804830767a7fb2629f2964b9ea6d8c44e25beb26a82fc30316f627c76300432'

STEPS = {1: ('hotplug',), 2: ('bot-copy',), 3: ('uas-copy',),
         4: ('safe-remove',), 5: ('tree-report', 'tree-quicksave'),
         6: ('restart-controller', 'restart-controller-refused-cleanly'),
         8: ('uas-load',), 9: ('bot-load',)}
PORTS = {'xhci': {'S1': '1.1', 'S2': '5.2', 'S3': '6', 'UAS': '1.3', 'LOADBOT': '5.2', 'BOTSTALL': '1.3'},
         'ehci': {'UAS': '3', 'S1': '1.2', 'S2': '1.3', 'S3': '2'}}
RESTART_DISKS = ('S1', 'S2', 'S3', 'UAS')
LOAD_CLOCK_SLACK_FRACTION = 0.10
LOAD_CLOCK_SLACK_SECONDS = 60


def read(path):
    try:
        return path.read_text(encoding='utf-8-sig', errors='replace')
    except OSError:
        return ''


def ring0_spin(text, system):
    """A stopped heartbeat is a freeze only with eight matching ring-0 samples."""
    parts = re.split(r'^--- sample \d+\s*$', text, flags=re.M)
    if len(parts) != 9:
        return False
    ips = []
    for part in parts[1:]:
        ip = re.findall(r'\bEIP=([0-9a-f]+)\b', part, re.I)
        if (len(ip) != 1 or re.findall(r'\bCPL=(\d+)\b', part) != ['0']
                or re.findall(r'\bHLT=(\d+)\b', part) != ['0']):
            return False
        ips.append(int(ip[0], 16))
    return min(ips) >= (0xC0000000 if system == '98se' else 0x80000000) and max(ips) - min(ips) < 0x40000


def serial(path):
    text = read(path)
    # Ignore a partially written final line.
    return [line.rstrip() for line in text.split('\n')[:-1]]


def rows(path):
    parsed = [json.loads(line) for line in path.read_text(encoding='utf-8-sig').splitlines() if line]
    if not all(isinstance(row, dict) and isinstance(row.get('event'), str)
               and isinstance(row.get('boot'), str) for row in parsed):
        raise ValueError('host-evidence.jsonl contains an invalid row')
    return parsed


def screenshot(root, name):
    if not isinstance(name, str) or not re.fullmatch(r'screens/[a-zA-Z0-9_.-]+\.png', name):
        return False
    try:
        with (root / name).open('rb') as file:
            return file.read(8) == b'\x89PNG\r\n\x1a\n' and file.seek(0, 2) > 32
    except OSError:
        return False


def frame_matches(root, name, identify):
    if not screenshot(root, name):
        return None
    try:
        return identify(read_png((root / name).read_bytes(), Screen))
    except (OSError, ValueError, IndexError, struct.error, zlib.error):
        return None


def eject_refusal(root, records, step, lines):
    for row in records:
        command = row.get('command')
        if (row.get('event') not in ('dialog-match', 'dialog-unmatched') or row.get('step') != step
                or not isinstance(command, str)
                or not re.fullmatch(r'4' if step == 4 else r'6-eject-(S[123]|UAS)', command)
                or 'E0 SD ASK KEYS ' + command not in lines):
            continue
        if (dialog(root, records, step, 'safe-remove', 'ret', command)
                and frame_matches(root, row.get('screenshot'), dialogs.xp_eject_changed)):
            return 'Tree refused ' + command + ': the device list changed; nothing was stopped'
    return None


STOP_UNCONFIRMED = 'XP stop claim lacks two matching screen captures'
STOP_UNATTESTED = 'XP stop without the install, binding and variant attestation'
BLUE_UNREAD = 'unexplained navy XP screen kept for diagnosis'
PNG = b'\x89PNG\r\n\x1a\n'


def claimed_pair(row):
    """The claim's two screenshots, when they are distinct, consecutive capture slots."""
    shown = row.get('screenshots')
    # Runners before the capture list recorded only the agreeing pair.
    captures = row.get('captures', shown)
    if not isinstance(shown, list) or not isinstance(captures, list) or len(shown) != 2:
        return None
    first, second = shown
    if not isinstance(first, str) or not isinstance(second, str) or first == second:
        return None
    if captures.count(first) != 1 or captures.count(second) != 1:
        return None
    at = captures.index(first)
    return shown if at + 1 < len(captures) and captures[at + 1] == second else None


def xp_stop(root, boot, records):
    """A stop counts with two distinct consecutive captures of the same drawn STOP line."""
    claims = [row for row in records if row.get('event') == 'xp-stop' and row.get('boot') == boot]
    for row in reversed(claims):
        pair = claimed_pair(row)
        if ('captures' not in row and row.get('boot') == boot
                and row.get('screenshots') == ['screens/xp-stop-0.png', 'screens/xp-stop-1.png']):
            # The first helper-era observer always wrote these two slots.
            pair = row['screenshots']
        if not pair:
            continue
        ids = [frame_matches(root, name, dialogs.xp_stop_identity) for name in pair]
        if ids[0] and ids[0] == ids[1]:
            return frame_matches(root, pair[1], dialogs.xp_bugcheck)
    if claims:
        return None
    # Earlier watchers saved the stop page as an unconfirmed wizard.
    names = sorted(p.relative_to(root).as_posix()
                   for p in (root / 'screens').glob(boot + '-w*-unconfirmed-fnh.png'))
    ids = [frame_matches(root, name, dialogs.xp_stop_identity) for name in names]
    return next((frame_matches(root, name, dialogs.xp_bugcheck)
                 for name, ident in zip(names, ids) if ident and ids.count(ident) >= 2), None)


def stop_frames(root):
    """Every readable 640 x 480 screenshot that shows an XP stop page."""
    found = []
    for path in sorted((root / 'screens').glob('*.png')):
        try:
            with path.open('rb') as file:
                head = file.read(24)
        except OSError:
            continue
        if (len(head) != 24 or head[:8] != PNG or head[12:16] != b'IHDR'
                or struct.unpack('>II', head[16:24]) != (640, 480)):
            continue
        name = 'screens/' + path.name
        if frame_matches(root, name, dialogs.xp_bugcheck):
            found.append(name)
    return found


STOP_FIELDS = ('code', 'p1', 'p2', 'p3', 'p4')


def ocr_note(stop):
    """Name the STOP line digits that came from OCR, as field and position 1-8."""
    marks = stop.get('ocr_digits')
    if not isinstance(marks, list):
        return ''
    fields = defaultdict(list)
    for index in marks:
        if type(index) is int and 0 <= index < 40:
            fields[STOP_FIELDS[index // 8]].append(str(index % 8 + 1))
    if not fields:
        return ''
    return ' [OCR digits: ' + ', '.join(f'{name} #{",".join(spots)}' for name, spots in fields.items()) + ']'


def digits(code, parameters):
    """The 40 hexadecimal digits of an x86 STOP line, or None."""
    try:
        values = [int(str(value), 16) for value in [code, *parameters]]
    except (TypeError, ValueError):
        return None
    text = ''.join(f'{value:08X}' for value in values)
    return text if len(values) == 5 and len(text) == 40 else None


def log_block(lines, name):
    """The last forwarded log of that name (E0SEND.BAT), or None."""
    begin, end = f'E0 LOG-BEGIN {name}', f'E0 LOG-END {name}'
    starts = [i for i, line in enumerate(lines) if line == begin]
    if not starts:
        return None
    rest = lines[starts[-1] + 1:]
    return rest[:rest.index(end)] if end in rest else None


def reg_values(block):
    """reg query output as {lower-case value name: data}."""
    values = {}
    for line in block or []:
        match = re.fullmatch(r'\s+(\w+)\s+(REG_\w+)\s*(.*)', line)
        if match:
            values[match[1].casefold()] = match[3].strip()
    return values


def guest_ram_mib(root, boot):
    """The measured boot's -m from its recorded QEMU command line, in MiB."""
    match = re.search(r'(?:^|\s)-m\s+(?:size=)?(\d+)([MG]?)(?=[\s,]|$)', read(root / f'cmdline-{boot}.txt'))
    if not match:
        return None
    return int(match[1]) * (1024 if match[2] == 'G' else 1)


def dump_settings(root, boot, lines):
    """What the measured boot fails to attest about the complete-dump settings."""
    block = log_block(lines, 'crash-control-boot')
    if block is None:
        return ['measured-boot crash settings receipt']
    values = reg_values(block)
    missing = []
    if values.get('crashdumpenabled') != '0x1':
        missing.append('CrashDumpEnabled=1')
    if values.get('autoreboot') != '0x0':
        missing.append('AutoReboot=0')
    directory = None
    sizes = []
    for line in block:
        if match := re.fullmatch(r'\s*Directory of (.+?)\s*', line, re.I):
            directory = match[1].casefold()
        elif directory == 'c:\\' and (match := re.fullmatch(r'.*\s([\d,]+)\s+pagefile\.sys', line, re.I)):
            sizes.append(int(match[1].replace(',', '')))
    ram = guest_ram_mib(root, boot)
    if ram is None:
        missing.append('guest memory size')
    elif len(sizes) != 1 or sizes[0] < (ram + 1) << 20:
        missing.append(f'C:\\pagefile.sys of at least {ram + 1} MiB')
    return missing


def verifier_settings(install, lines):
    """What the receipts fail to attest about Driver Verifier on the candidate drivers."""
    missing = []
    values = reg_values(log_block(install, 'verifier'))
    if set(values.get('verifydrivers', '').casefold().split()) != {name.casefold() for name in VERIFIED}:
        missing.append('VerifyDrivers ' + ' '.join(VERIFIED))
    try:
        level = int(values.get('verifydriverlevel', ''), 16)
    except ValueError:
        level = None
    if level != VERIFY_FLAGS:
        missing.append(f'VerifyDriverLevel {VERIFY_FLAGS:#x}')
    query = log_block(lines, 'verifier-boot')
    if query is None:
        return missing + ['measured-boot verifier query']
    levels = [match[1] for line in query if (match := re.fullmatch(r'\s*Level:\s*([0-9A-Fa-f]+)', line))]
    if len(levels) != 1 or int(levels[0], 16) != VERIFY_FLAGS:
        missing.append(f'effective Verifier level {VERIFY_FLAGS:#x} on the measured boot')
    loads = {match[1].casefold(): int(match[2]) for line in query
             if (match := re.fullmatch(r'\s*Name:\s*(\S+),\s*loads:\s*(\d+),\s*unloads:\s*\d+', line))}
    if not set(loads) <= {name.casefold() for name in VERIFIED}:
        missing.append('only the configured drivers verified')
    # The xHCI driver is configured too but has no controller to load on in an EHCI leg.
    if loads.get('rdcuehci.sys', 0) < 1:
        missing.append('rdcuehci.sys loaded under Verifier on the measured boot')
    return missing


def dump_report(root, result, lines, host):
    """Each claimed dump file checked against the collected bytes, or None."""
    record = result.get('steps', {}).get('crash_dump') if isinstance(result, dict) else None
    if not isinstance(record, dict):
        return None
    files = record.get('files') if isinstance(record.get('files'), dict) else {}
    stops = {row.get('step') for row in host if row.get('event') == 'xp-stop'}
    done = any(row.get('event') == 'xp-stop-dump' and row.get('complete') is True
               and (row['step'] in stops if 'step' in row else len(stops) == 1)
               and frame_matches(root, row.get('screenshot'), dialogs.xp_dump_complete) for row in host)
    entries = []
    for name in sorted(files, key=lambda n: (n != crashdump.PAGEFILE_DUMP, n != crashdump.MINIDUMP, n)):
        path = root / 'crash-dump' / name
        if (not re.fullmatch(r'[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)?', name)
                or {'.', '..'} & set(name.split('/'))
                or not path.resolve().is_relative_to((root / 'crash-dump').resolve())):
            problem = 'unsafe name'
        else:
            problem = crashdump.verify(path, files[name])
        info = crashdump.header(path) if problem is None else None
        whole, kind = crashdump.usable(info, files[name].get('size') if problem is None else 0)
        if name == crashdump.PAGEFILE_DUMP and whole and not done:
            whole, kind = False, 'the stop page never showed the dump complete'
        entries.append(dict(name=name, problem=problem, header=info, usable=whole, kind=kind))
    inventory = {match[1]: match[2] for line in lines
                 if (match := re.fullmatch(r'E0 DUMP INVENTORY (\S+) (absent|present)', line))}
    return dict(entries=entries, error=record.get('error'), inventory=inventory,
                minidump_error=record.get('minidump_error'))


def glyph_agrees(screen, info):
    """True when every STOP line digit read by glyph equals the header's; None when unread."""
    if not isinstance(screen, dict) or not isinstance(screen.get('parameters'), list):
        return None
    shown = digits(screen.get('code'), screen['parameters'])
    header = digits(info.get('code'), info.get('parameters', []))
    if shown is None:
        return None
    if header is None:
        return False
    skip = {index for index in screen.get('ocr_digits') or [] if type(index) is int}
    return all(a == b for index, (a, b) in enumerate(zip(shown, header)) if index not in skip)


def current_dump(report, screen, cause):
    """The paging file dump that belongs to this stop, else (None, why)."""
    entry = next((e for e in report['entries'] if e['name'] == crashdump.PAGEFILE_DUMP), None) if report else None
    if entry is None:
        return None, 'no paging file dump'
    if entry['problem']:
        return None, entry['problem']
    if entry['header'] is None:
        return None, 'no readable paging file dump header'
    inventory = report['inventory']
    if not inventory:
        return None, 'no pre-run dump inventory'
    if inventory.get('MEMORY.DMP') != 'absent' or inventory.get('Minidump') != 'absent':
        return None, 'a dump file existed before the measured boot'
    agrees = glyph_agrees(screen, entry['header'])
    if agrees is None:
        named = re.search(r'STOP (0x[0-9A-F]{8})$', cause)
        if named is None:
            return None, 'no screen STOP line was read for comparison'
        agrees = entry['header']['code'] == named[1]
    if not agrees:
        return None, 'the screen STOP line differs'
    return entry, None


def stop_detail(cause, records, report=None):
    """The STOP line, from the current dump's header when one is proven, else from the screen."""
    screen = None
    named = re.search(r'STOP (0x[0-9A-F]{8})$', cause)
    for row in reversed(records):
        stop = row.get('stop') if row.get('event') == 'xp-stop' else None
        if not isinstance(stop, dict) or not isinstance(stop.get('parameters'), list):
            continue
        code = stop.get('code')
        if not isinstance(code, str) or (named and code != named[1]):
            continue
        screen = stop
        break
    shown = cause
    if screen:
        shown = f'STOP {screen["code"]} ({", ".join(map(str, screen["parameters"]))})' + ocr_note(screen)
    entry, why = current_dump(report, screen, cause)
    others = [e for e in (report or {}).get('entries', [])
              if e['header'] and e is not entry and e['name'] != crashdump.MINIDUMP]
    if entry:
        info = entry['header']
        detail = f'STOP {info["code"]} ({", ".join(info["parameters"])}) from the {entry["name"]} header'
        if screen and digits(screen['code'], screen['parameters']) != digits(info['code'], info['parameters']):
            detail += f'; screen read {shown} differs'
    else:
        detail = shown
        if why and report and report['entries']:
            detail += f'; dump not associated: {why}'
    for other in others:
        info = other['header']
        detail += f'; {other["name"]} header reads STOP {info["code"]} ({", ".join(info["parameters"])})'
    return detail


def dump_note(report):
    """Name the retained dump files and say which are whole."""
    if report is None:
        return ''
    if report['error'] or not report['entries']:
        return '; no crash dump retrieved'
    names = []
    for entry in report['entries']:
        if entry['problem'] or not entry['usable']:
            # A missing, altered, header-only or unfinished file is named as such.
            label = entry['problem'] or entry['kind']
        else:
            label = 'derived minidump' if entry['name'] == crashdump.MINIDUMP else ''
        names.append(entry['name'] + (f' ({label})' if label else ''))
    note = '; dump ' + ', '.join(names)
    if report['minidump_error'] and not any(e['name'] == crashdump.MINIDUMP for e in report['entries']):
        note += '; no minidump derived'
    return note


VERIFIER_FIELDS = ('driver', 'error', 'module', 'offset', 'address')
IO_VIOLATION = 0xC9   # DRIVER_VERIFIER_IOMANAGER_VIOLATION; parameter 1 is the WDM error number


def verifier_screen(root, records):
    """The Verifier fields the runner read, when its cells are those of its own confirmed capture."""
    for row in reversed(records):
        stop = row.get('stop') if row.get('event') == 'xp-stop' else None
        if not isinstance(stop, dict) or stop.get('layout') != 'verifier':
            continue
        pair = claimed_pair(row)
        cells = stop.get('cells')
        if not pair or not isinstance(cells, list) or frame_matches(root, pair[1], dialogs.verifier_lines) != tuple(
                cells):
            continue
        glyphs = dialogs.verifier_fields(*cells)
        marks = stop.get('ocr_chars') or {}
        if glyphs is None or not isinstance(marks, dict):
            continue
        fields = {name: stop.get(name) for name in VERIFIER_FIELDS}
        consistent = True
        for name in VERIFIER_FIELDS:
            value, read = fields[name], glyphs[name]
            spots = marks.get(name, [])
            # Only the cells without a glyph may come from OCR, and each of them must.
            if (not isinstance(value, str) or len(value) != len(read) or not isinstance(spots, list)
                    or sorted(spots) != [i + 1 for i, char in enumerate(read) if char == '?']
                    or any(a != b for a, b in zip(value, read) if b != '?') or '?' in value):
                consistent = False
        if consistent:
            return fields, marks
    return None, None


def verifier_detail(root, cause, records, report=None):
    """The Verifier stop: read from the page, with its dump header when it belongs to this stop."""
    shown = cause
    error = None
    match = re.fullmatch(re.escape(dialogs.VERIFIER) + r' in \S+ \(WDM DRIVER ERROR ([0-9A-Fa-f]+)\) at \S+', cause)
    if match:
        error = match[1]
    else:
        fields, marks = verifier_screen(root, records)
        if fields:
            shown = dialogs.verifier_message(fields)
            error = fields['error']
            spots = [f'{name} #{",".join(map(str, marks[name]))}' for name in VERIFIER_FIELDS if marks.get(name)]
            if spots:
                shown += ' [OCR characters: ' + ', '.join(spots) + ']'
    entry, why = None, 'no paging file dump'
    found = next((e for e in report['entries'] if e['name'] == crashdump.PAGEFILE_DUMP), None) if report else None
    if found is not None:
        info = found['header']
        if found['problem']:
            why = found['problem']
        elif not report['inventory']:
            why = 'no pre-run dump inventory'
        elif report['inventory'].get('MEMORY.DMP') != 'absent' or report['inventory'].get('Minidump') != 'absent':
            why = 'a dump file existed before the measured boot'
        elif (error is None or not info or int(info['code'], 16) != IO_VIOLATION
              or int(info['parameters'][0], 16) != int(error, 16)):
            why = f'the header is not STOP 0x{IO_VIOLATION:08X} with the WDM error number on the page'
        else:
            entry, why = found, None
    detail = shown
    if entry:
        info = entry['header']
        detail += f'; STOP {info["code"]} ({", ".join(info["parameters"])}) from the {entry["name"]} header'
    elif why and report and report['entries']:
        detail += f'; dump not associated: {why}'
    for other in (report or {}).get('entries', []):
        if other['header'] and other is not entry and other['name'] != crashdump.MINIDUMP:
            info = other['header']
            detail += f'; {other["name"]} header reads STOP {info["code"]} ({", ".join(info["parameters"])})'
    return detail


def disk_error_frame(root, name):
    if not screenshot(root, name):
        return False
    try:
        data = (root / name).read_bytes()
        # The guest monitor writes 720x400, non-interlaced RGB for text mode.
        if data[12:29] != b'IHDR' + struct.pack('>IIBBBBB', 720, 400, 8, 2, 0, 0, 0):
            return False
        return dialogs.disk_write_error(read_png(data, Screen))
    except (OSError, ValueError, IndexError, struct.error, zlib.error):
        return False


def modal_detail(ocr):
    lines = [' '.join(line.split()) for text in ocr for line in text.splitlines() if line.strip()]
    readable = [line for line in lines if line not in ('ocr unavailable', 'ocr found no text')]
    cause = next((line for line in readable if re.search(r'disk write error|fatal exception', line, re.I)),
                 readable[0] if readable else lines[0])
    return f'MODAL-ERROR: Windows system-modal text-mode error: {cause}'


def modal_error(root, records):
    names = ['screens/freeze-0.png', 'screens/freeze-1.png']
    if not any(row.get('event') == 'modal-error' and row.get('screenshots') == names for row in records):
        return None
    try:
        if all(screenshot(root, name) and screens.blue_message(read_png((root / name).read_bytes(), Screen))
               for name in names):
            ocr = [read(root / (Path(name).stem + '.ocr.txt')).strip() or 'ocr unavailable' for name in names]
            return modal_detail(ocr)
    except (OSError, ValueError, IndexError, struct.error, zlib.error):
        pass
    return None


def storage_modal(root, records, boot, lines, number, allowed=(), device=None):
    span = step_range(lines, number, allow_open=True)
    if not span:
        return False
    paths = [row.get('screenshot') for row in records
             if row.get('event') == 'disk-error' and row.get('step') == number
             and row.get('screenshot') not in allowed]
    for row in records:
        if row.get('event') == 'benchmark' and row.get('step') == number:
            paths.extend('screens/' + str(event.get('screenshot')) for event in
                         row.get('report', {}).get('events', []) if event.get('kind') == 'disk-write-error')
    if span.stop == len(lines):
        dev = device or {2: 'S1', 3: 'UAS', 8: 'UAS', 9: 'LOADBOT'}[number]
        asks = [i for i in span if lines[i] == f'E0 SD ASK PLUG {dev}']
        if len(asks) == 1:
            # The runner indexes serial receipts over complete E0 lines.
            index = sum(line.startswith('E0 ') for line in lines[:asks[0]])
            watermarks = [row.get('frame_index') for row in records if row.get('event') == 'storage-ask'
                          and row.get('step') == number and row.get('serial_index') == index]
            if len(watermarks) == 1 and type(watermarks[0]) is int and watermarks[0] >= 0:
                for path in (root / 'screens').glob(boot + '-w*-message.png'):
                    match = re.fullmatch(re.escape(boot) + r'-w(\d+)-message\.png', path.name)
                    if match and int(match[1]) > watermarks[0]:
                        paths.append('screens/' + path.name)
            elif not any(row.get('event') == 'storage-ask' for row in records):
                # Archival watcher numbers count screenshots only. Those runs
                # recorded no ASK watermark, so ordering against serial is
                # unknowable. Use a lone terminal message for the open step.
                legacy = list((root / 'screens').glob(boot + '-w*-message.png'))
                if len(legacy) == 1:
                    paths.append('screens/' + legacy[0].name)
    return any(disk_error_frame(root, path) for path in paths)


def shutdown(root, receipts, boot, lines, system, *, require_qmp=False):
    if 'E0 POWEROFF' not in lines:
        return None
    matches = [r for r in receipts if r.get('boot') == boot and r.get('event') == 'shutdown']
    if len(matches) != 1:
        return None
    row = matches[0]
    if row.get('mode') == 'guest' and row.get('exit') == 0:
        if require_qmp:
            event = row.get('qmp_shutdown')
            if (not isinstance(event, dict) or event.get('event') != 'SHUTDOWN'
                    or not isinstance(event.get('data'), dict)
                    or event['data'].get('reason') != 'guest-shutdown'):
                return None
        return 'guest'
    if row.get('mode') == 'FLAKE-0031' and system == '98se':
        base = 'poweroff-' + boot
        text = read(root / (base + '.txt'))
        if (row.get('registers') == base + '.txt'
                and row.get('screenshot') == f'screens/{base}.png'
                and screenshot(root, row['screenshot']) and ring0_spin(text, system)
                and all(int(ip, 16) < 0xC0040000 for ip in re.findall(r'\bEIP=([0-9a-fA-F]+)', text))):
            return 'FLAKE-0031'
    return None


def step_range(lines, number, allow_open=False):
    start = f'E0 SD STEP {number} BEGIN '
    end = f'E0 SD STEP {number} END'
    begins = [i for i, line in enumerate(lines) if line.startswith(start)]
    ends = [i for i, line in enumerate(lines) if line == end]
    if len(begins) == 1:
        first = begins[0] + 1
        limit = next((i for i in range(first, len(lines)) if lines[i].startswith('E0 SD STEP ')), len(lines))
        if ends == [limit] or (allow_open and not ends):
            return range(first, limit)
    return range(0)


def status(lines, number):
    prefix = f'E0 SD RESULT {number} '
    found = [line[len(prefix):].split(' ', 1)[0] for line in lines if line.startswith(prefix)]
    if 'FAIL' in found:
        return False
    if found == ['PASS']:
        return True
    return None


def marker(lines, pattern):
    return any(re.fullmatch('E0 SD ' + pattern, line) for line in lines)


def restart_disks(lines):
    rc = 'E0 SD RESTART RC 0'
    if lines.count(rc) != 1:
        return False
    pivot = lines.index(rc)
    for dev in RESTART_DISKS:
        before = [line[-1] for line in lines[:pivot]
                  if re.fullmatch(fr'E0 SD RESTART BEFORE {dev} [A-Z]', line)]
        if len(before) != 1:
            return False
        detached = f'E0 SD RESTART DETACHED {dev} {before[0]}'
        if detached not in lines[lines.index(f'E0 SD RESTART BEFORE {dev} {before[0]}') + 1:pivot]:
            return False
        if not marker(lines[pivot + 1:], fr'RESTART AFTER {dev} [A-Z]'):
            return False
    return True


def restart_text(lines):
    prefix = 'E0 SD RESTART TEXT '
    return ' '.join(' '.join(line[len(prefix):] for line in lines if line.startswith(prefix)).split())


def unplug_receipts(lines, host, devices):
    """Return the serial positions of requests with a confirmed detach."""
    # The runner indexes complete E0 lines, excluding the surrounding log text.
    indexes = [i for i, line in enumerate(lines) if line.startswith('E0 ')]
    matched = defaultdict(list)
    for row in host:
        index, dev = row.get('serial_index'), row.get('device')
        if (row.get('event') == 'unplug' and dev in devices and type(index) is int
                and 0 <= index < len(indexes) and lines[indexes[index]] == f'E0 SD ASK UNPLUG {dev}'):
            matched[indexes[index]].append('indexed')

    legacy = {row.get('device') for row in host
              if row.get('event') == 'unplug' and 'serial_index' not in row}
    for dev in devices.keys() & legacy:
        # Older runners handled requests synchronously and logged each completed
        # transition in order. Require the full device sequence to align before
        # using an unindexed receipt. A later cycle may also unplug this disk.
        transitions = []
        attached = False
        for index, line in enumerate(lines):
            if not attached and line in (f'E0 SD ASK PLUG {dev}', f'E0 SD ASK ENSURE {dev}'):
                transitions.append(('plug', index))
                attached = True
            elif attached and line in (f'E0 SD ASK UNPLUG {dev}', 'E0 SD ASK UNPLUG ALL'):
                transitions.append(('unplug', index))
                attached = False
        receipts = [row for row in host if row.get('device') == dev and row.get('event') in ('plug', 'unplug')]
        if [row['event'] for row in receipts] != [event for event, _ in transitions]:
            continue
        for row, (event, index) in zip(receipts, transitions):
            if (event == 'unplug' and 'serial_index' not in row and lines[index] == f'E0 SD ASK UNPLUG {dev}'):
                matched[index].append('legacy')
    return {index: sources[0] for index, sources in matched.items() if len(sources) == 1}


def safe_eject_request(lines, first, dev, unplugged, allow_keys_done=True):
    tag = f'6-eject-{dev}'
    asks = [i for i, line in enumerate(lines) if line == f'E0 SD ASK KEYS {tag}']
    unplugs = [i for i, line in enumerate(lines) if line == f'E0 SD ASK UNPLUG {dev}']
    if len(asks) != 1 or len(unplugs) != 1 or asks[0] >= unplugs[0]:
        return None
    request = unplugs[0]
    receipt = unplugged.get(first + request)
    if receipt is None:
        return None
    eject = lines[asks[0] + 1:request]
    codes = [m[1] for line in eject if (m := re.fullmatch(fr'E0 SD EJECT RC {dev} (-?\d+)', line))]
    # The older runner requested detach only after Tree returned zero and
    # WaitGone confirmed the marker disappeared.
    if codes == ['0'] or (allow_keys_done and receipt == 'legacy' and not codes
                          and f'E0 SD KEYS DONE {tag}' in eject):
        return request
    return None


def restart_safely_detached(part, first, unplugged):
    restart = next((i for i, line in enumerate(part)
                    if line == 'E0 SD ASK KEYS 6' or line.startswith('E0 SD RESTART RC ')), len(part))
    for dev in RESTART_DISKS:
        request = safe_eject_request(part[:restart], first, dev, unplugged)
        if request is None:
            return False
        if not marker(part[request + 1:restart], fr'RESTART DETACHED {dev} [A-Z]'):
            return False
    return True


def stale_restart_letter(part, first, unplugged):
    for index, line in enumerate(part):
        current = re.fullmatch(r'E0 SD RESULT 6 FAIL stale letter ([A-Z]) after safe removal of (S[123]|UAS)',
                               line)
        legacy = re.fullmatch(r'E0 SD RESULT 6 RIG drive letter still present after safe removal: ([A-Z])',
                              line)
        if not (current or legacy):
            continue
        before = [entry for entry in part[:index] if entry.startswith('E0 SD ') and entry != 'E0 SD HB']
        if current:
            miss = fr'E0 SD STORAGE MISS {current[2]} unmap pnp=\d+ stable=\d+ error=0'
            if before and re.fullmatch(miss, before[-1]):
                before.pop()
        if not before or not (request := re.fullmatch(r'E0 SD ASK UNPLUG (S[123]|UAS)', before[-1])):
            continue
        dev, letter = request[1], (current or legacy)[1]
        if (current and current[2] != dev) or f'E0 SD RESTART BEFORE {dev} {letter}' not in before:
            continue
        if safe_eject_request(part[:index], first, dev, unplugged, allow_keys_done=bool(legacy)) is not None:
            return f'stale drive letter {letter} after successful Safely Remove of {dev}'
    return None


def uas_bound(lines, system):
    return (marker(lines, r'UAS BOUND rdcuas USB\\.+')
            and (system == 'xp' or marker(lines, r'UAS BRIDGE MATCH rdcuasio\.pdr')))


def plug(receipts, controller, device, speed=None):
    path = PORTS[controller][device]
    pat = r'\bPort\s+' + re.escape(path) + r','
    return [r for r in receipts if r.get('event') == 'plug' and r.get('device') == device
            and re.search(pat, r.get('line', ''), re.I)
            and (speed is None or re.search(fr'\bSpeed\s+{speed}(?:\.0+)?\s+Mb/s\b', r.get('line', ''), re.I))]


def hotplug(lines, host, controller, first, unplugged):
    """Require the ordered arrival and departure of two cycles at each port."""
    cursor = 0
    for i, dev in enumerate(('S1', 'S2', 'S3') * 2, 1):
        expected = (f'CYCLE {i} {dev}', f'ASK PLUG {dev}', fr'UP {dev} [A-Z] \d+s',
                    f'ASK UNPLUG {dev}', fr'GONE {dev} \d+s')
        for pattern in expected:
            while cursor < len(lines) and not re.fullmatch('E0 SD ' + pattern, lines[cursor]):
                cursor += 1
            if cursor == len(lines):
                return False
            if pattern == f'ASK UNPLUG {dev}' and first + cursor not in unplugged:
                return False
            cursor += 1
    return all(len(plug(host, controller, dev)) >= 2 for dev in ('S1', 'S2', 'S3'))


def tree(lines, mode, require_snapshot):
    start = f'E0 TREE BEGIN {mode}'
    if start not in lines:
        return None
    body = lines[lines.index(start) + 1:]
    if 'E0 TREE END' not in body:
        return None
    body = body[:body.index('E0 TREE END')]
    returns = [int(m[1]) for line in body if (m := re.fullmatch(r'E0 TREE RETURN (\d+) \d+', line))]
    if len(returns) != 1:
        return None
    if returns != [0] or any(line.startswith('E0 TREE ERROR ') for line in body):
        return False
    files = {m[2].split('\\')[-1].upper()
             for line in body if (m := re.fullmatch(r'E0 TREE FILE ([1-9]\d*) (.+)', line))}
    if mode == 'capture':
        if any(line == 'E0 LOG-MISSING tree-report' or line.startswith('E0 LOG-MISSING tree-report ')
               for line in lines):
            return None
        begin, end = 'E0 LOG-BEGIN tree-report', 'E0 LOG-END tree-report'
        if begin not in lines or end not in lines:
            return None
        report = lines[lines.index(begin) + 1:lines.index(end)]
        return 'HUBTREE.TXT' in files and any(line.strip() for line in report)
    if not {'REPORT.TXT', 'RDCUSET.TXT', 'README.TXT'} <= files:
        return False
    manifest = [line.removeprefix('E0 TREE MANIFEST ') for line in body
                if line.startswith('E0 TREE MANIFEST ')]
    report = any(line.startswith('REPORT.TXT ') and line.endswith('(saved)') for line in manifest)
    settings = any(line.startswith('RDCUSET.TXT ') and line.endswith('(saved)') for line in manifest)
    if not require_snapshot:
        return report and settings
    snapshots = {match[1].upper() for line in manifest
                 if (match := re.fullmatch(r"(\S+)\.\*\s+the driver's snapshots.* \(saved\)", line))}
    controller_sets = [line for line in manifest if re.match(r'Controller \d+ \(', line)]
    parsed = [re.fullmatch(r'Controller \d+ \([^)]+\): ([A-Z0-9_-]+)(\.[DTPB][0-9A-F]'
                           r'(?:(?:, | and )\.[DTPB][0-9A-F])*)\.', line, re.I) for line in controller_sets]
    if any(match is None for match in parsed):
        return None
    numbered = False
    for match in parsed:
        if match[1].upper() not in snapshots:
            return False
        extensions = set(re.findall(r'\.[DTPB][0-9A-F]', match[2].upper()))
        if not {match[1].upper() + ext for ext in extensions} <= files:
            return False
        numbered |= any({ext, '.T' + ext[-1], '.P' + ext[-1]} <= extensions
                        for ext in extensions if ext.startswith('.D'))
    ordinary = any({name[:-4] + ext for ext in ('.DEV', '.TXT', '.PSC')} <= files
                   for name in files if name.endswith('.DEV') and name[:-4] in snapshots)
    if not controller_sets:
        # Older transcripts can have just the summary and file inventory.
        numbered = any({name[:-2] + kind + name[-1] for kind in 'DTP'} <= files
                       for name in files if re.search(r'\.D[0-9A-F]$', name) and name[:-3] in snapshots)
    # Raw extension data requires the driver's full snapshot level.
    return report and settings and (ordinary or numbered)


def pending_tree(lines, *, action=None):
    for index in range(len(lines) - 1, -1, -1):
        line = lines[index]
        if line == 'E0 TREE END' or re.fullmatch(r'E0 SD TREE \w+ BEGIN', line):
            return None
        match = re.fullmatch(r'(?:E0 TREE BEGIN|E0 SD TL) (\w+)', line)
        if match:
            if match[1] in ('capture', 'quick') and (action is None or action in lines[index + 1:]):
                return match[1]
            return None
    return None


def dialog(root, host, step, name, key, command=None):
    return next((row for row in host if row.get('event') == 'dialog' and row.get('step') == step
                 and row.get('name') == name and row.get('key') == key
                 and (command is None or row.get('command') == command)
                 and screenshot(root, row.get('screenshot'))), None)


def xp_bot_create_failure(lines):
    errors = {}
    for line in lines:
        match = re.fullmatch(r'E0 SD UASLOAD FAIL (buf|nb) id=\d+ op=create off=0 bytes=0 error=([1-9]\d*) elapsed=\d+', line)
        if match:
            errors.setdefault(match[1], match[2])
    if errors == {'buf': '3', 'nb': '3'}:
        return 'bot-load: both file creates returned path not found (3)'
    if errors:
        details = ', '.join(f'{mode} error {error}' for mode, error in errors.items())
        return f'bot-load: original file create failed ({details})'
    return None


def load(root, host, lines, number, system):
    reports = [r.get('report', {}) for r in host if r.get('event') == 'benchmark' and r.get('step') == number]
    if any(r.get('failed') for r in reports):
        if any(screenshot(root, 'screens/' + str(e.get('screenshot', ''))) for r in reports
               for e in r.get('events', []) if e.get('kind') == 'cdm-error'):
            return False
        return None
    cops = marker(lines, 'COMPARE LOAD 3145728 2097152 OK')
    if not cops:
        return None
    if system == '98se':
        if len(reports) != 1 or not marker(lines, r'CDM EXIT -?\d+'):
            return None
        report = reports[0]
        if not report.get('fallback') or report.get('started'):
            measured = report.get('result') or {}
            values = measured.get('values')
            if (report.get('finished') and isinstance(values, list) and len(values) == 6
                    and all(isinstance(v, (int, float)) and v > 0 for v in values)
                    and screenshot(root, 'screens/' + measured.get('screenshot', ''))):
                return True
            return None
    if marker(lines, r'LOADRC 0') and all(marker(lines, fr'UASLOAD END {kind} errors=0 verify=0 .+')
                                           for kind in ('buf', 'nb')):
        return True
    return None


def load_duration(lines, minutes, host_times):
    """Verify both native modes and bound the guest sum by the host receipt span."""
    elapsed, passes, first, start, end = 0, 0, None, None, -1
    for i, line in enumerate(lines):
        if begin := re.fullmatch(r'E0 SD LOAD PASS BEGIN (\d+)', line):
            if start is not None or int(begin[1]) != passes + 1:
                return False
            if first is None:
                first = i
            start = i
        elif close := re.fullmatch(r'E0 SD LOAD PASS END (\d+) (\d+)', line):
            if start is None or int(close[1]) != passes + 1 or int(close[2]) < elapsed:
                return False
            part = lines[start + 1:i]
            if part.count('E0 SD LOADRC 0') != 1 or not all(
                    marker(part, fr'UASLOAD END {mode} errors=0 verify=0 .+') for mode in ('buf', 'nb')):
                return False
            passes += 1
            elapsed, start, end = int(close[2]), None, i
    if (start is not None or elapsed < minutes * 60
            or not marker(lines[end + 1:], 'COMPARE LOAD 3145728 2097152 OK')):
        return False
    if host_times is None:
        return None
    slack = elapsed * LOAD_CLOCK_SLACK_FRACTION + LOAD_CLOCK_SLACK_SECONDS
    return host_times[end] - host_times[first] >= elapsed - slack


def forced_replug(part, records, controller, first, unplugged, system='98se',
                  compare='COMPARE LOAD 3145728 2097152 OK'):
    sequence = (compare, 'PULL BEGIN UAS', 'ASK UNPLUG UAS', 'PULL GONE UAS',
                'PULL INTERRUPTED UAS', 'ASK PLUG UAS', 'COMPARE REPLUG 3145728 2097152 OK')
    at = -1
    for receipt in sequence:
        try:
            at = part.index('E0 SD ' + receipt, at + 1)
        except ValueError:
            return False
        if receipt == 'ASK UNPLUG UAS' and unplugged.get(first + at) != 'indexed':
            return False
        if receipt == 'ASK PLUG UAS':
            replug = at
    tail = part[replug + 1:at]
    speed = 5000 if controller == 'xhci' else 480
    return (len(plug(records, controller, 'UAS', speed)) == 2
            and uas_bound(tail, system))


def allowed_pull_errors(part, lines, records, first):
    """Confine the disk-error allowance to the confirmed detach/replug interval."""
    try:
        pull = part.index('E0 SD PULL BEGIN UAS')
        ask = part.index('E0 SD ASK UNPLUG UAS', pull + 1)
    except ValueError:
        return set()
    index = sum(line.startswith('E0 ') for line in lines[:first + ask])
    detached = [row.get('elapsed_s') for row in records if row.get('event') == 'unplug'
                and row.get('device') == 'UAS' and row.get('serial_index') == index]
    if len(detached) != 1 or type(detached[0]) not in (int, float):
        return set()
    replug = next((row['elapsed_s'] for row in records if row.get('event') == 'forced-replug'
                   and type(row.get('elapsed_s')) in (int, float)), float('inf'))
    return {row.get('screenshot') for row in records if row.get('event') == 'disk-error'
            and row.get('step') == 8 and type(row.get('elapsed_s')) in (int, float)
            and detached[0] <= row['elapsed_s'] < replug}


def clean_uas_eject(lines):
    """Prove the same bound UAS disk and letter went away before the detach ask."""
    receipts = [line for line in lines if line.startswith((
        'E0 SD UAS BOUND ', 'E0 SD UP LOAD ', 'E0 SD COMPARE LOAD ',
        'E0 SD EJECT BEGIN ', 'E0 SD ASK KEYS ', 'E0 SD KEYS DONE ',
        'E0 SD EJECT RC ', 'E0 SD EJECT GONE ', 'E0 SD EJECT FAIL ',
        'E0 SD ASK UNPLUG '))]
    if len(receipts) != 9:
        return False
    bound = re.fullmatch(r'E0 SD UAS BOUND rdcuas (USB\\[^\\]+\\SDUAS)', receipts[0], re.I)
    mounted = re.fullmatch(r'E0 SD UP LOAD ([D-Z]) UAS', receipts[1])
    if not bound or not mounted:
        return False
    ident, letter = bound[1], mounted[1]
    return receipts[2:] == [
        'E0 SD COMPARE LOAD 3145728 2097152 OK',
        f'E0 SD EJECT BEGIN UAS {letter} {ident}',
        'E0 SD ASK KEYS 8-eject-UAS',
        'E0 SD KEYS DONE 8-eject-UAS',
        'E0 SD EJECT RC UAS 0',
        f'E0 SD EJECT GONE UAS {letter}',
        'E0 SD ASK UNPLUG UAS',
    ]


def install_ok(lines, system, controller, leg=None):
    leg = leg or {}
    if 'E0 USBREAD END' not in lines:
        return False
    required = {'install': (['0'], ['3'])}
    if system == 'xp' and controller == 'ehci' and leg.get('variant') != 'inbox':
        required['ehci-havedisk'] = (['0'], ['3'])
    if system == 'xp' and leg.get('crash_dump'):
        required['crash-control'] = (['0'],)
    if system == 'xp' and leg.get('variant') == 'verifier':
        required['verifier'] = (['0'],)
    for command, allowed in required.items():
        prefix = f'E0 EXIT {command} '
        exits = [line[len(prefix):] for line in lines if line.startswith(prefix)]
        if exits not in allowed:
            return False
    return True


def controller_bound(lines, controller, leg, install=()):
    if leg.get('variant') == 'inbox':
        # Exactly one binding line, naming Windows' own driver, and no Have Disk at install.
        found = [line for line in lines if line.startswith('E0 SD CONTROLLER ')]
        return (len(found) == 1 and bool(re.fullmatch(fr'E0 SD CONTROLLER INBOX usb{controller} PCI\\.+', found[0]))
                and not any(line.startswith('E0 EXIT ehci-havedisk ') for line in install))
    return f'E0 SD CONTROLLER MATCH rdcu{controller}' in lines


def attestation(root, leg, boot, install, lines):
    """What the install, binding and variant receipts fail to attest."""
    system, controller = leg['os'], leg['controller']
    missing = []
    if not install_ok(install, system, controller, leg):
        missing.append('install receipt')
    if not controller_bound(lines, controller, leg, install):
        missing.append('inbox usb%s binding' % controller if leg.get('variant') == 'inbox'
                       else 'candidate controller binding')
    if system == 'xp' and leg.get('crash_dump'):
        missing += dump_settings(root, boot, lines)
    if system == 'xp' and leg.get('variant') == 'verifier':
        missing += verifier_settings(install, lines)
    return missing


def stall_binding(lines, records, leg):
    dev = stall_device(leg)
    if dev == 'BOTSTALL':
        bound = (marker(lines, r'BOT BOUND rdcumsc USB\\.+\\SDBOTSTALL')
                 and marker(lines, r'BOT BRIDGE MATCH rdcumsio\.pdr'))
    else:
        bound = uas_bound(lines, leg['os'])
    return bound and plug(records, leg['controller'], dev, 5000)


def stalled_read(trace, transport, on, off):
    """Match a pending fixture read to a transport reset or a Bulk-Only cancel."""
    prefix = r'^(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d{6})Z ('
    submit, reset = ('usb_uas_command', 'usb_uas_reset') if transport == 'uas' else (
        'usb_msd_cmd_submit', 'usb_msd_reset')
    completions = ('usb_uas_scsi_complete',) if transport == 'uas' else (
        'usb_msd_cmd_complete', 'usb_msd_send_status')
    cancels = () if transport == 'uas' else ('usb_msd_cmd_cancel',)
    kinds = (submit, reset, *completions, *cancels, 'scsi_req_parsed_lba')
    event = re.compile(prefix + '|'.join(kinds) + r')\b(.*)')
    pending = {}
    last_submit = None
    for line in trace:
        match = event.match(line)
        if not match:
            continue
        stamp, kind, fields = match.groups()
        at = datetime.fromisoformat(stamp).replace(tzinfo=timezone.utc).timestamp()
        if not on <= at < off:
            continue
        dev = re.search(r'\bdev (\d+)\b', fields) if transport == 'uas' else None
        address = dev[1] if dev else None
        if transport == 'uas' and kind != 'scsi_req_parsed_lba' and address is None:
            continue
        if kind == reset:
            if any(key[0] == address and read_at is not None and at - read_at >= 15
                   for key, read_at in pending.items()):
                return True
            pending = {key: read_at for key, read_at in pending.items() if key[0] != address}
            last_submit = None
        elif kind == 'scsi_req_parsed_lba':
            parsed = re.search(r'\btag (\d+) command (\d+) lba (\d+)\b', fields)
            if parsed and last_submit is not None:
                key, submitted = last_submit
                if (key[1] == int(parsed[1]) and int(parsed[2]) in (8, 40, 136, 168)
                        and int(parsed[3]) in STALL_READ_LBAS):
                    pending[key] = submitted
            last_submit = None
        elif tag := re.search(r'\btag (0x[0-9a-f]+)\b', fields, re.I):
            key = address, int(tag[1], 16)
            if kind == submit:
                pending[key] = None
                last_submit = key, at
            else:
                read_at = pending.pop(key, None)
                if kind == 'usb_msd_cmd_cancel' and read_at is not None and at - read_at >= 15:
                    return True
                last_submit = None
    return False


def stall_timeout(root, boot, records, dev):
    changes = [[row for row in records if row['event'] == event and row.get('device') == dev]
               for event in ('stall', 'unstall')]
    if any(len(group) != 1 for group in changes):
        return False
    applied, released = (group[0] for group in changes)
    transport = 'uas' if dev == 'UAS' else 'bot'
    try:
        on, off = applied.get('unix_s'), released.get('unix_s')
        if (type(on) not in (int, float) or type(off) not in (int, float)
                or not 15 <= off - on < float('inf')):
            return False
        with (root / f'{transport}-trace-{boot}.log').open(encoding='ascii', errors='replace') as trace:
            return stalled_read(trace, transport, on, off)
    except (OSError, ValueError):
        return False


def indexed_receipts(receipts, lines, *, e0_only=False):
    if e0_only:
        receipts = [(at, line) for at, line in receipts if line.startswith('E0 ')]
    if [line for _, line in receipts] != lines:
        raise ValueError('helper receipt order differs from raw records')
    return receipts


def stall_timed(root, boot, lines):
    return indexed_receipts(timed_receipts(root / f'helper-{boot}.timed.tsv'), lines, e0_only=True)


def stall_replug(root, boot, lines, records, dev):
    """A guest can see a stale letter before the host completes device_del."""
    try:
        timed = stall_timed(root, boot, lines)
        gone = lines.index('E0 SD STALL PROBE old marker gone')
        unplug = lines.index(f'E0 SD ASK UNPLUG {dev}', lines.index('E0 SD STALL LOAD BEGIN') + 1)
        plug_at = lines.index(f'E0 SD ASK PLUG {dev}', gone + 1)
        returned = lines.index('E0 SD STALL PROBE marker returned', plug_at + 1)
        ok = next(i for i in range(returned + 1, len(lines)) if lines[i].startswith('E0 SD STALL PROBE replug ok '))
    except (OSError, ValueError, StopIteration):
        return False
    if not unplug < gone < plug_at < returned < ok:
        return False
    return stall_replug_receipts(timed, records, dev, unplug, plug_at, ok)


def stall_replug_receipts(timed, records, dev, unplug, plug_at, next_receipt):
    host = [(row.get('event'), row.get('serial_index'), row.get('elapsed_s')) for row in records
            if row.get('device') == dev and (row.get('event'), row.get('serial_index')) in
            (('unplug', unplug), ('plug', plug_at))]
    if len(host) != 2 or [row[:2] for row in host] != [('unplug', unplug), ('plug', plug_at)]:
        return False
    off, on = (row[2] for row in host)
    return (type(off) in (int, float) and type(on) in (int, float)
            and round(timed[unplug][0], 3) <= off <= on < timed[next_receipt][0]
            and round(timed[plug_at][0], 3) <= on)


def stall_replug_compare(root, boot, lines, records, leg, span):
    dev = stall_device(leg)
    try:
        timed = stall_timed(root, boot, lines)
        complete = lines.index('E0 SD STALL OUTCOME complete', span.start, span.stop)
        detach = lines.index(f'E0 SD ASK UNPLUG {dev}', complete + 1, span.stop)
        attach = lines.index(f'E0 SD ASK PLUG {dev}', detach + 1, span.stop)
        compare = lines.index('E0 SD COMPARE STALL 3145728 2097152 OK', attach + 1, span.stop)
        lines.index('E0 SD STALL RECOVERED replug', compare + 1, span.stop)
    except (OSError, ValueError):
        return False
    binding = lines[attach + 1:compare]
    plugs = [row for row in plug(records, leg['controller'], dev, 5000) if row.get('serial_index') == attach]
    if not plugs or not stall_binding(binding, plugs, leg):
        return False
    first = next(i for i in range(attach + 1, compare) if lines[i].startswith(
        ('E0 SD BOT BOUND ', 'E0 SD BOT BRIDGE MATCH ', 'E0 SD UAS BOUND ', 'E0 SD UAS BRIDGE MATCH ')))
    return stall_replug_receipts(timed, records, dev, detach, attach, first)


def stall_recovery_timeout(root, boot, lines, deadline):
    if type(deadline) not in (int, float):
        return False
    try:
        timed = [(at, line) for at, line in stall_timed(root, boot, lines) if round(at, 3) <= deadline]
        before = [line for _, line in timed]
        span = step_range(before, 3, allow_open=True)
        if not span or span.stop != len(before) or 'E0 POWEROFF' in before:
            return False
        part = before[span.start:span.stop]
        begin = part.index('E0 SD STALL RECOVERY BEGIN')
    except (OSError, ValueError):
        return False
    if (part.count('E0 SD STALL RECOVERY BEGIN') != 1
            or 'E0 SD STALL RECOVERY END' in part or status(part, 3) is not None):
        return False
    recovery = timed[span.start + begin:]
    beats = [at for at, line in recovery if HEARTBEAT.fullmatch(line)]
    live = liveness(recovery)
    return (deadline >= round(recovery[0][0] + STALL_COMPARE_LIMIT, 3) and len(beats) >= 2
            and deadline - beats[-1] < STALL_S and live['max_guest_s'] > 0 and not live['stalled'])


def stall_sample(root, image, value):
    if (not isinstance(image, str) or not re.fullmatch(r'screens/stall-text-\d+(?:-after-\d+)?\.png', image)
            or not isinstance(value, str)):
        return False
    try:
        path = root / image
        return path.is_file() and path.with_suffix('.txt').read_text(encoding='utf-8') == value + '\n'
    except (OSError, UnicodeError):
        return False


def stall_review(root, boot, lines, records, leg):
    """Summarize the guest copy and probe receipts and check console delivery."""
    proof = [r for r in records if r['event'] == 'stall-console']
    all_looks = [r for r in records if r['event'] == 'stall-key']
    looks = [r for r in all_looks if r.get('classification') not in ('unreadable', 'graphics')
             and r.get('before') != GRAPHICS and stall_sample(root, r.get('screenshot'), r.get('before'))
             and (not (r.get('key') or r.get('after') is not None or r.get('after_classification'))
                  or stall_sample(root, r.get('after_screenshot'), r.get('after')))]
    screen_error = len(looks) != len(all_looks) or any(r.get('error') for r in all_looks)
    questions = [r for r in looks if r.get('classification') == 'dos-question']
    blues = [r for r in looks if r.get('classification') in WINDOWS_MESSAGES]

    def answered(row, key):
        return (row.get('key') == key and row.get('delivered') is True
                and delivered(row.get('before'), row.get('after'), key))

    retries = sum(answered(r, 'r') for r in questions)
    failed = any(answered(r, 'f') for r in questions)
    messages = list(dict.fromkeys(
        f'{kind}: {" ".join(text.split())}'
        for r in looks for field, classification in (('before', 'classification'), ('after', 'after_classification'))
        if isinstance(text := r.get(field), str) and (kind := r.get(classification)) in WINDOWS_ERRORS
        and WINDOWS_PROMPT in text.lower() and windows_error(text) == kind))
    modal = 'MODAL-ERROR: ' + ' | '.join(messages) if messages else None
    copy = next((line.split()[-1] for line in lines if line.startswith('E0 SD STALL OUTCOME ')), None)
    route = next((line.split()[-1] for line in lines if line.startswith('E0 SD STALL RECOVERED ')), None)
    probes = [line.removeprefix('E0 SD STALL PROBE ') for line in lines if line.startswith('E0 SD STALL PROBE ')]
    detail = ('DOS question shown' if questions else 'no DOS question observed') + f', {retries} delivered Retries'
    if any(line.startswith(('E0 SD UAS DRIVER LOG ', 'E0 SD STALL DRIVER LOG ')) and re.search(
            r'rdcumsis: (?:unit \d+: IOP answered 1e|IOP \d+ callback IOR/SRB 1e00)\b', line, re.I)
           for line in lines):
        detail += ', driver logged 1e'
    if messages:
        detail += ', ' + ' | '.join(messages)
    elif blues:
        detail += ', Windows blue message shown'
    outcome = 'Fail key delivered' if failed else {
        'complete': 'copy returned a file', 'failed': 'copy failed', 'timeout': 'copy timed out',
    }.get(copy, 'copy outcome unrecorded')
    detail += f', {outcome}'
    if route:
        detail += f', {route} comparison'
    elif probes:
        detail += ', probe ' + ', probe '.join(probes)
        if any(probe.startswith('replug ok ') for probe in probes):
            if not stall_replug(root, boot, lines, records, stall_device(leg)):
                detail += ' (replug unproven)'
    elif any(line.startswith('E0 SD STALL DIRECT ') for line in lines):
        detail += ', replug attempted'

    error = next((line.removeprefix('E0 SD RIG STALL ') for line in lines
                  if line.startswith('E0 SD RIG STALL ')), None)
    ask = 'E0 SD ASK STALL CONSOLE'
    guest_key = 'E0 SD STALL CONSOLE KEY x'
    began = 'E0 SD STALL IDLE BEGIN'
    load = 'E0 SD STALL LOAD BEGIN'
    if ask in lines or load in lines or copy or any(line.startswith('E0 SD RESULT 3 PASS ') for line in lines):
        if (lines.count(ask) != 1 or lines.count(guest_key) != 1 or lines.count(began) != 1
                or len(proof) != 1 or proof[0].get('sent') is not True
                or proof[0].get('serial_index') != lines.index(ask)
                or not lines.index(ask) < lines.index(guest_key) < lines.index(began)):
            error = error or 'stall console input proof failed'
    if not error and (load in lines or copy):
        dev = stall_device(leg)
        idle_end = 'E0 SD STALL IDLE END'
        on = f'E0 SD ASK STALL {dev}'
        off = f'E0 SD ASK UNSTALL {dev}'
        recovery = 'E0 SD STALL RECOVERY BEGIN'
        host = [r for r in records if r['event'] == 'stall-start'
                or (r['event'] in ('stall', 'unstall') and r.get('device') == dev)]
        try:
            timed = stall_timed(root, boot, lines)
            marks = (began, idle_end, on, load, off)
            first, idle, start, copying, release = (lines.index(mark) for mark in marks)
            worker = [i for i, line in enumerate(lines) if line.startswith('E0 SD ')]
            copy_states = [match[1] for line in lines[copying:release]
                           if (match := re.fullmatch(r'E0 SD STALL (HELD|ENDED) \d+s', line))]
            if (not all(lines.count(mark) == 1 for mark in marks)
                    or not first < idle < start < copying < release
                    or worker[worker.index(idle) + 1] != start
                    or timed[idle][0] - timed[first][0] < 45):
                error = 'missing or short stall idle interval'
            elif (len(copy_states) != 1 or lines[worker[worker.index(release) - 1]] != 'E0 SD ASK STALL LOOK'
                  or [(r['event'], r.get('serial_index'), r.get('sent')) for r in host] != [
                    ('stall', start, None), ('stall-start', start, True), ('unstall', release, None)]):
                error = 'missing or out-of-order throttle, copy start or release receipts'
            else:
                outcome = lines.index(f'E0 SD STALL OUTCOME {copy}') if copy else len(lines)
                recovered_at = lines.index(recovery) if recovery in lines else len(lines)
                unstall = host[-1].get('elapsed_s')
                if (type(unstall) not in (int, float) or not round(timed[release][0], 3) <= unstall
                        or (copy and (not release < outcome or not unstall < timed[outcome][0]))
                        or (recovery in lines and not (copy == 'complete' and outcome < recovered_at))):
                    error = 'backend release was not confirmed before the copy outcome or recovery'
                elif copy in ('complete', 'failed'):
                    ask_release = 'E0 SD ASK STALL RELEASE'
                    guest_ack = 'E0 SD STALL RELEASE KEY u'
                    if (lines.count(ask_release) != 1 or lines.count(guest_ack) != 1
                            or not release < lines.index(ask_release) < lines.index(guest_ack) < outcome
                            or not unstall < timed[lines.index(guest_ack)][0]
                            or [(r.get('serial_index'), r.get('sent')) for r in records
                                if r['event'] == 'stall-release-key'] != [(lines.index(ask_release), True)]):
                        error = 'missing or out-of-order release key acknowledgement'
        except (OSError, ValueError):
            error = 'missing or invalid stall timing receipts'
    asks = [(i, 'held' if line.endswith('LOOK') else 'released') for i, line in enumerate(lines)
            if line in ('E0 SD ASK STALL LOOK', 'E0 SD ASK STALL CHECK')]
    if asks != [(r.get('serial_index'), r.get('phase')) for r in all_looks] or (copy and (not asks or asks[0][1] != 'held')):
        error = error or 'missing or out-of-order stall screen receipts'
        screen_error = True
    elif screen_error:
        error = error or 'stall screen evidence is missing, unreadable or inconsistent'
    if not error:
        if any(r.get('key') and (r.get('key') not in (
                ('r', 'f') if r in questions else ('ret',) if r in blues else ())
                or not answered(r, r['key'])) for r in looks):
            error = 'stall prompt key delivery was not verified'
        elif ((questions and not retries)
              or any(r.get('phase') == 'released' and not (answered(r, 'r') or answered(r, 'f'))
                     for r in questions)
              or any(r.get('phase') == 'released' and not answered(r, 'ret') for r in blues)
              or (blues and not any(answered(r, 'ret') for r in blues))):
            error = 'stall prompt was shown without a delivered answer'
        elif any(r.get('phase') == 'held' and r.get('key') for r in looks):
            error = 'stall key sent before backend release'
        elif retries > MAX_RETRIES or (failed and retries != MAX_RETRIES):
            error = 'invalid stall Retry and Fail sequence'
    return detail, error, failed or copy in ('failed', 'timeout'), modal, screen_error


def read_checks(leg, evidence_dir, flakes, result=None):
    root = Path(evidence_dir)
    wanted = leg['required_checks']
    checks = dict.fromkeys(wanted)
    system, controller = leg['os'], leg['controller']
    try:
        host = rows(root / 'host-evidence.jsonl')
    except (OSError, TypeError, ValueError):
        return checks, 'missing or invalid host evidence', None
    boot = 'stress-retry' if any((root / f'{stream}-stress-retry.log').is_file()
                                 for stream in ('serial', 'debugcon')) else 'stress'
    records = [row for row in host if row.get('boot') == boot]
    recovered = [row for row in records if row.get('event') == 'helper-stall-recovered']
    stall_failure = None
    if recovered:
        details = []
        for row in recovered:
            detail = f'step {row.get("step")}'
            if row.get('cycle') is not None:
                detail += f' cycle {row["cycle"]}'
            detail += f' {row.get("classification") or "UNKNOWN"}'
            if row.get('duration_s') is not None:
                detail += f' {row["duration_s"]} s'
            details.append(detail)
        stall_failure = 'STALL-RECOVERED: ' + ', '.join(details)
    lines = boot_records(root, boot)
    if leg.get('storage_stall'):
        lines = [line for line in lines if line.startswith('E0 ')]
    setup = serial(root / 'serial-setup.log')
    timed_helper = HELPER_RECEIPT in setup or OLD_HELPER_RECEIPT in setup
    install = serial(root / 'serial-install.log')
    done = 'E0 SD ALLDONE' in lines
    xp = system == 'xp'
    # Stops count from any boot: the install boot loads the candidate driver too.
    stop = None
    stop_records = records
    stop_boot = boot
    if xp:
        other_boots = dict.fromkeys(row['boot'] for row in host if row['event'] == 'xp-stop')
        for tag in dict.fromkeys((boot, *other_boots)):
            stop = xp_stop(root, tag, host)
            if stop:
                stop_boot = tag
                stop_records = [row for row in host if row['boot'] == tag]
                break
    stop_claim = xp and (any(row.get('event') == 'xp-stop' for row in host) or bool(stop_frames(root)))
    blue = xp and any(row.get('event') == 'xp-blue-unread' for row in host)
    if 'uas-pump-counters' in checks and done:
        counts = [int(value) for line in lines if line.startswith('E0 SD UAS REPORT ')
                  for value in re.findall(r'inline retirements[= ](\d+)', line)]
        if counts:
            checks['uas-pump-counters'] = any(counts)
    if 'stall-timeout' in checks:
        if stall_timeout(root, boot, records, stall_device(leg)):
            checks['stall-timeout'] = True
    if 'foreign-policy' in checks and done:
        reports = '\n'.join(line for line in lines if line.startswith('E0 SD UAS DRIVER LOG '))
        debug = reports + '\n' + read(root / f'debugcon-{boot}.log')
        checks['foreign-policy'] = bool(re.search(
            r'rdcuas: transfer policy not supported|streams extension query (?:refused|not sent)',
            debug, re.I))
    if 'no-bugcheck' in checks and done and not (stop or stop_claim or blue):
        checks['no-bugcheck'] = True
    stop_lines = lines if stop_boot == boot else boot_records(root, stop_boot)
    report = dump_report(root, result, stop_lines, stop_records) if stop_claim or blue else None
    missing = attestation(root, leg, stop_boot, install, stop_lines)
    helper_missing = (any(HEARTBEAT.fullmatch(line) and line.startswith('E0 HB ') for line in stop_lines)
                      and (not (timed_helper or LEGACY_HELPER_RECEIPT in setup)
                           or not any(line.startswith('E0 SETUP OK ') for line in setup)))
    if helper_missing:
        missing.append('guest helper SHA-256 or setup receipt')
    bugcheck = None
    if stop:
        if stop.startswith(dialogs.VERIFIER):
            detail = bugcheck = verifier_detail(root, stop, stop_records, report)
        else:
            detail = stop_detail(stop, stop_records, report)
            bugcheck = 'BUGCHECK: ' + detail
        if missing:
            # A stop before the variant was proven installed and bound is no product verdict.
            reason = f'{STOP_UNATTESTED}: {detail}; missing ' + ', '.join(missing)
            return checks, reason + dump_note(report), None
        if 'no-bugcheck' in checks:
            checks['no-bugcheck'] = False
        if leg.get('variant') == 'inbox':
            # Windows' own driver held the controller; other RDC drivers were still loaded.
            bugcheck += f' (usb{controller} bound)'
        bugcheck += dump_note(report)
    elif stop_claim:
        # Name a Verifier page the judge itself read on a kept screen.
        pages = [(message, name) for name in stop_frames(root)
                 if (message := frame_matches(root, name, dialogs.xp_bugcheck))
                 and message.startswith(dialogs.VERIFIER)]
        seen = max(pages, key=lambda page: len(page[0]), default=None)
        unconfirmed = STOP_UNCONFIRMED + (f': {seen[0]} ({seen[1]})' if seen else '') + dump_note(report)
    elif blue:
        unconfirmed = BLUE_UNREAD + dump_note(report)
    if not (stop_claim or blue):
        modal = modal_error(root, records)
        if modal:
            return checks, None, modal
        if helper_missing:
            return checks, 'missing guest helper SHA-256 or setup receipt', stall_failure
    inc = shutdown(root, host, 'install', install, system)
    end = shutdown(root, host, boot, lines, system, require_qmp=timed_helper)
    freeze_rows = [r for r in records if r.get('event') == 'freeze']
    frozen = any(r.get('registers') == 'freeze-regs.txt' for r in freeze_rows) and ring0_spin(
        read(root / 'freeze-regs.txt'), system)
    attested = {tag for tag, mode in (('install', inc), (boot, end)) if mode == 'FLAKE-0031'}
    declared = {f.split()[1].rstrip(':') for f in flakes if f.startswith('FLAKE-0031 ') and len(f.split()) > 1}
    if frozen:
        if 'no-freeze' in checks:
            checks['no-freeze'] = False
    elif done and not freeze_rows:
        if 'no-freeze' in checks:
            checks['no-freeze'] = True
    if 'clean-shutdown' in checks and done and inc and end and attested == declared:
        checks['clean-shutdown'] = True
    if missing and not stop:
        errors = [unconfirmed] if stop_claim or blue else []
        return checks, '; '.join(errors + ['missing candidate controller or install receipt ('
                                           + ', '.join(missing) + ')']), stall_failure

    unplugged = unplug_receipts(lines, records, PORTS[controller])
    rig_errors = [row['error'] for row in host if row['event'] == 'stop-observer-error'
                  and isinstance(row.get('error'), str)]
    host_times = None
    if (timed_helper and done) or leg.get('load_minutes'):
        try:
            receipts = timed_receipts(root / f'helper-{boot}.timed.tsv')
            indexed = indexed_receipts(receipts, lines, e0_only=leg.get('storage_stall'))
            host_times = [at for at, _ in indexed]
            if timed_helper and done and liveness(receipts)['stalled']:
                rig_errors.append('helper liveness gap reached 30 s')
        except (OSError, ValueError):
            rig_errors.append('missing or invalid timed helper receipts')
    fail_reason = None
    rig_errors.extend(line[6:] for line in lines if re.fullmatch(
        r'E0 SD HELPER (?:worker (?:launch failed|exit [1-9][0-9]*)|TREELEG launch failed'
        r'|TREELEG (?:capture|quick|snapshot) (?:launch|status) failed [0-9]+)', line))
    if xp or leg.get('variant') == 'clean-load':
        rig_errors.extend(line[6:] for line in lines if line.startswith('E0 SD RIG STORAGE '))
    if any(row.get('event') == 'modal-error' for row in records):
        rig_errors.append('modal claim lacks two matching text-mode screenshots')
    for number, names in STEPS.items():
        if leg.get('bulk_only'):
            if number == 2:
                continue
            if number == 3:
                names = ('bot-copy',)
        active = [name for name in names if name in checks]
        if not active:
            continue
        span = step_range(lines, number)
        part = lines[span.start:span.stop]
        if number in (4, 6):
            open_span = step_range(lines, number, allow_open=True)
            returns = lines[open_span.start:open_span.stop]
            refusal = eject_refusal(root, records, number, returns) if system == 'xp' else None
            if refusal:
                checks[active[0]] = False
                fail_reason = fail_reason or refusal
                continue
            verb = 'EJECT' if number == 4 else 'RESTART'
            codes = [int(rc[1]) for line in returns
                     if (rc := re.fullmatch(fr'E0 SD {verb} RC (-?\d+)', line))]
            # TREELEG and launch failures can yield high exit codes on either OS.
            # A code in this range cannot establish what the Tree did.
            rig_code = next((code for code in codes if code >= 89), None)
            if rig_code is not None:
                rig_errors.append(f'{verb.lower()} launcher returned rig exit {rig_code}')
                continue
            if number == 6 and controller == 'ehci' and any(code != 2 for code in codes):
                checks[active[0]] = False
                continue
        if number == 9 and leg['id'] == 'xp-load':
            # The original create can fail before capture or the guest worker returns.
            open_span = step_range(lines, number, allow_open=True)
            create_failure = xp_bot_create_failure(lines[open_span.start:open_span.stop])
            if create_failure:
                checks['bot-load'] = False
                fail_reason = create_failure
                continue
        reported = status(part, number)
        if number == 6 and 'restart-controller' in active:
            eject_failed = next((line.removeprefix('E0 SD RESULT 6 FAIL ')
                                 for line in returns if line.startswith(
                                     'E0 SD RESULT 6 FAIL safe removal did not complete for ')), None)
            if eject_failed:
                fail_reason = fail_reason or eject_failed
                checks['restart-controller'] = False
                continue
            stale = stale_restart_letter(returns, open_span.start, unplugged)
            if stale:
                fail_reason = stale
                checks['restart-controller'] = False
                continue
            if marker(returns, r'RESULT 6 FAIL stale letter .+'):
                rig_errors.append('stale drive letter lacks successful eject or detach evidence')
                continue
            restart_failed = marker(returns, r'RESULT 6 FAIL (?:(?:.* )?/restart\b.*|disks did not mount after restart.*)')
            if restart_failed and not restart_safely_detached(returns, open_span.start, unplugged):
                rig_errors.append('restart without Tree safe removal')
                continue
        if number == 6 and reported is None:
            prefix = 'E0 SD RESULT 6 RIG '
            detail = next((line[len(prefix):] for line in part if line.startswith(prefix)), None)
            if detail:
                rig_errors.append(detail)
        # Benchmark failure can precede a terminal guest marker.
        measure = load(root, records, part, number, system) if number in (8, 9) else None
        forced = number == 8 and leg['id'] == '98se-load'
        open_span = step_range(lines, number, allow_open=True) if forced else None
        allowed = (allowed_pull_errors(lines[open_span.start:open_span.stop], lines, records, open_span.start)
                   if open_span else ())
        disk_error = (system == '98se' and number in (2, 3, 8, 9)
                      and storage_modal(root, records, boot, lines, number, allowed,
                                        stall_device(leg) if number == 3 else None))
        if (forced and open_span and not part and 'E0 SD PULL BEGIN UAS' in lines[open_span.start:]
                and any(row.get('event') == 'unplug' and row.get('device') == 'UAS' for row in records)):
            checks[active[0]] = False
            fail_reason = fail_reason or 'UAS forced removal or recovery did not complete'
        if disk_error:
            fail_reason = 'Disk Write Error (known issue 0061 family)'
        if number in (8, 9) and reported is False and fail_reason is None:
            if all(marker(part, fr'UASLOAD FAIL {mode} id=\d+ op=create off=0 bytes=0 error=3 elapsed=\d+')
                   for mode in ('buf', 'nb')):
                fail_reason = f'{active[0]}: both file creates returned path not found (3)'
        timed_out = (leg.get('load_minutes') and number in (8, 9)
                     and step_range(lines, number, allow_open=True).start
                     and any(row.get('event') == 'load-timeout' and row.get('step') == number for row in records))
        if timed_out:
            fail_reason = fail_reason or f'{active[0]} timed out'
        if number == 3 and leg.get('bulk_only') and reported is False:
            binding_failure = next((line.removeprefix('E0 SD RESULT 3 FAIL ') for line in part
                                    if line.startswith('E0 SD RESULT 3 FAIL BOT ')), None)
            if binding_failure:
                if not plug(records, controller, 'BOTSTALL', 5000):
                    rig_errors.append('Bulk-Only fixture attachment unconfirmed')
                    continue
                fail_reason = fail_reason or binding_failure
        if reported is False or measure is False or disk_error or timed_out:
            checks.update(dict.fromkeys(active, False))
            continue
        if number == 5:
            if part:
                for name in active:
                    mode = 'capture' if name == 'tree-report' else 'quick'
                    checks[name] = tree(part, mode, controller == 'xhci')
            open_span = step_range(lines, number, allow_open=True)
            receipts = lines[open_span.start:open_span.stop]
            pending = pending_tree(receipts)
            for row in records:
                mode = row.get('mode')
                if row.get('event') != 'tree-timeout' or mode not in ('capture', 'quick'):
                    continue
                name = 'tree-report' if mode == 'capture' else 'tree-quicksave'
                if name not in active or pending != mode or not screenshot(root, row.get('screenshot')):
                    continue
                if mode == 'quick' and not pending_tree(receipts, action='E0 TREE ACTION Quick save hotkey handler'):
                    checks[name] = None
                    rig_errors.append('TREELEG helper/launch: Quick Save timed out without its hotkey action receipt')
                else:
                    checks[name] = False
            continue
        if not part or reported is not True:
            continue
        if number == 1:
            proof = hotplug(part, records, controller, span.start, unplugged)
        elif number == 2:
            proof = marker(part, 'COMPARE BOT 3145728 2097152 OK')
        elif number == 3:
            dev = stall_device(leg) or 'UAS'
            if leg.get('storage_stall'):
                transport = 'BOT' if dev == 'BOTSTALL' else 'UAS'
                routes = [line for line in part if line.startswith('E0 SD STALL RECOVERED ')]
                proof = (stall_binding(part, records, leg) and marker(part, f'COMPARE {transport} 3145728 2097152 OK')
                         and marker(part, 'STALL OUTCOME complete')
                         and marker(part, 'COMPARE STALL 3145728 2097152 OK')
                         and routes in (['E0 SD STALL RECOVERED direct'], ['E0 SD STALL RECOVERED replug']))
                if proof and routes == ['E0 SD STALL RECOVERED replug']:
                    proof = stall_replug_compare(root, boot, lines, records, leg, span)
            else:
                speed = 5000 if controller == 'xhci' else 480
                proof = (uas_bound(part, system) and marker(part, 'COMPARE UAS 3145728 2097152 OK')
                         and plug(records, controller, dev, speed))
            if proof and leg.get('uas_surprise'):
                proof = forced_replug(part, records, controller, span.start, unplugged,
                                      system, 'COMPARE UAS 3145728 2097152 OK')
        elif number == 4:
            proof = (marker(part, 'EJECT RC 0') and marker(part, 'EJECT GONE [A-Z]')
                     and dialog(root, records, 4, 'safe-remove', 'ret'))
        elif number == 6 and controller == 'ehci':
            proof = (marker(part, 'RESTART RC 2')
                     and 'no rdcuxhci controller has the instance id' in restart_text(part).casefold())
        elif number == 6:
            proof = (restart_disks(part) and restart_text(part)
                     and all(dialog(root, records, 6, 'safe-remove', 'ret', f'6-eject-{dev}')
                             for dev in RESTART_DISKS)
                     and dialog(root, records, 6, 'restart-confirm', 'shift-tab')
                     and dialog(root, records, 6, 'restart-confirm', 'ret'))
        else:
            dev = 'UAS' if number == 8 else 'LOADBOT'
            proof = (measure and plug(records, controller, dev, 5000 if number == 8 else None)
                     and (forced or marker(part, fr'GONE {dev} \d+s'))
                     and (number != 8 or uas_bound(part, system)))
            if proof and number == 8 and leg.get('variant') == 'clean-load':
                proof = (clean_uas_eject(part)
                         and dialog(root, records, 8, 'safe-remove', 'ret', '8-eject-UAS')
                         and unplugged.get(span.start + part.index('E0 SD ASK UNPLUG UAS')) == 'indexed')
            if 'load_minutes' in leg:
                times = host_times[span.start:span.stop] if host_times is not None else None
                duration = load_duration(part, leg['load_minutes'], times)
                if duration is False:
                    checks[active[0]] = False
                    fail_reason = fail_reason or f'{active[0]} failed the load duration check'
                proof = proof and duration
            if proof and forced:
                proof = forced_replug(part, records, controller, span.start, unplugged)
                if not proof:
                    checks[active[0]] = False
                    fail_reason = fail_reason or 'UAS forced removal or recovery unconfirmed'
        if proof:
            checks[active[0]] = True
    if freeze_rows and not frozen:
        rig_errors.append('freeze claim lacks eight HLT=0 ring-0 samples')
    if attested != declared:
        rig_errors.append('shutdown flake declaration differs from its evidence')
    for row in recovered:
        step = row.get('step')
        if type(step) is int:
            for name in STEPS.get(step, ()):
                if name in checks:
                    checks[name] = False
    if stall_failure:
        fail_reason = stall_failure + (' | ' + fail_reason if fail_reason else '')
    if (stop_claim or blue) and not stop:
        rig_errors.insert(0, unconfirmed)
    return checks, '; '.join(rig_errors) or None, bugcheck or fail_reason


def removal_dirty(root):
    """Match the samples to the diagnostic boot's indexed UAS removal."""
    boot = 'stress-retry' if any((root / f'{stream}-stress-retry.log').is_file()
                                 for stream in ('serial', 'debugcon')) else 'stress'
    result = dict(counter=r'VFAT\DirtyData', scope='guest-wide', unit='bytes', boot=boot,
                  before_attach=None, before_detach=None, receipt_to_detach_s=None,
                  post_detach_disk_error=None)
    try:
        # capture() assigns serial_index after filtering the selected transport to E0 lines.
        receipts = [(at, line) for at, line in timed_receipts(root / f'helper-{boot}.timed.tsv')
                    if line.startswith('E0 ')]
    except (OSError, ValueError):
        return result
    lines = [line for _, line in receipts]
    span = step_range(lines, 8, allow_open=True)
    if not span:
        return result
    try:
        plug = lines.index('E0 SD ASK PLUG UAS', span.start, span.stop)
        ask = lines.index('E0 SD ASK UNPLUG UAS', plug + 1, span.stop)
    except ValueError:
        return result

    def sample(phase, start, stop):
        prefix = f'E0 SD DIRTY UAS {phase} '
        found = [(at, line[len(prefix):]) for at, line in receipts[start:stop] if line.startswith(prefix)]
        if len(found) != 1:
            return None, None
        at, reading = found[0]
        match = re.fullmatch(r'(value|error)=([0-9]{1,10})', reading)
        if match and int(match[2]) <= 0xffffffff:
            return at, {match[1]: int(match[2])}
        error = 'probe missing' if reading == 'probe-missing' else 'probe or receipt failure'
        return at, {'error': error}

    _, result['before_attach'] = sample('before', span.start, plug)
    at, result['before_detach'] = sample('detach', plug + 1, ask)
    try:
        host = [row for row in rows(root / 'host-evidence.jsonl') if row['boot'] == boot]
    except (OSError, ValueError):
        return result

    def stamp(event):
        times = [row.get('elapsed_s') for row in host if row['event'] == event
                 and row.get('device') == 'UAS' and row.get('serial_index') == ask]
        if (len(times) == 1 and type(times[0]) in (int, float)
                and round(receipts[ask][0], 3) <= times[0] < 24 * 60 * 60):
            return times[0]
        return None

    start = stamp('unplug-start')
    if at is not None and start is not None:
        result['receipt_to_detach_s'] = round(start - round(at, 3), 3)
    end = stamp('unplug')
    if start is None or end is None or end < start:
        return result
    # The watcher records positive observations only.
    if any(row['event'] == 'disk-error' and row.get('step') == 8
           and type(row.get('elapsed_s')) in (int, float) and end <= row['elapsed_s'] < float('inf')
           and disk_error_frame(root, row.get('screenshot'))
           for row in host):
        result['post_detach_disk_error'] = True
    return result


def dirty_summary(sample):
    def reading(key):
        row = sample[key] or {}
        if 'value' in row:
            return str(row['value'])
        return f'unavailable ({row["error"]})' if 'error' in row else 'unavailable'

    age = sample['receipt_to_detach_s']
    timing = f'{age:.3f} s' if age is not None else 'unavailable'
    return (f'VFAT Dirty Data (guest-wide bytes) before attach={reading("before_attach")}, '
            f'before detach={reading("before_detach")}, receipt to device_del={timing}, '
            'counter freshness unverified')


def judge_leg(leg, evidence_dir, candidate_sha256, previous_sha256):
    checks = dict.fromkeys(leg['required_checks'])
    flakes = []
    dirty = None
    stall_detail = None

    def verdict(state, reason):
        outcome = dict(verdict=state, checks=checks, flakes=flakes, reason=reason)
        if stall_detail is not None:
            outcome['stall_detail'] = stall_detail
            if stall_detail != reason:
                outcome['reason'] = f'{reason} | {stall_detail}' if reason else stall_detail
        if dirty is not None:
            outcome['removal_dirty'] = dirty
            summary = dirty_summary(dirty)
            outcome['reason'] = f'{reason} | {summary}' if reason else summary
        return outcome

    try:
        result = json.loads(read(Path(evidence_dir) / 'result.json'))
        if not isinstance(result, dict) or result.get('schema') != 1 or result.get('leg') != leg['id']:
            return verdict('INCOMPLETE', 'wrong stress result schema or leg')
        flakes = result.get('flakes')
        reported = result.get('checks')
        if (not isinstance(flakes, list) or not all(isinstance(f, str) and f.split() for f in flakes)
                or not isinstance(reported, dict) or any(v is not None and type(v) is not bool
                                                        for v in reported.values())):
            flakes = []
            return verdict('INCOMPLETE', 'invalid checks or flakes')
        if leg['id'] == '98se-load' and 'removal_dirty' in result:
            dirty = removal_dirty(Path(evidence_dir))
        checks, evidence_error, fail_reason = read_checks(leg, evidence_dir, flakes, result)
        if result.get('driver_override') is not None:
            return verdict('INCOMPLETE', 'developer driver override')
        rig_error = result.get('rig_error')
        if rig_error and not result.get('candidate_sha256'):
            return verdict('INCOMPLETE', 'rig error: ' + str(rig_error).splitlines()[0])
        if (not candidate_sha256 or result.get('candidate_sha256') != candidate_sha256
                or result.get('previous_sha256') != previous_sha256):
            return verdict('INCOMPLETE', 'candidate or previous SHA-256 differs')
        stall_error = stall_modal = None
        if leg.get('storage_stall'):
            root = Path(evidence_dir)
            boot = ('stress-retry' if any((root / f'{stream}-stress-retry.log').is_file()
                                          for stream in ('serial', 'debugcon')) else 'stress')
            records = [row for row in rows(root / 'host-evidence.jsonl') if row['boot'] == boot]
            lines = [line for line in boot_records(root, boot) if line.startswith('E0 ')]
            stall_detail, stall_error, failed, stall_modal, screen_error = stall_review(root, boot, lines, records, leg)
        if fail_reason and fail_reason.startswith(('BUGCHECK:', dialogs.VERIFIER)):
            return verdict('FAIL', fail_reason)
        if evidence_error and any(tag in evidence_error for tag in (STOP_UNCONFIRMED, STOP_UNATTESTED, BLUE_UNREAD)):
            # A stop page explains any later failure, but an unread or unattested one is no verdict.
            return verdict('INCOMPLETE', evidence_error)
        if leg.get('storage_stall'):
            dev = stall_device(leg)
            copy_check = 'bot-copy' if leg.get('bulk_only') else 'uas-copy'
            span = step_range(lines, 3, allow_open=True)
            load_at = next((i for i in span if lines[i] == 'E0 SD STALL LOAD BEGIN'), span.stop)
            bound = stall_binding(lines[span.start:load_at], records, leg)
            screen = stall_modal
            if not screen and fail_reason and fail_reason.startswith('MODAL-ERROR:'):
                screen = fail_reason
            if not screen and storage_modal(root, records, boot, lines, 3, device=dev):
                screen = 'Disk Write Error (known issue 0061 family)'
            if screen:
                if 'E0 SD STALL RECOVERY BEGIN' in lines and stall_error:
                    checks[copy_check] = None
                    return verdict('INCOMPLETE', screen + ' | rig error: ' + stall_error)
                install = serial(root / 'serial-install.log')
                missing = attestation(root, leg, boot, install, lines)
                if not bound:
                    missing.append('stalled device binding')
                if screen_error:
                    missing.append('usable stall screen evidence')
                if missing:
                    checks[copy_check] = None
                    return verdict('INCOMPLETE', screen + ' | missing ' + ', '.join(missing))
                checks[copy_check] = False
                return verdict('FAIL', screen)
            if fail_reason and fail_reason.startswith('STALL-RECOVERED:'):
                return verdict('FAIL', fail_reason)
            if checks.get('no-freeze') is False:
                return verdict('FAIL', 'confirmed freeze')
            deadlines = [(row['event'], row.get('elapsed_s')) for row in records if row.get('step') == 3
                         and row['event'] in ('stall-step-timeout', 'stall-recovery-timeout')]
            if deadlines:
                if (len(deadlines) == 1 and deadlines[0][0] == 'stall-recovery-timeout' and bound
                        and not (stall_error or evidence_error) and checks['stall-timeout'] is True
                        and stall_recovery_timeout(root, boot, lines, deadlines[0][1])):
                    checks[copy_check] = False
                    return verdict('FAIL', 'recovery I/O did not return')
                checks[copy_check] = None
                detail = 'Stress step 3 timed out'
                if missing := stall_error or evidence_error or (None if bound else 'missing stalled device binding'):
                    detail += ' | ' + missing
                return verdict('INCOMPLETE', 'rig error: ' + detail)
            if 'E0 SD STALL LOAD BEGIN' in lines or failed:
                if not bound:
                    stall_error = stall_error or 'missing stalled device binding'
                if failed and evidence_error:
                    stall_error = stall_error or evidence_error
                if not stall_error and checks['stall-timeout'] is not True:
                    checks[copy_check] = None
                    return verdict('INCOMPLETE', 'no timed-out fixture read proved by the QEMU trace')
            if stall_error:
                checks[copy_check] = checks['stall-timeout'] = None
                return verdict('INCOMPLETE', 'rig error: ' + stall_error)
            if failed:
                checks[copy_check] = False
                fail_reason = fail_reason or 'stalled copy failed'
        if fail_reason and fail_reason.startswith(('MODAL-ERROR:', 'STALL-RECOVERED:')):
            return verdict('FAIL', fail_reason)
        if any(value is False for value in checks.values()):
            return verdict('FAIL', fail_reason or 'raw evidence shows a failed check')
        if any(f.split()[0] not in leg['allowed_flakes'] for f in flakes):
            return verdict('INCOMPLETE', 'flake is not allowed on this leg')
        if rig_error or evidence_error:
            errors = [evidence_error] if evidence_error else []
            if rig_error:
                errors.append('rig error: ' + str(rig_error).splitlines()[0])
            return verdict('INCOMPLETE', '; '.join(errors))
        if any(checks[name] is not True or reported.get(name) is not True for name in checks):
            missing = [name for name in checks if checks[name] is not True or reported.get(name) is not True]
            return verdict('INCOMPLETE', 'unconfirmed check(s): ' + ', '.join(missing))
        if flakes:
            return verdict('FLAKE-PASS', 'required checks and known shutdown flake verified')
        return verdict('PASS', 'required checks verified')
    except (OSError, ValueError, TypeError, KeyError, AttributeError):
        return verdict('INCOMPLETE', 'missing or malformed stress evidence')
