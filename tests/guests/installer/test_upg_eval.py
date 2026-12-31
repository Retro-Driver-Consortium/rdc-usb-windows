"""The host self-test of the upgrade reading's checks for xHCI98 with its
Thunderbolt part (upg_eval.py, tb_checks; design record 0056, section 8),
of inst_run.py's and upg_9x.py's switches for it and of the guest legs'
names (guest/UPLEG.CMD, guest/UPLEG9.BAT, guest/U9UP.BAT) and of the
guest tool's lines (tests/guests/rdcu-nt/guest/rdcudev.c, filters and
setfilt). No guest, no QEMU. Python 3, standard library only.

  python test_upg_eval.py
"""

import contextlib
import io
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import upg_eval as U   # noqa: E402

GUEST = os.path.join(HERE, 'guest')
RDCUDEV_C = os.path.join(HERE, '..', 'rdcu-nt', 'guest', 'rdcudev.c')

NF = 'ERROR: The system was unable to find the specified registry key or value.'
CTRL_ID = 'PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\3&267A616A&0&50'
BRIDGE_ID = 'PCI\\VEN_1B36&DEV_0001&SUBSYS_00000000&REV_00\\3&267A616A&0&48'
SVC_KEY = 'SYSTEM\\CurrentControlSet\\Services\\'


def start_sec(svc, v):
    if v is None:
        return ''
    if v == 'absent':
        return '--- start %s\n%s\n' % (svc, NF)
    return ('--- start %s\nHKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\%s\n'
            '    Start    REG_DWORD    0x%x\n' % (svc, svc, v))


def running_sec(svc, state):
    if state is None:
        return ''
    if state == 'absent':
        return '--- running %s\n[SC] OpenService FAILED 1060:\n\nThe specified service does not exist.\n' % svc
    n = {'RUNNING': 4, 'STOPPED': 1, 'START_PENDING': 2, 'STOP_PENDING': 3, 'PAUSED': 7}[state]
    return ('--- running %s\nSERVICE_NAME: %s\n        TYPE               : 10  WIN32_OWN_PROCESS\n'
            '        STATE              : %d  %s\n' % (svc, svc, n, state))


def up_nt(journal='committed', marker='present', trigger=True, starts=None, mark_state='STOPPED', keys=None):
    """A reading of UPLEG.CMD's :up as reg.exe and sc.exe print it."""
    t = '--- journal\n'
    if journal is None:
        t += NF + '\n'
    else:
        t += ('HKEY_LOCAL_MACHINE\\Software\\RdcUsb\\Upgrade\n'
              '    Head    REG_SZ    %s;0;;01dd7cc73ca7260a-534\n' % journal)
    t += '--- result\n%s\n--- marker\n%s\n--- trigger\n' % (NF, marker)
    if trigger:
        t += ('HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\rdcufin\n'
              '    Type    REG_DWORD    0x10\nSERVICE_NAME: rdcufin\n')
    else:
        t += NF + '\n[SC] OpenService FAILED 1060:\n'
    t += '--- binding\nsee enum-x\n'
    t += start_sec('xhci98', 3)
    t += start_sec('xhcihlpr', 4) + start_sec('xhcimsi', 'absent')
    t += running_sec('xhci98', 'STOPPED')
    t += '--- run\nHKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Run\n'
    t += '--- uninstall\n%s\n--- files\nrdcuxhci.sys\n' % NF
    s = {'xhcicm': 3, 'xhcimark': 2, 'xhcipfw': 1, 'xhcipff': 'absent'}
    s.update(starts or {})
    k = dict((n, 'absent' if s[n] == 'absent' else 'present') for n in s)
    k.update(keys or {})
    for n in ('xhcicm', 'xhcimark', 'xhcipfw', 'xhcipff'):
        t += start_sec(n, s[n])
        if k[n] is not None:
            t += '--- key %s\n%s\n' % (n, k[n])
    t += running_sec('xhcimark', mark_state)
    return t


def ctrl(service):
    return ('device %s\n  status = 0180200A, problem = 0 (started)\n  service = %s\n' % (CTRL_ID, service))


def filt(lists, end=True, errors=0):
    t = ''
    for (kind, ident, ul), names in lists:
        t += 'filt | %s | %s | %s | %s\n' % (kind, ident, ul, names if isinstance(names, str) else ','.join(names))
    if end:
        t += 'filt | end | devices 61 | cddb 40 | errors %d\n' % errors
    return t


CDDB_IDE = ('cddb', 'pci#ven_8086&dev_7010', 'U')
BEFORE = [(('dev', BRIDGE_ID, 'L'), ['xhcicm']),
          (('cddb', 'rdcutest#plant', 'L'), ['e0keep', 'xhcicm']),
          (CDDB_IDE, ['other1'])]
AFTER = [(('dev', BRIDGE_ID, 'U'), ['rdcucm']),
         (('cddb', 'rdcutest#plant', 'L'), ['e0keep']),
         (CDDB_IDE, ['other1'])]
CONSOLE = ("Experimental support for Thunderbolt / USB4\n"
           "  The upgrade from xHCI98 puts it in place of xHCI98's: installed without\n"
           "  asking.\n")
CDDB_T = U.CDDB + '\\rdcutest#plant|LowerFilters'
LOG_RUN = ('[18:25:04.921] upgrade journal: open;0;;01dd7cc73ca7260a-534\n'
           '[18:25:05.100] upgrade: changed: SYSTEM\\CurrentControlSet\\Services\\xhcimark|Start\n'
           '[18:25:05.200] upgrade: the mark service stopped, or not there\n'
           '[18:25:05.300] upgrade: changed: prop|%s|L\n'
           '[18:25:05.400] upgrade: changed: %s\n'
           '[18:25:09.921] upgrade: changed: %s|oem0.inf\n'
           '[18:25:10.171] upgrade: changed: SYSTEM\\CurrentControlSet\\Services\\xhcihlpr|Start\n'
           '[18:25:10.200] upgrade: changed, a restart owed: SYSTEM\\CurrentControlSet\\Services\\xhcipfw|Start\n'
           % (BRIDGE_ID, CDDB_T, CTRL_ID))


def lines_nt(fins=2):
    l = ['R PHASE 1 xhci98 switch', 'R EXIT install-xhci98 0', 'R PHASE 2 upgrade switch',
         'R CHECK kbd-x98 PASS token x', 'R CHECK stick-x98-write PASS D:\\RAND1.BIN', 'R CHECK stick-x98-read PASS',
         'R EXIT upgrade 3']
    for n in range(1, fins + 1):
        l.append('R PHASE 3 finish %d' % n)
        if n == 1:
            l += ['R CHECK kbd-fin1 PASS token y', 'R CHECK stick-fin1-write PASS', 'R CHECK stick-fin1-read PASS']
    l += ['R CHECK kbd-last PASS token z', 'R CHECK stick-last-write PASS', 'R CHECK stick-last-read PASS', 'R END']
    return l


def logs_nt():
    """A whole passing reading of a build with task 11.32 (expect 1132)."""
    gone = dict((n, 'absent') for n in ('xhcicm', 'xhcimark', 'xhcipfw', 'xhcipff'))
    return {
        'up-x98': up_nt(journal=None, marker='absent', trigger=False, mark_state='RUNNING'),
        'ctrl-x98': ctrl('xhci98'), 'enum-x98': '',
        'filt-x98': filt(BEFORE),
        'out-run': CONSOLE, 'log-run': LOG_RUN,
        'up-after-run': up_nt(starts={'xhcimark': 4, 'xhcipfw': 4}),
        'ctrl-after-run': ctrl('rdcuxhci'), 'enum-after-run': '',
        'filt-after-run': filt(AFTER),
        'up-fin1': up_nt(journal=None, marker='absent', trigger=False, starts=gone, mark_state='absent'),
        'ctrl-fin1': ctrl('rdcuxhci'), 'enum-fin1': '',
        'roothub-fin1': 'device USB\\RDCUXHCI_ROOT_HUB\\4&1\n  status = 0180200A, problem = 0 (started)\n',
        'filt-fin1': filt(AFTER),
        'finlog-1': 'finish: upgrade journal: found, state committed\nfinish: upgrade: check passed\n',
        'up-fin2': up_nt(journal=None, marker='absent', trigger=False, starts=gone, mark_state='absent'),
    }


RB = {'RAND1.BIN': True, 'RAND2.BIN': True, 'RAND3.BIN': True}


def run_nt(logs=None, lines=None, mark=True, expect='1132'):
    cs = U.checks(lines if lines is not None else lines_nt(), logs if logs is not None else logs_nt(), 'switch',
                  'nt', expect, RB, True, mark)
    return cs, dict((c[0], c[1]) for c in cs)


class Parts(unittest.TestCase):
    def test_filt_lists(self):
        l, w = U.filt_lists(filt(BEFORE))
        self.assertTrue(w)
        self.assertEqual(l[('dev', BRIDGE_ID.upper(), 'L')], ['xhcicm'])
        self.assertEqual(l[('cddb', 'RDCUTEST#PLANT', 'L')], ['e0keep', 'xhcicm'])
        self.assertEqual(U.filt_lists(None), (None, None))
        self.assertFalse(U.filt_lists(filt(BEFORE, end=False))[1])
        self.assertFalse(U.filt_lists(filt(BEFORE, errors=1))[1])
        l, w = U.filt_lists(filt([(('dev', 'X', 'U'), 'type 1'), (('dev', 'Y', 'L'), 'error 5'),
                                  (('cddb', 'Z', 'U'), 'too long')]))
        self.assertEqual(l, {('dev', 'X', 'U'): None, ('dev', 'Y', 'L'): None, ('cddb', 'Z', 'U'): None})
        # A list of another type is no listing read whole, even where the
        # end line says no error.
        self.assertFalse(w)
        self.assertFalse(U.filt_lists(filt(BEFORE + [(('dev', 'X', 'U'), 'type 1')]))[1])

    def test_lists(self):
        self.assertEqual(U.theirs_out(['a', 'XHCICM', 'b', 'xhcipfw', 'xhcipff', 'c']), ['a', 'b', 'c'])
        K = U.kept_in_order
        self.assertTrue(K(['a', 'b'], ['a', 'b']))
        self.assertTrue(K(['rdcupff', 'a', 'RdcuCm', 'b'], ['a', 'b']))
        self.assertTrue(K([], []))
        self.assertFalse(K(['b', 'a'], ['a', 'b']))
        self.assertFalse(K(['a'], ['a', 'b']))
        self.assertFalse(K(['a', 'c', 'b'], ['a', 'b']))
        # A name of this project's there before is kept as any other.
        self.assertTrue(K(['rdcucm', 'other'], ['rdcucm', 'other']))
        self.assertFalse(K(['other'], ['rdcucm', 'other']))
        self.assertEqual(U.names_x98(['a', 'xhcicm']), ['xhcicm'])
        self.assertEqual(U.list_target(('dev', 'PCI\\X', 'U')), 'prop|PCI\\X|U')
        self.assertEqual(U.list_target(('cddb', 'pci#y', 'L')), U.CDDB + '\\pci#y|LowerFilters')
        self.assertEqual(U.list_target(('cddb', 'pci#y', 'U')), U.CDDB + '\\pci#y|UpperFilters')

    def test_changed(self):
        self.assertTrue(U.changed(LOG_RUN, 'prop|%s|L' % BRIDGE_ID.lower()))
        self.assertTrue(U.changed(LOG_RUN, SVC_KEY + 'xhcipfw|Start'))
        self.assertFalse(U.changed(LOG_RUN, 'prop|%s|U' % BRIDGE_ID))
        self.assertFalse(U.changed(LOG_RUN, SVC_KEY + 'xhcimar'))
        self.assertFalse(U.changed(None, 'x'))

    def test_said(self):
        self.assertTrue(U.said(CONSOLE, U.TB_FORCED))
        log = ("[18:24:59.700]   The upgrade from xHCI98 puts it in place of xHCI98's: installed without\n"
               "[18:24:59.701]   asking.\n")
        self.assertTrue(U.said(log, U.TB_FORCED))
        self.assertFalse(U.said("  The upgrade from xHCI98 puts it in place of xHCI98's:\n", U.TB_FORCED))

    def test_start_running(self):
        up = up_nt()
        self.assertEqual(U._start(up, 'xhcimark'), 2)
        self.assertEqual(U._start(up, 'xhcipff'), 'absent')
        self.assertIsNone(U._start(up, 'nosuch'))
        self.assertIsNone(U._start(None, 'xhcimark'))
        self.assertTrue(U._not_running(up, 'xhcimark'))
        self.assertFalse(U._not_running(up_nt(mark_state='RUNNING'), 'xhcimark'))
        self.assertTrue(U._not_running(up_nt(mark_state='absent'), 'xhcimark'))
        self.assertIsNone(U._not_running(up_nt(mark_state=None), 'xhcimark'))
        self.assertIsNone(U._not_running('--- running xhcimark\nAccess is denied.\n', 'xhcimark'))
        for st in ('START_PENDING', 'STOP_PENDING', 'PAUSED'):
            self.assertFalse(U._not_running(up_nt(mark_state=st), 'xhcimark'), st)
        self.assertEqual(U._key(up, 'xhcicm'), 'present')
        self.assertEqual(U._key(up, 'xhcipff'), 'absent')
        self.assertIsNone(U._key(up, 'nosuch'))


