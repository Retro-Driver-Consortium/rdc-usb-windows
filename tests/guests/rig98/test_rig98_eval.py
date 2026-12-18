"""Host self-test of rig98_eval.py and rig98_plan.py: the formats they parse
and the guest scripts' names, each check read with a sample that passes and
with an altered copy of it that must fail (python test_rig98_eval.py; no
guest, no QEMU).
"""

import os
import sys
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rig98_eval as ev      # noqa: E402
import rig98_plan as plan    # noqa: E402

fails = []
count = [0]


def check(name, cond, detail=''):
    count[0] += 1
    if not cond:
        fails.append('%s %s' % (name, detail))
        print('FAIL', name, detail)


def pci(dev, drv):
    return ('[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_8086&DEV_%s&SUBSYS_11001AF4&REV_00\\BUS_00&DEV_1D&FUNC_00]\r\n'
            '"Driver"="USB\\\\%s"\r\n"DeviceDesc"="x"\r\n\r\n' % (dev, drv))


def cls(num, desc):
    return ('[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\%s]\r\n'
            '"DriverDesc"="%s"\r\n\r\n' % (num, desc))


PCI_OK = 'REGEDIT4\r\n\r\n' + pci('293A', '0003') + pci('2934', '0000') + pci('2935', '0001') + pci('2936', '0002')
CLS_OK = ('REGEDIT4\r\n\r\n' + cls('0000', 'USB Universal Host Controller') + cls('0001', 'USB Universal Host Controller')
          + cls('0002', 'USB Universal Host Controller') + cls('0003', 'USB 2.0 Enhanced Host Controller (RDC)'))
DYN_OK = ('REGEDIT4\r\n\r\n[HKEY_DYN_DATA\\Config Manager\\Enum\\C1234567]\r\n"HardWareKey"="PCI\\\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_00\\\\BUS_00&DEV_1D&FUNC_07"\r\n'
          '"Problem"=hex:00,00,00,00\r\n"Status"=hex:ce,6a,88,19\r\n')
SNAP = {'enum-pci': PCI_OK, 'class-usb': CLS_OK, 'dyn': DYN_OK, 'drivers': ' RDCUEHCI SYS   110,813\n',
        'enum-usb': '[HKEY_LOCAL_MACHINE\\Enum\\USB\\VID_46F4&PID_0001\\RDSTICK0001]\r\n'}
LOGOK = 'EHCI: found at 00:1d.7\nEHCI: device 0: 46f4:0001 class 00, high speed, EHCI port 3\nEHCI: started, 6 ports\n'
LINES = ['RD KBD K123456', 'RD CHECK stick-write PASS D:\\x', 'RD CHECK stick-read PASS', 'RD END']


def status(r):
    return r['status']


# ---- the guest's lines
t = 'x\r\nRD NOTE a\r\nRD LOG-BEGIN inst1-dyn\r\n[k]\r\nRD LOG-END inst1-dyn\r\nRD CHECK a-b FAIL why\r\nRD CHECK a-b PASS\r\n'
lines, logs = ev.split_serial(t)
check('split lines', lines == ['RD NOTE a', 'RD CHECK a-b FAIL why', 'RD CHECK a-b PASS'], lines)
check('split log', logs == {'inst1-dyn': '[k]'}, logs)
check('checks later wins', ev.checks(lines) == {'a-b': 'PASS'}, ev.checks(lines))
check('token', ev.token_arrived(['RD KBD K1'], 'K1') and not ev.token_arrived(['RD KBD K12'], 'K1'))
check('snap_logs', ev.snap_logs({'use-dyn': 'a', 'inst1-dyn': 'b'}, 'use') == {'dyn': 'a'})

# ---- the registry
b = ev.reg_blocks(PCI_OK)
check('reg_blocks keys', len(b) == 4, len(b))
check('pci_key', ev.pci_key(b, ('8086', '293A')) is not None and ev.pci_key(b, ('8086', '9999')) is None)
check('class_key', ev.class_key(ev.reg_blocks(CLS_OK), 'USB\\0003')['DriverDesc'].endswith('(RDC)'))
check('hex continuation', ev.reg_blocks('[K]\r\n"v"=hex:00,01,\\\r\n  02\r\n')['K']['v'] == 'hex:00,01,02')
check('problem 0', ev.problem_of(DYN_OK, 'VEN_8086&DEV_293A') == 0)
check('problem 28', ev.problem_of(DYN_OK.replace('hex:00,00,00,00', 'hex:1c,00,00,00'), 'VEN_8086&DEV_293A') == 28)
check('problem dword', ev.problem_of(DYN_OK.replace('hex:00,00,00,00', 'dword:0000001c'), 'VEN_8086&DEV_293A') == 28)
check('problem none', ev.problem_of(DYN_OK, 'VEN_8086&DEV_1111') is None)


