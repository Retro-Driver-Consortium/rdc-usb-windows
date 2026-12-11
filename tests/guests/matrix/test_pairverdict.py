"""Host self-test of pairverdict.py (python test_pairverdict.py; no guest):
records are made in a temporary folder, a reading of the exit matrix with
every check passing and ones with a check altered, readings of rig98, and the
verdict of each pair read back. Each verdict case would fail on a rule that
mixed up two of the verdicts or folded checks together before comparing."""

import json
import os
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pairverdict as P  # noqa: E402

WANT = 'a' * 64
HUB_OK = 'x|x|problem=0|USB\\VID_0409&PID_55AA\\5&1&0&1|Generic USB Hub\n'
HUB_BAD = 'x|x|problem=10|USB\\VID_0409&PID_55AA\\5&1&0&1|Generic USB Hub\n'
CM = ('cm-disable', 'cm-enable', 'cm-remove', 'cm-rescan')


def matrix_record(driver='rdcu', fail=(), drop=(), end=True, mouse=None, hub=HUB_OK, host_bad=(), exits=None,
                  profile='98se', legs=(), cancel=False):
    """A record in which every check passes, with the checks named in fail
    FAILing and those in drop absent."""
    names = ['kbd', 'hkbd', 'ckbd', 'kbd-enable', 'kbd-rescan', 'driver-file']
    sticks = ['stick', 'hstick', 'stick-moved', 'stick-cold', 'stick-enable', 'stick-rescan']
    if cancel:
        sticks.append('stick-cancel')
    lines = []
    for n in names:
        if n not in drop:
            lines.append('E0 CHECK %s %s' % (n, 'FAIL' if n in fail else 'PASS'))
    for s in sticks:
        for suffix in ('write', 'read'):
            k = '%s-%s' % (s, suffix)
            if k not in drop:
                lines.append('E0 CHECK %s %s' % (k, 'FAIL' if k in fail else 'PASS'))
    for k in CM:
        lines.append('E0 EXIT %s %s' % (k, (exits or {}).get(k, '0')))
    if end:
        lines.append('E0 END')
    rb = {}
    for n, f in (('RAND1.BIN', 'stick'), ('RAND5.BIN', 'hstick'), ('RAND6.BIN', 'stick-moved'),
                 ('RAND7.BIN', 'stick-cold'), ('RAND3.BIN', 'stick-enable'), ('RAND4.BIN', 'stick-rescan'),
                 ('RAND2.BIN', 'stick-cancel')):
        if f == 'stick-cancel' and not cancel:
            rb[n] = None        # run_matrix.py records every name, None where the file is not there
            continue
        rb[n] = 'b' * 64 if f in host_bad else WANT
    m = {}
    for k in ('mouse', 'hmouse', 'cmouse', 'mouse-enable', 'mouse-rescan'):
        px = (mouse or {}).get(k, 50)
        m[k] = {'usb_mouse_active': px != 0, 'pixels_changed': px}
    rec = {'lines': lines, 'rand_sha256': WANT, 'stick_readback_sha256': rb, 'mouse': m, 'driver': driver,
           'profile': profile, 'base': 'b.qcow2', 'cdrom': None, 'legs': [{'name': n} for n in legs]}
    return rec, {'tree-hub': hub}


def write_matrix(root, name, rec_logs, nested=False):
    rec, logs = rec_logs
    d = os.path.join(root, name)
    if nested:
        d = os.path.join(d, '98se')
    os.makedirs(os.path.join(d, 'logs'))
    with open(os.path.join(d, 'result.json'), 'w') as f:
        json.dump(rec, f)
    for k, v in logs.items():
        with open(os.path.join(d, 'logs', k + '.txt'), 'w') as f:
            f.write(v)
    return d