class Nt(unittest.TestCase):
    def test_pass(self):
        cs, d = run_nt()
        v, bad = U.verdict(cs)
        self.assertEqual((v, bad), ('PASS', []))
        for n in ('tb-forced-said', 'stage1-xhcimark-start', 'stage1-xhcipfw-start', 'stage1-xhcipff-start',
                  'stage1-mark-stop-logged', 'stage1-xhcimark-not-running', 'x98-filters-read-whole',
                  'stage1-filters-read-whole', 'mark-planted-dev', 'mark-planted-cddb', 'mark-other-name-kept',
                  'stage1-no-list-names-x98', 'fin1-filters-read-whole', 'fin1-no-list-names-x98',
                  'fin1-check-passed', 'fin1-xhcimark-not-running', 'stage2-xhcicm-removed',
                  'stage2-xhcimark-removed', 'stage2-xhcipfw-removed'):
            self.assertIn(n, d)
        self.assertNotIn('stage2-xhcipff-removed', d)
        self.assertEqual(len([n for n in d if n.startswith('stage1-list ')]), 2)

    def test_without_mark_no_plant_checks(self):
        cs, d = run_nt(mark=False)
        self.assertEqual(U.verdict(cs)[0], 'PASS')
        self.assertNotIn('mark-planted-dev', d)
        self.assertNotIn('mark-other-name-kept', d)

    def test_no_tb_no_tb_checks(self):
        cs = U.checks(lines_nt(), logs_nt(), 'switch', 'nt', '1132', RB)
        self.assertNotIn('tb-forced-said', [c[0] for c in cs])

    def test_console(self):
        l = logs_nt()
        l['out-run'] = 'Experimental support\n  /yes: N (/thunderbolt installs it).\n'
        self.assertFalse(run_nt(l)[1]['tb-forced-said'])
        del l['out-run']
        del l['log-run']
        self.assertIsNone(run_nt(l)[1]['tb-forced-said'])

    def test_starts(self):
        l = logs_nt()
        l['up-after-run'] = up_nt(starts={'xhcimark': 2, 'xhcipfw': 4})
        self.assertFalse(run_nt(l)[1]['stage1-xhcimark-start'])
        l = logs_nt()
        l['log-run'] = LOG_RUN.replace('xhcimark|Start', 'xhcimark|Tag')
        self.assertFalse(run_nt(l)[1]['stage1-xhcimark-start'])
        l = logs_nt()
        l['up-after-run'] = up_nt(starts={'xhcimark': 4, 'xhcipfw': 4, 'xhcipff': 4})
        self.assertFalse(run_nt(l)[1]['stage1-xhcipff-start'])
        l = logs_nt()
        l['up-x98'] = up_nt(journal=None, marker='absent', trigger=False, starts={'xhcimark': 4})
        l['log-run'] = LOG_RUN.replace('xhcimark|Start', 'xhcimark|Tag')
        self.assertTrue(run_nt(l)[1]['stage1-xhcimark-start'])
        l = logs_nt()
        l['up-after-run'] = up_nt(starts={'xhcimark': None, 'xhcipfw': 4})
        self.assertIsNone(run_nt(l)[1]['stage1-xhcimark-start'])

    def test_mark_service(self):
        l = logs_nt()
        l['log-run'] = LOG_RUN.replace('the mark service stopped, or not there',
                                       'the mark service did not stop, or was not read')
        self.assertFalse(run_nt(l)[1]['stage1-mark-stop-logged'])
        l = logs_nt()
        l['up-after-run'] = up_nt(starts={'xhcimark': 4, 'xhcipfw': 4}, mark_state='RUNNING')
        self.assertFalse(run_nt(l)[1]['stage1-xhcimark-not-running'])
        l = logs_nt()
        l['up-fin1'] = up_nt(journal=None, marker='absent', trigger=False, mark_state='RUNNING')
        self.assertFalse(run_nt(l)[1]['fin1-xhcimark-not-running'])

    def test_xhci98_key_deleted(self):
        key = 'fin1-xhci98-not-running'
        self.assertTrue(run_nt(logs_nt())[1][key])
        up = up_nt(journal=None, marker='absent', trigger=False)
        gone = '--- running xhci98\n[SC] QueryServiceStatus FAILED 2:\n\nThe system cannot find the file specified.\n\n'
        l = logs_nt()
        l['up-fin1'] = up.replace(running_sec('xhci98', 'STOPPED'), gone)
        self.assertTrue(run_nt(l)[1][key])
        l = logs_nt()
        l['up-fin1'] = up.replace(running_sec('xhci98', 'STOPPED'), running_sec('xhci98', 'absent'))
        self.assertTrue(run_nt(l)[1][key])
        l = logs_nt()
        l['up-fin1'] = up.replace(running_sec('xhci98', 'STOPPED'), running_sec('xhci98', 'RUNNING'))
        self.assertFalse(run_nt(l)[1][key])
        l = logs_nt()
        l['up-fin1'] = up.replace(running_sec('xhci98', 'STOPPED'), '--- running xhci98\nsomething else\n')
        self.assertIsNone(run_nt(l)[1][key])

    def test_filters_not_whole(self):
        l = logs_nt()
        l['filt-after-run'] = filt(AFTER, end=False)
        self.assertFalse(run_nt(l)[1]['stage1-filters-read-whole'])
        l = logs_nt()
        l['filt-x98'] = filt(BEFORE, errors=2)
        self.assertFalse(run_nt(l)[1]['x98-filters-read-whole'])
        l = logs_nt()
        del l['filt-after-run']
        cs, d = run_nt(l)
        self.assertIsNone(d['stage1-no-list-names-x98'])
        self.assertEqual(U.verdict(cs)[0], 'FAIL')

    def test_list_still_names(self):
        l = logs_nt()
        l['filt-after-run'] = filt([(('dev', BRIDGE_ID, 'L'), ['xhcicm'])] + AFTER[1:])
        d = run_nt(l)[1]
        self.assertFalse(d['stage1-list dev %s L' % BRIDGE_ID.upper()])
        self.assertFalse(d['stage1-no-list-names-x98'])

    def test_list_order_and_ours(self):
        before = BEFORE + [(('dev', 'ROOT\\X\\0000', 'U'), ['a', 'xhcipfw', 'b'])]
        log = LOG_RUN + '[18:25:05.500] upgrade: changed: prop|ROOT\\X\\0000|U\n'
        for after, ok in ((['a', 'b'], True), (['rdcupff', 'a', 'b'], True), (['b', 'a'], False),
                          (['a'], False), (['a', 'b', 'c'], False)):
            l = logs_nt()
            l['filt-x98'] = filt(before)
            l['log-run'] = log
            l['filt-after-run'] = filt(AFTER + [(('dev', 'ROOT\\X\\0000', 'U'), after)])
            self.assertEqual(run_nt(l)[1]['stage1-list dev ROOT\\X\\0000 U'], ok, after)

    def test_list_not_logged(self):
        l = logs_nt()
        l['log-run'] = LOG_RUN.replace('prop|%s|L' % BRIDGE_ID, 'prop|%s|U' % BRIDGE_ID)
        self.assertFalse(run_nt(l)[1]['stage1-list dev %s L' % BRIDGE_ID.upper()])
        l = logs_nt()
        l['log-run'] = LOG_RUN.replace(CDDB_T, 'x')
        self.assertFalse(run_nt(l)[1]['stage1-list cddb RDCUTEST#PLANT L'])

    def test_list_unreadable_after(self):
        l = logs_nt()
        l['filt-after-run'] = filt([(('cddb', 'rdcutest#plant', 'L'), 'type 1')] + AFTER[2:])
        self.assertFalse(run_nt(l)[1]['stage1-list cddb RDCUTEST#PLANT L'])

    def test_plants(self):
        l = logs_nt()
        l['filt-x98'] = filt(BEFORE[1:])
        d = run_nt(l)[1]
        self.assertFalse(d['mark-planted-dev'])
        self.assertTrue(d['mark-planted-cddb'])
        l = logs_nt()
        l['filt-x98'] = filt([BEFORE[0], (('cddb', 'rdcutest#plant', 'L'), ['e0keep']), BEFORE[2]])
        self.assertFalse(run_nt(l)[1]['mark-planted-cddb'])
        l = logs_nt()
        l['filt-after-run'] = filt([AFTER[0], AFTER[2]])
        d = run_nt(l)[1]
        self.assertFalse(d['mark-other-name-kept'])
        self.assertFalse(d['stage1-list cddb RDCUTEST#PLANT L'])

    def test_fin1(self):
        l = logs_nt()
        l['filt-fin1'] = filt(BEFORE)
        self.assertFalse(run_nt(l)[1]['fin1-no-list-names-x98'])
        l = logs_nt()
        l['finlog-1'] = 'finish: upgrade: check: a filter list names one of xHCI98\'s filters, or was not read\n'
        self.assertFalse(run_nt(l)[1]['fin1-check-passed'])
        l = logs_nt()
        del l['finlog-1']
        self.assertIsNone(run_nt(l)[1]['fin1-check-passed'])
        l = logs_nt()
        l['filt-fin1'] = filt(AFTER, errors=1)
        self.assertFalse(run_nt(l)[1]['fin1-filters-read-whole'])

    def test_stage2(self):
        l = logs_nt()
        l['up-fin2'] = up_nt(journal=None, marker='absent', trigger=False,
                             starts={'xhcicm': 'absent', 'xhcimark': 4, 'xhcipfw': 'absent'})
        d = run_nt(l)[1]
        self.assertFalse(d['stage2-xhcimark-removed'])
        self.assertTrue(d['stage2-xhcicm-removed'])
        # A key left behind without its Start value is not removed.
        l = logs_nt()
        l['up-fin2'] = up_nt(journal=None, marker='absent', trigger=False,
                             starts={'xhcicm': 'absent', 'xhcimark': 'absent', 'xhcipfw': 'absent'},
                             keys={'xhcipfw': 'present'})
        d = run_nt(l)[1]
        self.assertFalse(d['stage2-xhcipfw-removed'])
        self.assertTrue(d['stage2-xhcimark-removed'])
        # A key not read, before or after, proves nothing.
        l = logs_nt()
        l['up-fin2'] = up_nt(journal=None, marker='absent', trigger=False,
                             starts=dict((n, 'absent') for n in ('xhcicm', 'xhcimark', 'xhcipfw')),
                             keys={'xhcimark': 'unreadable'})
        cs, d = run_nt(l)
        self.assertIsNone(d['stage2-xhcimark-removed'])
        self.assertEqual(U.verdict(cs)[0], 'FAIL')
        l = logs_nt()
        l['up-x98'] = up_nt(journal=None, marker='absent', trigger=False, mark_state='RUNNING',
                            keys={'xhcicm': 'unreadable'})
        cs, d = run_nt(l)
        self.assertIsNone(d['stage2-xhcicm-removed'])
        self.assertEqual(U.verdict(cs)[0], 'FAIL')
        d = run_nt(expect='1131')[1]
        self.assertNotIn('stage2-xhcicm-removed', d)

    def test_not_reached(self):
        cs, d = run_nt(lines=lines_nt()[:7], logs=dict((k, v) for k, v in logs_nt().items()
                                                       if not k.endswith(('fin1', 'fin2', '-1'))))
        self.assertNotIn('fin1-check-passed', d)
        self.assertEqual(U.verdict(cs)[0], 'FAIL')

    def test_other_hows(self):
        for how in ('noswitch', 'ref'):
            cs = U.checks(lines_nt(), logs_nt(), how, 'nt', '1132', RB, True, True)
            self.assertNotIn('tb-forced-said', [c[0] for c in cs])


def up_9x(static, trigger=False, read=True):
    t = '--- journal\n"Head"="committed;0;;x"\n--- result\n--- marker\npresent\n--- trigger\n'
    if trigger:
        t += '"RDC USB Upgrade"="C:\\\\WINDOWS\\\\SYSTEM\\\\RDCUFIN.EXE"\n'
    t += '--- run\n--- uninstall\n--- devicepath\n--- pfw\n'
    if static:
        t += '"StaticVxD"="C:\\\\WINDOWS\\\\SYSTEM\\\\XHCIPFW.VXD"\n'
    if read:
        t += 'pfw-read\n'
    return t + '--- files\n'


LOG_9X = ('[10:00:00.000] upgrade: changed: System\\CurrentControlSet\\Services\\VxD\\XHCIPFW|StaticVxD\n')


