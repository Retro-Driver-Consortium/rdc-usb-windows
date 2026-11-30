"""A device's name from its product string (README.md; docs/roadmap.md,
task 3.6): this project's package installed by its own installer, then a
device that no INF of Windows' own or of the package names, QEMU's
usb-serial (an FTDI FT232 by its ids, 0403:6001), plugged into a root port
of qemu-xhci, and the name the system shows for it read from the
configuration manager's tree and from its registry key.

  python run_names.py one --guest <profile> --base <image> --package <folder>
                          --e0cm <exe> --work <folder> --port N [--cdrom iso]
  python run_names.py summary --work <folder>

"one" is tests/guests/matrix/run_matrix.py's run with this folder's legs
and the device below. "summary" reads each reading's record and writes
names.txt in the work folder.
"""

import argparse
import json
import os
import re
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
import qemuguest as q      # noqa: E402
import run_matrix as rm    # noqa: E402

N_GUEST = os.path.join(HERE, 'guest')

# QEMU's usb-serial on root port 1, its back end a null character device
# given on the command line, and always-plugged: in a first attempt on
# 2000 without it, no device appeared under the root hub in the guest's
# tree. Its ids are FTDI's (0403:6001); no INF of the
# systems read here names them, and the package carries none.
SERIAL = {'driver': 'usb-serial', 'id': 'nser', 'bus': 'xh.0', 'port': '1', 'chardev': 'nserc',
          'always-plugged': True}
SERIAL_ID = r'USB\\VID_0403&PID_6001'


class Names(rm.Matrix):
    def prepare(self):
        super().prepare()
        os.remove(os.path.join(self.medium, 'E0DATA', 'BIG.BIN'))
        for f in os.listdir(N_GUEST):
            shutil.copy(os.path.join(N_GUEST, f), self.medium)
        for e in ('CMD', 'BAT'):
            os.replace(os.path.join(self.medium, 'NLEG.' + e), os.path.join(self.medium, 'E0LEG.' + e))

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'nm-' + self.a.guest
        return a + ['-chardev', 'null,id=nserc']

    def plug(self, what):
        if what != 'serial':
            return super().plug(what)
        if what in self.plugged:
            return
        r = q.qmp(self.qmp, 'device_add', dict(SERIAL), allow_error=True)
        self.plugged.add(what)
        time.sleep(2)
        # QEMU's own account of the device, its model description among it.
        self.note('plugged serial (%s): %s' % (r, q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))


# ---------------------------------------------------------------- summary

def evaluate(d):
    with open(os.path.join(d, 'result.json')) as f:
        rec = json.load(f)
    logs = {}
    ld = os.path.join(d, 'logs')
    if os.path.isdir(ld):
        for f in os.listdir(ld):
            with open(os.path.join(ld, f), encoding='latin-1') as h:
                logs[f[:-4]] = h.read()
    lines = rec.get('lines', [])
    res = {'install': next((l.split()[3] for l in lines if l.startswith('E0 EXIT install ')), '-')}
    tree = rm.tree_lines(logs, 'tree-names')
    dev = rm.find(tree, SERIAL_ID)
    res['tree'] = ['%s "%s" problem=%s' % (x[3], x[4], rm.problem(x)) for x in dev] or 'not in tree'
    ctl = rm.find(tree, r'^PCI\\VEN_1B36&DEV_000D')
    res['controller'] = ['"%s" problem=%s' % (x[4], rm.problem(x)) for x in ctl] or 'absent'
    reg = logs.get('reg-names', '')
    res['devicedesc'] = sorted(set(m for m in re.findall(r'^"DeviceDesc"="([^"]*)"', reg, re.M | re.I)))
    host = ' '.join(l for l in open(os.path.join(d, 'host.log'), encoding='latin-1') if 'plugged serial' in l)
    m = re.search(r'Product ([^,/]+?)(?:,| /|$)', host)
    res['qemu_product'] = m.group(1).strip() if m else '-'
    res['end'] = 'END seen' if any(l.startswith('E0 END') for l in lines) else 'did not reach END'
    return rec, res


def summary(work):
    out = {}
    text = []
    for name in sorted(os.listdir(work)):
        d = os.path.join(work, name)
        if not os.path.exists(os.path.join(d, 'result.json')):
            continue
        try:
            rec, res = evaluate(d)
        except Exception as e:
            rec, res = {}, {'error': str(e)}
        out[name] = res
        text.append('== %s (%s, %s s): %s' % (name, rec.get('system'), rec.get('seconds'), res.get('end')))
        for k in ('install', 'controller', 'qemu_product', 'tree', 'devicedesc'):
            text.append('  %-14s %s' % (k, res.get(k, '-')))
    with open(os.path.join(work, 'names.json'), 'w') as f:
        json.dump(out, f, indent=1)
    with open(os.path.join(work, 'names.txt'), 'w') as f:
        f.write('\n'.join(text) + '\n')
    print('\n'.join(text))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=rm.ORDER)
    for n in ('--base', '--package', '--e0cm', '--work'):
        o.add_argument(n, required=True)
    o.add_argument('--port', type=int, required=True)
    o.add_argument('--cdrom')
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--layout', choices=('qwerty', 'dvorak'))
    rm.add_leg_args(o)
    s = sub.add_parser('summary')
    s.add_argument('--work', required=True)
    a = ap.parse_args()
    if a.cmd == 'summary':
        summary(a.work)
        return 0
    r = Names(a)
    r.prepare()
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('reading %s' % ('ended (E0 END seen)' if ok else 'did not reach its end'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