def alt(snap, **kw):
    d = dict(snap)
    d.update(kw)
    return d


# ---- each row, passing and altered
K = 'ich9'
check('install pass', status(ev.check_install(K, SNAP)) == ev.PASS, ev.check_install(K, SNAP))
check('install altered (system driver)', status(ev.check_install(K, alt(SNAP, **{'class-usb': CLS_OK.replace(' (RDC)', '')}))) == ev.FAIL)
check('install altered (no driver value)', status(ev.check_install(K, alt(SNAP, **{'enum-pci': PCI_OK.replace('"USB\\\\0003"', '"USB\\\\0099"')}))) == ev.FAIL)
check('install not read', status(ev.check_install(K, {})) == ev.NOTREAD)
check('install uhci not read', status(ev.check_install('uhci', {})) == ev.NOTREAD)
check('driver file pass', status(ev.check_driver_file(K, SNAP)) == ev.PASS)
check('driver file altered', status(ev.check_driver_file(K, alt(SNAP, drivers='USBD SYS\n'))) == ev.FAIL)
check('started pass', status(ev.check_started(K, SNAP)) == ev.PASS)
check('started altered', status(ev.check_started(K, alt(SNAP, dyn=DYN_OK.replace('hex:00,00,00,00', 'hex:0a,00,00,00')))) == ev.FAIL)
check('started no devnode', status(ev.check_started(K, alt(SNAP, dyn='REGEDIT4\r\n'))) == ev.FAIL)
check('log pass', status(ev.check_log(K, LOGOK, 'qemu')) == ev.PASS)
BMELOG = ('rdcuxhci: bme.found=00000406\n'
          'bme.clear.granted=00000402\r\n'
          'qemu.bme.cleared=04060402\r\n'
          'rdcuxhci: qemu.bme.started.ports=00000008\n')
check('BME hook and core note with ports', status(ev.check_bme_cleared(BMELOG)) == ev.PASS)
check('BME already clear', status(ev.check_bme_cleared(BMELOG.replace('04060402', '04020402'))) == ev.PASS)
for old, new in (('qemu.bme.cleared', 'qemu.bme.ignored'), ('04060402', '04060406'),
                 ('04060402', '04060400'), ('bme.clear.granted', 'bme.set.granted'),
                 ('bme.clear.granted=00000402', 'bme.clear.granted=00000002'),
                 ('00000008', '00000000')):
    check('BME altered ' + old, status(ev.check_bme_cleared(BMELOG.replace(old, new))) == ev.FAIL)
check('BME no debugcon', status(ev.check_bme_cleared(None)) == ev.NOTREAD)

check('log altered', status(ev.check_log(K, LOGOK.replace('started, 6 ports', 'start failed'), 'qemu')) == ev.FAIL)
check('log release skipped', status(ev.check_log(K, None, 'release')) == ev.SKIP)
check('companions pass', status(ev.check_companions(K, SNAP)) == ev.PASS)
check('companions altered (one with the package driver)',
      status(ev.check_companions(K, alt(SNAP, **{'class-usb': CLS_OK.replace('USB Universal Host Controller', 'USB (RDC)', 1)}))) == ev.FAIL)
check('companions altered (one without a driver)',
      status(ev.check_companions(K, alt(SNAP, **{'enum-pci': PCI_OK.replace('"USB\\\\0001"', '"USB\\\\0077"')}))) == ev.FAIL)
