"""The driver's log read on one guest (roadmap task 2.7; README.md): this
project's package installed by its own installer, then one start at each
setting - the install's level 2 with RdcUsbLogDebugView 0, then levels 0 to
4 with RdcUsbLogDebugView 1, then level 4 with it 0 - each with DebugView capturing, a stick
plugged and written, and the USB Tree's report; the settings changed with
the Tree's own /setlevel and /set. Where the out disk has no drive letter
(as on 7), the report and the DebugView log come over COM1 instead.

  python run_logs.py one --guest <profile> --base <image> --package <folder>
                         --e0cm <exe> --dbgview <Dbgview.exe> --work <folder>
                         --port N [--cdrom iso] [--dbgview6 <Dbgview.exe>]
  python run_logs.py again --guest <profile> --base <image> --package <folder>
                           --e0cm <exe> --work <folder> --port N [--cdrom iso]
  python run_logs.py check --dir <work>/<profile>

"one" is tests/guests/tree/run_tree.py's run (and through it
tests/guests/matrix/run_matrix.py's) with this folder's legs and DebugView
on the medium; the out disk is the tree rig's. --dbgview is DebugView's
program, which no file here names or carries (README.md, "DebugView");
--dbgview6 the later one, which the leg runs on Vista and 7.
"again" is one more start of a reading that stopped before its end, as
run_matrix.py's. "check" reads the out disk back into files/ and writes check.txt: for each
start, what the report's "RDC USB driver log" section says and holds, and
how many lines DebugView logged and how many of them are shaped as the
driver's records (label=value). A start whose report holds no "RDC USB driver
log" section is printed as NOT READ, with no counts.
"""

import argparse
import hashlib
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, os.path.join(HERE, '..', 'tree'))
import run_matrix as rm    # noqa: E402
import run_tree as rt      # noqa: E402

L_GUEST = os.path.join(HERE, 'guest')

# The starts, in order: name, RdcUsbLogVerbosity, RdcUsbLogDebugView.
STARTS = [('2D0', 2, 0), ('0D1', 0, 1), ('1D1', 1, 1), ('2D1', 2, 1), ('3D1', 3, 1), ('4D1', 4, 1),
          ('4D0', 4, 0)]

# A record of the driver's log as the ring holds it: a label, "=", eight hex
# digits; and the labels whose value is an address, the records level 4
# alone keeps (XhciLogNoteAddress in src/wdm and the core).
RECORD = re.compile(r'[a-z][a-z0-9_.]*=[0-9A-F]{8}')
ADDRESS = re.compile(r'(start\.bar|start\.common\.pa|start\.ok|evt\.ring\.pa|pirq\.rcba|noroute\.rcba)=')


class Logs(rt.Tree):
    def prepare(self):
        super().prepare()
        for f in os.listdir(L_GUEST):
            shutil.copy(os.path.join(L_GUEST, f), self.medium)
        for e in ('CMD', 'BAT'):
            os.replace(os.path.join(self.medium, 'LLEG.' + e), os.path.join(self.medium, 'E0LEG.' + e))
        shutil.copy(self.a.dbgview, os.path.join(self.medium, 'DBGVIEW.EXE'))
        if self.a.dbgview6:
            shutil.copy(self.a.dbgview6, os.path.join(self.medium, 'DBGV6.EXE'))
            self.note('the later DebugView on the medium: %s' % rt.hashlib.sha256(
                open(self.a.dbgview6, 'rb').read()).hexdigest())
        self.note('DebugView on the medium: %s' % rt.hashlib.sha256(
            open(self.a.dbgview, 'rb').read()).hexdigest())

    def qemu_args(self, tag):
        a = super().qemu_args(tag)
        a[a.index('-name') + 1] = 'lg-' + self.a.guest
        return a


# ---------------------------------------------------------------- check

def section(text):
    """The report's "RDC USB driver log" section, as the device report
    nests it ("Driver log (rdcuxhci)", each line behind "| "): its lines
    with that prefix taken off."""
    lines = text.replace('\r', '').split('\n')
    for i, l in enumerate(lines):
        k = l.find('RDC USB driver log')
        if k < 0 or '|' not in l[:k]:
            continue
        pre = l[:k]
        out = [l[k:]]
        for m in lines[i + 1:]:
            if not m.startswith(pre.rstrip()):
                break
            out.append(m[len(pre):] if m.startswith(pre) else '')
        return out
    return []


def log_lines(sec):
    """The records under "Log (... records ...):" in the section: the
    lines shaped as a record, the notes in brackets left out."""
    out = []
    on = False
    for l in sec:
        if l.startswith('  Log ('):
            on = True
            continue
        if on and RECORD.match(l.strip()):
            out.append(l.strip())
    return out