def rig98_record(driver='rdcu', kbd='PASS', stick='SKIP', started='PASS', enum='PASS', ended='PASS', flavour='release'):
    rows = [{'name': 'install', 'status': 'PASS', 'detail': ''},
            {'name': 'driver-file', 'status': 'PASS', 'detail': ''},
            {'name': 'started', 'status': started, 'detail': ''},
            {'name': 'kbd', 'status': kbd, 'detail': ''},
            {'name': 'stick-enum', 'status': enum, 'detail': ''},
            {'name': 'stick-rw', 'status': {'SKIP': 'not applicable'}.get(stick, stick), 'detail': ''},
            {'name': 'ended', 'status': ended, 'detail': ''}]
    return {'guest': '98se', 'controller': 'xhci', 'driver': driver, 'rows': rows, 'flavour': flavour,
            'base': 'b.qcow2', 'cdrom': None}


class Base(unittest.TestCase):
    def setUp(self):
        self.t = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self.t)

    def pair(self, ours, control):
        a = write_matrix(self.t, 'ours', ours)
        b = write_matrix(self.t, 'ctl', control)
        return P.one(a, b)

    def ctl(self, **kw):
        return matrix_record(driver='xhci98', **kw)


class Verdicts(Base):
    def test_both_pass(self):
        v, text = self.pair(matrix_record(), self.ctl())
        self.assertEqual(v, P.BOTH_PASS, text)

    def test_ours_only_fails(self):
        v, text = self.pair(matrix_record(fail=('kbd-enable',)), self.ctl())
        self.assertEqual(v, P.OURS_ONLY, text)
        self.assertIn('reenable', text)

    def test_cut_copy_recovery_is_compared(self):
        # the cut copy's recovery (stick-cancel, RAND2.BIN) is a check of the storage group
        v, text = self.pair(matrix_record(cancel=True, fail=('stick-cancel-read',)), self.ctl(cancel=True))
        self.assertEqual(v, P.OURS_ONLY, text)

    def test_cut_copy_readback_is_compared(self):
        v, text = self.pair(matrix_record(cancel=True, host_bad=('stick-cancel',)), self.ctl(cancel=True))
        self.assertEqual(v, P.OURS_ONLY, text)

    def test_cut_copy_recovery_passing_on_both(self):
        v, text = self.pair(matrix_record(cancel=True), self.ctl(cancel=True))
        self.assertEqual(v, P.BOTH_PASS, text)

    def test_cut_copy_recovery_on_one_reading_only_is_not_decided(self):
        v, text = self.pair(matrix_record(cancel=True), self.ctl())
        self.assertEqual(v, P.UNDECIDED, text)

    def test_both_fail(self):
        v, text = self.pair(matrix_record(fail=('kbd-enable',)), self.ctl(fail=('kbd-enable',)))
        self.assertEqual(v, P.BOTH_FAIL, text)

    def test_control_only_fails(self):
        v, text = self.pair(matrix_record(), self.ctl(fail=('stick-write',)))
        self.assertEqual(v, P.CONTROL_ONLY, text)

    def test_ours_only_outranks_both_fail(self):
        v, _ = self.pair(matrix_record(fail=('kbd-enable', 'stick-write')), self.ctl(fail=('kbd-enable',)))
        self.assertEqual(v, P.OURS_ONLY)

    def test_different_checks_of_a_group_are_not_both_fail(self):
        # ours fails the enable's keyboard, the control the rescan's: each failed a check
        # the other passed, so ours failed something xHCI98 did not
        v, text = self.pair(matrix_record(fail=('kbd-enable',)), self.ctl(fail=('kbd-rescan',)))
        self.assertEqual(v, P.OURS_ONLY, text)

    def test_failed_command_exit_fails_reenable(self):
        v, text = self.pair(matrix_record(exits={'cm-disable': '5'}), self.ctl())
        self.assertEqual(v, P.OURS_ONLY, text)
        self.assertIn('cm-disable', text)

    def test_not_decided_when_a_check_is_missing(self):
        v, text = self.pair(matrix_record(drop=('ckbd',)), self.ctl())
        self.assertEqual(v, P.UNDECIDED, text)

    def test_not_decided_outranks_a_failure_seen(self):
        v, text = self.pair(matrix_record(drop=('ckbd',), fail=('stick-write',)), self.ctl(fail=('stick-write',)))
        self.assertEqual(v, P.UNDECIDED, text)
        self.assertIn('stick-write', text)

    def test_hang_of_ours_against_a_control_that_ended(self):
        v, text = self.pair(matrix_record(end=False, drop=('ckbd', 'stick-cold-write')), self.ctl())
        self.assertEqual(v, P.OURS_ONLY, text)
        self.assertIn('end', text)

    def test_legacy_fixture_abort(self):
        rec, logs = matrix_record(end=False, drop=('kbd-enable',))
        rec['lines'].append('E0 CHECK fixture-pending-install FAIL KS.SYS absent')
        v, text = self.pair((rec, logs), self.ctl())
        self.assertEqual(v, P.UNDECIDED, text)
        self.assertIn('ours: fixture failure: KS.SYS absent', text)
        self.assertNotIn(P.OURS_ONLY, text)

    def test_completed_fixture_only(self):
        rec, logs = self.ctl()
        rec['fixture_failure'] = 'source prompt still open'
        v, text = self.pair(matrix_record(), (rec, logs))
        self.assertEqual(v, P.UNDECIDED, text)
        self.assertIn('xHCI98: fixture failure: source prompt still open', text)

    def test_completed_fixture_with_failed_check(self):
        rec, logs = matrix_record(fail=('kbd-enable',))
        rec['fixture_failure'] = 'source prompt still open'
        v, text = self.pair((rec, logs), self.ctl())
        self.assertEqual(v, P.OURS_ONLY, text)
        self.assertIn('ours: fixture failure: source prompt still open', text)
        self.assertIn('kbd-enable', text)

    def test_completed_fixture_with_checksum_mismatch(self):
        rec, logs = matrix_record(host_bad=('stick-rescan',))
        rec['fixture_failure'] = 'source prompt still open'
        v, text = self.pair((rec, logs), self.ctl())
        self.assertEqual(v, P.OURS_ONLY, text)
        self.assertIn('ours: fixture failure: source prompt still open', text)
        self.assertIn('stick-rescan-host', text)

    def test_fixture_diagnostic_does_not_explain_later_hang(self):
        rec, logs = matrix_record(end=False)
        rec['fixture_failure'] = 'source prompt still open'
        v, text = self.pair((rec, logs), self.ctl())
        self.assertEqual(v, P.OURS_ONLY, text)
        self.assertIn('ours: fixture failure: source prompt still open', text)

    def test_hang_of_both(self):
        v, _ = self.pair(matrix_record(end=False, drop=('ckbd',)), self.ctl(end=False, drop=('ckbd',)))
        self.assertEqual(v, P.BOTH_FAIL)

    def test_hang_of_the_control_alone_is_a_note(self):
        v, _ = self.pair(matrix_record(), self.ctl(end=False, drop=('ckbd',)))
        self.assertEqual(v, P.CONTROL_ONLY)

    def test_host_readback_difference_fails_storage(self):
        v, text = self.pair(matrix_record(host_bad=('stick-cold',)), self.ctl())
        self.assertEqual(v, P.OURS_ONLY, text)
        self.assertIn('stick-cold-host', text)

    def test_dead_mouse_behind_the_hub(self):
        v, text = self.pair(matrix_record(), self.ctl(mouse={'hmouse': 0}))
        self.assertEqual(v, P.CONTROL_ONLY, text)

    def test_mouse_screen_not_taken_is_not_read(self):
        v, text = self.pair(matrix_record(mouse={'mouse': -1}), self.ctl())
        self.assertEqual(v, P.UNDECIDED, text)

    def test_hub_problem(self):
        v, text = self.pair(matrix_record(hub=HUB_BAD), self.ctl())
        self.assertEqual(v, P.OURS_ONLY, text)
        self.assertIn('hub-entry', text)

    def test_no_tree_log_is_not_read(self):
        v, _ = self.pair((matrix_record()[0], {}), self.ctl())
        self.assertEqual(v, P.UNDECIDED)

    def test_missing_driver_file_check_is_not_a_control(self):
        v, text = self.pair(matrix_record(), self.ctl(drop=('driver-file',)))
        self.assertEqual(v, P.UNDECIDED, text)
        self.assertIn('not recorded', text)

    def test_unrecorded_or_unknown_driver_is_not_ours(self):
        for bad in (None, 'bogus'):
            rec, logs = matrix_record()
            if bad is None:
                del rec['driver']
            else:
                rec['driver'] = bad
            shutil.rmtree(os.path.join(self.t, 'ours'), ignore_errors=True)
            shutil.rmtree(os.path.join(self.t, 'ctl'), ignore_errors=True)
            v, text = self.pair((rec, logs), self.ctl())
            self.assertEqual(v, P.UNDECIDED, text)

    def test_roles_reversed(self):
        v, text = self.pair(self.ctl(fail=('kbd',)), matrix_record())
        self.assertEqual(v, P.UNDECIDED, text)

    def test_failure_of_the_control_before_our_hang_stays_in_the_detail(self):
        v, text = self.pair(matrix_record(end=False, drop=('ckbd',)), self.ctl(fail=('ckbd',)))
        self.assertEqual(v, P.OURS_ONLY, text)
        self.assertIn('ckbd', text)

    def test_the_intended_driver_must_have_served(self):
        # every device check passes but the control's driver file is missing: not a control
        v, text = self.pair(matrix_record(), self.ctl(fail=('driver-file',)))
        self.assertEqual(v, P.UNDECIDED, text)
        self.assertIn('intended driver', text)

    def test_two_records_of_one_driver_are_not_a_pair(self):
        v, text = self.pair(matrix_record(), matrix_record())
        self.assertEqual(v, P.UNDECIDED, text)

    def test_readings_of_different_systems_refused(self):
        a = write_matrix(self.t, 'ours', matrix_record())
        b = write_matrix(self.t, 'ctl', self.ctl(profile='xp'))
        with self.assertRaises(SystemExit):
            P.one(a, b)

    def test_readings_with_different_legs_refused(self):
        a = write_matrix(self.t, 'ours', matrix_record())
        b = write_matrix(self.t, 'ctl', self.ctl(legs=('im2',)))
        with self.assertRaises(SystemExit):
            P.one(a, b)