check('kbd pass', status(ev.check_kbd(LINES, 'K123456')) == ev.PASS)
check('kbd altered', status(ev.check_kbd([], 'K123456')) == ev.FAIL)
check('started altered (not DN_STARTED)', status(ev.check_started(K, alt(SNAP, dyn=DYN_OK.replace('hex:ce,6a,88,19', 'hex:c6,6a,88,19')))) == ev.FAIL)
check('started altered (no Status)', status(ev.check_started(K, alt(SNAP, dyn=DYN_OK.replace('"Status"=hex:ce,6a,88,19', '')))) == ev.FAIL)
check('install altered (another RDC description)', status(ev.check_install(K, alt(SNAP, **{'class-usb': CLS_OK.replace('USB 2.0 Enhanced Host Controller (RDC)', 'USB 3 Controller (RDC)')}))) == ev.FAIL)
XPCI = 'REGEDIT4\r\n\r\n' + pci('000D', '0000').replace('VEN_8086&DEV_000D', 'VEN_1B36&DEV_000D')
XCLS = 'REGEDIT4\r\n\r\n' + cls('0000', 'USB 3 Controller (Red Hat QEMU xHCI) (RDC)')
check('install pass (xhci, the product name in the description)', ev.check_install('xhci', {'enum-pci': XPCI, 'class-usb': XCLS})['status'] == ev.PASS, ev.check_install('xhci', {'enum-pci': XPCI, 'class-usb': XCLS}))
check('install altered (xhci, the generic description)', ev.check_install('xhci', {'enum-pci': XPCI, 'class-usb': XCLS.replace('Red Hat QEMU xHCI) (RDC', 'RDC')})['status'] == ev.FAIL)
check('install altered (no DriverDesc)', status(ev.check_install(K, alt(SNAP, **{'class-usb': CLS_OK.replace('"DriverDesc"="USB 2.0 Enhanced Host Controller (RDC)"', '')}))) == ev.FAIL)
check('companions altered (empty class key)', status(ev.check_companions(K, alt(SNAP, **{'class-usb': CLS_OK.replace('"DriverDesc"="USB Universal Host Controller"', '', 1)}))) == ev.FAIL)
UHCI_PCI = 'REGEDIT4\r\n\r\n' + pci('7020', '0000').replace('DEV_7020', 'DEV_7020')
check('system driver pass (uhci)', ev.check_install('uhci', {'enum-pci': UHCI_PCI, 'class-usb': CLS_OK})['status'] == ev.PASS, ev.check_install('uhci', {'enum-pci': UHCI_PCI, 'class-usb': CLS_OK}))
check('system driver altered (package driver on uhci)', ev.check_install('uhci', {'enum-pci': UHCI_PCI, 'class-usb': CLS_OK.replace('USB Universal Host Controller', 'USB (RDC)', 1)})['status'] == ev.FAIL)
check('system driver altered (no binding)', ev.check_install('uhci', {'enum-pci': UHCI_PCI.replace('"USB\\\\0000"', '""'), 'class-usb': CLS_OK})['status'] == ev.FAIL)
check('stick-enum altered (unrelated line)', status(ev.check_stick_enum(K, SNAP, 'note 46f4:0001 mentioned\n', 'qemu')) == ev.FAIL)
check('stick-enum altered (registry, no instance)', status(ev.check_stick_enum(K, alt(SNAP, **{'enum-usb': '[HKEY_LOCAL_MACHINE\\Enum\\USB\\VID_46F4&PID_0001]\r\n'}), None, 'release')) == ev.FAIL)
check('stick-enum pass (log)', status(ev.check_stick_enum(K, SNAP, LOGOK, 'qemu')) == ev.PASS)
check('stick-enum altered (full speed)', status(ev.check_stick_enum(K, SNAP, LOGOK.replace('high speed', 'full speed'), 'qemu')) == ev.FAIL)
check('stick-enum pass (registry)', status(ev.check_stick_enum(K, SNAP, None, 'release')) == ev.PASS)
check('stick-enum altered (registry)', status(ev.check_stick_enum(K, alt(SNAP, **{'enum-usb': 'x'}), None, 'release')) == ev.FAIL)

