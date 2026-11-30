"""Reads RDDET reports (guest/rddet.c) and condenses each to one row per
PCI USB host controller: what identifies it, what binds it, whether it is
started, and the answer of the rule written in
docs/testing/usb-stack-detection-facts.md.

  python condense.py REPORT.txt [...]          one table per report
  python condense.py --json OUT.json REPORT.txt [...]

Also a module: parse(text) gives the report as a dict, verdict(c, family)
the rule's answer for one controller.
"""

import argparse
import json
import os
import re
import sys

CR_SUCCESS = 0


def _val(rest):
    """'[t7 n146] a | b {2 items}' -> (type, length, text)."""
    m = re.match(r'\[t(\d+) n(\d+)\] ?(.*)$', rest)
    if not m:
        return None, None, rest
    return int(m.group(1)), int(m.group(2)), m.group(3)


def items(text, typ):
    if text is None:
        return []
    if typ == 7:
        text = re.sub(r' \{\d+ items\}$', '', text)
        return [x for x in text.split(' | ') if x]
    return [x for x in text.split(',') if x]


def parse(text):
    r = {'header': {}, 'pci': [], 'controllers': [], 'devices': [], 'services': {}, 'files': {},
         'dyn': [], 'tree': [], 'legacy': [], 'end': False}
    sec = None
    cur = None
    sub = None
    for raw in text.splitlines():
        line = raw.rstrip('\r')
        if line.startswith('RDDET END'):
            r['end'] = True
            continue
        if line.startswith('RDDET 1 '):
            m = re.match(r'RDDET 1 platform (\S+) version (\S+) build (\d+) csd "(.*)" wow64 (\d)', line)
            if m:
                r['header'].update(platform=m.group(1), version=m.group(2), build=int(m.group(3)),
                                   csd=m.group(4), wow64=int(m.group(5)))
            continue
        if line.startswith('os.') and ' = ' in line:
            k, v = line[3:].split(' = ', 1)
            r['header'][k] = _val(v)[2]
            continue
        if line.startswith('runtime '):
            r['header']['runtime'] = line[8:]
            continue
        m = re.match(r'^\[(\w+)(?: (.*))?\]$', line)
        if m:
            sec = m.group(1)
            sub = None
            if sec == 'controller':
                cur = {'instance': m.group(2), 'reg': {}, 'profile': {}, 'driverkey': None, 'drv': {},
                       'files': [], 'service': None, 'svc': {}, 'svc_state': None, 'filters': [],
                       'cm': {}, 'cm_node': None, 'cm_locate': [], 'children': [], 'type_reg': None,
                       'type_cm': None}
                r['controllers'].append(cur)
            elif sec == 'device':
                cur = {'instance': m.group(2), 'reg': {}, 'driverkey': None, 'drv': {}, 'files': [],
                       'cm_node': None}
                r['devices'].append(cur)
            continue
        if sec == 'pci' and line.startswith('pci '):
            r['pci'].append(line[4:])
        elif sec in ('controller', 'device'):
            if line.startswith('reg.') and ' = ' in line:
                k, v = line[4:].split(' = ', 1)
                cur['reg'][k] = _val(v)
            elif line.startswith('profile.') and ' = ' in line:
                k, v = line[8:].split(' = ', 1)
                cur['profile'][k] = _val(v)
            elif line.startswith('type.reg '):
                cur['type_reg'] = line[9:]
            elif line.startswith('type.cm '):
                cur['type_cm'] = line[8:]
            elif line.startswith('driverkey '):
                cur['driverkey'] = line[10:]
                sub = 'drv'
            elif line.startswith('service '):
                if line.startswith('service state '):
                    cur['svc_state'] = line[14:]
                else:
                    cur['service'] = line[8:]
                    sub = 'svc'
            elif line.startswith('filter service '):
                cur['filters'].append(line[15:])
                sub = None
            elif line.startswith('  ') and ' = ' in line and sub in ('drv', 'svc') and not line.startswith('  grandchild'):
                k, v = line.strip().split(' = ', 1)
                cur[sub][k] = _val(v)
            elif line.startswith('file ') or line.startswith('filter file '):
                cur['files'].append(line.split('file ', 1)[1])
            elif line.startswith('cm.locate'):
                cur['cm_locate'].append(line[10:])
            elif line.startswith('cm.node '):
                cur['cm_node'] = line[8:]
            elif line.startswith('cm.') and ' = ' in line:
                k, v = line[3:].split(' = ', 1)
                name = k.split(' ', 1)[0]
                if v.startswith('! cr'):
                    cur['cm'][name] = ('cr', int(v.split()[-1]), None)
                else:
                    cur['cm'][name] = _val(v)
            elif line.startswith('child.node '):
                cur['children'].append({'node': line[11:], 'props': {}, 'grand': []})
            elif line.startswith('child.') and ' = ' in line and cur['children']:
                k, v = line[6:].split(' = ', 1)
                cur['children'][-1]['props'][k.split(' ', 1)[0]] = None if v.startswith('! cr') else _val(v)
            elif line.startswith('  grandchild.node ') and cur['children']:
                cur['children'][-1]['grand'].append(line[18:])
        elif sec == 'services':
            if line.startswith('service ') and not line.startswith('service state'):
                sub = line[8:].split(' ')[0]
                r['services'][sub] = {'line': line[8:], 'values': {}, 'state': None, 'file': None}
            elif line.startswith('service state') and sub:
                r['services'][sub]['state'] = line[14:]
            elif line.startswith('  ') and ' = ' in line and sub:
                k, v = line.strip().split(' = ', 1)
                r['services'][sub]['values'][k] = _val(v)
            elif line.startswith('file ') and sub:
                r['services'][sub]['file'] = line[5:]
        elif sec == 'files':
            if line.startswith('file '):
                path = line[5:].split(' ', 1)[0]
                r['files'][path] = line[5 + len(path) + 1:]
            else:
                r['files'].setdefault('_listing', []).append(line)
        elif sec == 'dyn' and line.startswith('dyn '):
            r['dyn'].append(line[4:])
        elif sec == 'tree' and line.strip():
            r['tree'].append(line)
        elif sec == 'legacy':
            r['legacy'].append(line)
    return r