class Rig98(Base):
    def write(self, name, rec):
        d = os.path.join(self.t, name)
        os.makedirs(d)
        with open(os.path.join(d, 'result.json'), 'w') as f:
            json.dump(rec, f)
        return d

    def one(self, ours, ctl):
        return P.one(self.write('a', ours), self.write('b', ctl))

    def test_both_pass(self):
        v, _ = self.one(rig98_record(), rig98_record(driver='xhci98'))
        self.assertEqual(v, P.BOTH_PASS)

    def test_keyboard_ours_only(self):
        v, _ = self.one(rig98_record(kbd='FAIL'), rig98_record(driver='xhci98'))
        self.assertEqual(v, P.OURS_ONLY)

    def test_not_started_on_both(self):
        v, _ = self.one(rig98_record(started='FAIL', kbd='FAIL'), rig98_record(driver='xhci98', started='FAIL', kbd='FAIL'))
        self.assertEqual(v, P.BOTH_FAIL)

    def test_started_not_read_is_not_decided(self):
        v, _ = self.one(rig98_record(started='not read'), rig98_record(driver='xhci98'))
        self.assertEqual(v, P.UNDECIDED)

    def test_stick_enumeration_is_compared(self):
        v, text = self.one(rig98_record(), rig98_record(driver='xhci98', enum='FAIL'))
        self.assertEqual(v, P.CONTROL_ONLY, text)

    def test_stick_required_and_failing(self):
        v, _ = self.one(rig98_record(stick='PASS'), rig98_record(driver='xhci98', stick='FAIL'))
        self.assertEqual(v, P.CONTROL_ONLY)

    def test_install_row_failing_on_the_control_is_not_a_control(self):
        c = rig98_record(driver='xhci98')
        for r in c['rows']:
            if r['name'] == 'install':
                r['status'] = 'FAIL'
        v, _ = self.one(rig98_record(), c)
        self.assertEqual(v, P.UNDECIDED)

    def test_missing_identity_rows_are_not_a_control(self):
        c = rig98_record(driver='xhci98')
        c['rows'] = [r for r in c['rows'] if r['name'] != 'driver-file']
        v, text = self.one(rig98_record(), c)
        self.assertEqual(v, P.UNDECIDED, text)
        self.assertIn('not recorded', text)

    def test_one_sided_not_applicable_is_not_decided(self):
        v, _ = self.one(rig98_record(stick='SKIP'), rig98_record(driver='xhci98', stick='FAIL'))
        self.assertEqual(v, P.UNDECIDED)

    def test_different_flavours_refused(self):
        a = self.write('a', rig98_record())
        b = self.write('b', rig98_record(driver='xhci98', flavour='qemu'))
        with self.assertRaises(SystemExit):
            P.one(a, b)

    def test_different_rigs_refused(self):
        a = self.write('a', rig98_record())
        b = write_matrix(self.t, 'm', self.ctl())
        with self.assertRaises(SystemExit):
            P.one(a, b)