# Trimmed use logs and registry exports from the base and branch 98 SE runs.
for source in ('base', 'branch'):
    fixtures = Path(HERE, 'fixtures')
    debug = (fixtures / ('xhci-stick-%s-debugcon.txt' % source)).read_text(encoding='ascii')
    usb = (fixtures / ('xhci-stick-%s-enum.txt' % source)).read_text(encoding='ascii')
    result = ev.check_stick_enum('xhci', {'enum-usb': usb}, debug, 'qemu')
    check('xhci stick-enum %s fixture' % source, status(result) == ev.PASS, result)
    other_usb = '\n\n'.join(block for block in usb.split('\n\n') if 'VID_46F4&PID_0001' not in block)
    check('xhci stick-enum %s without the stick instance' % source,
          status(ev.check_stick_enum('xhci', {'enum-usb': other_usb}, debug, 'qemu')) == ev.FAIL)
    check('xhci stick-enum %s without the stick descriptor' % source,
          status(ev.check_stick_enum('xhci', {'enum-usb': usb},
                                     debug.replace('46F40001', '46F40002'), 'qemu')) == ev.FAIL)
    # The keyboard's high-speed evidence must not make a stick pass.
    no_speed = ''.join(line for line in debug.splitlines(keepends=True)
                       if 'high speed=00000002' not in line)
    check('xhci stick-enum %s without stick speed' % source,
          status(ev.check_stick_enum('xhci', {'enum-usb': usb}, no_speed, 'qemu')) == ev.FAIL)
    before, descriptor, after = debug.partition('rdcuxhci: hcd: device descriptor, idVendor/idProduct=46F40001')
    assert descriptor
    for counter in ('devices addressed', 'port speed decoded - high speed',
                    'slot context speed - high speed'):
        line = 'rdcuxhci: %s=00000002\n' % counter
        assert line in after
        prefix = 'rdcuxhci: %s=' % counter
        no_baseline = ''.join(line for line in before.splitlines(keepends=True)
                              if not line.startswith(prefix)) + descriptor + after
        check('xhci stick-enum %s without a baseline for %s' % (source, counter),
              status(ev.check_stick_enum('xhci', {'enum-usb': usb}, no_baseline,
                                         'qemu')) == ev.FAIL)
        check('xhci stick-enum %s without an advance in %s' % (source, counter),
              status(ev.check_stick_enum('xhci', {'enum-usb': usb},
                                         debug.replace(line, line.replace('00000002', '00000001')),
                                         'qemu')) == ev.FAIL)

chk = ev.checks(LINES)
check('stick-rw pass', status(ev.check_stick_rw(chk, ev.PASS, 'drive')) == ev.PASS)
check('stick-rw altered (host differs)', status(ev.check_stick_rw(chk, ev.FAIL, 'drive')) == ev.FAIL)
check('stick-rw altered (guest read)', status(ev.check_stick_rw(dict(chk, **{'stick-read': 'FAIL'}), ev.PASS, 'drive')) == ev.FAIL)
check('stick-rw altered (no lines)', status(ev.check_stick_rw({}, ev.FAIL, 'drive')) == ev.FAIL)
check('stick-rw none not required', status(ev.check_stick_rw({}, ev.FAIL, 'none')) == ev.SKIP)

# ---- the whole
rows, code = ev.evaluate(K, 'qemu', SNAP, SNAP, LOGOK, LINES, 'K123456', ev.PASS, 'drive', True)
check('evaluate pass', code == 0, [r for r in rows if r['status'] != ev.PASS])
rows, code = ev.evaluate(K, 'qemu', SNAP, SNAP, LOGOK, LINES[1:], 'K123456', ev.PASS, 'drive', True)
check('evaluate kbd missing', code == 2)
rows, code = ev.evaluate(K, 'qemu', SNAP, SNAP, LOGOK, LINES, 'K123456', ev.PASS, 'drive', False)
check('evaluate not ended', code == 1)
UH = {'enum-pci': UHCI_PCI, 'class-usb': CLS_OK, 'enum-usb': SNAP['enum-usb'], 'dyn': DYN_OK.replace('293A', '7020')}
rows, code = ev.evaluate('uhci', 'release', UH, UH, None, LINES, 'K123456', ev.PASS, 'drive', True)
check('evaluate uhci', code == 0, [r for r in rows if r['status'] not in (ev.PASS, ev.SKIP)])
check('summary names exit', ev.summary(K, '98se', rows, 0).endswith('exit 0'))

