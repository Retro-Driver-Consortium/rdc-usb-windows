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


if __name__ == '__main__':
    unittest.main(verbosity=1)
