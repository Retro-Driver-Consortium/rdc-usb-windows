"""Host self-test of the reading of task 8.2 (README.md): byhand.py's
update folder (DriverVer raised, every other byte and file kept, its
refusals), its readers of RDCUDEV's show and of the guest's COM1 lines
(tests/guests/rdcu-nt/guest/rdcudev.c show and dump_key), its rows and
verdict on whole made-up runs; run_byhand.py's profiles; and
guest\\BLEG.CMD's labels against the names the checks read. No QEMU, no
guest. Python 3, standard library only.

  python selftest.py

Exit 0 when every check passes, 1 otherwise; each check is printed.
"""

import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import byhand as b         # noqa: E402

RESULTS = []


def check(name, got, want):
    ok = got == want
    RESULTS.append(ok)
    print('%s %s%s' % ('PASS' if ok else 'FAIL', name, '' if ok else ': got %r, want %r' % (got, want)))


def raises(name, fn):
    try:
        fn()
    except ValueError:
        check(name, True, True)
        return
    check(name, 'no ValueError', 'ValueError')


INF = ('; rdcuxhci.inf\r\n[Version]\r\nSignature="$Windows NT$"\r\nClass=USB\r\n'
       'Provider=%RDC%\r\nDriverVer=11/23/2026,0.1.0.0\r\n\r\n[Strings]\r\nRDC="Retro Driver Consortium"\r\n')


def show(version, problem=0, started=True, service='rdcuxhci', inf='oem3.inf'):
    return '\n'.join([
        r'device PCI\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\3&13C0B0C5&0&20',
        '  status = 0180200A, problem = %d (%s)' % (problem, 'started' if started else 'not started'),
        '  description = USB 3 Controller (Red Hat QEMU xHCI) (RDC)',
        '  friendly name = ',
        '  manufacturer = Retro Driver Consortium',
        '  service = %s' % service,
        '  hardware ids = [PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01] [PCI\\VEN_1B36&DEV_000D]',
        '  driver = {36FC9E60-C465-11CF-8056-444553540000}\\0000',
        r'  driver key HKLM\SYSTEM\CurrentControlSet\Control\Class\{36FC9E60-C465-11CF-8056-444553540000}\0000:',
        '    InfPath = "%s"' % inf,
        '    ProviderName = "Retro Driver Consortium"',
        '    DriverVersion = "%s"' % version,
        '    RdcUsbXhciCommandTimeoutMs = dword 5000 (0x1388)',
    ])


HUB = '\n'.join([r'device USB\RDCUXHCI_ROOT_HUB\4&1', '  status = 0180200A, problem = 0 (started)',
                 '  service = rdcuxhci'])


def good_run(first='0.1.0.0', update='0.1.0.1'):
    lines = ['R BOOT', 'R PHASE 1 install-by-hand', 'R EXIT install-havedisk 0', 'R POWEROFF',
             'R BOOT', 'R PHASE 2 read-then-update', 'R CHECK kbd-first PASS token K123456 after 10 s',
             'R CHECK stick-ss-write PASS F:\\RAND1.BIN', 'R CHECK stick-ss-read PASS',
             'R EXIT update-havedisk 0', 'R RESTART',
             'R BOOT', 'R PHASE 3 after-update-restart', 'R CHECK kbd-updated PASS token K654321 after 5 s',
             'R CHECK stick-hs-write PASS F:\\RAND2.BIN', 'R CHECK stick-hs-read PASS', 'R END', 'R POWEROFF']
    logs = {'ctrl-boot': show(first), 'roothub-boot': HUB,
            'ctrl-updated': show(update, inf='oem4.inf'), 'roothub-updated': HUB,
            'ctrl-afterupdate': show(update, inf='oem4.inf'), 'roothub-afterupdate': HUB}
    return lines, logs


