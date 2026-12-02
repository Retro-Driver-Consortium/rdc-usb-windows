"""Run the matrix with regression triggers, or judge a saved reading."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import argparse
import json
import os
import re
import shutil
import sys

# Imports must not write caches into the imported rigs.
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
import run_matrix as rm
import legs
import x98_check as xc

EXTRA = {
    'x11e460': dict(kind='dev', values={'RdcUsbQemuPsiE460': 1}, ss=True),
    'x12busy': dict(kind='dev', values={'RdcUsbQemuStartHold': 3000}),
    'x12dead': dict(kind='dev', values={'RdcUsbInterruptMode': 0,
                                      'RdcUsbQemuDeadLine': 1}),
    'x31ring': dict(kind='dev', arg='big', values={'RdcUsbQemuHciVersion': 0x96,
                                                'RdcUsbXhciEventRingTrbs': 1024}),
    'x30aud': dict(kind='audio'),
}
for name in xc.NAMES:
    entry = dict(EXTRA[name], task='xHCI98', qemu=True, systems=legs.NT)
    if name in legs.LEGS and legs.LEGS[name] != entry:
        raise ValueError('leg collision: ' + name)
    legs.LEGS[name] = entry
    if name not in legs.ORDER:
        legs.ORDER.append(name)


class X98Reg(rm.Matrix):
    def superspeed(self):
        return bool(self.cur_leg and EXTRA.get(self.cur_leg['name'], {}).get('ss'))

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        if self.superspeed():
            old = 'qemu-xhci,id=xh,p2=4,p3=0'
            args[args.index(old)] = 'qemu-xhci,id=xh,p2=4,p3=4'
        if self.cur_leg and self.cur_leg['name'] == 'x12busy':
            # An attached device is needed while the boot-time hold lives.
            args += ['-device', 'usb-kbd,id=e0kbd,bus=xh.0,port=1,display=e0vga']
        return args

    def start(self, tag):
        proc = super().start(tag)
        if self.cur_leg and self.cur_leg['name'] == 'x12busy':
            self.plugged.add('kbd')
        return proc


def read_text(path):
    try:
        with open(path, 'rb') as f:
            return f.read().decode('ascii', errors='replace')
    except OSError:
        return ''


def check(folder):
    with open(os.path.join(folder, 'result.json')) as f:
        rec = json.load(f)
    profile = rec.get('profile', '')
    plan = {x['name']: x for x in rec.get('legs', [])}
    boots = rec.get('leg_boots') or {}
    checks = {}
    for line in rec.get('lines', []):
        m = re.match(r'E0 CHECK (\S+) (PASS|FAIL)\b', line)
        if m:
            # A later success must not hide an earlier failed check.
            key, value = m.groups()
            checks[key] = 'FAIL' if 'FAIL' in (checks.get(key), value) else value
    items = []
    for name in xc.NAMES:
        tag = boots.get(name)
        if tag is not None and (not re.fullmatch(r'[a-zA-Z0-9_-]+', str(tag))):
            raise ValueError('invalid start tag')
        text = read_text(os.path.join(folder, 'debugcon-%s.log' % tag)) if tag else ''
        audio = None
        if name == 'x30aud' and tag:
            try:
                audio = legs.analyse_wav(os.path.join(folder, 'audio-%s.wav' % tag))
            except (OSError, ValueError, EOFError):
                pass
        item = xc.judge(name, profile, text, tag is not None, checks,
                        plan.get(name, {}), rec, legs.start_records(text), audio)
        if name in plan and tag is None:
            item['detail'] = ['selected but no start recorded']
        items.append(item)
    report = '\n'.join('%s %s%s' % (x['verdict'], x['name'],
                         ': ' + '; '.join(x['detail']) if x['detail'] else '') for x in items) + '\n'
    for filename, content in (
            ('check.txt', report),
            ('check.json', json.dumps(dict(profile=profile, items=items), indent=2) + '\n')):
        with open(os.path.join(folder, filename), 'wb') as f:
            f.write(content.replace('\n', '\r\n').encode('ascii', errors='backslashreplace'))
    print(report, end='')
    judged = [x for x in items if x['name'] in plan or x['name'] in boots]
    return 0 if judged and all(x['verdict'] in ('PASS', 'N/A') for x in judged) else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest='cmd', required=True)
    one = sub.add_parser('one')
    one.add_argument('--guest', required=True, choices=legs.NT)
    for opt in ('base', 'package', 'e0cm', 'work'):
        one.add_argument('--' + opt, required=True)
    one.add_argument('--port', required=True, type=int)
    one.add_argument('--cdrom')
    one.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    one.add_argument('--layout', choices=('qwerty', 'dvorak'))
    rm.add_leg_args(one)
    one.set_defaults(legs=','.join(xc.NAMES), legs_only=True, xhci98=None)
    judge = sub.add_parser('check')
    judge.add_argument('--dir', required=True)
    a = ap.parse_args()
    if a.cmd == 'check':
        return check(a.dir)
    if a.flavour != 'qemu':
        ap.error('these legs require --flavour qemu')
    if a.legs == 'all':
        a.legs = ','.join(xc.NAMES)
    if not a.legs or any(n not in EXTRA for n in a.legs.split(',')):
        ap.error("--legs must name this rig's legs")
    rm.check_package(a.package)
    rig = X98Reg(a)
    rig.prepare()
    ended = False
    try:
        rig.setup_boot()
        ended = rig.leg()
    except Exception as exc:
        rig.note('stopped: %s' % exc)
    finally:
        rig.finish()
    return 0 if check(rig.dir) == 0 and ended else 1


if __name__ == '__main__':
    sys.exit(main())