class Table(Base):
    def test_table_finds_the_queue_ids_and_counts(self):
        # ours in the exit matrix's work folder under the queue's long id, the control in a results folder
        write_matrix(os.path.join(self.t, 'vm'), 'work-r1.final.smoke-r1.J1', matrix_record(), nested=True)
        write_matrix(os.path.join(self.t, 'res'), 'r1.final.x98pair-r1.J2', self.ctl(fail=('kbd',)))
        write_matrix(os.path.join(self.t, 'vm'), 'work-r1.final.smoke-r1.J3', matrix_record(), nested=True)
        write_matrix(os.path.join(self.t, 'res'), 'J4', self.ctl())
        pairs = os.path.join(self.t, 'pairs.json')
        with open(pairs, 'w') as f:
            json.dump({'pairs': [{'id': 'p1', 'ours': 'J1', 'control': 'J2'},
                                 {'id': 'p2', 'ours': 'J3', 'control': 'J4'},
                                 {'id': 'p3', 'ours': 'J1', 'control': 'NOPE'}]}, f)
        rows, text = P.table(pairs, [os.path.join(self.t, 'vm'), os.path.join(self.t, 'res')])
        self.assertEqual(rows, [('p1', P.CONTROL_ONLY), ('p2', P.BOTH_PASS), ('p3', P.UNDECIDED)])
        self.assertIn('no record: control NOPE', text)
        self.assertIn('xHCI98 only fails 1', text)

    def test_a_longer_id_that_only_ends_alike_is_not_taken(self):
        write_matrix(os.path.join(self.t, 'res'), 'xJ1', matrix_record())
        self.assertIsNone(P.find_record([os.path.join(self.t, 'res')], 'J1'))


