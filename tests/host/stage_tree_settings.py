"""Rows for test_trset.c: every setting docs/using/settings-download.txt heads
with a range, and every RdcUsb value an INF writes here or in the pinned
function-driver payloads. The suite holds the USB Tree's table to them.
scripts/settings/tree-rows.allow says what may differ, each with its reason."""
from pathlib import Path
import re
import sys

root, out, class_dir = map(Path, sys.argv[1:4])
TABS = {'rdcuxhci.sys': 'TRS_TAB_USB', 'rdcuehci.sys': 'TRS_TAB_EHCI', 'rdcucm.sys': 'TRS_TAB_CM',
        'rdcunet.sys': 'TRS_TAB_NET', 'RDCUPFW.VXD': 'TRS_TAB_CM', '(rdcumark)': 'TRS_TAB_CM',
        'rdcuas.sys': 'TRS_TAB_USB'}
errors = []

allow = {}
page = root / 'scripts/settings/tree-rows.allow'
for number, line in enumerate(page.read_text(encoding='ascii').splitlines(), 1):
    if not line.strip() or line.startswith('#'):
        continue
    parts = [p.strip() for p in line.split('|', 3)]
    if len(parts) != 4 or parts[2] not in ('row', 'range', 'default') or not parts[3] or tuple(parts[:3]) in allow:
        errors.append(f'{page.name}:{number}: want NAME | TAB or INF | row, range or default | reason, once')
        continue
    allow[tuple(parts[:3])] = 0


def allowed(name, where, what):
    key = (name, where, what)
    if key in allow:
        allow[key] += 1
        return True
    return False


docs = []
tab = None
lines = (root / 'docs/using/settings-download.txt').read_text(encoding='ascii').splitlines()
for number, line in enumerate(lines, 1):
    if number < len(lines) and re.fullmatch(r'-{4,}', lines[number]):
        tab = next((t for sys_name, t in TABS.items() if sys_name in line), None)
    match = re.fullmatch(r'(RdcUsb\w+(?:, RdcUsb\w+)*)   \((.*)\)', line)
    if not match:
        if re.match(r'RdcUsb\w+(, RdcUsb\w+)* {2,}', line):
            errors.append(f'settings-download.txt:{number}: a heading this check cannot read')
        continue
    if tab is None:
        errors.append(f'settings-download.txt:{number}: a setting in a section with no Tree tab')
        continue
    for name in match[1].split(', '):
        if allowed(name, tab, 'row'):
            continue
        text = match[2]
        span = re.match(r'(?:Tree accepts )?(\d+)-(\d+),|(\d+) or (\d+),|(\d+)(?:, \d+)+ or (\d+),', text)
        least = re.match(r'(\d+) (?:or more|to RdcUsb\w+),', text)
        first = re.search(r'\b(?:default|absent) (\d+)(?=,|$)', text)
        other = re.search(r'\binstalled (\d+)(?=,|$| on )', text)
        # A list of numbers that are not one after another: the Tree's picks.
        listed = span is not None and ' or ' in span[0] and int(span[span.lastindex]) > 1
        bounds = [int(v) for v in span.groups() if v is not None] if span else [int(least[1]) if least else 0, 0]
        if allowed(name, tab, 'range'):
            span = least = None
            listed = False
        elif span is None and least is None:
            errors.append(f'settings-download.txt:{number}: {name}: no range in numbers, and no allow row')
        if allowed(name, tab, 'default'):
            first = None
        elif first is None:
            errors.append(f'settings-download.txt:{number}: {name}: no default in a number, and no allow row')
        value = int(first[1]) if first else 0
        picks = ' '.join(re.findall(r'\d+', text.split(', default')[0].split(', absent')[0])) if listed else ''
        docs.append('    { "%s", %s, %d, %dUL, %dUL, %d, %dUL, %dUL, "settings-download.txt:%d", "%s" },' % (
            name, tab, 3 if listed else 2 if span else 1 if least else 0, bounds[0], bounds[1], first is not None, value,
            int(other[1]) if other else value, number, picks))

infs = {}
files = [(root, p) for p in sorted((root / 'src').rglob('*')) if p.suffix.lower() == '.inf']
payload = class_dir / 'releases'
if not payload.is_dir():
    print('SKIP the function-driver payloads: no class checkout; only this repository\'s INF files are read.')
# releases/test is a test set, in no package of this repository.
files += [(class_dir, p) for p in sorted(payload.rglob('*')) if p.suffix.lower() == '.inf'
          and p.relative_to(payload).parts[0] != 'test']
for base, path in files:
    data = path.read_bytes()
    text = data.decode('utf-16' if data[:2] in (b'\xff\xfe', b'\xfe\xff') else 'cp1252')
    rel = path.relative_to(base).as_posix()
    for line in text.splitlines():
        line = line.split(';', 1)[0]
        for name in re.findall(r'(?<![\w\\/])"?(RdcUsb[A-Z]\w+)"?\s*,', line):
            if name.startswith('RdcUsbQemu'):
                continue
            where = 'TRS_TAB_EHCI' if rel.startswith('src/wdm/ehci/') else 'TRS_TAB_CM' if rel.startswith('src/wdm/cm/') \
                else 'TRS_TAB_USB' if rel.startswith('src/wdm/rdcuxhc') else '-1'
            if allowed(name, 'INF', 'row'):
                continue
            row = re.search(name + r'"?\s*,\s*(0x[0-9A-Fa-f]+|\d+)\s*,\s*([^,]+(?:,[^,]+)*)$', line.strip())
            value = None
            if row and int(row[1], 0) & 0xffff in (1, 3) and int(row[1], 0) & 0x10000 == 0:
                part = [int(v, 16) for v in row[2].split(',')]
                value = sum(v << (8 * i) for i, v in enumerate(part)) if len(part) == 4 else None
            elif row and int(row[1], 0) & 0x10001 == 0x10001:
                value = int(row[2], 0)
            elif row and re.fullmatch(r'"\d+"', row[2].strip()):
                value = int(row[2].strip()[1:-1])
            if allowed(name, 'INF', 'default'):
                value = None
            infs.setdefault((name, where, value), rel)
for key, used in allow.items():
    if not used:
        errors.append('tree-rows.allow: no use for ' + ' | '.join(key))
if errors:
    raise SystemExit('\n'.join(errors))
rows = ['    { "%s", %s, %d, %dUL, "%s" },' % (n, w, v is not None, v or 0, f)
        for (n, w, v), f in sorted(infs.items(), key=str)]
text = ('static const TREE_DOC treeDocs[] = {\n' + '\n'.join(docs) + '\n};\nstatic const TREE_INF treeInfs[] = {\n'
        + '\n'.join(rows) + '\n};\n')
(out / 'tree_settings.inc').write_bytes(text.replace('\n', '\r\n').encode('ascii'))
print(f'tree settings: {len(docs)} documented, {len(rows)} written by INF files')