class Nine(unittest.TestCase):
    def run9(self, x98=True, after=False, fin=False, log=LOG_9X, console=CONSOLE):
        lines = ['E0 PHASE 1 xhci98', 'E0 PHASE 2 upgrade', 'E0 EXIT upgrade 3', 'E0 PHASE F finish 1',
                 'E0 PHASE F finish 2']
        logs = {'up-x98': up_9x(x98), 'up-after-run': up_9x(after, True), 'up-fin1': up_9x(fin),
                'up-fin2': up_9x(fin), 'out-run': console, 'log-run': log}
        cs = U.tb_checks(lines, logs, 'switch', '9x', '1132')
        return cs, dict((c[0], c[1]) for c in cs)

    def test_pass(self):
        cs, d = self.run9()
        self.assertEqual(U.verdict(cs), ('PASS', []))
        self.assertEqual(sorted(d), sorted(['tb-forced-said', 'x98-xhcipfw-static', 'stage1-xhcipfw-static-logged',
                                            'stage1-xhcipfw-static-gone', 'fin1-xhcipfw-static-gone',
                                            'fin2-xhcipfw-static-gone']))

    def test_fail(self):
        self.assertFalse(self.run9(x98=False)[1]['x98-xhcipfw-static'])
        self.assertFalse(self.run9(after=True)[1]['stage1-xhcipfw-static-gone'])
        self.assertFalse(self.run9(fin=True)[1]['fin1-xhcipfw-static-gone'])
        self.assertFalse(self.run9(log='')[1]['stage1-xhcipfw-static-logged'])
        self.assertFalse(self.run9(console='/yes: N\n')[1]['tb-forced-said'])

    def test_unread(self):
        self.assertIsNone(U._vxd_static('--- journal\n'))
        self.assertIsNone(U._vxd_static(None))
        # A reader that made no file this run (a stale file's lines, or none)
        # is not a reading of absence.
        self.assertIsNone(U._vxd_static(up_9x(False, read=False)))
        self.assertIsNone(U._vxd_static(up_9x(True, read=False)))
        self.assertFalse(U._vxd_static(up_9x(False)))
        self.assertTrue(U._vxd_static(up_9x(True)))

    def test_reader_not_read(self):
        lines = ['E0 PHASE 1 xhci98', 'E0 PHASE 2 upgrade', 'E0 EXIT upgrade 3', 'E0 PHASE F finish 1',
                 'E0 PHASE F finish 2']
        logs = {'up-x98': up_9x(True), 'up-after-run': up_9x(False, True, read=False),
                'up-fin1': up_9x(False), 'up-fin2': up_9x(False), 'out-run': CONSOLE, 'log-run': LOG_9X}
        cs = U.tb_checks(lines, logs, 'switch', '9x', '1132')
        d = dict((c[0], c[1]) for c in cs)
        self.assertIsNone(d['stage1-xhcipfw-static-gone'])
        self.assertEqual(U.verdict(cs)[0], 'FAIL')

    def test_switch_went_to_reference(self):
        # A 98 SE upgrade reading whose leg took the reference's path after
        # stage 1 (the phase lines a leg with R2.ON made in error sends):
        # no finish start is read, and the reading does not pass.
        lines = ['E0 PHASE 1 xhci98', 'E0 EXIT install-xhci98 3', 'E0 PHASE 2 upgrade', 'E0 RUN upgrade /upgrade /yes',
                 'E0 EXIT upgrade 3', 'E0 PHASE R ref-install', 'E0 RUN ref-install /yes', 'E0 EXIT ref-install 1',
                 'E0 PHASE R ref-read', 'E0 END']
        logs = {'up-x98': up_9x(True), 'up-after-run': up_9x(False, True), 'up-end': up_9x(False)}
        self.assertEqual(U.fin_tags(lines, '9x', logs), [])
        cs = U.checks(lines, logs, 'switch', '9x', '1132', RB)
        d = dict((c[0], c[1]) for c in cs)
        self.assertIsNone(d['finish-read'])
        self.assertEqual(U.verdict(cs)[0], 'FAIL')
        # The same reading with its finish starts read has them.
        lines = lines[:5] + ['E0 PHASE F finish 1', 'E0 PHASE F finish 2', 'E0 END']
        self.assertEqual(U.fin_tags(lines, '9x', logs), ['fin1', 'fin2'])


def read(p):
    with open(p, 'rb') as f:
        return f.read().decode('ascii')


class Guest(unittest.TestCase):
    def labels(self, text):
        return set(m.group(1).lower() for m in re.finditer(r'^:(\w+)', text, re.M))

    def test_upleg(self):
        t = read(os.path.join(GUEST, 'UPLEG.CMD'))
        have = self.labels(t)
        for m in re.finditer(r'(?:goto|call) :?(\w+)', t, re.I):
            n = m.group(1).lower()
            if n != 'eof':
                self.assertIn(n, have, n)
        for n in ('if exist %XC%:\\X98TB.TXT set "XTB=/thunderbolt"', 'call %XX% /console %XTB% /yes',
                  'if exist %XC%:\\X98MARK.TXT call :plant', 'call :send filt-%1', '"%XT%" filters',
                  '"%XT%" setfilt "PCI\\VEN_1B36&DEV_0001" L xhcicm',
                  'CriticalDeviceDatabase\\rdcutest#plant" /v LowerFilters /t REG_MULTI_SZ /d "e0keep\\0xhcicm"',
                  'echo --- start %%s', 'echo --- key %%s', 'echo --- running xhcimark',
                  'find /i "unable to find the specified registry key"', '(echo unreadable>>', 'sc query xhcimark',
                  'call :send up-%1', 'call :send out-run', 'call :send log-run', 'call :send finlog-%XN%'):
            self.assertIn(n, t, n)
        self.assertRegex(t, r'for %%s in \(xhcicm xhcimark xhcipfw xhcipff\)')
        # :plant runs before the reading of phase 2, which the checks take
        # as the lists before the upgrade.
        self.assertLess(t.index('call :plant'), t.index('call :state x98'))
        self.assertLess(t.index('call :state x98'), t.index('"%XS%" /upgrade /yes'))
        # The plant names what PLANT_DEV and PLANT_CDDB look for.
        self.assertIn(U.PLANT_DEV[1], t)
        self.assertIn(U.PLANT_CDDB[1].lower(), t.lower())

    def test_upleg9(self):
        t = read(os.path.join(GUEST, 'UPLEG9.BAT'))
        have = self.labels(t)
        for m in re.finditer(r'goto (\w+)', t, re.I):
            self.assertIn(m.group(1).lower(), have)
        self.assertIn('call INSTALL.BAT /console /thunderbolt /yes /nopause /log C:\\E0\\X98.LOG', t)
        self.assertIn('if exist %XC%:\\X98TB.TXT goto ph1tb', t)
        # The upgrade's phase 2 marks the finish starts, not the reference's
        # install, where REF.TXT is not on the medium: each marker on a line
        # of its own, since COMMAND.COM makes an IF line's redirected file
        # whether or not the test holds.
        i = t.index(':ph2\r\n')
        ph2 = t[i:t.index('echo E0 PHASE 2 upgrade', i)]
        self.assertIn('if exist %XC%:\\REF.TXT goto ph2mr\r\necho x>C:\\E0\\F1.ON\r\ngoto ph2m\r\n', ph2)
        self.assertIn(':ph2mr\r\necho x>C:\\E0\\R2.ON\r\n:ph2m\r\n', ph2)
        s = read(os.path.join(GUEST, 'U9UP.BAT'))
        self.assertIn('if errorlevel 1 goto u9trig\r\necho x>C:\\E0\\TRIG.ON\r\n:u9trig', s)
        for name, text in (('UPLEG9.BAT', t), ('U9UP.BAT', s)):
            for line in text.splitlines():
                l = line.strip().lower()
                if l.startswith('if ') and re.search(r'[^>]>[^>]', l) and '>nul' not in l:
                    self.fail('%s: an IF line that makes a file whether or not its test holds: %s' % (name, line))
        self.assertIn('echo --- pfw', s)
        # The pfw section: the earlier reading's file removed before the
        # reader runs, and the marker that upg_eval.py asks for written only
        # where this run's reader made its file.
        self.assertIn('if exist C:\\E0\\V.TXT del C:\\E0\\V.TXT\r\n', s)
        self.assertIn('if exist C:\\E0\\V.TXT goto u9nopfw\r\nstart /w cscript //nologo %XC%:\\E0VAL.VBS '
                      'C:\\E0\\V.TXT System\\CurrentControlSet\\Services\\VxD\\XHCIPFW StaticVxD\r\n'
                      'type C:\\E0\\V.TXT>>C:\\E0\\U.TXT\r\nif exist C:\\E0\\V.TXT echo pfw-read>>C:\\E0\\U.TXT\r\n'
                      ':u9nopfw\r\n', s)

    def test_rdcudev_lines(self):
        c = read(RDCUDEV_C)
        for n in ('"filt | dev | %s | %c | %s\\n"', '"filt | cddb | %s | %c | %s\\n"',
                  '"filt | end | devices %lu | cddb %lu | errors %lu\\n"', '"| type %lu\\n"'.replace('"| ', ''),
                  'SPDRP_UPPERFILTERS', 'SPDRP_LOWERFILTERS', 'DIGCF_ALLCLASSES)',
                  'SetupDiSetDeviceRegistryPropertyA', '_stricmp(argv[1], "filters")',
                  'if (e != ERROR_FILE_NOT_FOUND)',
                  '_stricmp(argv[1], "setfilt")'):
            self.assertIn(n, c, n)

    def test_ascii_crlf(self):
        for p in (os.path.join(GUEST, 'UPLEG.CMD'), os.path.join(GUEST, 'UPLEG9.BAT'),
                  os.path.join(GUEST, 'U9UP.BAT'), RDCUDEV_C):
            with open(p, 'rb') as h:
                b = h.read()
            self.assertTrue(all(c < 0x80 for c in b), p)
            self.assertEqual(b.count(b'\n'), b.count(b'\r\n'), p)


class Switches(unittest.TestCase):
    def setUp(self):
        sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-nt'))
        import inst_run
        self.inst_run = inst_run
        self.argv = sys.argv

    def tearDown(self):
        sys.argv = self.argv

    def refused(self, mod, args):
        sys.argv = ['x'] + args
        with self.assertRaises(SystemExit) as c, contextlib.redirect_stderr(io.StringIO()):
            mod.main()
        return c.exception.code

    def test_finish_defaults(self):
        self.assertIn("'--upgrade-expect', default='1132', choices=['1131', '1132']",
                      read(os.path.join(HERE, 'inst_run.py')))
        self.assertIn("'--expect', default='1132', choices=['1131', '1132']",
                      read(os.path.join(HERE, 'upg_9x.py')))

    def test_inst_run_refusals(self):
        base = ['--guest', 'xp', '--base', 'b', '--package', 'nosuch-pkg', '--bin', 'b', '--work', 'w', '--port', '1']
        self.assertEqual(self.refused(self.inst_run, base + ['--upgrade-tb']), 2)
        self.assertEqual(self.refused(self.inst_run, base + ['--upgrade-mark']), 2)
        # A package without the connection manager: the upgrade would stop,
        # exit 5, before any change.
        self.assertEqual(self.refused(self.inst_run, base + ['--upgrade', 'x98', '--upgrade-tb']), 2)
        import tempfile
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, 'INSTALL.BAT'), 'w') as f:
                f.write('x')
            self.assertEqual(self.refused(self.inst_run, base + ['--upgrade', d, '--tb', 'install']), 2)

    def test_inst_run_machine(self):
        class A(object):
            guest = 'xp'
            elevate = None
            work = 'w'
            name = 'n'
            port = 48900
            qemu = 'qemu-system-x86_64'
            bare_setup = False
            two_xhci = False
            mixed = False
            tb = None
            upgrade = None
            upgrade_mark = True
        r = self.inst_run.Install(A())
        r.disk = 'disk.qcow2'
        r.medium = 'medium'
        self.assertIn('pci-bridge,id=tbbr,chassis_nr=1,addr=0x9', r.qemu_args('setup'))
        self.assertIn('pci-bridge,id=tbbr,chassis_nr=1,addr=0x9', r.qemu_args('b1'))
        r.a.upgrade_mark = False
        self.assertNotIn('pci-bridge,id=tbbr,chassis_nr=1,addr=0x9', r.qemu_args('b1'))

    def test_upg_9x_refusal(self):
        sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
        sys.path.insert(0, os.path.join(HERE, '..'))
        try:
            import upg_9x
        except ImportError as e:
            self.skipTest('the matrix rig does not import here: %s' % e)
        import tempfile
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, 'INSTALL.BAT'), 'w') as f:
                f.write('x')
            base = ['--guest', '98se', '--base', 'b', '--package', 'nosuch-pkg', '--x98', d, '--e0cm', 'e',
                    '--work', 'w', '--port', '1']
            code = self.refused(upg_9x, base + ['--tb'])
            self.assertIn('make_pkg.py --cm', str(code))




# Reduced copied guest readings: only lines consumed by checks remain.

XP_LINES = ['R EXIT install-xhci98 3',
 'R CHECK kbd-x98 PASS token K337099 after 20 s',
 'R CHECK stick-x98-write PASS D:\\RAND1.BIN',
 'R CHECK stick-x98-read PASS',
 'R EXIT upgrade 3',
 'R CHECK kbd-fin1 PASS token K370443 after 20 s',
 'R CHECK stick-fin1-write PASS D:\\RAND2.BIN',
 'R CHECK stick-fin1-read PASS',
 'R CHECK kbd-last PASS token K163801 after 20 s',
 'R CHECK stick-last-write PASS D:\\RAND3.BIN',
 'R CHECK stick-last-read PASS']