class GuestScripts(unittest.TestCase):
    """The control reading's branch in the guest scripts: taken only where
    the medium has X98.TXT, and every label it jumps to is there."""
    HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'guest')

    def text(self, name):
        with open(os.path.join(self.HERE, name), encoding='ascii', newline='') as f:
            return f.read().replace('\r\n', '\n')

    def test_bat_branches(self):
        t = self.text('MLEG.BAT')
        for line in (r'if exist %XC%:\X98.TXT goto ph1x' + '\n', r'if exist %XC%:\X98.TXT goto ph2x' + '\n'):
            self.assertEqual(t.count(line), 1, line)
        for lab in (':ph1x\n', ':ph1y\n', ':ph2x\n', ':ph2y\n'):
            self.assertEqual(t.count(lab), 1, lab)
        self.assertIn(r'call INSTALL.BAT /console /yes /nopause /log C:\E0\INSTALL.LOG', t)
        self.assertIn('XHCI98.SYS', t)

    def test_cmd_branch(self):
        t = self.text('MLEG.CMD')
        self.assertEqual(t.count(r'if exist %XC%:\X98.TXT goto ph1x' + '\n'), 1)
        for lab in (':ph1x\n', ':ph1y\n'):
            self.assertEqual(t.count(lab), 1, lab)
        self.assertIn(r'call %XC%:\X98\INSTALL.BAT /console /yes /nopause /log %XL%\INSTALL.LOG', t)
        # without X98.TXT the defaults are this project's
        self.assertIn('set "XSVC=rdcuxhci"', t)
        self.assertIn('set "XDRV=rdcuxhci.sys"', t)
        self.assertIn(r'set "XCER=%XC%:\PKG\rdcutest.cer"', t)
        self.assertIn(r'set "XCER=%XC%:\X98\nt-x64\xhci98-test.cer"', t)

    def test_nt5_signing_imports_the_certificate_before_install(self):
        t = self.text('MLEG.CMD')
        phase0 = t[t.index('if /i "%XA%"=="AMD64" goto signing'):t.index('\n:ph1\n')]
        self.assertIn('if not defined XNT5 goto ph1\n'
                      r'if exist %XC%:\X98.TXT goto signing' + '\n'
                      'if not exist "%XCER%" goto ph1\n', phase0)
        self.assertIn('if defined XNT5 goto signing_nt5\nif not exist "%XBC%" goto signing_nt5\n', phase0)
        bcdedit, nt5 = phase0.split('\n:signing_nt5\n')
        self.assertIn(r'"%XBC%" /set testsigning on >%XL%\BCD.TXT 2>&1', bcdedit)
        self.assertTrue(bcdedit.endswith('goto off\n'))
        self.assertTrue(nt5.endswith('call :signing_cert_nt5\ngoto ph1\n'))

        helper, certutil = t.split('\n:signing_cert_nt5\n')[1].split('\n:signing_cert_util\n')
        self.assertLess(helper.index('if defined PROCESSOR_ARCHITEW6432'),
                        helper.index(r'if exist "%SystemRoot%\system32\certutil.exe"'))
        missing, tools = helper.split('if not exist "%XCER%" (\n', 1)[1].split('\n)\n', 1)
        self.assertIn(r'>%XL%\CERT.TXT echo Selected test certificate is missing: "%XCER%"', missing)
        self.assertIn('    set "XE1=1"\n    set "XE2=1"\n    goto signing_cert_report', missing)
        self.assertIn('    call :signing_cert_util\n    goto signing_cert_report\n', tools)
        self.assertIn(r'set "XREG=%XC%:\E0DATA\CERT.REG"', helper)
        self.assertIn(r'start "" /wait "%SystemRoot%\regedit.exe" /s "%XREG%" >>%XL%\CERT.TXT 2>&1' + '\n'
                      r'>>%XL%\CERT.TXT echo START /WAIT status %ERRORLEVEL%', helper)
        for store in ('Root', 'TrustedPublisher'):
            self.assertIn(r'"%SystemRoot%\system32\cscript.exe" //nologo "%XC%:\MCERT.VBS" "%XREG%" ' + store,
                          helper)
            self.assertIn(r'"%SystemRoot%\system32\certutil.exe" -addstore -f ' + store + ' "%XCER%"',
                          certutil)
        self.assertIn(r'>COM1 echo E0 EXIT signing-cert %XE1% %XE2%' + '\n'
                      r'call :send signing-cert %XL%\CERT.TXT', certutil)

    def test_nt5_driver_evidence_brackets_the_reboot(self):
        t = self.text('MLEG.CMD')
        self.assertIn('ver | find " 5." >NUL\nif not errorlevel 1 set "XNT5=1"', t)
        phase2 = t[t.index('\n:ph2\n'):t.index('\n:ph3\n')]
        phase3 = t[t.index('\n:ph3\n'):t.index('\n:ph4\n')]
        self.assertIn('if defined XNT5 call :nt5-evidence boot2 setupapi-full\ngoto off', phase2)
        self.assertIn('if not defined XNT5 (', phase2)
        self.assertIn(r'call :send setupapi-full %SystemRoot%\inf\setupapi.dev.log', phase2)
        self.assertIn(
            'if defined XNT5 (\n    call :nt5-evidence boot3 setupapi-boot3\n) else (\n'
            r'    call :send setupapi-boot3 %SystemRoot%\inf\setupapi.dev.log' '\n)\ncall :bind boot3',
            phase3)

        capture = t[t.index('\n:nt5-evidence\n'):t.index('\n:send\n')]
        for command in (
                r'call :send %2 "%SystemRoot%\setupapi.log"',
                r'if exist "%SystemRoot%\setupapi.app.log" call :send setupapi-app-%1 "%SystemRoot%\setupapi.app.log"',
                r'dir /b /a-d "%SystemRoot%\inf\oem*.inf" >%XL%\OEMINF.TXT 2>&1',
                r'dir /b /a-d /s "%SystemRoot%\system32\CatRoot2" >%XL%\CATROOT2.TXT 2>&1',
                r'reg query "HKLM\SOFTWARE\Microsoft\Driver Signing" /v Policy >%XL%\DRVSIGN.TXT 2>&1',
                r'cscript //nologo "%XC%:\E0LIST.VBS" signing >%XL%\DRVSIGN.TXT 2>&1',
                r'call :send oem-inf-%1 %XL%\OEMINF.TXT',
                r'call :send catroot2-%1 %XL%\CATROOT2.TXT',
                r'call :send driver-signing-%1 %XL%\DRVSIGN.TXT'):
            self.assertIn(command, capture)

    def test_no_bare_rdcu_names_left_in_the_checks(self):
        t = self.text('MLEG.CMD')
        self.assertNotIn('findstr /c:"service=rdcuxhci "', t)

    def test_no_reinstall_of_this_projects_driver_in_a_control(self):
        t = self.text('MLEG.CMD')
        i = t.index('\n:rebind\n')
        self.assertIn(r'if exist %XC%:\X98.TXT goto :eof', t[i:i + 400])


class Rules(unittest.TestCase):
    def test_pair_state_table(self):
        s = P.pair_state
        self.assertEqual(s(P.PASS, P.PASS), P.BOTH_PASS)
        self.assertEqual(s(P.FAIL, P.PASS), P.OURS_ONLY)
        self.assertEqual(s(P.FAIL, P.FAIL), P.BOTH_FAIL)
        self.assertEqual(s(P.PASS, P.FAIL), P.CONTROL_ONLY)
        self.assertEqual(s(P.NOTREAD, P.PASS), P.UNDECIDED)
        self.assertEqual(s(P.PASS, P.NOTREAD), P.UNDECIDED)
        self.assertIsNone(s(P.NA, P.NA))

    def test_combine_order(self):
        c = P.combine
        self.assertEqual(c([P.BOTH_PASS, P.CONTROL_ONLY]), P.CONTROL_ONLY)
        self.assertEqual(c([P.BOTH_FAIL, P.OURS_ONLY]), P.OURS_ONLY)
        self.assertEqual(c([P.UNDECIDED, P.OURS_ONLY]), P.UNDECIDED)
        self.assertEqual(c([None]), P.UNDECIDED)


if __name__ == '__main__':
    unittest.main()