def main():
    # --- raise_driverver
    new, old = b.raise_driverver(INF, '0.1.0.1')
    check('raise: old version read', old, '0.1.0.0')
    check('raise: the line rewritten, CR LF kept', 'DriverVer=11/23/2026,0.1.0.1\r\n' in new, True)
    check('raise: every other byte kept', new.replace('0.1.0.1', '0.1.0.0'), INF)
    check('raise: LF-only text kept LF-only', b.raise_driverver(INF.replace('\r\n', '\n'), '0.2.0.0')[0],
          INF.replace('\r\n', '\n').replace('0.1.0.0', '0.2.0.0'))
    raises('raise: same version refused', lambda: b.raise_driverver(INF, '0.1.0.0'))
    raises('raise: lower version refused', lambda: b.raise_driverver(INF, '0.0.9.9'))
    raises('raise: no DriverVer refused', lambda: b.raise_driverver(INF.replace('DriverVer', 'Driverx'), '0.1.0.1'))
    raises('raise: two DriverVer lines refused', lambda: b.raise_driverver(INF + 'DriverVer=1/1/2026,0.1.0.0\r\n',
                                                                            '0.1.0.1'))
    raises('raise: three-part version refused', lambda: b.raise_driverver(INF, '0.1.1'))
    check('version order is numeric', b.version_key('0.1.0.10') > b.version_key('0.1.0.9'), True)

    # --- make_update
    tmp = tempfile.mkdtemp(prefix='byhand-selftest-')
    try:
        src = os.path.join(tmp, 'nt-x86')
        os.makedirs(src)
        with open(os.path.join(src, 'rdcuxhci.inf'), 'wb') as f:
            f.write(INF.encode('latin-1'))
        for n, data in (('rdcuxhci.sys', b'MZ\x90\x00sys'), ('rdcuhlpr.sys', b'MZhlpr'),
                        ('rdcuflpn.inf', b'; class\r\n')):
            with open(os.path.join(src, n), 'wb') as f:
                f.write(data)
        dst = os.path.join(tmp, 'PKG2')
        u = b.make_update(src, dst, '0.1.0.1')
        check('update: versions', (u['old'], u['new']), ('0.1.0.0', '0.1.0.1'))
        check('update: every file of the folder', u['files'],
              ['rdcuflpn.inf', 'rdcuhlpr.sys', 'rdcuxhci.inf', 'rdcuxhci.sys'])
        for n in ('rdcuxhci.sys', 'rdcuhlpr.sys', 'rdcuflpn.inf'):
            with open(os.path.join(src, n), 'rb') as f1, open(os.path.join(dst, n), 'rb') as f2:
                check('update: %s unchanged' % n, f1.read() == f2.read(), True)
        with open(os.path.join(dst, 'rdcuxhci.inf'), 'rb') as f:
            check('update: INF names the new version', b'DriverVer=11/23/2026,0.1.0.1\r\n' in f.read(), True)
        with open(os.path.join(src, 'rdcuxhci.inf'), 'rb') as f:
            check('update: source INF untouched', f.read(), INF.encode('latin-1'))
        raises('update: an existing destination refused', lambda: b.make_update(src, dst, '0.1.0.2'))
        os.remove(os.path.join(src, 'rdcuxhci.inf'))
        raises('update: a folder without rdcuxhci.inf refused',
               lambda: b.make_update(src, os.path.join(tmp, 'x'), '0.1.0.1'))
    finally:
        shutil.rmtree(tmp)

    # --- readers
    v = b.driver_values(show('0.1.0.0'))
    check('show: values read', (v['problem'], v['started'], v['service'], v['DriverVersion'], v['InfPath']),
          (0, True, 'rdcuxhci', '0.1.0.0', 'oem3.inf'))
    v = b.driver_values(show('0.1.0.0', problem=10, started=False))
    check('show: problem and not started read', (v['problem'], v['started']), (10, False))
    check('show: nothing shown', b.driver_values('RDCUDEV: no present device starts with PCI\\VEN_1B36'), {})
    check('exit: the last line counts', b.exit_code(['R EXIT install-update 2', 'R EXIT install-havedisk 0'],
                                                    'install'), ('havedisk', 0))
    check('exit: another name not taken', b.exit_code(['R EXIT update-havedisk 0'], 'install'), None)
    check('check line: read', b.check_line(['R CHECK stick-ss-read PASS'], 'stick-ss-read'), 'PASS')
    check('check line: a longer name not taken', b.check_line(['R CHECK stick-ss-read-x PASS'], 'stick-ss-read'),
          None)

    # --- evaluate
    lines, logs = good_run()
    rows = b.evaluate(lines, logs, '0.1.0.0', '0.1.0.1')
    check('evaluate: row names', [r[0] for r in rows],
          ['install-by-hand', 'state-after-install-cold-start', 'kbd-first', 'stick-ss-write', 'stick-ss-read',
           'update-by-hand', 'state-after-update', 'state-after-update-restart', 'kbd-updated',
           'stick-hs-write', 'stick-hs-read', 'end'])
    check('evaluate: a good run passes', b.verdict(rows), 'PASS')

    lines2 = [l.replace('R EXIT update-havedisk 0', 'R EXIT update-update 3') for l in lines]
    check('evaluate: update exit 3 (restart needed) passes',
          b.verdict(b.evaluate(lines2, logs, '0.1.0.0', '0.1.0.1')), 'PASS')
    lines2 = [l.replace('R EXIT update-havedisk 0', 'R EXIT update-havedisk 3') for l in lines]
    check('evaluate: Have Disk exit 3 (restart needed) passes', dict((r[0], r[1]) for r in
          b.evaluate(lines2, logs, '0.1.0.0', '0.1.0.1'))['update-by-hand'], 'PASS')
    lines2 = [l.replace('R EXIT install-havedisk 0', 'R EXIT install-havedisk 3') for l in lines]
    check('evaluate: install by Have Disk exit 3 (restart needed) passes', dict((r[0], r[1]) for r in
          b.evaluate(lines2, logs, '0.1.0.0', '0.1.0.1'))['install-by-hand'], 'PASS')
    lines2 = [l.replace('R EXIT update-havedisk 0', 'R EXIT update-havedisk 2') for l in lines]
    check('evaluate: Have Disk exit 2 fails', dict((r[0], r[1]) for r in
          b.evaluate(lines2, logs, '0.1.0.0', '0.1.0.1'))['update-by-hand'], 'FAIL')

    logs2 = dict(logs, **{'ctrl-afterupdate': show('0.1.0.0')})
    r = dict((x[0], x[1]) for x in b.evaluate(lines, logs2, '0.1.0.0', '0.1.0.1'))
    check('evaluate: the old version after the restart fails', r['state-after-update-restart'], 'FAIL')
    logs2 = dict(logs, **{'ctrl-updated': show('0.1.0.1', problem=10, started=False)})
    r = dict((x[0], x[1]) for x in b.evaluate(lines, logs2, '0.1.0.0', '0.1.0.1'))
    check('evaluate: a problem code fails', r['state-after-update'], 'FAIL')
    logs2 = dict(logs, **{'ctrl-boot': show('0.1.0.0', service='usbxhci')})
    r = dict((x[0], x[1]) for x in b.evaluate(lines, logs2, '0.1.0.0', '0.1.0.1'))
    check('evaluate: another service fails', r['state-after-install-cold-start'], 'FAIL')
    logs2 = dict(logs, **{'roothub-boot': 'RDCUDEV: no present device starts with USB\\RDCUXHCI_ROOT_HUB'})
    r = dict((x[0], x[1]) for x in b.evaluate(lines, logs2, '0.1.0.0', '0.1.0.1'))
    check('evaluate: no root hub fails', r['state-after-install-cold-start'], 'FAIL')
    logs2 = dict(logs)
    del logs2['ctrl-afterupdate']
    rows = b.evaluate([l for l in lines if 'PHASE 3' not in l and 'hs-' not in l and 'kbd-updated' not in l
                       and l != 'R END'], logs2, '0.1.0.0', '0.1.0.1')
    check('evaluate: a run stopped before phase 3 is incomplete', b.verdict(rows), 'INCOMPLETE')
    check('evaluate: its rows not read', [r[0] for r in rows if r[1] == 'NOT READ'],
          ['state-after-update-restart', 'kbd-updated', 'stick-hs-write', 'stick-hs-read', 'end'])
    lines2 = [l.replace('stick-ss-read PASS', 'stick-ss-read FAIL fc exit 1') for l in lines]
    check('evaluate: a failed copy check fails the run', b.verdict(b.evaluate(lines2, logs, '0.1.0.0', '0.1.0.1')),
          'FAIL')

    # --- BLEG.CMD against the names the checks read
    with open(os.path.join(HERE, 'guest', 'BLEG.CMD'), 'rb') as f:
        raw = f.read()
    check('BLEG.CMD: ASCII', all(c < 128 for c in raw), True)
    check('BLEG.CMD: CR LF line ends', raw.count(b'\n') == raw.count(b'\r\n') and raw.count(b'\n') > 0, True)
    text = raw.decode('ascii')
    for label in ('call :byhand install PKG', 'call :byhand update PKG2', 'call :state boot',
                  'call :state updated', 'call :state afterupdate', 'call :kbd kbd-first', 'call :kbd kbd-updated',
                  'call :stick stick-ss 300 RAND1.BIN', 'call :stick stick-hs 300 RAND2.BIN',
                  'echo R END>COM1', 'echo R RESTART>COM1', 'echo R WANT quiet>COM1'):
        check('BLEG.CMD: %s' % label, label in text, True)
    check('BLEG.CMD: :byhand says R EXIT <name>-<way>',
          ('R EXIT %1-update %XE%' in text) and ('R EXIT %1-havedisk %ERRORLEVEL%' in text), True)
    check('BLEG.CMD: :state sends ctrl- and roothub- logs',
          ('call :send ctrl-%1' in text) and ('call :send roothub-%1' in text), True)
    labels = set(re.findall(r'^:(\w+)', text, re.M))
    called = set(re.findall(r'(?:call :|goto )(\w+)', text)) - {'eof'}
    check('BLEG.CMD: every label called or jumped to exists', sorted(called - labels), [])
    for f in ('RINFO.VBS', 'rdcudev.c', 'RKBD.CMD', 'RPOLL.CMD', 'RSETUP.CMD', 'RRUN.VBS'):
        check('rdcu-nt guest file the rig relies on: %s' % f,
              os.path.exists(os.path.join(HERE, '..', 'rdcu-nt', 'guest', f)), True)

    # --- run_byhand's profiles (its import needs rdcu-nt's files only)
    sys.path.insert(1, os.path.join(HERE, '..', 'rdcu-nt'))
    import run_byhand        # noqa: E402
    check('run_byhand: the 32-bit profiles', run_byhand.PROFILES, ['10', '2000', '7', '81', 'vista', 'xp'])

    n = len(RESULTS)
    bad = RESULTS.count(False)
    print('%d checks, %d failed' % (n, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