XP_LOGS = {'ctrl-after-run': 'device PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\3&267A616A&0&50\n'
                   '  service = rdcuxhci\n',
 'ctrl-fin1': 'device PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\3&267A616A&0&50\n'
              '  status = 0180400A, problem = 0 (started)\n'
              '  service = rdcuxhci\n',
 'ctrl-x98': 'device PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\3&267A616A&0&50\n'
             '  service = xhci98\n',
 'finlog-1': 'finish: upgrade journal: found, state committed\n',
 'roothub-fin1': '  status = 0180000A, problem = 0 (started)\n',
 'up-after-run': '--- journal\n'
                 '    Head\tREG_SZ\tcommitted;0;;u1\n'
                 '--- marker\n'
                 'present\n'
                 '--- trigger\n'
                 '    Type\tREG_DWORD\t0x10\n'
                 '--- start xhcihlpr\n'
                 '    Start\tREG_DWORD\t0x4\n'
                 '--- start xhcimsi\n'
                 'Error:  The system was unable to find the specified registry key or value\n'
                 '--- run\n'
                 '--- uninstall\n'
                 'Error:  The system was unable to find the specified registry key or value\n',
 'up-fin1': '--- journal\n'
            'Error:  The system was unable to find the specified registry key or value\n'
            '--- marker\n'
            'absent\n'
            '--- trigger\n'
            'Error:  The system was unable to find the specified registry key or value\n'
            '--- running xhci98\n'
            '[SC] QueryServiceStatus FAILED 2:\n'
            '--- result\n'
            '    Result\tREG_SZ\tu1;done; the log lists any xHCI98 settings that were changed\n'}

N98_LINES = ['E0 EXIT install-xhci98 3',
 'E0 CHECK kbd-x98 PASS seen',
 'E0 CHECK stick-x98-write PASS F:\\RAND1.BIN',
 'E0 CHECK stick-x98-read PASS',
 'E0 EXIT upgrade 3',
 'E0 CHECK kbd-fin1 PASS seen',
 'E0 CHECK stick-fin1-write PASS F:\\RAND2.BIN',
 'E0 CHECK stick-fin1-read PASS',
 'E0 CHECK kbd-last PASS seen',
 'E0 CHECK stick-last-write PASS F:\\RAND3.BIN',
 'E0 CHECK stick-last-read PASS']

N98_LOGS = {'class-after-run': '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0002]\n'
                    '"NTMPDriver"="rdcuxhci.sys"\n',
 'class-fin1': '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0002]\n'
               '"NTMPDriver"="rdcuxhci.sys"\n',
 'class-x98': '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\0002]\n'
              '"NTMPDriver"="xhci98.sys"\n',
 'enum-after-run': '[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01]\n'
                   '"Driver"="USB\\\\0002"\n',
 'enum-fin1': '[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01]\n'
              '"Driver"="USB\\\\0002"\n',
 'enum-x98': '[HKEY_LOCAL_MACHINE\\Enum\\PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01]\n'
             '"Driver"="USB\\\\0002"\n',
 'finlog-1': 'finish: upgrade journal: found, state committed\n',
 'tree-fin1': '3 | status=19886ACE | problem=0 | '
              'PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\BUS_00&DEV_03&FUNC_00 | xHCI98 USB 3 '
              'Controller (Red Hat QEMU xHCI)\n'
              '4 | status=19886ACE | problem=0 | '
              'USB\\RDCUXHCI_ROOT_HUB\\0PCI&VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01&BUS_00&DEV_03&FUNC_00 '
              '| USB 3 Root Hub (RDC)\n',
 'up-after-run': '--- journal\n'
                 '"Head"="committed;0;;u1"\n'
                 '--- marker\n'
                 'present\n'
                 '--- trigger\n'
                 '"RDC USB Upgrade"="\\"C:\\\\WINDOWS\\\\SYSTEM\\\\RDCUFIN.EXE\\" /finish"\n'
                 '--- run\n'
                 '--- uninstall\n',
 'up-fin1': '--- journal\n"Head"="rolling back;0;rb;u1"\n--- marker\npresent\n',
 'up-fin5': '--- journal\n'
            '"Head"="rollback failed;3;rsb;u1"\n'
            '--- result\n'
            '"Result"="u1;stopped after 3 attempts; state rollback failed"\n'
            '--- marker\n'
            'absent\n'
            '--- trigger\n'}


class CopiedReadings(unittest.TestCase):
    def judge(self, lines, logs, family, expect):
        return U.verdict(U.checks(lines, logs, 'switch', family, expect, RB))

    def test_xp_completed(self):
        self.assertEqual(self.judge(XP_LINES, XP_LOGS, 'nt', '1132'), ('PASS', []))
        self.assertEqual(self.judge(XP_LINES, XP_LOGS, 'nt', '1131'),
                         ('FAIL', ['fin1-journal-checked', 'spent-after-attempts']))

    def test_98_rolling_back_and_spent(self):
        self.assertEqual(self.judge(N98_LINES, N98_LOGS, '9x', '1132'),
                         ('FAIL', ['fin1-marker-gone', 'fin1-journal-ended']))
        self.assertEqual(self.judge(N98_LINES, N98_LOGS, '9x', '1131'),
                         ('FAIL', ['fin1-marker-gone', 'fin1-journal-checked',
                                   'spent-after-attempts']))