def node_state(text):
    """'ID status 0x.. problem N (cr C)' -> (status, problem, cr)."""
    m = re.search(r'status 0x([0-9A-Fa-f]+) problem (\d+) \(cr (\d+)\)', text or '')
    if not m:
        return None
    return int(m.group(1), 16), int(m.group(2)), int(m.group(3))


DN_STARTED = 0x00000008
DN_HAS_PROBLEM = 0x00000400
DN_DISABLEABLE = 0x00002000


def summary(c, family):
    """The facts of one controller the rule reads."""
    reg = c['reg']
    hw = items(reg.get('HardwareID', (None, None, None))[2], reg.get('HardwareID', (None,))[0])
    cid = items(reg.get('CompatibleIDs', (None, None, None))[2], reg.get('CompatibleIDs', (None,))[0])
    drv = reg.get('Driver', (None, None, None))[2]
    svc = reg.get('Service', (None, None, None))[2]
    present = any(l.endswith(' ok') for l in c['cm_locate']) and not any('phantom ok' in l for l in c['cm_locate'])
    phantom = any('phantom ok' in l for l in c['cm_locate'])
    st = node_state(c['cm_node']) if c['cm_node'] else None
    cmhw = c['cm'].get('HardwareID')
    cmcid = c['cm'].get('CompatibleIDs')
    driverkey_ok = (bool(drv) and c['driverkey'] is not None and 'absent' not in c['driverkey']
                    and not c['driverkey'].startswith('('))
    files = c['files']
    image = [f for f in files if not f.lower().split(' ')[0].endswith('.inf')]
    image_ok = bool(image) and all(' present ' in f for f in image)
    prof = c['profile'].get('CSConfigFlags')
    return dict(
        instance=c['instance'], type_reg=c['type_reg'], type_cm=c['type_cm'],
        hw_n=len(hw), cid_n=len(cid), hw_type=reg.get('HardwareID', (None,))[0],
        cm_hw_n=len(items(cmhw[2], cmhw[0])) if cmhw and cmhw[0] not in (None, 'cr') else None,
        cm_cid_n=len(items(cmcid[2], cmcid[0])) if cmcid and cmcid[0] not in (None, 'cr') else None,
        driver=drv, service=svc, driverkey=driverkey_ok,
        provider=c['drv'].get('ProviderName', (None, None, None))[2],
        infpath=c['drv'].get('InfPath', (None, None, None))[2],
        ntmp=c['drv'].get('NTMPDriver', (None, None, None))[2],
        devloader=c['drv'].get('DevLoader', (None, None, None))[2],
        image=image, image_ok=image_ok,
        configflags=reg.get('ConfigFlags', (None, None, None))[2],
        csconfigflags=prof[2] if prof else None,
        present=present, phantom=phantom,
        status=st[0] if st else None, problem=st[1] if st else None,
        svc_state=c['svc_state'],
        children=[ch['node'] for ch in c['children']],
    )


