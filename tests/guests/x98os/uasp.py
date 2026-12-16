"""Backported UASPStor guest procedure; external payload stays in run media."""
import os
import shutil
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
from rigcore import tree_report

HWID = r'USB\Class_08&SubClass_06&Prot_62'


def devices(disk):
    # StoreJet creates its own scsi-hd child from the drive property.
    return ['-drive', 'if=none,id=uasdisk,format=raw,file=' + disk,
            '-device', 'usb-uas-storejet,id=uas,bus=xh.0,port=1,drive=uasdisk,serial=UASPTEST01']


def missing(a):
    paths = [('base', a.base), ('model binary', a.qemu),
             ('certificate', os.path.join(a.package, 'rdcutest.cer')),
             ('x64 driver', os.path.join(a.package, 'nt-x64', 'rdcuxhci.sys')),
             ('x64 INF', os.path.join(a.package, 'nt-x64', 'rdcuxhci.inf')),
             ('x64 catalog', os.path.join(a.package, 'nt-x64', 'rdcuxhci.cat')),
             ('x64 device tool', os.path.join(a.rdcudev or '', 'RDCUDEV.EXE'))]
    if not a.uasp_pack or not os.path.isdir(a.uasp_pack):
        return ['external UASP pack missing']
    paths += [('UASP INF', os.path.join(a.uasp_pack, 'uaspstor.inf')),
              ('UASP driver', os.path.join(a.uasp_pack, 'uaspstor.sys'))]
    absent = [label + ' missing' for label, path in paths if not os.path.isfile(path)]
    if not absent and not amd64(os.path.join(a.rdcudev, 'RDCUDEV.EXE')):
        absent.append('device tool is not AMD64')
    return absent


def amd64(path):
    import struct
    try:
        with open(path, 'rb') as f:
            data = f.read()
        at = struct.unpack_from('<I', data, 60)[0]
        return data[:2] == b'MZ' and data[at:at + 4] == b'PE\x00\x00' and struct.unpack_from('<H', data, at + 4)[0] == 0x8664
    except (OSError, struct.error):
        return False


def stage(rig, medium):
    shutil.copytree(rig.a.uasp_pack, os.path.join(medium, 'UASP'))
    shutil.copy(os.path.join(rig.a.rdcudev, 'RDCUDEV.EXE'), medium)
    if rig.a.tree:
        shutil.copy(rig.a.tree, os.path.join(medium, 'RDCUTR64.EXE'))
    for name in ('uasp_probe.ps1', 'uasp_bind.ps1'):
        shutil.copy(os.path.join(os.path.dirname(__file__), name), medium)
    with open(os.path.join(rig.dir, 'uas.raw'), 'wb') as f:
        f.truncate(128 * 1024 * 1024)
    import hashlib
    manifest = []
    for root, _, files in os.walk(os.path.join(medium, 'UASP')):
        for name in sorted(files):
            path = os.path.join(root, name)
            with open(path, 'rb') as f:
                digest = hashlib.sha256(f.read()).hexdigest()
            manifest.append(digest + ' ' + os.path.relpath(path, medium))
    with open(os.path.join(rig.dir, 'uasp-payload.txt'), 'w') as f:
        f.write('\n'.join(manifest))


def script():
    with open(os.path.join(os.path.dirname(__file__), 'uasp_leg.cmd'), encoding='ascii', newline='') as f:
        return f.read()