class ReleaseGate(unittest.TestCase):
    ctl = r'pci\ven_1b36&dev_000d\1'
    old_hub = r'usb\xhci98_root_hub\1'
    root = r'usb\rdcuxhci_root_hub\1'
    hub = r'usb\vid_0409&pid_55aa\1'
    kbd = r'usb\vid_0627&pid_0001\2'
    uas = r'usb\vid_46f4&pid_0003\x98uas01'
    ios = r'rdcuuas\iosdisk\disk'
    bot = r'usb\vid_46f4&pid_0001\x98bot01'
    ps2 = r'acpi\pnp0303\2'
    uas_id = r'usb\class_08&subclass_06&prot_62'
    bot_id = r'usb\class_08&subclass_06&prot_50'
    source_infs = ('inf-owner\txhciuas.inf\t1\t0\n'
                   'inf-line\txhciuas.inf\t' + uas_id + '\n')
    own_infs = 'inf-owner\tRetro Driver Consortiumrdcuxhci.inf\t0\t1\n'
    markers = ''.join('read\t' + reader + '\t1\n'
                      for reader in ('enum', 'services', 'run', 'process', 'inf'))
    devicepath = 'devicepath\t%windir%\\inf\nwindows-dir\tC:\\WINDOWS\n'
    installed = 'x98-install\tpresent\tC:\\Custom Drivers\\XHCI\n'
    startup = ('run\thklm\tsoftware\\microsoft\\windows\\currentversion\\run\t'
               'xHCI98 USB Tree\tC:\\XHCI98\\XHCITR.EXE\n')

    @staticmethod
    def dev(did, service, ids=''):
        return '\t'.join(('dev', did, 'USB\\0001', ids, '', service + '.sys' if service else '',
                          '*ntkern' if service else '', '')) + '\n'

    @staticmethod
    def tree(rows):
        return ''.join(f'{depth} | status=00000008 | problem=0 | {did} | {name}\n'
                       for depth, did, name in rows)

    def setUp(self):
        v = self
        base = [(0, r'htree\root\0', 'Root'), (1, v.ctl, 'Controller')]
        stack = [(3, v.hub, 'USB Hub'), (4, v.kbd, 'Keyboard'),
                 (3, v.uas, 'UAS'), (3, v.bot, 'Mass Storage')]
        pre_tree = self.tree([*base, (2, v.old_hub, 'Root Hub'), *stack])
        final_tree = self.tree([*base, (2, v.root, 'Root Hub'), *stack[:3],
                                (4, v.ios, 'IOS Disk'), stack[3]])
        pre = (v.markers + v.devicepath + v.installed + v.dev(v.ctl, 'xhci98') + v.dev(v.old_hub, 'xhci98') +
               v.dev(v.uas, 'xhciuas', v.uas_id) + v.dev(v.bot, 'usbstor', v.bot_id) +
               v.startup + 'process\tC:\\XHCI98\\XHCITR.EXE\nsvc\txhci98\t3\txhci98.sys\n' +
               v.source_infs + v.own_infs)
        final = (v.markers + v.devicepath + v.dev(v.ctl, 'rdcuxhci') + v.dev(v.root, 'rdcuxhci') +
                 v.dev(v.hub, 'usbhub') + v.dev(v.kbd, 'hidusb') + v.dev(v.uas, 'rdcuas', v.uas_id) +
                 v.dev(v.ios, 'rdcuasio').replace('.sys', '.pdr').replace('*ntkern', '*IOS') +
                 v.dev(v.bot, 'usbstor', v.bot_id) +
                 v.dev(v.old_hub, '') + v.own_infs)
        setup = ('==== rdcuwiz /unattended 0.1.1.0\n'
                 'Left by an earlier xHCI98 (not changed): staged INF C:\\WINDOWS\\INF\\OTHER\\xhciuas.inf\n'
                 'Exit code 3. The log is C:\\RDCUINST.LOG\n[23:00:00.00] exit 3\n')
        self.logs = {'P0TREE.TXT': pre_tree, 'P0REG.TXT': pre,
                     'P0RW.TXT': 'rw\tUAS\tF\t1\nrw\tBOT\tG\t1\n',
                     'A0TREE.TXT': final_tree, 'A0REG.TXT': final,
                     'A1TREE.TXT': final_tree, 'A1REG.TXT': final,
                     'A1RW.TXT': 'rw\tUAS\tF\t1\nrw\tBOT\tG\t1\n',
                     'U0TREE.TXT': self.tree([*base, (1, v.ps2, 'PS/2 Keyboard')]),
                     'U0REG.TXT': v.markers + v.dev(v.ctl, '') + 'desktop\t1\n',
                     'X98INST.LOG': '[00:00:01.00] exit 3\n', 'X98UNIN.LOG': 'exit 0\n',
                     'SETUP.LOG': setup, 'REMOVE.LOG': setup + 'uninstall\nexit 3\n',
                     'F1SETUP.LOG': 'xhci98: removed INF C:\\WINDOWS\\INF\\OTHER\\xhciuas.inf\n'
                                    'upgrade: removals: 1 removed, 0 at the restart, 0 kept, 0 failed\n'}
        sha = 'a' * 64
        disk = {tag + role + '.BIN': sha for tag in ('P0', 'A1') for role in ('U', 'B')}
        self.rec = dict(guest='98se', mode='present', setup_exit=3, uninstall_exit=3,
                        uas_before='xhciuas', uas_after='rdcuas',
                        finish={'boot': 'F1', 'trigger': False}, tree_reads=[
                            n for n in self.logs if n.endswith('TREE.TXT')],
                        boots={'final': {'actions': ['replug']}},
                        random_sha256=sha, disk_sha256=dict(disk), readback_sha256=dict(disk),
                        uas_trace='usb_uas_command dev 0 lun 0')

    def check(self, name):
        return U.gate_checks(self.rec, lambda n: self.logs.get(n, ''))[name]['status']

    def test_complete_gate(self):
        self.assertTrue(all(c['status'] == 'PASS' for c in U.gate_checks(
            self.rec, lambda n: self.logs.get(n, '')).values()))

    def test_tree_eject_is_an_independent_menu_observation(self):
        log = lambda name: self.logs.get(name, '')
        existing = U.gate_checks(self.rec, log)
        self.rec['tree_eject_reading'] = True
        self.assertEqual(self.check('tree-eject'), 'NOT-READ')
        self.rec['tree_screenshots'] = ['disk', 'device']
        self.logs['TEDISK.TXT'] = f'X98 TREE disk menu 0000 {self.ios}\n'
        self.logs['TEDEVICE.TXT'] = f'X98 TREE device menu 0003 {self.uas}\n'
        checks = U.gate_checks(self.rec, log)
        row = checks.pop('tree-eject')
        self.assertEqual(row['status'], 'FAIL')
        self.assertIn('disabled (0x0003', row['evidence'])
        self.assertEqual(checks, existing)
        self.logs['TEDEVICE.TXT'] = self.logs['TEDEVICE.TXT'].replace('0003', '0000', 1)
        self.assertEqual(self.check('tree-eject'), 'PASS')
        self.logs['TEDISK.TXT'] = self.logs['TEDISK.TXT'].replace(self.ios, self.bot)
        self.assertEqual(self.check('tree-eject'), 'FAIL')
        self.logs['TEDISK.TXT'] = f'X98 TREE disk menu 0003 {self.ios}\n'
        self.assertEqual(self.check('tree-eject'), 'FAIL')
        self.rec['tree_screenshots'].remove('disk')
        self.assertEqual(self.check('tree-eject'), 'NOT-READ')

    def test_menu_replay_accepts_legacy_capture_receipts(self):
        self.rec['tree_eject_reading'] = True
        self.rec['boots']['final']['actions'] += ['tree-disk', 'tree-device']
        self.logs['TEDISK.TXT'] = f'X98 TREE disk menu 0000 {self.ios}\n'
        self.logs['TEDEVICE.TXT'] = f'X98 TREE device menu 0000 {self.uas}\n'
        self.assertEqual(self.check('tree-eject'), 'PASS')
        self.rec['tree_screenshots'] = []
        self.assertEqual(self.check('tree-eject'), 'NOT-READ')

    def test_null_receipts_are_unread(self):
        for key, row in (('uas_before', 'x98-before'), ('uas_after', 'uas-bound'),
                         ('finish', 'x98-leftovers'), ('boots', 'no-stale-inf'),
                         ('readback_sha256', 'letters-rw')):
            with self.subTest(key=key):
                saved, self.rec[key] = self.rec[key], None
                self.assertEqual(self.check(row), 'NOT-READ')
                self.rec[key] = saved
        del self.rec['finish']['boot']
        self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')
        self.logs['SETUP.LOG'] += 'upgrade: removals: some are left\n'
        self.assertEqual(self.check('x98-leftovers'), 'FAIL')

    def test_mixed_transport_ids_do_not_prove_uas(self):
        final = self.logs['A1REG.TXT']
        self.logs['A1REG.TXT'] = final.replace(self.uas_id, self.uas_id + '|' + self.bot_id)
        self.assertEqual(self.check('uas-bound'), 'NOT-READ')

    def test_each_required_file_and_receipt(self):
        required = {
            'SETUP.LOG': ('setup-exit', 'x98-leftovers'), 'P0REG.TXT': ('x98-before', 'x98-leftovers'),
            'P0TREE.TXT': ('x98-before',), 'P0RW.TXT': ('letters-rw',),
            'A0TREE.TXT': ('no-stale-inf',), 'A1TREE.TXT': ('no-stale-inf', 'rebound', 'uas-bound'),
            'A1REG.TXT': ('rebound', 'uas-bound', 'no-stale-inf', 'x98-leftovers', 'x98-tree-gone'),
            'A1RW.TXT': ('letters-rw',), 'U0REG.TXT': ('uninstall',),
            'U0TREE.TXT': ('uninstall',), 'REMOVE.LOG': ('uninstall',),
        }
        for file, checks in required.items():
            for check in checks:
                with self.subTest(file=file, check=check):
                    value = self.logs.pop(file)
                    self.assertNotEqual(self.check(check), 'PASS')
                    self.logs[file] = value
        for key, check in (('setup_exit', 'setup-exit'), ('uninstall_exit', 'uninstall'),
                           ('uas_trace', 'uas-bound'), ('finish', 'rebound'),
                           ('random_sha256', 'letters-rw'), ('disk_sha256', 'letters-rw'),
                           ('readback_sha256', 'letters-rw'), ('boots', 'no-stale-inf')):
            value = self.rec.pop(key)
            with self.subTest(key=key):
                self.assertNotEqual(self.check(check), 'PASS')
            self.rec[key] = value

    def test_each_required_line(self):
        cases = [
            ('SETUP.LOG', r'(?m)^\[.*\] exit 3\n', 'setup-exit'),
            ('A1REG.TXT', r'(?m)^read\tinf\t1\n', 'no-stale-inf'),
            ('A1REG.TXT', r'(?m)^read\tenum\t1\n', 'rebound'),
            ('A1REG.TXT', r'(?m)^read\tservices\t1\n', 'rebound'),
            ('A1REG.TXT', r'(?m)^read\t(?:run|process)\t1\n', 'x98-tree-gone'),
            ('P0REG.TXT', r'(?m)^(?:run|process)\t.*\n', 'x98-before'),
            ('A1REG.TXT', r'(?m)^dev\t.*iosdisk.*\n', 'uas-bound'),
            ('U0REG.TXT', r'(?m)^(?:desktop|read)\t.*\n', 'uninstall'),
            ('P0RW.TXT', r'(?m)^rw\t.*\n', 'letters-rw'),
            ('A1RW.TXT', r'(?m)^rw\t.*\n', 'letters-rw'),
            ('A1TREE.TXT', r'(?m)^[1-4] \| (?![^\n]*iosdisk).*\n', 'rebound'),
            ('A1TREE.TXT', r'(?m)^4 \| .*iosdisk.*\n', 'uas-bound'),
        ]
        for file, pattern, check in cases:
            original = self.logs[file]
            matches = list(re.finditer(pattern, original))
            self.assertTrue(matches)
            for match in matches:
                with self.subTest(file=file, line=match[0]):
                    self.logs[file] = original[:match.start()] + original[match.end():]
                    self.assertNotEqual(self.check(check), 'PASS')
            self.logs[file] = original

    def test_contrary_values(self):
        cases = [
            ('SETUP.LOG', 'exit 3\n', 'exit 2\n', 'setup-exit'),
            ('P0REG.TXT', 'xhciuas.sys', 'usbstor.sys', 'x98-before'),
            ('P0REG.TXT', 'xhci98.sys\t*ntkern', 'rdcuxhci.sys\t*ntkern', 'x98-before'),
            ('SETUP.LOG', 'OTHER\\xhciuas.inf', 'OTHER\\Retro Driver Consortiumrdcuxhci.inf', 'x98-leftovers'),
            ('A1REG.TXT', 'rdcuxhci.sys', 'xhci98.sys', 'rebound'),
            ('A1REG.TXT', 'rdcuxhci.sys', 'usbxhci.sys', 'rebound'),
            ('A1REG.TXT', 'hidusb.sys', 'usbstor.sys', 'rebound'),
            ('A1REG.TXT', 'rdcuas.sys', 'xhciuas.sys', 'uas-bound'),
            ('A1REG.TXT', 'rdcuasio.pdr', 'stor98.mpd', 'uas-bound'),
            ('A1REG.TXT', 'prot_62', 'prot_50', 'uas-bound'),
            ('A1REG.TXT', self.dev(self.old_hub, ''), self.dev(self.old_hub, 'xhci98'), 'rebound'),
            ('A1REG.TXT', self.own_infs, self.own_infs + self.source_infs, 'no-stale-inf'),
            ('A1REG.TXT', self.own_infs, self.own_infs + self.source_infs, 'x98-leftovers'),
            ('A1REG.TXT', self.own_infs, self.own_infs + 'svc\txhci98\t4\t\n', 'x98-leftovers'),
            ('A1REG.TXT', self.own_infs, self.own_infs + self.startup, 'x98-tree-gone'),
            ('A1REG.TXT', self.own_infs, self.own_infs + 'process\tXHCITR.EXE\n', 'x98-tree-gone'),
            ('A1RW.TXT', 'BOT\tG\t1', 'BOT\tF\t1', 'letters-rw'),
            ('A1RW.TXT', 'BOT\tG\t1', 'BOT\tG\t0', 'letters-rw'),
            ('A1TREE.TXT', 'problem=0 | ' + self.kbd, 'problem=10 | ' + self.kbd, 'rebound'),
            ('U0REG.TXT', 'desktop\t1', 'desktop\t0', 'uninstall'),
            ('U0REG.TXT', 'desktop\t1', 'desktop\t1\nsvc\trdcuxhci\t3\t\n', 'uninstall'),
            ('U0REG.TXT', 'desktop\t1', 'desktop\t1\n' + self.startup, 'uninstall'),
            ('U0REG.TXT', self.dev(self.ctl, ''), self.dev(self.ctl, 'rdcuxhci'), 'uninstall'),
            ('U0TREE.TXT', self.ps2, 'keyboard missing', 'uninstall'),
        ]
        for file, old, new, check in cases:
            with self.subTest(file=file, value=new, check=check):
                original = self.logs[file]
                self.assertIn(old, original)
                self.logs[file] = original.replace(old, new, 1)
                self.assertEqual(self.check(check), 'FAIL')
                self.logs[file] = original
        for name in ('disk_sha256', 'readback_sha256'):
            for proof in self.rec[name]:
                with self.subTest(name=name, proof=proof):
                    got = self.rec[name][proof]
                    self.rec[name][proof] = 'b' * 64
                    self.assertEqual(self.check('letters-rw'), 'FAIL')
                    self.rec[name][proof] = got

    def test_late_and_gone(self):
        self.rec['tree_reads'].append('P1TREE.TXT')
        self.logs['P1TREE.TXT'] = '\n'.join(
            l for l in self.logs['P0TREE.TXT'].splitlines() if self.uas not in l and self.bot not in l)
        self.logs['P1REG.TXT'] = self.logs['P0REG.TXT']
        self.rec['mode'] = 'late'
        self.rec['boots']['final']['actions'].append('attach')
        self.assertEqual(self.check('x98-before'), 'PASS')
        self.assertEqual(self.check('no-stale-inf'), 'PASS')
        self.rec['boots']['final']['actions'].remove('attach')
        self.assertEqual(self.check('no-stale-inf'), 'FAIL')
        self.rec['boots']['late-pnp'] = {'actions': ['attach']}
        self.assertEqual(self.check('no-stale-inf'), 'PASS')
        self.rec['mode'] = 'gone'
        self.assertEqual(self.check('x98-before'), 'FAIL')
        self.logs['P1REG.TXT'] = self.markers + self.devicepath + 'x98-install\tabsent\t\n'
        self.assertEqual(self.check('x98-before'), 'PASS')
        self.assertEqual(self.check('x98-uninstall'), 'PASS')

    def use_nt_services(self):
        for tag in ('P0', 'A0', 'A1', 'U0'):
            tree = tag + 'TREE.TXT'
            scsi = r'scsi\disk&ven_qemu&prod_harddisk\1'
            self.logs[tree] = self.logs[tree].replace(self.ios, scsi)
            name = tag + 'REG.TXT'
            lines = []
            for line in self.logs[name].splitlines():
                fields = line.split('\t')
                if fields[0] == 'dev':
                    if fields[1] == self.ios:
                        fields[1], fields[2] = scsi, 'disk'
                    else:
                        fields[2] = re.sub(r'\.(?:sys|pdr)$', '', fields[5])
                    fields[5:7] = ['', '']
                    line = '\t'.join(fields)
                lines.append(line)
            self.logs[name] = '\n'.join(lines) + '\n'

    def test_nt_reads_service_without_reg_exe(self):
        self.rec['guest'] = '2000'
        self.use_nt_services()
        self.logs['P0REG.TXT'] += 'version\t5.0.2195\tService Pack 4\n'
        self.assertTrue(all(c['status'] == 'PASS' for c in U.gate_checks(
            self.rec, lambda n: self.logs.get(n, '')).values()))
        self.logs['P0REG.TXT'] = self.logs['P0REG.TXT'].replace('Service Pack 4', 'Service Pack 3')
        self.assertEqual(self.check('x98-before'), 'FAIL')
        self.logs['A1REG.TXT'] = self.logs['A1REG.TXT'].replace('\trdcuas\t', '\tuaspstor\t')
        self.assertEqual(self.check('uas-bound'), 'FAIL')

    def test_reported_keep_does_not_excuse_identified_residue(self):
        self.logs['A1REG.TXT'] += 'svc\txhci98\t4\t\n'
        for summary in ('upgrade: removals: 1 removed, 0 at the restart, 0 kept, 0 failed',
                        'upgrade: removals: 1 removed, 0 at the restart, 1 kept, 0 failed',
                        'leftovers: 5 found, offer 1'):
            with self.subTest(summary=summary):
                self.logs['F1SETUP.LOG'] = summary + '\n'
                self.assertEqual(self.check('x98-leftovers'), 'FAIL')

    def test_incomplete_leftover_log_cannot_pass(self):
        finish = self.logs['F1SETUP.LOG']
        for line in ('leftovers: not read (the Windows folder)',
                     'upgrade: removals: not read (the Windows folder)',
                     'xhci98: leftovers not listed: it is installed or not read',
                     'xhci98: leftover not listed (name too long): C:\\old.inf',
                     'upgrade: removals: the device entries not read whole'):
            with self.subTest(line=line):
                self.logs['F1SETUP.LOG'] = finish + line + '\n'
                self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')
        self.logs['F1SETUP.LOG'] = finish.splitlines()[0] + '\n'
        self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')
        self.logs['F1SETUP.LOG'] += 'upgrade: removals: 1 removed\n'
        self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')
        self.logs['F1SETUP.LOG'] += 'leftovers: 1 found, offer 1\n'
        self.assertEqual(self.check('x98-leftovers'), 'PASS')

    def test_explicit_leftovers_fail(self):
        summary = 'upgrade: removals: some are left'
        clean = self.logs
        for name, prefix in (('SETUP.LOG', ''), ('F1SETUP.LOG', 'finish: ')):
            with self.subTest(log=name):
                self.logs = {name: prefix + summary + '\n'}
                self.assertEqual(self.check('x98-leftovers'), 'FAIL')
        self.logs = clean
        finish = self.logs['F1SETUP.LOG']
        for detail in ('', 'upgrade: removals: the device entries not read whole\n'):
            with self.subTest(detail=detail):
                self.logs['F1SETUP.LOG'] = finish + detail + 'finish: ' + summary + '\n'
                self.assertEqual(self.check('x98-leftovers'), 'FAIL')

    def test_own_inf_logged_as_leftover(self):
        self.logs['F1SETUP.LOG'] += (
            '[12:00:00.00] xhci98: leftover staged INF C:\\WINDOWS\\INF\\OTHER\\'
            'Retro Driver Consortiumrdcuxhci.inf\n')
        self.assertEqual(self.check('x98-leftovers'), 'FAIL')

    def test_ended_removal_compares_final_inventory(self):
        self.logs['F1SETUP.LOG'] = 'upgrade: removals: ended\n'
        self.assertEqual(self.check('x98-leftovers'), 'PASS')
        self.logs['F1SETUP.LOG'] = ('finish: upgrade: removals: 19 removed, 0 at the restart, 1 kept, 0 failed\n'
                                  'finish: upgrade: removals: ended\n')
        self.assertEqual(self.check('x98-leftovers'), 'PASS')
        final = self.logs['A1REG.TXT']
        for row in ('svc\txhcicm\t4\t\n', 'inf-owner\tC:\\WINDOWS\\INF\\OEM33.INF\t1\t0\n'):
            with self.subTest(row=row):
                self.logs['A1REG.TXT'] = final + row
                self.assertEqual(self.check('x98-leftovers'), 'FAIL')

    def test_finish_rollback_checks_final_leftovers(self):
        self.use_nt_services()
        self.rec.update(guest='764')
        self.logs['F1SETUP.LOG'] = (
            'finish: upgrade: check: a service of xHCI98\'s is running, or not read\n'
            'finish: upgrade: put back: the check after the restart failed\n')
        final = self.logs['A1REG.TXT']
        self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')
        self.logs['A1REG.TXT'] = ''
        self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')
        for row in ('svc\txhciuas\t3\txhciuas.sys\n', 'inf-owner\tC:\\Windows\\INF\\oem3.inf\t1\t0\n'):
            with self.subTest(row=row):
                self.logs['A1REG.TXT'] = final + row
                self.assertEqual(self.check('x98-leftovers'), 'FAIL')

    def test_nt_uninstall_requires_successful_retry_and_clean_final_snapshot(self):
        self.rec.update(guest='xp', uninstall_exit=4)
        self.use_nt_services()
        self.logs['REMOVE.LOG'] = 'exit 4\n'
        self.assertEqual(self.check('uninstall'), 'FAIL')
        final = self.logs['U0REG.TXT']
        for code in (0, 3):
            with self.subTest(retry=code):
                self.rec['uninstall_retry_exit'] = code
                self.logs['REMOVE2.LOG'] = f'exit 4\nexit {code}\n'
                self.assertEqual(self.check('uninstall'), 'PASS')
                for residue in ('svc\trdcuas\t3\trdcuas.sys\n', self.own_infs):
                    self.logs['U0REG.TXT'] = final + residue
                    self.assertEqual(self.check('uninstall'), 'FAIL')
                self.logs['U0REG.TXT'] = ''
                self.assertEqual(self.check('uninstall'), 'NOT-READ')
                self.logs['U0REG.TXT'] = final
        for receipt, logged in ((0, 4), (0, 3), (3, 0), (3, None), (4, 4), (5, 5)):
            with self.subTest(receipt=receipt, logged=logged):
                self.rec['uninstall_retry_exit'] = receipt
                self.logs['REMOVE2.LOG'] = '' if logged is None else f'exit {logged}\n'
                self.assertEqual(self.check('uninstall'), 'FAIL')
        self.rec['uninstall_retry_exit'] = 3
        self.logs['REMOVE2.LOG'] = 'exit 3\n'
        self.logs['REMOVE.LOG'] = 'exit 3\n'
        self.assertEqual(self.check('uninstall'), 'FAIL')

    def giveup_fixture(self):
        journal = r'Software\RdcUsb\Uninstall'
        node = r'SYSTEM\CurrentControlSet\Enum\Root\LEGACY_RDCUFIN'
        giveup = 'finish: uninstall journal: removal incomplete, will retry at the next start\n'
        completed = 'finish: No part of this package was found. Removal complete.\n'
        self.rec.update(guest='2000', giveup=True, giveup_wizard=True)
        self.logs['U0REG.TXT'] = self.logs['U0REG.TXT'].replace(
            f'dev\t{self.ctl}\tUSB\\0001\t', f'dev\t{self.ctl}\t\t')
        trigger = 'svc\trdcufin\t2\tC:\\WINNT\\SYSTEM32\\rdcufin.exe\n'
        first_log = giveup + '[00:11:00.000] legacy node ROOT\\LEGACY_RDCUFIN\\0000: removed\n'
        self.logs.update({
            'U1REG.TXT': self.logs['U0REG.TXT'] + trigger,
            'U1JRN.TXT': f'{journal}\tState\tsz\tresuming:1\n',
            'U1NODE.TXT': f'{node}\t\tabsent\t2\n',
            'U1RUN.LOG': first_log,
            'U0JRN.TXT': f'{journal}\t\tabsent\t2\n',
            'U0RUN.LOG': first_log + completed,
        })

    def test_giveup_removes_node_and_retry_finishes(self):
        self.giveup_fixture()
        checks = U.gate_checks(self.rec, lambda name: self.logs.get(name, ''))
        for name in ('uninstall', 'giveup-read', 'node-removed-at-giveup', 'retry-finishes'):
            self.assertEqual(checks[name]['status'], 'PASS')

    def test_giveup_requires_a_fresh_giveup_line_a_pending_trigger_and_the_wizard(self):
        self.giveup_fixture()
        self.logs['U1RUN.LOG'] = self.logs['REMOVE.LOG']
        self.assertEqual(self.check('giveup-read'), 'FAIL')
        self.giveup_fixture()
        self.logs['REMOVE.LOG'] += self.logs['U1RUN.LOG']
        self.assertEqual(self.check('giveup-read'), 'FAIL')
        self.setUp()
        self.giveup_fixture()
        self.rec['giveup_wizard'] = False
        self.assertEqual(self.check('giveup-read'), 'FAIL')
        self.rec['giveup_wizard'] = True
        self.logs['U1REG.TXT'] = self.logs['U0REG.TXT']
        self.assertEqual(self.check('giveup-read'), 'FAIL')
        self.giveup_fixture()
        self.logs['U1JRN.TXT'] = self.logs['U0JRN.TXT']
        self.assertEqual(self.check('giveup-read'), 'FAIL')

    def test_giveup_rejects_an_identity_change_even_with_a_giveup_line(self):
        self.giveup_fixture()
        self.logs['U1RUN.LOG'] += "finish: uninstall journal: the finisher's identity changed\n"
        self.assertEqual(self.check('giveup-read'), 'FAIL')

    def test_retry_fails_if_residue_or_journal_remains_or_completion_is_stale(self):
        self.giveup_fixture()
        clean = self.logs['U0REG.TXT']
        self.logs['U0REG.TXT'] = self.logs['U1REG.TXT']
        self.assertEqual(self.check('uninstall'), 'FAIL')
        self.assertEqual(self.check('retry-finishes'), 'FAIL')
        self.logs['U0REG.TXT'] = clean
        closed = self.logs['U0JRN.TXT']
        self.logs['U0JRN.TXT'] = self.logs['U1JRN.TXT']
        self.assertEqual(self.check('retry-finishes'), 'FAIL')
        self.logs['U0JRN.TXT'] = closed
        self.logs['U1RUN.LOG'] = self.logs['U0RUN.LOG']
        self.assertEqual(self.check('retry-finishes'), 'FAIL')

    def test_2000_requires_both_node_removal_and_a_missing_enum_key(self):
        self.giveup_fixture()
        absent = self.logs['U1NODE.TXT']
        self.logs['U1NODE.TXT'] = absent.replace('\t\tabsent\t2', '\tClass\tsz\tLegacyDriver')
        self.assertEqual(self.check('node-removed-at-giveup'), 'FAIL')
        self.logs['U1NODE.TXT'] = absent.replace('\t2\n', '\t5\n')
        self.assertEqual(self.check('node-removed-at-giveup'), 'FAIL')
        self.logs['U1NODE.TXT'] = absent
        self.logs['U1RUN.LOG'] = self.logs['U1RUN.LOG'].partition('[')[0]
        self.assertEqual(self.check('node-removed-at-giveup'), 'FAIL')

    def test_uninstall_lists_exact_residue_and_ps2_evidence_without_changing_gate(self):
        self.rec['guest'] = '2000'
        self.use_nt_services()
        base = self.logs['U0REG.TXT']
        rows = [
            r'SYSTEM\CurrentControlSet\Services\RdcuFin',
            r'SYSTEM\CurrentControlSet\Enum\Root\LEGACY_RDCUFIN',
            r'SYSTEM\CurrentControlSet\Enum\Root\LEGACY_RDCUFIN\0000',
        ]
        ps2 = r'Root\*PNP030b\1_0_22_0_32_0'
        live = f'0 | status=8 | problem=0 | {ps2} | Standard PS/2 Keyboard'
        self.logs['UBREG.TXT'] = '\n'.join(f'rdc-key\t{row}' for row in rows)
        self.logs['UBTREE.TXT'] = live
        self.rec['tree_reads'] += ['UBTREE.TXT']
        self.logs['U0REG.TXT'] = base + f'dev\t{ps2}\ti8042prt\tPS2_KEYBOARD\t*PNP030b\t\t\tkeyboard.inf\n'
        self.logs['U0REG.TXT'] += '\n'.join(f'rdc-key\t{row}' for row in rows[1:]) + '\n'
        # Diagnostic rows alone never change the existing uninstall predicate.
        before = self.check('uninstall')
        self.logs['U0REG.TXT'] += 'dev\tRoot\\LEGACY_RDCUFIN\\0000\trdcufin\t\t\t\t\t\n'
        check = U.gate_checks(self.rec, lambda name: self.logs.get(name, ''))['uninstall']
        self.assertEqual(before, 'PASS')
        self.assertEqual(check['status'], 'FAIL')
        self.assertIn('\n'.join(rows), check['evidence'])
        self.assertIn(f'PS/2 live tree:\n{live}', check['evidence'])
        self.assertIn(f'PS/2 registry IDs: {ps2}', check['evidence'])
        self.assertIn('U0 registry residue:\n' + '\n'.join(rows[1:]), check['evidence'])

    def test_uninstall_absence_requires_complete_captures(self):
        registry = ("version\t5.0.2195\tService Pack 4\ndesktop\t1\n"
                    "read\tenum\t1\nread\tservices\t1\nread\trun\t1\n"
                    "read\tprocess\t1\nread\tinf\t1\n")
        row = "0 | status=8 | problem=0 | HTREE\\ROOT\\0 | Root\n"
        tree = row + "X98 tree complete\n"
        for reg, raw, read, residue, ps2 in (
                ("", "", True, "unread", "unread"),
                (registry.split("read\trun")[0], row, True, "unread", "unread"),
                (registry[:-1], tree[:-1], True, "unread", "unread"),
                (registry, tree, False, "none", "unread"),
                (registry, "X98 tree complete\n", True, "none", "unread"),
                (registry, row + "1 | stat\nX98 tree complete\n", True, "none", "unread"),
                (registry, tree, True, "none", "none")):
            with self.subTest(reg=reg, tree=raw, read=read):
                self.logs['URREG.TXT'] = reg
                self.logs['URTREE.TXT'] = raw
                self.rec['tree_reads'] = ['URTREE.TXT'] if read else []
                detail = U.gate_checks(self.rec, lambda name: self.logs.get(name, ''))['uninstall']['evidence']
                self.assertIn(f'UR registry residue:\n{residue}\n', detail)
                self.assertIn(f'PS/2 live tree:\n{ps2}', detail.split('UR registry residue:')[1].split('U0 ')[0])

    def test_xp_native_bot_volume_and_rdc_uas_disk(self):
        self._native_bot_volume('xp')

    def test_2000_native_bot_volume_and_rdc_uas_disk(self):
        self._native_bot_volume('2000')

    def _native_bot_volume(self, guest):
        self.rec['guest'] = guest
        self.use_nt_services()
        disk = r'rdcuuas\disk&ven_qemu&prod_harddisk\x98uas01&0'
        scsi = r'scsi\disk&ven_qemu&prod_harddisk\1'
        bot_disk = r'usbstor\disk&ven_qemu\x98bot01&0'
        volume = r'storage\removablemedia\7&3afb14bd&0&rm'
        for tag in ('A0', 'A1'):
            self.logs[tag + 'TREE.TXT'] = self.logs[tag + 'TREE.TXT'].replace(scsi, disk) + self.tree([
                (4, bot_disk, 'USB Disk'), (5, volume, 'Generic volume')])
            self.logs[tag + 'REG.TXT'] = self.logs[tag + 'REG.TXT'].replace(scsi, disk) + (
                f'dev\t{bot_disk}\tdisk\t\t\t\t\tdisk.inf\n'
                f'dev\t{volume}\t\tSTORAGE\\Volume\tSTORAGE\\Volume\t\t\tvolume.inf\n')
        self.assertEqual(self.check('rebound'), 'PASS')
        self.assertEqual(self.check('uas-bound'), 'PASS')
        final = self.logs['A1REG.TXT']
        self.logs['A1REG.TXT'] = final.replace('volume.inf', 'foreign.inf')
        self.assertEqual(self.check('rebound'), 'FAIL')
        self.logs['A1REG.TXT'] = final.replace(f'{disk}\tdisk', f'{disk}\tforeign')
        self.assertEqual(self.check('uas-bound'), 'FAIL')

    def test_uninstall_refusal_before_shutdown_stall(self):
        self.rec.pop('uninstall_exit')
        self.rec['boots']['final']['lines'] = ['X98 exit REMOVE.TXT 5']
        self.logs['REMOVE.LOG'] = 'exit 5\n'
        self.logs['U0REG.TXT'] = ''
        self.assertEqual(self.check('uninstall'), 'FAIL')
        self.logs['REMOVE.LOG'] = 'exit 3\n'
        self.assertEqual(self.check('uninstall'), 'NOT-READ')

    def test_finish_failed_rollback_requires_final_leftover_evidence(self):
        self.use_nt_services()
        self.rec.update(guest='xp')
        self.logs['F1SETUP.LOG'] = (
            'finish: upgrade: stopped after 3 attempts; state rollback failed; '
            'left: no counts of the removals (see the log)\n')
        self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')
        self.logs['A1REG.TXT'] += 'inf-owner\tC:\\Windows\\INF\\oem1.inf\t1\t0\n'
        self.assertEqual(self.check('x98-leftovers'), 'FAIL')

    def test_checked_finish_with_leftover_devices_requires_inventory(self):
        log = ('finish: upgrade: stopped after 3 attempts; state checked; '
               'left: 1 device entries, 0 settings, 0 other drivers\' sets '
               'and 0 other items of xHCI98\'s (see the log)\n')
        self.logs['F1SETUP.LOG'] = log
        self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')
        self.logs['A1REG.TXT'] += self.source_infs
        self.assertEqual(self.check('x98-leftovers'), 'FAIL')
        self.logs['F1SETUP.LOG'] = log.replace('1 device entries', '0 device entries')
        self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')

    def test_windows_10_uses_uaspstor_and_requires_migration_and_traffic(self):
        self.use_nt_services()
        self.rec.update(guest='1064', uas_before='UASPStor', uas_after='UASPStor')
        for tag, driver in (('P0', 'xhciuas'), ('A0', 'rdcuas'), ('A1', 'rdcuas')):
            name = tag + 'REG.TXT'
            self.logs[name] = self.logs[name].replace(f'\t{driver}\t', '\tUASPStor\t')
        self.assertEqual(self.check('x98-before'), 'PASS')
        self.assertEqual(self.check('uas-bound'), 'PASS')
        self.assertEqual(self.check('rebound'), 'PASS')
        final = self.logs['A1REG.TXT']
        for old in ('xhci98', 'xhciuas', 'xhcicm'):
            with self.subTest(service=old):
                self.logs['A1REG.TXT'] = final + f'dev\troot\\phantom\\0001\t{old}\t\t\t\t\t\n'
                self.assertEqual(self.check('rebound'), 'FAIL')
        self.logs['A1REG.TXT'] = final.replace('\trdcuxhci\t', '\tusbxhci\t', 1)
        self.assertEqual(self.check('rebound'), 'FAIL')
        self.logs['A1REG.TXT'] = final
        for trace in (None, 'usb_msd_cmd_submit dev 0'):
            with self.subTest(trace=trace):
                self.rec['uas_trace'] = trace
                self.assertEqual(self.check('uas-bound'), 'NOT-READ')
                self.assertEqual(self.check('rebound'), 'NOT-READ')

    def test_unread_devnode_status(self):
        final = self.logs['A1TREE.TXT']
        for missing in ('status-cr=13 | problem=-', 'status=- | problem=-', 'status=- | problem=0'):
            with self.subTest(missing=missing):
                self.logs['A1TREE.TXT'] = final.replace('status=00000008 | problem=0 | ' + self.uas,
                                                     missing + ' | ' + self.uas)
                self.assertEqual(self.check('rebound'), 'NOT-READ')
                self.assertEqual(self.check('uas-bound'), 'NOT-READ')
        self.logs['A1TREE.TXT'] = final.replace('status=00000008 | problem=0 | ' + self.ios,
                                             'status-cr=13 | problem=- | ' + self.ios)
        self.assertEqual(self.check('uas-bound'), 'NOT-READ')
        self.logs['U0TREE.TXT'] = self.logs['U0TREE.TXT'].replace('status=00000008', 'status=-')
        self.assertEqual(self.check('uninstall'), 'NOT-READ')

    def test_ios_loader_does_not_hide_unknown_port_driver(self):
        final = self.logs['A1REG.TXT']
        self.logs['A1REG.TXT'] = final.replace('rdcuasio.pdr', 'foreign.mpd')
        self.assertEqual(self.check('rebound'), 'FAIL')
        self.logs['A1REG.TXT'] = final.replace('rdcuasio.pdr', '')
        self.assertEqual(self.check('rebound'), 'FAIL')

    def test_9x_accepts_only_the_proven_bot_ios_chain(self):
        bot_disk = r'usbstor\disk&ven_qemu\x98bot01&0'
        scsi_disk = r'scsi\qemu_disk\usbstor&disk&ven_qemu&x98bot01&000'
        original_tree = self.logs['A1TREE.TXT']
        original_reg = self.logs['A1REG.TXT']
        for guest in ('98se', 'me'):
            with self.subTest(guest=guest):
                self.rec['guest'] = guest
                self.logs['A1TREE.TXT'] = original_tree + self.tree([
                    (4, bot_disk, 'USB Storage'), (5, scsi_disk, 'Disk')])
                final = original_reg + (
                    f'dev\t{bot_disk}\tstorage\\0000\t\t\tusbmphlp.pdr\t*ios\tusbntmap.inf\n'
                    f'dev\t{scsi_disk}\tdiskdrive\\0000\t\t\t\t\tdiskdrv.inf\n')
                self.logs['A1REG.TXT'] = final
                self.assertEqual(self.check('rebound'), 'PASS')
                for bad in (final.replace('usbmphlp.pdr', 'unknown.pdr'),
                            final.replace('diskdrv.inf', 'other.inf'),
                            final.replace(self.dev(self.bot, 'usbstor', self.bot_id),
                                          self.dev(self.bot, 'hidusb', self.bot_id))):
                    self.logs['A1REG.TXT'] = bad
                    self.assertEqual(self.check('rebound'), 'FAIL')

    def test_9x_accepts_native_esdi_only_below_the_rdc_ios_disk(self):
        esdi = r'esdi\qemu____qemu_harddisk___2\rdcuuas&iosdisk&0usb&vid_46f4&pid_0003&x98uas0100'
        for tag in ('A0', 'A1'):
            tree, reg = tag + 'TREE.TXT', tag + 'REG.TXT'
            row = self.tree([(5, esdi, 'Disk drive')])
            self.logs[tree] = self.logs[tree].replace(self.tree([(4, self.ios, 'IOS Disk')]),
                                                     self.tree([(4, self.ios, 'IOS Disk')]) + row)
            self.logs[reg] += f'dev\t{esdi}\tDiskDrive\\0007\tGenDisk\t\t\t\tDISKDRV.INF\n'
        self.assertEqual(self.check('rebound'), 'PASS')
        self.assertEqual(self.check('uas-bound'), 'PASS')
        native = self.logs['A1REG.TXT']
        for bad in (native.replace('DISKDRV.INF', 'foreign.inf'),
                    native.replace('\t\t\tDISKDRV.INF', '\tforeign.pdr\t\tDISKDRV.INF'),
                    native.replace('rdcuasio.pdr', 'foreign.pdr')):
            self.logs['A1REG.TXT'] = bad
            self.assertEqual(self.check('rebound'), 'FAIL')
        self.logs['A1REG.TXT'] = native
        self.logs['A1TREE.TXT'] = self.logs['A1TREE.TXT'].replace(row, '') + row
        self.assertEqual(self.check('rebound'), 'FAIL')

    def test_owner_and_foreign_bindings_before_and_after_replug(self):
        for mode in ('present', 'late'):
            self.rec['mode'] = mode
            for tag in ('A0', 'A1'):
                name = tag + 'REG.TXT'
                good = self.logs[name]
                for change, check in (
                        (good.replace('rdcuas.sys', 'xhciuas.sys'), 'uas-bound'),
                        (good + self.dev(r'usb\vid_46f4&pid_0003\phantom', 'xhciuas'), 'rebound'),
                        (good.replace('rdcuasio.pdr', 'foreign.pdr'), 'rebound')):
                    with self.subTest(mode=mode, phase=tag, check=check):
                        self.logs[name] = change
                        self.assertEqual(self.check(check), 'FAIL')
                self.logs[name] = good
        self.assertEqual(self.check('uas-bound'), 'PASS')
        self.assertEqual(self.check('rebound'), 'PASS')

    def test_removals_ended_with_kept_or_pending_items(self):
        self.logs['F1SETUP.LOG'] = ('finish: upgrade: removals: 12 removed, 1 at the restart, '
                                   '3 kept, 0 failed\nfinish: upgrade: removals: ended\n')
        self.assertEqual(self.check('x98-leftovers'), 'PASS')
        self.logs['F1SETUP.LOG'] += 'finish: upgrade: removals: some are left\n'
        self.assertEqual(self.check('x98-leftovers'), 'FAIL')

    def test_no_stale_inf_does_not_infer_a_binding_from_missing_uas(self):
        for tag in ('A0', 'A1'):
            tree = tag + 'TREE.TXT'
            self.logs[tree] = ''.join(line for line in self.logs[tree].splitlines(keepends=True)
                                      if self.uas not in line and self.ios not in line)
        self.assertEqual(self.check('no-stale-inf'), 'NOT-READ')
        self.assertEqual(self.check('uas-bound'), 'FAIL')
        self.logs['A1REG.TXT'] += self.source_infs
        self.assertEqual(self.check('no-stale-inf'), 'FAIL')

    def test_read_tree_without_the_controller_or_uas_fails_uas_bound(self):
        self.logs['A1TREE.TXT'] = self.tree([(0, r'htree\root\0', 'Root')])
        self.assertEqual(self.check('uas-bound'), 'FAIL')
        del self.logs['A1TREE.TXT']
        self.assertEqual(self.check('uas-bound'), 'NOT-READ')

    def test_storejet_is_recognized_on_9x(self):
        self.rec['uas_fixture'] = 'storejet'
        for name in self.logs:
            self.logs[name] = self.logs[name].replace('vid_46f4&pid_0003', 'vid_174c&pid_5106')
        for check in ('x98-before', 'rebound', 'uas-bound', 'no-stale-inf'):
            self.assertEqual(self.check(check), 'PASS', check)

    def test_9x_console_log_and_install_record(self):
        self.rec['mode'] = 'gone'
        self.logs['P1REG.TXT'] = 'x98-install\tabsent\t\n'
        for label, log, registry in (('install', 'X98INST.LOG', 'P0REG.TXT'),
                                     ('uninstall', 'X98UNIN.LOG', 'P1REG.TXT')):
            name = 'x98-' + label
            original = self.logs[log]
            self.assertEqual(self.check(name), 'PASS')
            self.logs[log] = 'unread trailer\n'
            self.assertEqual(self.check(name), 'NOT-READ')
            self.logs[log] = 'exit 2\n'
            self.assertEqual(self.check(name), 'FAIL')
            self.logs[log] = original
            state = self.logs[registry]
            self.logs[registry] = re.sub(r'(?m)^x98-install\t.*\n', '', state)
            self.assertEqual(self.check(name), 'NOT-READ')
            wrong = 'x98-install\tabsent\t\n' if label == 'install' else self.installed
            self.logs[registry] += wrong
            self.assertEqual(self.check(name), 'FAIL')

    def test_9x_search_paths_and_matching_infs(self):
        self.logs['F1SETUP.LOG'] = 'upgrade: removals: ended\n'
        final = self.logs['A1REG.TXT']
        for folder in (r'C:\XHCI98', r'C:\Custom Drivers\XHCI'):
            with self.subTest(folder=folder):
                inf = folder + r'\XHCIUAS.INF'
                self.logs['A1REG.TXT'] = final + f'inf-owner\t{inf}\t1\t0\ninf-line\t{inf}\t{self.uas_id}\n'
                self.assertEqual(self.check('x98-leftovers'), 'FAIL')
                self.assertEqual(self.check('no-stale-inf'), 'FAIL')
                self.logs['A1REG.TXT'] = final.replace('%windir%\\inf', '%windir%\\inf;"' + folder + '\\"')
                self.assertEqual(self.check('x98-leftovers'), 'FAIL')
                self.assertEqual(self.check('no-stale-inf'), 'FAIL')
        self.logs['A1REG.TXT'] = final.replace(self.devicepath, '')
        self.assertEqual(self.check('x98-leftovers'), 'NOT-READ')
        self.assertEqual(self.check('no-stale-inf'), 'NOT-READ')


