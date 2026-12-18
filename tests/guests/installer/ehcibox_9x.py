"""EHCI box reading on 98 SE and ME; see README.md, The EHCI box."""

import argparse
import json
import os
from pathlib import Path
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
sys.path.insert(0, HERE)
import run_matrix          # noqa: E402
import ehcibox_eval
import qemuguest as q
from ehcibox_rig import EhciMachine
sys.path.insert(0, os.path.join(HERE, '..', 'power'))
from run_power import Power

GUEST = os.path.join(HERE, 'guest')


class Ehci9x(EhciMachine, run_matrix.Matrix):
    # SETUP OK is followed by power-off; the next start applies hardware changes.
    setup_question_key = setup_restart_key = 'alt-n'

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        if getattr(self.a, 'standby_tool', None):
            args += ['-global', 'PIIX4_PM.disable_s3=0']
        if getattr(self.a, 'standby_uas', False):
            args += ['-device', 'qemu-xhci,id=uasxh,p2=4,p3=4']
            if tag != 'setup':
                args += ['-drive', 'if=none,id=uas9,format=qcow2,file=' + str(self.uas_disk),
                         '-device', 'usb-uas,id=uas9host,bus=uasxh.0,port=2,serial=UASSTANDBY9',
                         '-device', 'scsi-hd,bus=uas9host.0,drive=uas9,removable=on']
        return args

    def prepare(self):
        super().prepare()
        m = self.medium
        shutil.copy(os.path.join(GUEST, 'ELEG9.BAT'), os.path.join(m, 'E0LEG.BAT'))
        for f in ('E9ST.BAT', 'T9RUN.BAT'):
            shutil.copy(os.path.join(GUEST, f), m)
        if getattr(self.a, 'standby_tool', None):
            shutil.copy(self.a.standby_tool, os.path.join(m, 'PSLEEP.EXE'))
            shutil.copy(os.path.join(GUEST, 'E9SLP.BAT'), m)
            self.power = {}
        if getattr(self.a, 'standby_uas', False):
            src = Path(self.dir) / 'uas-source'
            src.mkdir()
            seed = bytes(range(256)) * 4096
            (src / 'UAS9.BIN').write_bytes(seed)
            (Path(m) / 'UAS9.BIN').write_bytes(seed)
            self.uas_disk = Path(self.dir) / 'uas9.qcow2'
            q.make_fat_image(self.qimg, src, str(self.uas_disk), disk_signature=0x39534155)
            (Path(m) / 'UAS9.ON').touch()
        for flag, on in (('EREFUSE.TXT', self.a.ehci_refuse), ('EALONE.TXT', self.a.ehci_alone),
                         ('EWAIT.TXT', self.a.ehci_box and self.a.guest == 'me')):
            if on:
                with open(os.path.join(m, flag), 'w') as f:
                    f.write('x\n')

    def install_seen(self):
        # After the enumeration start, walk any remaining hardware
        # wizard and let the leg control when the guest switches off.
        return any(l.startswith('E0 PHASE') or l == 'E0 NOTE restarting before the EHCI binding reading'
                   for l in self.all_lines()) or super().install_seen()

    def on_line(self, l, w):
        # The rig controls the restart once the poller starts the EHCI
        # leg, including the enumeration start.
        if l.startswith('E0 PHASE') or l == 'E0 NOTE ehci-preflight':
            run_matrix.Watch.installed = True
        if l == 'E0 WANT wake s3' and getattr(self.a, 'standby_tool', None):
            Power.wake_s3(self)
            return
        super().on_line(l, w)

    def finish(self):
        super().finish()
        p = os.path.join(self.dir, 'result.json')
        with open(p) as f:
            rec = json.load(f)
        want = rec.get('rand_sha256')
        back = {n: v == want for n, v in rec.get('stick_readback_sha256', {}).items()}
        if getattr(self.a, 'standby_tool', None):
            rec['power'] = self.power
            checks = standby_checks(self.all_lines(), self.logs(), self.power, back)
            if getattr(self.a, 'standby_uas', False):
                lines = self.all_lines()
                checks['same-mounted-uas'] = checks.pop('same-mounted-stick')
                checks['uas-before-and-after'] = all(
                    any(line.startswith('E0 CHECK ' + name + ' PASS ') for line in lines)
                    for name in ('uas-before-s3', 'uas-after-s3'))
            rec['standby_checks'] = checks
            self.ehcibox_verdict = 'PASS' if all(checks.values()) else 'FAIL'
            rec['ehcibox_verdict'] = self.ehcibox_verdict
            with open(p, 'w') as f:
                json.dump(rec, f, indent=1)
            for name, passed in checks.items():
                self.note('standby %s: %s' % (name, 'PASS' if passed else 'FAIL'))
            return
        cs = ehcibox_eval.checks(self.all_lines(), self.logs(), '9x', self.a.ehci_refuse,
                                 self.a.ehci_alone, back)
        v, bad = ehcibox_eval.verdict(cs)
        rec.update(ehcibox_checks=cs, ehcibox_verdict=v,
                   storage_checks=ehcibox_eval.storage_checks(self.all_lines(), back, '9x'))
        with open(p, 'w') as f:
            json.dump(rec, f, indent=1)
        self.ehcibox_verdict = v
        for c in cs:
            self.note('EHCI check %-40s %s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[c[1]], c[2]))
        self.note('EHCI verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))


def standby_checks(lines, logs, power, back):
    observed = {}
    for phase in ('devices', 'wake'):
        bind = ehcibox_eval.bindings(logs, phase, '9x')
        ehci = ehcibox_eval.selected(bind, ehcibox_eval.CTRL)
        companions = ehcibox_eval.selected(bind, ehcibox_eval.COMP)
        nodes = ehcibox_eval.tree(logs.get('tree-' + phase))
        healthy = [n for n in nodes if ehcibox_eval.healthy(n)]
        stick = {n['id'] for n in healthy if n['id'] == ehcibox_eval.STICK and
                 any(a in ehci for a in n['ancestors'])}
        keys = {n['id'] for n in healthy if 'keyboard' in n['name'].lower() and
                any(a in companions for a in n['ancestors'])}
        observed[phase] = (ehci, companions, stick, keys)
    initial = observed['devices']
    s3 = power.get('s3', {})
    return {
        'slept-and-woke': (s3.get('status') == 'suspended' and
                           s3.get('status_after') == 'running' and
                           'E0 EXIT suspend-s3 0' in lines),
        'same-mounted-stick': 'PSLEEP: retained read PASS' in logs.get('psleep-s3', ''),
        'same-ehci-and-companion-path': (
            len(initial[0]) == 1 and set(initial[0].values()) == {'rdcuehci'} and
            len(initial[1]) == 3 and set(initial[1].values()) <= {'uhcd', 'usbuhci'} and
            len(initial[2]) == 1 and bool(initial[3]) and initial == observed['wake']),
        'before-and-after-io': (all(any(l == 'E0 CHECK ' + key + ' PASS' or
                                      l.startswith('E0 CHECK ' + key + ' PASS ') for l in lines)
                                   for key in ('kbd', 'kbd-s3', 'stick-hs-write', 'stick-hs-read',
                                               'stick-s3-write', 'stick-s3-read')) and
                                all(back.get(file) for file in ('RAND1.BIN', 'RAND2.BIN'))),
        'end': 'E0 END standby' in lines,
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=['98se', 'me'])
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--package', required=True, help="make_pkg.py's proof folder")
    ap.add_argument('--e0cm', required=True, help='E0CM.EXE (tests/guests/build-e0cm.cmd)')
    ap.add_argument('--work', required=True, help='the working folder; <work>/<guest> must not exist')
    ap.add_argument('--port', type=int, required=True, help='QMP port (VNC on the next one)')
    em = ap.add_mutually_exclusive_group(required=True)
    em.add_argument('--ehci-box', action='store_true')
    em.add_argument('--ehci-refuse', action='store_true')
    ap.add_argument('--ehci-alone', action='store_true')
    ap.add_argument('--cdrom', help="the system's CD, offered to Windows' copy prompts as E:")
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--layout', choices=('qwerty', 'dvorak'))
    ap.add_argument('--standby-tool', help='read EHCI and its companions across S3 with PSLEEP.EXE')
    ap.add_argument('--standby-uas', action='store_true', help='retain a mounted xHCI UAS file across S3')
    a = ap.parse_args()
    if a.standby_uas and not a.standby_tool:
        ap.error('--standby-uas requires --standby-tool')
    if a.standby_tool and not a.ehci_box:
        ap.error('--standby-tool requires --ehci-box')
    a.sleep = 30
    if a.ehci_refuse and a.guest != '98se':
        ap.error('--ehci-refuse reads the NUSB USB 2.0 base on 98 SE')
    # The matrix's own arguments a reading without legs leaves unset.
    for k in ('legs', 'legs_only', 'rdcudev', 'ftdi', 'dbgview', 'ctllen'):
        setattr(a, k, None)
    a.flavour = 'release'
    r = Ehci9x(a)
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
    if not ok:
        return 1
    return 2 if getattr(r, 'ehcibox_verdict', 'PASS') != 'PASS' else 0


if __name__ == '__main__':
    sys.exit(main())