def judge(rec, logs):
    bad, absent = [], []
    lines = rec.get('lines', [])
    begin, end = 'E0 LEG x50uasp begin', 'E0 LEG x50uasp end'
    if lines.count(begin) != 1 or lines.count(end) != 1:
        absent.append('unique completed guest procedure')
    elif lines.index(begin) >= lines.index(end):
        bad.append('invalid procedure order')
    for key, expected in [('signing-cert', '0 0'), ('signing-bcdedit', '0'), ('install', None),
                          ('uasp-update', None)]:
        got = [s[len('E0 EXIT ' + key + ' '):] for s in lines if s.startswith('E0 EXIT ' + key + ' ')]
        if len(got) != 1:
            absent.append('operation ' + key)
        elif got[0] not in (('0', '3') if expected is None else (expected,)):
            bad.append('operation failed: ' + key + ' ' + got[0])
    tag = 'x50uasp-probe'
    first, last = 'E0 LOG-BEGIN ' + tag, 'E0 LOG-END ' + tag
    if (lines.count(first) != 1 or lines.count(last) != 1 or
            any(k.startswith(tag + '_') for k in logs)):
        absent.append('unique complete probe log')
    elif begin in lines and end in lines and not (lines.index(begin) < lines.index(first) < lines.index(last) < lines.index(end)):
        bad.append('probe outside procedure')
    for key in ('x50uasp-probe',):
        got = [v for v in lines if v.startswith('E0 EXIT ' + key + ' ')]
        if got != ['E0 EXIT ' + key + ' 0']:
            (bad if got else absent).append('probe operation failed or missing')
    tree_tag = 'tree-x50uasp-cold'
    if (lines.count('E0 LOG-BEGIN ' + tree_tag) != 1 or
            lines.count('E0 LOG-END ' + tree_tag) != 1):
        absent.append('complete cold devnode snapshot')
    import judge as common
    rows = common.tree(logs.get('tree-x50uasp-cold', ''))
    for prefix in (r'PCI\VEN_1B36&DEV_000D', r'USB\VID_174C&PID_5106'):
        found = [v for v in rows if v['id'].startswith(prefix)]
        if len(found) != 1:
            (bad if rows else absent).append('one cold devnode ' + prefix)
        elif found[0]['problem'] != 0 or not (found[0]['status'] or 0) & 8:
            bad.append('cold devnode not started: ' + prefix)
    text = logs.get(tag, '')
    if re.search(r'^FAIL ', text, re.M):
        bad.append('guest probe: ' + '; '.join(s for s in text.splitlines() if s.startswith('FAIL ')))
    required = ['OS 6.1.7601 64', 'HCD rdcuxhci STARTED', 'UAS UASPStor STARTED',
                'DISK UASPTEST01 VERIFIED', 'FORMAT PASS']
    required += ['ROUND %d 16777216 PASS' % n for n in range(1, 5)]
    required += ['PROBE COMPLETE']
    for marker in required:
        if text.splitlines().count(marker) != 1:
            absent.append(marker)
    if rec.get('host_errors'):
        absent.append('host collection error')
    report = logs.get('x50uasp-report', '')
    part = tree_report.controller_part(report)
    pci = r'PCI\VEN_1B36&DEV_000D'
    if part is None:
        blocks = re.split(r'USB host controller \(', report, flags=re.I)[1:]
        selected = [v for v in blocks if re.search(r'Instance ID:\s*' + re.escape(pci), v, re.I)
                    and re.search(r'Opened as:\s*\S+', v)]
    else:
        selected = [entry for instance, entry in tree_report.controller_entries(part)
                    if instance.startswith(pci) and re.search(r'(?m)^rdcuxhci driver log\r?$', entry)]
    counter_text = selected[0] if len(selected) == 1 else ''
    counts = re.findall(r'\(\d+ of (\d+) nonzero\.\)', counter_text)
    readable = any(int(v) >= 320 for v in counts)
    counters = {'report_retained': bool(report), 'readable': readable}
    for key in ('UsbdxV1Answered', 'UsbdxStreamOpens', 'XferShortRefused'):
        values = re.findall(key + r'\s*[:=]?\s+(\d+)', counter_text)
        counters[key] = int(values[0]) if len(values) == 1 else (0 if readable else None)
    if counters['XferShortRefused']:
        bad.append('short transfers refused')
    if readable and not counters['UsbdxV1Answered']:
        bad.append('V1 interface was not answered')
    return dict(name='x50uasp', verdict='FAIL' if bad else ('NOT READ' if absent else 'PASS'),
                detail=bad + absent,
                counters=counters)