class RollbackOut(unittest.TestCase):
    """Issue 0089: the forced-failure leg's own check."""

    ARP_OUT = 'Software\\x\t\tabsent\t2\n'
    ARP_DENIED = 'Software\\x\t\tabsent\t5\n'
    ARP_IN = 'Software\\x\tDisplayName\tsz\txHCI98\n'
    FAIL = ("finish: upgrade: check: a filter list names one of xHCI98's filters, or was not read\n"
            'finish: upgrade rollback: apply failed: PCI\\VEN_1B21&DEV_1042\\0\n'
            'finish: upgrade: stopped after 3 attempts; state rollback failed\n')
    RUN ='run\tHKLM\tSoftware\\Run\txHCI98 USB Tree\t"C:\\XHCI98\\XHCITR64.EXE" /tray\n'
    REG = 'read\trun\t1\nread\tprocess\t1\n'

    def judge(self, logs):
        return U._gate_rollback_out({'force_rollback_fail': True}, lambda n: logs.get(n, ''))

    def whole(self, **over):
        logs = {'F1SETUP.LOG': self.FAIL, 'F1ARP.TXT': self.ARP_OUT, 'A0ARP.TXT': self.ARP_OUT,
                'F1REG.TXT': self.REG, 'A0REG.TXT': self.REG}
        logs.update(over)
        return self.judge({k: v for k, v in logs.items() if v is not None})

    def test_out(self):
        status, _ = self.whole()
        self.assertIs(status, True)
        status, detail = self.whole(**{'A0REG.TXT': None})
        self.assertIsNone(status, 'a start whose Run values were not read decides nothing')
        self.assertIn("'A0'", detail)

    def test_boots_from_snapshots(self):
        # A start with a registry snapshot and no Setup log is still read.
        status, detail = self.whole(**{'F2REG.TXT': self.REG + self.RUN, 'F2ARP.TXT': self.ARP_OUT})
        self.assertIs(status, False)
        self.assertIn("'F2'", detail)
        status, detail = self.whole(**{'F2REG.TXT': self.REG})
        self.assertIsNone(status, 'its uninstall key not read')
        self.assertIn("'F2'", detail)

    def test_not_spent(self):
        status, detail = self.whole(**{'F1SETUP.LOG': self.FAIL.rsplit('finish: upgrade: stopped', 1)[0]})
        self.assertIsNone(status, 'the attempts not spent: nothing decided')
        self.assertIn('not spent', detail)

    def test_start_missing_whole(self):
        logs = {'F1SETUP.LOG': self.FAIL, 'F1ARP.TXT': self.ARP_OUT, 'A0ARP.TXT': self.ARP_OUT,
                'F1REG.TXT': self.REG, 'A0REG.TXT': self.REG}
        status, detail = U._gate_rollback_out({'force_rollback_fail': True, 'boots': {'F1': {}, 'F2': {}}},
                                              lambda n: logs.get(n, ''))
        self.assertIsNone(status, 'a start the receipt lists, with nothing read')
        self.assertIn("'F2'", detail)

    def test_start_without_snapshot(self):
        status, detail = self.whole(**{'F2SETUP.LOG': self.FAIL, 'F2ARP.TXT': self.ARP_IN})
        self.assertIs(status, False, 'a start with the uninstall entry back, its snapshot missing')
        status, detail = self.whole(**{'F2SETUP.LOG': self.FAIL, 'F2ARP.TXT': self.ARP_OUT})
        self.assertIsNone(status, 'its Run values not read')
        self.assertIn("'F2'", detail)

    def test_process_unread(self):
        status, detail = self.whole(**{'F1REG.TXT': 'read\trun\t1\nread\tprocess\t0\n'})
        self.assertIsNone(status, 'a start whose process list was not read decides nothing')
        self.assertIn("'F1'", detail)

    def test_tree_running(self):
        status, _ = self.whole(**{'F1REG.TXT': self.REG + 'process\tC:\\XHCI98\\XHCITR64.EXE\n'})
        self.assertIs(status, False, 'the Tree running at a start')

    def test_back(self):
        status, _ = self.whole(**{'A0ARP.TXT': self.ARP_IN})
        self.assertIs(status, False)
        status, _ = self.whole(**{'A0REG.TXT': self.REG + self.RUN})
        self.assertIs(status, False)

    def test_arp_errors(self):
        status, detail = self.whole(**{'A0ARP.TXT': self.ARP_DENIED})
        self.assertIsNone(status, 'a key not opened for another reason is not read')
        self.assertIn("'A0'", detail)
        self.assertEqual(U._gate_arp_state(self.ARP_OUT), 'absent')
        self.assertEqual(U._gate_arp_state(self.ARP_IN), 'present')
        self.assertIsNone(U._gate_arp_state(''))
        self.assertIsNone(U._gate_arp_state(self.ARP_IN + 'Software\\x\\y\t\tabsent\t5\n'))

    def test_premise(self):
        status, detail = self.whole(**{'F1SETUP.LOG': 'finish: upgrade: check passed\n'})
        self.assertIsNone(status)
        self.assertIn('premise not reached', detail)
        other = ("finish: upgrade: check: a service of xHCI98's is running, or not read\n"
                 'finish: upgrade rollback: apply failed: PCI\\VEN_1B21\n')
        status, _ = self.whole(**{'F1SETUP.LOG': other})
        self.assertIsNone(status, 'another check failing is not the premise')
        status, _ = self.whole(**{'F1SETUP.LOG': self.FAIL.replace('PCI\\VEN', 'Software\\VEN')})
        self.assertIsNone(status, 'a restore failing on a value, not the controller')
        status, _ = self.judge({'F1SETUP.LOG': self.FAIL, 'F1ARP.TXT': self.ARP_OUT})
        self.assertIsNone(status, 'no start read by its registry snapshot')