def verdict(s, family):
    """The rule (docs/testing/usb-stack-detection-facts.md), per family:
    served, bound but failed, not served, not present, cannot be read."""
    if family == 'ntold':
        return 'cannot be read'
    if s['type_reg'] is None:
        return 'cannot be read'
    if not s['present']:
        return 'not present'
    if s['status'] is None:
        return 'cannot be read'
    started = bool(s['status'] & DN_STARTED)
    prob = s['problem']
    bound = bool(s['driver']) and s['driverkey'] and (family == '9x' or bool(s['service']))
    if bound and started and prob == 0:
        # 9x: started is not enough; the NTMPDriver file must be there
        # (98 SE read started with usbehci.sys already deleted).
        if family == '9x' and not s['image_ok']:
            return 'bound, driver file missing'
        return 'served'
    if bound and prob == 22:
        return 'bound, disabled (problem 22)'
    if bound and not started:
        return 'bound but failed (problem %d)' % prob
    if not bound:
        return 'not served (problem %d)' % prob
    return 'cannot be read'


def family(r):
    """'9x', 'nt' (2000 and later) or 'ntold' (NT 3.51 and 4.0: NT 4.0 has a
    configuration manager, but its tree holds legacy nodes only)."""
    if r['header'].get('platform') == '9x':
        return '9x'
    try:
        major = int(str(r['header'].get('version', '0')).split('.')[0])
    except ValueError:
        major = 0
    return 'nt' if major >= 5 else 'ntold'


def short(inst):
    m = re.match(r'PCI\\VEN_(\w{4})&DEV_(\w{4})[^\\]*\\(.*)$', inst or '', re.I)
    return '%s:%s %s' % (m.group(1), m.group(2), m.group(3)) if m else inst


def table(path, r):
    fam = family(r)
    out = ['# %s: %s %s build %s %s' % (os.path.basename(path), r['header'].get('platform'),
                                         r['header'].get('version'), r['header'].get('build'),
                                         r['header'].get('csd'))]
    for c in r['controllers']:
        s = summary(c, fam)
        out.append('%-28s %-5s reg[%s] cm[%s] drv=%s svc=%s key=%s prov=%s img=%s cf=%s cs=%s pres=%s st=%s pr=%s -> %s' % (
            short(s['instance']), (s['type_reg'] or '').split()[-1], '%d/%d t%s' % (s['hw_n'], s['cid_n'], s['hw_type']),
            '%s/%s' % (s['cm_hw_n'], s['cm_cid_n']), s['driver'], s['service'], int(bool(s['driverkey'])),
            s['provider'], ','.join(os.path.basename(f.split(' ')[0]) + (':ok' if ' present ' in f else ':ABSENT') for f in s['image']) or '-',
            s['configflags'], s['csconfigflags'], int(s['present']) if not s['phantom'] else 'phantom',
            '0x%08X' % s['status'] if s['status'] is not None else '-', s['problem'], verdict(s, fam)))
    return '\n'.join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--json')
    ap.add_argument('reports', nargs='+')
    a = ap.parse_args()
    allr = {}
    for p in a.reports:
        with open(p, 'rb') as f:
            text = f.read().decode('latin-1')
        r = parse(text)
        allr[p] = r
        print(table(p, r))
        print()
    if a.json:
        with open(a.json, 'w') as f:
            json.dump(allr, f, indent=1)


if __name__ == '__main__':
    sys.exit(main())