# ---- the plan
check('plan 98se ich9 first', plan.install_plan('98se', 'ich9', 1) == ['def', 'def', 'def', 'drv'])
check('plan 98se ich9 later', plan.install_plan('98se', 'ich9', 2) == ['drv'])
check('plan me ich9 first', plan.install_plan('me', 'ich9', 1) == ['def', 'def', 'def'])
check('plan me ich9 second', plan.install_plan('me', 'ich9', 2) == ['drv'])
check('plan xhci', plan.install_plan('98se', 'xhci', 1) == ['drv'])
check('plan standalone EHCI', plan.install_plan('me', 'ehci', 1) == ['drv'])
check('plan uhci none', plan.install_plan('98se', 'uhci', 1) == [])
check('kind_of beyond', plan.kind_of(['drv'], 3) == 'def' and plan.kind_of(['def', 'drv'], 2) == 'drv')
s = plan.Sessions(gap=3)
seq = ['wizard', 'wizard', 'other', 'box', 'other', 'other', 'other', 'wizard', 'copy-files']
got = [s.look(k) for k in seq]
check('sessions', got == [1, 0, 0, 0, 0, 0, 0, 2, 0], got)
check('driver steps both systems', set(plan.DRIVER_STEPS) == {'98se', 'me'})
check('driver steps type the folder', all(any(st[0] == 't' and st[1] == 'D:\\RDCU' for st in v) for v in plan.DRIVER_STEPS.values()))
kbd, stick = plan.controller_devices('ich9')
check('devices ich9', 'usb_version=1' in kbd[1] and 'port=3' in stick[3], (kbd, stick))
kbd, stick = plan.controller_devices('uhci')
check('devices uhci', 'usb_version' not in kbd[1] and 'port=2' in stick[3])

# ---- the first page's pixels, on a synthetic screen
def px_of(changed=None):
    def px(x, y):
        if changed and (x, y) == changed:
            return (1, 2, 3)
        return ((x * 7 + y * 3) % 251, (x + y) % 253, (x * y) % 255)
    return px


bar = (40, 10, 450)
intro = (23, 35, 152, 354)
comp = (55, 69, 159, 383)
plan.MARKS['t'] = {'intro': (intro, plan.region_hash(px_of(), 40, 10, intro)),
                   'companion': (comp, plan.region_hash(px_of(), 40, 10, comp))}
check('first page companion', plan.first_page('t', px_of(), bar) == 'companion')
check('first page other', plan.first_page('t', px_of((10 + 160, 40 + 60)), bar) == 'other')
check('first page not a first page', plan.first_page('t', px_of((10 + 160, 40 + 25)), bar) is None)
check('first page narrow bar', plan.first_page('t', px_of(), (40, 10, 200)) is None)
check('first page no marks', plan.first_page('me', px_of(), bar) is None)
del plan.MARKS['t']

check('window body grey', plan.window_body(lambda x, y: (192, 192, 192), (40, 10, 450)) is True)
check('window body navy desktop', plan.window_body(lambda x, y: (0, 0, 128), (40, 10, 450)) is False)
check('window body none', plan.window_body(px_of(), None) is False)

check('dos window', plan.dos_window((5, 1, 413)) is True)
check('centred box is not a dos window', plan.dos_window((195, 147, 503)) is False)
check('cascaded wizard is not a dos window', plan.dos_window((3, 3, 437)) is False)

check('restart box none', plan.is_restart_box(px_of(), None) is False)
check('restart box not this title', plan.is_restart_box(px_of(), (40, 10, 450)) is False)

check('desktop up', plan.desktop_up(lambda x, y: (192, 192, 192), 640, 480) is True)
check('desktop up altered (black screen)', plan.desktop_up(lambda x, y: (0, 0, 0), 640, 480) is False)
check('desktop up altered (navy)', plan.desktop_up(lambda x, y: (0, 0, 128), 640, 480) is False)
import tempfile, shutil as _sh
_t = tempfile.mkdtemp()
os.makedirs(os.path.join(_t, '98-me'))
open(os.path.join(_t, 'a.inf'), 'w').close()
open(os.path.join(_t, '98-me', 'a.sys'), 'w').close()
check('family folder split across folders is none', plan.family_folder(_t, ('a.inf', 'a.sys'), os.path.isfile) is None)
open(os.path.join(_t, '98-me', 'a.inf'), 'w').close()
check('family folder with both files', plan.family_folder(_t, ('a.inf', 'a.sys'), os.path.isfile) == os.path.join(_t, '98-me'))
_sh.rmtree(_t)
check('hot plug only for xhci', plan.HOT_PLUG == ('xhci',))

# ---- the guest scripts the rig types are on the medium
guest = os.path.join(HERE, 'guest')
check('RDEND.BAT', os.path.isfile(os.path.join(guest, 'RDEND.BAT')))
nine = os.path.join(HERE, '..', 'rdcu-9x', 'guest')
for f in ('RDSNAP.BAT', 'RDSTICK.BAT', 'RDKBD.BAT', 'RDSEND.BAT'):
    check('rdcu-9x ' + f, os.path.isfile(os.path.join(nine, f)))