class StreamsOffOwner(unittest.TestCase):
    """Issue 0089, streams off: the drive's Bulk-Only identity and its USBSTOR disk."""

    BOT = 'usb\\vid_174c&pid_5106\\x98uas01&bot'
    DISK = 'usbstor\\disk&ven_storejet&prod_transcend&rev_0\\x98uas01&0'
    SCSI = 'scsi\\disk&ven_storejet&prod_transcend\\1&0'

    def owner(self, disk, expected):
        branch = {self.BOT: ((), True, ''), disk: ((self.BOT,), True, '')}
        devs = {self.BOT: {'binding': 'C:\\Windows\\system32\\drivers\\USBSTOR.SYS'},
                disk: {'binding': 'C:\\Windows\\system32\\drivers\\disk.sys'}}
        return U._gate_uas_owner('A1', 'read\tenum\t1\n', {'x': 1}, branch, [self.BOT], devs,
                                 expected, False)[0]

    def test_usbstor_disk(self):
        self.assertIs(self.owner(self.DISK, 'usbstor'), True)
        self.assertIs(self.owner(self.DISK, 'rdcuas'), False, 'a USBSTOR disk is not a UAS disk')
        branch = {self.BOT: ((), True, ''), self.SCSI: ((self.BOT,), True, '')}
        self.assertEqual(U._gate_uas_disks(branch, [self.BOT], False, True), [])
        self.assertEqual(U._gate_uas_disks(branch, [self.BOT], False), [self.SCSI])