def check(a):
    d = a.dir
    qimg = os.path.join(os.path.dirname(shutil.which('qemu-img') or ''), 'qemu-img.exe')
    if not os.path.exists(qimg):
        qimg = 'qemu-img'
    keep = os.path.join(d, 'files')
    if os.path.exists(os.path.join(d, 'out.qcow2')):
        files = rt.fat_root(qimg, os.path.join(d, 'out.qcow2'), d)
        os.makedirs(keep, exist_ok=True)
        for n, b in files.items():
            with open(os.path.join(keep, n), 'wb') as f:
                f.write(b)
    else:
        files = dict((n, open(os.path.join(keep, n), 'rb').read()) for n in os.listdir(keep))
    # A start whose report and DebugView log went over COM1 (no out disk):
    # taken from the record's logs.
    ld = os.path.join(d, 'logs')
    for name, _, _ in STARTS:
        for k, n in (('rep-', 'REP%s.TXT'), ('dv-', 'DV%s.LOG')):
            p = os.path.join(ld, k + name + '.txt')
            if (n % name) not in files and os.path.exists(p):
                files[n % name] = open(p, 'rb').read()
    out = []
    say = out.append
    for n in sorted(files):
        say('%-14s %8d  %s' % (n, len(files[n]), hashlib.sha256(files[n]).hexdigest()))
    for name, level, dv in STARTS:
        say('')
        say('== start %s: RdcUsbLogVerbosity %d, RdcUsbLogDebugView %d' % (name, level, dv))
        rep = files.get('REP%s.TXT' % name)
        if rep is None:
            say('  report: not on the out disk')
            sec = []
        else:
            text = rep.decode('latin-1')
            sec = section(text)
            if not sec:
                say('  report: NOT READ: missing or unreadable driver-log section (%d bytes)' % len(rep))
                sec = None
            for l in (sec or []):
                if re.match(r'\s+(Build|Version|Recording|RdcUsbLogVerbosity|Level 4|\(RdcUsbLogDebugView|\(empty|Log \(|\(\d+ of \d+ nonzero)', l):
                    say('  report: ' + l.strip())
            if sec:
                say('  report: %d log records shown; PORTSC table in the file: %s; channel refused (status 6): %s' % (
                    len(log_lines(sec)), 'yes' if re.search(r'^\s+port\s+PORTSC', text, re.M) else 'no',
                    'yes' if 'status 6' in text else 'no'))
                addr = [l for l in log_lines(sec) if ADDRESS.match(l)]
                say('  report: %d log records of the address labels, first: %s' % (len(addr), addr[:4]))
        dvl = files.get('DV%s.LOG' % name)
        if dvl is None:
            say('  DebugView: no log on the out disk')
            continue
        text = dvl.decode('latin-1').replace('\r', '')
        lines = [l for l in text.split('\n') if l.strip()]
        say('  DebugView: %d lines' % len(lines))
        recs = [l for l in lines if RECORD.search(l)]
        say('  DebugView: %d lines shaped as the driver records (label=value), %d of the address labels' % (
            len(recs), len([l for l in recs if ADDRESS.match(RECORD.search(l).group(0))])))
        for l in lines[:12]:
            say('    | ' + l[:160])
    text = '\n'.join(out) + '\n'
    with open(os.path.join(d, 'check.txt'), 'w') as f:
        f.write(text)
    print(text)
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    o = sub.add_parser('one')
    o.add_argument('--guest', required=True, choices=rm.ORDER)
    for n in ('--base', '--package', '--e0cm', '--dbgview', '--work'):
        o.add_argument(n, required=True)
    o.add_argument('--dbgview6', help='the later DebugView, run on Vista and 7')
    o.add_argument('--port', type=int, required=True)
    o.add_argument('--cdrom')
    o.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    o.add_argument('--layout', choices=('qwerty', 'dvorak'))
    rm.add_leg_args(o, skip=('--dbgview',))
    g = sub.add_parser('again')
    g.add_argument('--guest', required=True, choices=rm.ORDER)
    for n in ('--base', '--package', '--e0cm', '--work'):
        g.add_argument(n, required=True)
    g.add_argument('--port', type=int, required=True)
    g.add_argument('--cdrom')
    g.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    g.add_argument('--layout', choices=('qwerty', 'dvorak'))
    g.add_argument('--deadline', type=int, default=3600)
    c = sub.add_parser('check')
    c.add_argument('--dir', required=True)
    a = ap.parse_args()
    if a.cmd == 'one' and a.guest in ('vista', '7') and not a.dbgview6:
        ap.error('--dbgview6 is required on vista and 7')
    if a.cmd == 'check':
        return check(a)
    if a.cmd == 'again':
        # One more start of a reading that stopped before its end, as
        # run_matrix.py's again, with this folder's legs put on the medium
        # again first.
        d = os.path.join(os.path.abspath(a.work), a.guest, 'medium')
        for e in ('CMD', 'BAT'):
            shutil.copy(os.path.join(L_GUEST, 'LLEG.' + e), os.path.join(d, 'E0LEG.' + e))
        rm.Matrix = Logs
        return rm.again(a)
    r = Logs(a)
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