txt = open(os.path.join(nine, 'RDSNAP.BAT'), 'rb').read().decode('latin-1')
for short in ('enum-pci', 'enum-usb', 'class-usb', 'dyn', 'drivers'):
    check('RDSNAP sends ' + short, '%2-' + short in txt)
txt = open(os.path.join(nine, 'RDSTICK.BAT'), 'rb').read().decode('latin-1')
check('RDSTICK check names', '%2-write' in txt and '%2-read' in txt)

# ---- a text-mode message between two looks reaches the base watcher's answer
sys.path.insert(0, os.path.join(HERE, '..'))
import screens_selftest as sst   # noqa: E402
import run_rig98 as rr           # noqa: E402
import screens as scr            # noqa: E402


class _Rig(object):
    desk_since = 5.0


def watch98(shots):
    fake = sst.Fake(shots)
    saved = rr.q, scr.q, scr.time.sleep
    rr.q = scr.q = fake
    scr.time.sleep = lambda t: None
    lines = []
    w = rr.Watch(0, 'qwerty', '9x', tempfile.gettempdir(), lines.append)
    w.rig = _Rig()
    try:
        for _ in range(len(shots)):
            w.look()
    finally:
        rr.q, scr.q, scr.time.sleep = saved
    return fake.sent, lines, w.rig


_a, _b = sst.message(), sst.message(cursor_at=(30, 12))
_keys, _lines, _rig = watch98([_a])
check('message: one look sends nothing', _keys == [])
check('message: the desktop timer is reset', _rig.desk_since is None)
_keys, _lines, _rig = watch98([_a, _b])
check('message: two looks get Escape from the base watcher', _keys == ['esc'])
check('message: the act is logged', len(_lines) == 1 and '9x message: Escape' in _lines[0])

# ---- an enumeration-only stick must not compete with the companion keyboard
def use_args(**altered):
    return SimpleNamespace(**dict(dict(guest='98se', controller='ich9', stick_rw='none', real=None,
                                        work='work', port=0, layout='qwerty'), **altered))


def use_events(a, settle='cond'):
    r = rr.Rig(a)
    events = []

    def start(tag, devices):
        r.tag = tag
        args = r.boot_args(tag, devices)
        events.append(('cold', any('id=rdkbd' in arg for arg in args),
                       any('id=rdstick' in arg for arg in args)))

    def wait(cond, limit, what):
        events.append(what)
        return settle if what == 'the storage wizard to end' else 'cond'

    r.start, r.wait = start, wait
    r.note = r.shot = Mock()
    r.snapshot = lambda name: events.append(('snapshot', name)) or True
    r.run_and_wait = lambda line, marker, *args, **kw: events.append(marker)
    r.shutdown = lambda: events.append('shutdown')
    with patch.object(rr.V, 'plug', side_effect=lambda ns: events.append(('plug', ns.what))), \
            patch.object(rr.q, 'console_chord'), patch.object(rr.q, 'console_text'), \
            patch.object(rr.time, 'sleep'):
        r.use_start()
    return events


check('ich9 enumeration only: keyboard first, then hotplug, snapshot and end',
      use_events(use_args()) == [('cold', True, False), 'the device wizards to end', 'the token',
                                 ('plug', 'stick'), 'the storage wizard to end', ('snapshot', 'use'),
                                 'RD END', 'shutdown'])
check('ich9 enumeration only altered: stuck storage wizard stops the reading',
      use_events(use_args(), settle='limit') == [('cold', True, False), 'the device wizards to end',
                                                'the token', ('plug', 'stick'), 'the storage wizard to end'])
for altered in ({'stick_rw': 'drive'}, {'guest': 'me'}, {'controller': 'ohci'}):
    check('ich9 enumeration only altered: cold stick %s' % altered,
          use_events(use_args(**altered))[0] == ('cold', True, True))
check('xhci keeps hotplugging both devices after the desktop',
      use_events(use_args(controller='xhci'))[0:4] ==
      [('cold', False, False), 'the desktop', ('plug', 'kbd'), ('plug', 'stick')])
real = rr.Rig(use_args(real='rtl8157'))
check('ich9 real fixture still boots with only the keyboard',
      real.boot_args('use', True) == plan.controller_devices('ich9')[0])