class UasRedo(unittest.TestCase):
    """Issue 0089, the maintainers' decision refining Q2258: the drive reinstalled."""

    ARP_OUT = 'Software\\x\t\tabsent\t2\n'
    ARP_IN = 'Software\\x\tDisplayName\tsz\txHCI98\n'
    NOTED = ('finish: upgrade: check: UAS parent USB\\VID_46F4&PID_0003\\X98UAS01 not working '
             'on rdcuas: binding rdcuas, state 0, status 0x01806400, problem 39; Windows '
             "installs it again after xHCI98's removals, no rollback\n")
    REMOVED = ('finish: upgrade: UAS drive USB\\VID_46F4&PID_0003\\X98UAS01: device node removed; '
               'parent USB\\ROOT_HUB30\\4&1&0\n')
    READY = ("finish: upgrade: UAS drives ready: the xhciuas service gone, no INF of xHCI98's left\n"
             'finish: upgrade: UAS drive USB\\VID_46F4&PID_0003\\X98UAS01: USB\\ROOT_HUB30\\4&1&0 '
             're-enumerated: 0x00000000\n')
    AGAIN = 'finish: upgrade: UAS drive USB\\VID_46F4&PID_0003\\X98UAS01 reinstalled by Windows\n'
    DONE = ('finish: upgrade: done; the log lists any xHCI98 settings that were changed; UAS drive '
            'USB\\VID_46F4&PID_0003\\X98UAS01 reinstalled by Windows\n')
    REG = 'read\trun\t1\nread\tprocess\t1\n'

    def judge(self, **over):
        logs = {'F1SETUP.LOG': self.NOTED + self.REMOVED + self.READY + self.AGAIN + self.DONE,
                'F1REG.TXT': self.REG, 'F1ARP.TXT': self.ARP_OUT, 'A0ARP.TXT': self.ARP_OUT,
                'A0REG.TXT': self.REG}
        logs.update(over)
        logs = {k: v for k, v in logs.items() if v is not None}
        return U._gate_uas_redo({'force_uas_fail': True}, lambda n: logs.get(n, ''))

    def test_reinstalled(self):
        status, _ = self.judge()
        self.assertIs(status, True)

    def test_premise(self):
        status, detail = self.judge(**{'F1SETUP.LOG': self.REMOVED + self.AGAIN + self.DONE})
        self.assertIsNone(status)
        self.assertIn('premise not reached', detail)
        status, _ = self.judge(**{'F1SETUP.LOG': self.NOTED.replace('problem 39', 'problem 0')
                                  + self.REMOVED + self.AGAIN + self.DONE})
        self.assertIsNone(status, 'no problem code: not the forced failure')
        status, _ = self.judge(**{'F1REG.TXT': None})
        self.assertIsNone(status, 'no start read by its registry snapshot')

    def test_failures(self):
        rolled = 'finish: upgrade journal: rolling back;0;r;x\n'
        for logs, why in (
                ({'F1SETUP.LOG': self.NOTED + rolled + self.REMOVED + self.AGAIN + self.DONE},
                 'a rollback'),
                ({'F1SETUP.LOG': self.NOTED + self.REMOVED + self.DONE}, 'not reinstalled'),
                ({'F1SETUP.LOG': self.NOTED + self.AGAIN + self.DONE}, 'no node removed'),
                ({'F1SETUP.LOG': self.NOTED + self.REMOVED + self.AGAIN}, 'not in the result'),
                ({'A0ARP.TXT': self.ARP_IN}, 'the uninstall entry back')):
            status, _ = self.judge(**logs)
            self.assertIs(status, False, why)

    def test_ready_and_reenumerated(self):
        for ready, why in (('', 'no readiness or re-enumeration'),
                           (self.READY.replace('0x00000000', '0x0000000D'), 're-enumeration failed'),
                           (self.READY.split('\n', 1)[1], 'not ready')):
            status, _ = self.judge(**{'F1SETUP.LOG': self.NOTED + self.REMOVED + ready + self.AGAIN
                                      + self.DONE})
            self.assertIs(status, False, why)

    def test_same_drive_in_order(self):
        other = lambda text: text.replace('X98UAS01', 'OTHER01')
        status, _ = self.judge(**{'F1SETUP.LOG': self.NOTED + other(self.REMOVED + self.AGAIN
                                                                    + self.DONE)})
        self.assertIs(status, False, 'another drive removed and reinstalled')
        status, _ = self.judge(**{'F1SETUP.LOG': self.REMOVED + self.AGAIN + self.NOTED + self.DONE})
        self.assertIs(status, False, 'removed and reinstalled before the check noted it')
        early = self.NOTED + self.READY + self.REMOVED + self.AGAIN + self.DONE
        status, _ = self.judge(**{'F1SETUP.LOG': early, 'F2SETUP.LOG': early,
                                  'F2REG.TXT': self.REG, 'F2ARP.TXT': self.ARP_OUT})
        self.assertIs(status, False, 'ready before the removal, in two copies of the log')

    def test_last_start_log_unread(self):
        for missing in (None, '', '   '):
            with self.subTest(log=missing):
                status, detail = self.judge(**{'F2REG.TXT': self.REG,
                                               'F2ARP.TXT': self.ARP_OUT,
                                               'F2SETUP.LOG': missing})
                self.assertIsNone(status)
                self.assertIn('F2 SETUP.LOG unread', detail)

    def test_tree_at_a0(self):
        status, _ = self.judge(**{'A0REG.TXT': self.REG + 'process\tC:\\XHCI98\\XHCITR64.EXE\n'})
        self.assertIs(status, False, 'the Tree running at the first start after')

    def test_tree_back_at_a_start(self):
        run = 'run\tHKLM\tSoftware\\Run\txHCI98 USB Tree\t"C:\\XHCI98\\XHCITR64.EXE" /tray\n'
        status, detail = self.judge(**{'F1REG.TXT': self.REG + run})
        self.assertIs(status, False, 'the Tree registered at the finish')
        self.assertIn("Tree at ['F1']", detail)

    def test_unread(self):
        status, detail = self.judge(**{'A0ARP.TXT': None})
        self.assertIsNone(status)
        self.assertIn("'A0'", detail)


if __name__ == '__main__':
    unittest.main(verbosity=1)