def use_wizard(skip_storage, looks, page):
    r = rr.Rig(use_args())
    r.tag, r.use_hid, r.skip_storage = 'use', plan.HID_STEPS['98se'], skip_storage
    r.note, r.walk = Mock(), Mock()
    s = Mock()
    s.digest.return_value = 'stable'
    w = rr.Watch(0, 'qwerty', '9x', tempfile.gettempdir(), r.note)
    w.rig, w.keep = r, Mock()
    with patch.object(scr, 'blue_message', return_value=False), \
            patch.object(scr, 'dialog98', return_value='wizard'), patch.object(scr, 'titlebar'), \
            patch.object(plan, 'window_body', return_value=True), \
            patch.object(plan, 'first_page', return_value=page), \
            patch.object(rr.q, 'send_chord') as key, patch.object(rr.time, 'sleep'):
        for _ in range(looks):
            w.look9x(s)
    return [call.args[1] for call in key.call_args_list], [call.args[1] for call in r.walk.call_args_list]


check('ich9 storage welcome: Escape instead of HID search', use_wizard(True, 2, 'other') == (['esc'], []))
check('ich9 storage welcome altered: one look sends nothing', use_wizard(True, 1, 'other') == ([], []))
check('ich9 storage welcome altered: unknown page gets no Enter', use_wizard(True, 2, None) == ([], []))
check('ich9 storage welcome altered: keyboard phase keeps HID walk',
      use_wizard(False, 2, 'other') == ([], ['hid']))

# The control reading: xHCI98's own driver expected on the xhci controller.
_saved = dict(ev.CONTROLLERS['xhci'])
_x_pci = ('REGEDIT4\r\n\r\n[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_00\\BUS_00&DEV_03&FUNC_00]\r\n'
          '"Driver"="USB\\\\0000"\r\n"DeviceDesc"="x"\r\n\r\n')
_x_ok = 'REGEDIT4\r\n\r\n' + cls('0000', 'xHCI98 USB 3 Controller (Red Hat QEMU xHCI)')
_x_own = 'REGEDIT4\r\n\r\n' + cls('0000', 'USB 3 Controller (Red Hat QEMU xHCI) (RDC)')
try:
    check('control: the package expects its own driver before', ev.CONTROLLERS['xhci']['inf'] == 'rdcuxhci.inf')
    check('control: the package\'s driver on a package run still passes',
          status(ev.check_install('xhci', {'enum-pci': _x_pci, 'class-usb': _x_own})) == ev.PASS)
    ev.use_driver('xhci98')
    check('control: inf and sys', ev.CONTROLLERS['xhci']['inf'] == 'xhci98.inf' and ev.CONTROLLERS['xhci']['sys'] == 'XHCI98.SYS')
    check('control: xHCI98 on the controller passes',
          status(ev.check_install('xhci', {'enum-pci': _x_pci, 'class-usb': _x_ok})) == ev.PASS)
    check('control: the package\'s driver on the controller fails',
          status(ev.check_install('xhci', {'enum-pci': _x_pci, 'class-usb': _x_own})) == ev.FAIL)
    check('control: the driver file is XHCI98.SYS',
          status(ev.check_driver_file('xhci', {'drivers': 'XHCI98 SYS 12345'})) == ev.PASS)
    check('control: no driver log is read',
          status(ev.check_log('xhci', None, 'qemu')) == ev.SKIP)
    ev.use_driver('rdcu')
    check("control: use_driver rdcu expects the package's driver again", ev.CONTROLLERS['xhci']['inf'] == 'rdcuxhci.inf')
    # the WINUSB control: its class key's description holds 'WINUSB', on ich9 and xhci
    _w_ok = 'REGEDIT4\r\n\r\n' + cls('0000', 'WINDRV WINUSB 1.3')
    ev.use_driver('winusb', 'xhci')
    check('winusb: inf and sys', ev.CONTROLLERS['xhci']['inf'] == 'WINUSB.INF' and ev.CONTROLLERS['xhci']['sys'] == 'WINUSBW.SYS')
    check('winusb: WINUSB on the controller passes',
          status(ev.check_install('xhci', {'enum-pci': _x_pci, 'class-usb': _w_ok})) == ev.PASS)
    check("winusb altered: the package's driver on the controller fails",
          status(ev.check_install('xhci', {'enum-pci': _x_pci, 'class-usb': _x_own})) == ev.FAIL)
    check('winusb: no driver log is read', status(ev.check_log('xhci', None, 'qemu')) == ev.SKIP)
    ev.use_driver('winusb', 'ich9')
    check('winusb: ich9 keeps its ids and companions', ev.CONTROLLERS['ich9']['ids'] == ('8086', '293A')
          and ev.CONTROLLERS['ich9']['companions'] == ('2934', '2935', '2936') and ev.CONTROLLERS['ich9']['inf'] == 'WINUSB.INF')
finally:
    ev.CONTROLLERS['xhci'] = _saved
    ev.CONTROLLERS['ich9'] = dict(ev._RDCU['ich9'])

# ---- --real: the real device's enumeration and the host's libusb lines
INFO = 'Device 0.1, Port 1, Speed 12 Mb/s, Product QEMU USB Keyboard, ID: rdkbd\n' \
       'Device 0.2, Port 4, Speed 5000 Mb/s, Product USB 10/100/1G/2.5G/5G LAN, ID: rdreal\n'
RLOG = 'XHCI: device 1: 0bda:8157 class 00, super speed, XHCI port 4, addr 2\n'
RSNAP = {'enum-usb': '[HKEY_LOCAL_MACHINE\\Enum\\USB\\VID_0BDA&PID_8157\\000300E04C560471]\r\n'}
check('real: 5000 Mb/s, super speed record, Enum instance',
      status(ev.check_real_enum('rtl8157', RSNAP, RLOG, 'qemu', INFO)) == ev.PASS)
check('real altered: 480 Mb/s in QEMU',
      status(ev.check_real_enum('rtl8157', RSNAP, RLOG, 'qemu', INFO.replace('5000', '480'))) == ev.FAIL)
check('real altered: a high speed record',
      status(ev.check_real_enum('rtl8157', RSNAP, RLOG.replace('super', 'high'), 'qemu', INFO)) == ev.FAIL)
check('real altered: no driver record',
      status(ev.check_real_enum('rtl8157', RSNAP, 'XHCI: started, 8 ports\n', 'qemu', INFO)) == ev.FAIL)
check('real altered: no Enum instance',
      status(ev.check_real_enum('rtl8157', SNAP, RLOG, 'qemu', INFO)) == ev.FAIL)
check('real altered: another device id',
      status(ev.check_real_enum('rtl8157', RSNAP, RLOG, 'qemu', INFO.replace('rdreal', 'rdstick'))) == ev.FAIL)
check('real: release flavour reads QEMU and Enum only',
      status(ev.check_real_enum('rtl8157', RSNAP, None, 'release', INFO)) == ev.PASS)
IINFO = INFO.replace('5000', '480')
check('real ich9: 480 Mb/s, Enum instance',
      status(ev.check_real_enum('rtl8157', RSNAP, RLOG.replace('super', 'high'), 'qemu', IINFO, kind='ich9')) == ev.PASS)
check('real ich9 altered: 5000 Mb/s in QEMU',
      status(ev.check_real_enum('rtl8157', RSNAP, RLOG.replace('super', 'high'), 'qemu', INFO, kind='ich9')) == ev.FAIL)
check('real ich9: no xhci device or slot record required',
      status(ev.check_real_enum('rtl8157', RSNAP, LOGOK, 'qemu', IINFO, kind='ich9')) == ev.PASS)
check('real ich9 altered: no Enum instance without an xhci record',
      status(ev.check_real_enum('rtl8157', SNAP, LOGOK, 'qemu', IINFO, kind='ich9')) == ev.FAIL)
IGN = 'libusb_kernel_driver_active: -12 [NOT_SUPPORTED]\n'
check('libusb: the ignored line counted apart', ev.libusb_lines(IGN * 3 + 'other\n') == (3, []))
check('libusb: clean passes', status(ev.check_libusb(IGN * 32, False)) == ev.PASS)
check('libusb altered: another libusb line',
      status(ev.check_libusb(IGN + 'libusb: error [winusbx] -1 [IO]\n', False)) == ev.FAIL)
check('libusb altered: the reading stopped', status(ev.check_libusb(IGN, True)) == ev.FAIL)
rrows, rcode = ev.evaluate_real('xhci', 'qemu', 'rtl8157', {}, RSNAP, RLOG, ['RD KBD K123456', 'RD END'],
                                'K123456', INFO, IGN, False, True)
check('real rows: the stick rows replaced',
      [r['name'] for r in rrows][6:8] == ['real-enum', 'host-libusb'] and
      not any(r['name'].startswith('stick') for r in rrows), [r['name'] for r in rrows])

print('%d checks, %d failed' % (count[0], len(fails)))
sys.exit(1 if fails else 0)
