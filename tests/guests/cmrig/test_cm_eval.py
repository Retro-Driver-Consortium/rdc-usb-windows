"""The host self-test of the connection manager readings' checks
(cm_eval.py), of run_cm.py's pure parts (the INF's two values, the medium,
the folders it may delete) and of the guest scripts' markers. No guest, no
QEMU. Python 3, standard library only.

  python test_cm_eval.py
"""

import os
import re
import sys
import tempfile
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import cm_eval as E    # noqa: E402
import run_cm as R     # noqa: E402

GUEST = os.path.join(HERE, 'guest')


def ring(*items):
    """A debug console's text: (label, value) as the driver's ring writes
    them, a string as a line of its own."""
    out = []
    for it in items:
        if isinstance(it, tuple):
            out.append('%s=%08X\r' % it)
        else:
            out.append(it)
    return '\n'.join(out) + '\n'


FLUSH = (('flush.reason', 2), ('flush.dropped', 0), ('flush.truncated', 0))

# What the stage's base image wrote on XP in the smoke reading, with the
# record the stage adds (cm.plat.facts): the order and values are the log's.
NT_RING = ring(('cm.start', 1), ('cm.nhi.vendor', 0x8086), ('cm.nhi.device', 0x15BF),
               ('cm.nhi.class', 0x088000), ('cm.plat.facts', E.FACTS_NT), ('cm.profile', 2),
               ('cm.cfg.ids', 0x15BF8086), ('cm.reenum.member', 0x20801),
               ('cm.bind', 0), ('cm.driver-ready', 0xA2), ('cm.dev.count', 0),
               *FLUSH, ('cm.chain.start', 0x10100), ('cm.chain.attach', 0x02020210), *FLUSH)
# 98 SE and ME: the role is chosen with no ids read: the NHI's own ids are 0.
VMM_RING = ring(('cm.start', 1), ('cm.nhi.vendor', 0), ('cm.nhi.device', 0), ('cm.nhi.class', 0),
                ('cm.plat.facts', E.FACTS_VMM), ('cm.profile', 2), ('cm.cfg.ids', 0x15BF8086),
                ('cm.bind', 0), ('cm.driver-ready', 0xA2), *FLUSH)

NHI = 'PCI\\VEN_8086&DEV_15BF&SUBSYS_22B017AA&REV_01\\6&1B2238ED&0&00000040'
NVME = 'PCI\\VEN_1B36&DEV_0010&SUBSYS_11001AF4&REV_02\\7&2&0&0000'
ROOT = 'HTREE\\ROOT\\0'


def tree_block(tag, ids, rc=0, end=True, root=True):
    lines = ['CM TREE-BEGIN %s ' % tag, 'CM TREE %s errorlevel %d ' % (tag, rc)]
    if root:
        lines.append('0 | status=- | problem=- | %s | ' % ROOT)
    for depth, (i, prob) in enumerate(ids):
        lines.append('%d | status=0180200A | problem=%s | %s | some device' % (depth + 1, prob, i))
    if end:
        lines.append('CM TREE-END %s ' % tag)
    return '\n'.join(lines) + '\n'


NVME_OK = 'CM NVME BEGIN nvment\nCM NVME DRIVER errorlevel 0\nCM NVME DRIVE E\nCM NVME WRITE ok E\nCM NVME END\n'


def nt_serial(nhi_problem=0, plug=True, pulled=None, nvme=NVME_OK):
    s = 'CM INST BEGIN\nCM INST nhi errorlevel 3\nCM INST ports errorlevel 0\nCM INST END\n'
    s += tree_block('b0', [(NHI, nhi_problem)])
    if plug:
        s += tree_block('plug', [(NHI, 0), (NVME, 1)])
        s += nvme
    if pulled is not None:
        s += tree_block('pull', [(NHI, 0)] + ([(NVME, 1)] if pulled is False else []))
    return s


def by_name(cs):
    return dict((c[0], c) for c in cs)


PLUGGED = {'plugged': True}
PULLED = {'plugged': True, 'unplugged': True}


class Records(unittest.TestCase):
    def test_equals_form(self):
        r = E.ring_records('cm.start=00000001\r\ncm.plat.facts=00080202\r\n')
        self.assertEqual(r, [('cm.start', 1), ('cm.plat.facts', 0x00080202)])

    def test_image_note_and_torn_lines(self):
        r = E.ring_records('cm.unload 0x0000000A\ncm.log.head\nnot a record at all\n'
                           'cm.start=00000000\ncm.stop=0000\n')
        self.assertEqual(r, [('cm.unload', 10), ('cm.start', 0)])

    def test_partial_line_is_not_a_record(self):
        self.assertEqual(E.ring_records('cm.sta'), [])
        self.assertEqual(E.ring_records(''), [])
        self.assertEqual(E.ring_records(None), [])

    def test_tree(self):
        s = tree_block('b0', [(NHI, 0), (NVME, 28)])
        t = E.tree(s, 'b0')
        self.assertEqual(t[NHI.upper()], 0)
        self.assertEqual(t[NVME.upper()], 28)
        self.assertIsNone(t[ROOT])
        self.assertIsNone(E.tree(s, 'plug'))

    def test_tree_must_be_whole(self):
        # An empty block, one with no end marker, one whose tool failed, and
        # one that is only the tool's error text are not a tree.
        self.assertIsNone(E.tree('CM TREE-BEGIN x \nCM TREE x errorlevel 0 \nCM TREE-END x \n', 'x'))
        self.assertIsNone(E.tree(tree_block('x', [(NHI, 0)], end=False), 'x'))
        self.assertIsNone(E.tree(tree_block('x', [(NHI, 0)], rc=2), 'x'))
        self.assertIsNone(E.tree('CM TREE-BEGIN x \nCM TREE x errorlevel 0 \nRDCUDEV: error 5\nCM TREE-END x \n', 'x'))
        self.assertIsNone(E.tree(tree_block('x', [(NHI, 0)]).replace('CM TREE x errorlevel 0 \n', ''), 'x'))

    def test_a_row_with_no_status_is_kept(self):
        t = E.tree(tree_block('x', [(NVME, '-')]), 'x')
        self.assertIn(NVME.upper(), t)
        self.assertIsNone(t[NVME.upper()])

    def test_install_level_takes_the_last(self):
        s = 'CM INST nhi errorlevel 1\nCM INST nhi errorlevel 3\n'
        self.assertEqual(E.install_level(s, 'nhi'), 3)
        self.assertIsNone(E.install_level(s, 'ports'))

    def test_lossless(self):
        self.assertIs(E.lossless(E.ring_records(ring(*FLUSH))), True)
        self.assertIs(E.lossless(E.ring_records(ring(('flush.dropped', 4), ('flush.truncated', 0)))), False)
        self.assertIs(E.lossless(E.ring_records(ring(('flush.dropped', 0), ('flush.truncated', 1)))), False)
        self.assertIsNone(E.lossless(E.ring_records(ring(('cm.start', 1)))))
        # Both counters are needed: one alone does not show a whole capture.
        self.assertIsNone(E.lossless(E.ring_records(ring(('flush.dropped', 0)))))
        self.assertIsNone(E.lossless(E.ring_records(ring(('flush.truncated', 0)))))
        self.assertIs(E.lossless(E.ring_records(ring(('flush.dropped', 0), ('flush.truncated', 0),
                                                     ('flush.dropped', 3)))), False)


class NtLegs(unittest.TestCase):
    def test_l1_passes(self):
        cs = E.checks('L1', NT_RING, nt_serial(), PLUGGED)
        self.assertEqual(E.verdict(cs), ('PASS', []), cs)

    def test_facts_of_the_other_kernel_fail(self):
        bad = NT_RING.replace('cm.plat.facts=00080202', 'cm.plat.facts=00280101')
        cs = E.checks('L1', bad, nt_serial(), PLUGGED)
        v, names = E.verdict(cs)
        self.assertEqual(v, 'FAIL')
        self.assertIn('platform-facts', names)
        self.assertIn('00280101', by_name(cs)['platform-facts'][2])

    def test_one_wrong_record_among_right_ones_fails(self):
        two = NT_RING + ring(('cm.plat.facts', 0x00000000))
        cs = by_name(E.checks('L1', two, nt_serial(), PLUGGED))
        self.assertIs(cs['platform-facts'][1], False)

    def test_no_facts_record_with_a_log_is_a_failure(self):
        old = NT_RING.replace('cm.plat.facts=00080202\r\n', '')
        cs = by_name(E.checks('L1', old, nt_serial(), PLUGGED))
        self.assertIs(cs['platform-facts'][1], False)

    def test_empty_log_is_not_read(self):
        cs = E.checks('L1', '', nt_serial(), PLUGGED)
        self.assertEqual(E.verdict(cs)[0], 'INCOMPLETE')
        self.assertIs(by_name(cs)['log-read'][1], None)
        self.assertIs(by_name(cs)['platform-facts'][1], None)

    def test_cm_failed_fails(self):
        bad = NT_RING + ring(('cm.failed', 5))
        cs = by_name(E.checks('L1', bad, nt_serial(), PLUGGED))
        self.assertIs(cs['no-failure'][1], False)
        self.assertIs(cs['client-ready'][1], False)

    def test_start_with_no_bind_is_not_a_start(self):
        # cm.start is written before the BAR is checked and the client bound.
        no_bind = NT_RING.replace('cm.bind=00000000\r\n', '').replace('cm.driver-ready=000000A2\r\n', '')
        cs = by_name(E.checks('L1', no_bind, nt_serial(), PLUGGED))
        self.assertIs(cs['driver-started'][1], True)
        self.assertIsNot(cs['client-ready'][1], True)

    def test_inert_start_fails(self):
        inert = NT_RING.replace('cm.bind=00000000\r\n', '').replace('cm.driver-ready=000000A2\r\n', 'cm.inert=00000003\r\n')
        cs = by_name(E.checks('L1', inert, nt_serial(), PLUGGED))
        self.assertIs(cs['client-ready'][1], False)

    def test_an_earlier_inert_start_is_not_held_against_the_last(self):
        two = ring(('cm.start', 1), ('cm.inert', 3)) + NT_RING
        cs = by_name(E.checks('L1', two, nt_serial(), PLUGGED))
        self.assertIs(cs['client-ready'][1], True)

    def test_bind_error_is_not_ready(self):
        bad = NT_RING.replace('cm.bind=00000000', 'cm.bind=00000005')
        cs = by_name(E.checks('L1', bad, nt_serial(), PLUGGED))
        self.assertIsNot(cs['client-ready'][1], True)

    def test_wrong_controller(self):
        bad = NT_RING.replace('cm.cfg.ids=15BF8086', 'cm.cfg.ids=156D8086')
        cs = by_name(E.checks('L1', bad, nt_serial(), PLUGGED))
        self.assertIs(cs['controller'][1], False)

    def test_nhi_with_a_problem_code(self):
        cs = by_name(E.checks('L1', NT_RING, nt_serial(nhi_problem=10), PLUGGED))
        self.assertIs(cs['nhi-started'][1], False)

    def test_nhi_with_an_unknown_status_is_not_a_pass(self):
        s = nt_serial().replace('problem=0 | ' + NHI, 'problem=- | ' + NHI, 1)
        cs = by_name(E.checks('L1', NT_RING, s, PLUGGED))
        self.assertIsNot(cs['nhi-started'][1], True)

    def test_not_plugged_is_not_read(self):
        cs = by_name(E.checks('L1', NT_RING, nt_serial(plug=False), {}))
        self.assertIs(cs['device-appears'][1], None)

    def test_plugged_but_no_device(self):
        s = nt_serial(plug=False) + tree_block('plug', [(NHI, 0)])
        cs = by_name(E.checks('L1', NT_RING, s, PLUGGED))
        self.assertIs(cs['device-appears'][1], False)

    def test_a_drive_already_there_before_the_plug_is_not_an_appearance(self):
        s = 'CM INST nhi errorlevel 0\nCM INST ports errorlevel 0\n'
        s += tree_block('b0', [(NHI, 0), (NVME, 1)]) + tree_block('plug', [(NHI, 0), (NVME, 1)])
        cs = by_name(E.checks('L1', NT_RING, s, PLUGGED))
        self.assertIs(cs['device-appears'][1], False)

    def test_no_baseline_tree_means_no_appearance_is_judged(self):
        s = nt_serial().replace('CM TREE b0 errorlevel 0 \n', '')
        cs = by_name(E.checks('L1', NT_RING, s, PLUGGED))
        self.assertIs(cs['device-appears'][1], None)

    def test_install_refusal(self):
        s = nt_serial().replace('nhi errorlevel 3', 'nhi errorlevel 1')
        cs = by_name(E.checks('L1', NT_RING, s, PLUGGED))
        self.assertIs(cs['install-nhi'][1], False)

    def test_install_not_sent(self):
        cs = by_name(E.checks('L1', NT_RING, tree_block('b0', [(NHI, 0)]), {}))
        self.assertIs(cs['install-nhi'][1], None)
        self.assertIs(cs['install-ports'][1], None)

    def test_a_discovered_port_is_not_a_started_filter(self):
        # cm.reenum.member and cm.chain.attach alone: no child filter started.
        weak = NT_RING.replace('cm.chain.start=00010100\r\n', '')
        cs = by_name(E.checks('L1', weak, nt_serial(), PLUGGED))
        self.assertIs(cs['filter-role'][1], None)

    def test_a_lossy_capture_is_not_a_whole_log(self):
        lossy = NT_RING.replace('flush.dropped=00000000', 'flush.dropped=00000200', 1)
        cs = by_name(E.checks('L1', lossy, nt_serial(), PLUGGED))
        self.assertIs(cs['log-read'][1], None)
        self.assertIs(cs['no-failure'][1], None)
        self.assertEqual(E.verdict(E.checks('L1', lossy, nt_serial(), PLUGGED))[0], 'INCOMPLETE')

    def test_a_failure_in_a_lossy_capture_still_fails(self):
        lossy = NT_RING.replace('flush.dropped=00000000', 'flush.dropped=00000200', 1) + ring(('cm.failed', 5))
        cs = by_name(E.checks('L1', lossy, nt_serial(), PLUGGED))
        self.assertIs(cs['no-failure'][1], False)

    def test_a_crash_fails(self):
        cs = by_name(E.checks('L1', NT_RING, nt_serial(), {'plugged': True, 'crashed': True}))
        self.assertIs(cs['no-crash'][1], False)


class NvmeStep(unittest.TestCase):
    def test_no_step_is_incomplete(self):
        cs = by_name(E.checks('L1', NT_RING, nt_serial(nvme=''), PLUGGED))
        self.assertIsNone(cs['nvme-volume'][1])
        self.assertIsNone(cs['nvme-write-read'][1])

    def test_no_volume_fails(self):
        s = nt_serial(nvme='CM NVME BEGIN nvment\nCM NVME NONE no volume with TESTDATA.BIN\nCM NVME END\n')
        cs = by_name(E.checks('L1', NT_RING, s, PLUGGED))
        self.assertIs(cs['nvme-volume'][1], False)
        self.assertIs(cs['nvme-write-read'][1], False)

    def test_bad_compare_fails(self):
        s = nt_serial(nvme='CM NVME BEGIN inbox\nCM NVME DRIVE E\nCM NVME WRITE fail E\nCM NVME END\n')
        cs = by_name(E.checks('L1', NT_RING, s, PLUGGED))
        self.assertIs(cs['nvme-volume'][1], True)
        self.assertIs(cs['nvme-write-read'][1], False)

    def test_which_driver(self):
        self.assertEqual({k: E.LEGS[k].get('nvme') for k in E.LEGS},
                         {'L1': 'nvment', 'L2': 'nvment', 'L3': None, 'L4': None, 'L5': 'nvment',
                          'L7': 'nvment', 'L8': 'inbox', 'L9': 'inbox', 'L10': 'inbox', 'L11': None,
                          'L12': 'inbox', 'x17chain': None, 'x17w2k': None,
                          'x17route': None, 'x18place': None, 'x18reopen': None, 'x21line': None,
                          'prep98': None, 'prepme': None, 'nv98': None, 'nvme': None})

    def test_medium64_keeps_the_signed_infs(self):
        with tempfile.TemporaryDirectory() as t:
            cm = os.path.join(t, 'img', 'amd64', 'cm')
            os.makedirs(cm)
            for f in ('rdcucm.sys', 'rdcucm.inf', 'rdcucm.cat', 'rdcucmf.inx', 'rdcucmf.cat'):
                with open(os.path.join(cm, f), 'wb') as h:
                    h.write(f.encode())
            with open(os.path.join(t, 'img', 'amd64', 'rdcutest.cer'), 'wb') as h:
                h.write(b'cer')
            tool = os.path.join(t, 'RDCUDEV.EXE')
            with open(tool, 'wb') as h:
                h.write(b'MZ')
            med = os.path.join(t, 'm')
            R.make_medium(os.path.join(t, 'img'), tool, med, E.LEGS['L12'])
            self.assertEqual(sorted(os.listdir(os.path.join(med, 'CM'))),
                             ['VERB.TXT', 'rdcucm.cat', 'rdcucm.inf', 'rdcucm.sys', 'rdcucmf.cat', 'rdcucmf.inf',
                              'rdcutest.cer'])
            with open(os.path.join(med, 'CM', 'rdcucm.inf'), 'rb') as h:
                self.assertEqual(h.read(), b'rdcucm.inf')
            with open(os.path.join(med, 'CM', 'rdcucmf.inf'), 'rb') as h:
                self.assertEqual(h.read(), b'rdcucmf.inx')


class SevenLeg(unittest.TestCase):
    L2_RING = NT_RING + ring(('cm.chain.attach.pdo', 0xC0DE0000), ('cm.chain.id.pdo', 0xC0DE1000))

    def test_l2_passes(self):
        cs = E.checks('L2', self.L2_RING, nt_serial(pulled=True), PULLED)
        self.assertEqual(E.verdict(cs), ('PASS', []), cs)

    def test_kept_child_record_fails_l2(self):
        bad = self.L2_RING + ring(('cm.kept.pdo', 0xDEAD))
        cs = by_name(E.checks('L2', bad, nt_serial(pulled=True), PULLED))
        self.assertIs(cs['no-kept-child'][1], False)

    def test_no_address_record_at_all_does_not_show_level_4(self):
        # The level did not take (an older value, say): an absence proves nothing.
        cs = by_name(E.checks('L2', NT_RING, nt_serial(pulled=True), PULLED))
        self.assertIs(cs['no-kept-child'][1], None)
        self.assertEqual(E.verdict(E.checks('L2', NT_RING, nt_serial(pulled=True), PULLED))[0], 'INCOMPLETE')

    def test_kept_child_on_a_lossy_capture(self):
        lossy = self.L2_RING.replace('flush.truncated=00000000', 'flush.truncated=00000003', 1)
        cs = by_name(E.checks('L2', lossy, nt_serial(pulled=True), PULLED))
        self.assertIs(cs['no-kept-child'][1], None)

    def test_kept_child_is_asked_at_level_4_alone(self):
        cs = by_name(E.checks('L1', NT_RING, nt_serial(), PLUGGED))
        self.assertNotIn('no-kept-child', cs)
        self.assertEqual(E.LEGS['L2']['verbosity'], 4)
        self.assertTrue(all(E.LEGS[k]['verbosity'] == 2 for k in ('L1', 'L3', 'L4', 'L5')))

    def test_pull_leaves_the_drive_listed(self):
        cs = by_name(E.checks('L2', self.L2_RING, nt_serial(pulled=False), PULLED))
        self.assertIs(cs['device-pulled'][1], False)

    def test_pull_not_done(self):
        cs = by_name(E.checks('L2', self.L2_RING, nt_serial(), PLUGGED))
        self.assertIs(cs['device-pulled'][1], None)

    def test_an_unreadable_pull_tree_is_not_a_removal(self):
        for bad in (tree_block('pull', [], end=True), tree_block('pull', [(NHI, 0)], end=False),
                    tree_block('pull', [(NHI, 0)], rc=1)):
            s = nt_serial() + bad
            cs = by_name(E.checks('L2', self.L2_RING, s, PULLED))
            self.assertIs(cs['device-pulled'][1], None, bad)

    def test_pull_without_the_drive_ever_listed(self):
        s = nt_serial(plug=False) + tree_block('plug', [(NHI, 0)]) + tree_block('pull', [(NHI, 0)])
        cs = by_name(E.checks('L2', self.L2_RING, s, PULLED))
        self.assertIs(cs['device-pulled'][1], None)


class NineXLegs(unittest.TestCase):
    SERIAL = ('CM COPY BEGIN \nCM INST copy errorlevel 0 \nCM COPY END \n'
              'CM SNAP BEGIN \n[HKEY_DYN_DATA\\Config Manager\\Enum\\C1234]\n"HardWareKey"="PCI\\\\VEN_8086"\nCM SNAP END \n')

    def test_l3_passes(self):
        cs = E.checks('L3', VMM_RING, self.SERIAL, {})
        self.assertEqual(E.verdict(cs), ('PASS', []), cs)

    def test_l4_passes(self):
        cs = E.checks('L4', VMM_RING, self.SERIAL, {})
        self.assertEqual(E.verdict(cs)[0], 'PASS')

    def test_the_98_controller_ids_are_read_from_the_configuration_space(self):
        # cm.nhi.vendor and cm.nhi.device are 0 on 98 SE and ME (VMM_RING):
        # a healthy start must not fail on them.
        self.assertIn('cm.nhi.vendor=00000000', VMM_RING)
        cs = by_name(E.checks('L3', VMM_RING, self.SERIAL, {}))
        self.assertIs(cs['controller'][1], True)
        bad = VMM_RING.replace('cm.cfg.ids=15BF8086', 'cm.cfg.ids=00000000')
        self.assertIs(by_name(E.checks('L3', bad, self.SERIAL, {}))['controller'][1], False)

    def test_nt_facts_on_98_fail(self):
        bad = VMM_RING.replace('cm.plat.facts=00280101', 'cm.plat.facts=00080202')
        cs = by_name(E.checks('L3', bad, self.SERIAL, {}))
        self.assertIs(cs['platform-facts'][1], False)

    def test_no_start_means_no_driver(self):
        cs = by_name(E.checks('L3', ring(('cm.plat.facts', E.FACTS_VMM), *FLUSH), self.SERIAL, {}))
        self.assertIs(cs['driver-started'][1], False)
        self.assertIs(cs['client-ready'][1], False)

    def test_an_inert_start_on_98_fails(self):
        inert = VMM_RING.replace('cm.bind=00000000\r\n', '').replace('cm.driver-ready=000000A2\r\n', 'cm.inert=00000002\r\n')
        cs = E.checks('L3', inert, self.SERIAL, {})
        self.assertEqual(E.verdict(cs)[0], 'FAIL')
        self.assertIs(by_name(cs)['client-ready'][1], False)

    def test_filter_role_on_98_fails(self):
        for label in ('cm.chain.start', 'cm.chain.attach', 'cm.chain.bind'):
            bad = VMM_RING + ring((label, 1))
            cs = by_name(E.checks('L3', bad, self.SERIAL, {}))
            self.assertIs(cs['no-filter-role'][1], False, label)

    def test_no_filter_role_on_a_lossy_capture_is_not_read(self):
        lossy = VMM_RING.replace('flush.dropped=00000000', 'flush.dropped=00000001')
        cs = by_name(E.checks('L3', lossy, self.SERIAL, {}))
        self.assertIs(cs['no-filter-role'][1], None)

    def test_copy_failed(self):
        cs = by_name(E.checks('L3', VMM_RING, self.SERIAL.replace('errorlevel 0', 'errorlevel 1'), {}))
        self.assertIs(cs['install-staged'][1], False)

    def test_the_snapshot_is_judged(self):
        none = by_name(E.checks('L3', VMM_RING, 'CM INST copy errorlevel 0 \n', {}))
        self.assertIs(none['devnodes-read'][1], None)
        empty = by_name(E.checks('L3', VMM_RING, 'CM INST copy errorlevel 0 \nCM SNAP BEGIN \n\nCM SNAP END \n', {}))
        self.assertIs(empty['devnodes-read'][1], False)
        torn = by_name(E.checks('L3', VMM_RING, 'CM SNAP BEGIN \nsome\n', {}))
        self.assertIs(torn['devnodes-read'][1], None)

    def test_a_snapshot_without_devnodes_is_not_one(self):
        for body in ('REGEDIT4\n', 'REGEDIT4\nThe export failed.\n',
                     'REGEDIT4\n[HKEY_DYN_DATA\\Config Manager\\Enum\\C1234]\n"Other"="x"\n'):
            s = 'CM INST copy errorlevel 0 \nCM SNAP BEGIN \n' + body + 'CM SNAP END \n'
            cs = by_name(E.checks('L3', VMM_RING, s, {}))
            self.assertIs(cs['devnodes-read'][1], False, body)

    def test_missing_facts_on_a_lossy_capture_are_not_a_failure(self):
        lossy = NT_RING.replace('cm.plat.facts=00080202\r\n', '').replace('flush.dropped=00000000', 'flush.dropped=00000001', 1)
        cs = by_name(E.checks('L1', lossy, nt_serial(), PLUGGED))
        self.assertIs(cs['platform-facts'][1], None)
        # A wrong value that was seen still fails on a lossy capture.
        wrong = lossy.replace('cm.start=00000001', 'cm.start=00000001\r\ncm.plat.facts=00280101', 1)
        self.assertIs(by_name(E.checks('L1', wrong, nt_serial(), PLUGGED))['platform-facts'][1], False)

    def test_an_unreadable_nhi_status_is_not_a_failure(self):
        s = nt_serial().replace('problem=0 | ' + NHI, 'problem=- | ' + NHI, 1)
        cs = by_name(E.checks('L1', NT_RING, s, PLUGGED))
        self.assertIs(cs['nhi-started'][1], None)

    def test_nt_checks_are_not_asked_of_98(self):
        cs = by_name(E.checks('L3', VMM_RING, self.SERIAL, {}))
        for n in ('nhi-started', 'device-appears', 'filter-role', 'install-nhi'):
            self.assertNotIn(n, cs)


class U4Legs(unittest.TestCase):
    ASM_NHI = 'PCI\\VEN_1B21&DEV_2425&SUBSYS_24251B21&REV_01\\5&1&0&00000040'
    ASM_BRIDGE = 'PCI\\VEN_1B21&DEV_2463&SUBSYS_24631B21&REV_00\\5&1&0&00000010'
    ASM_NVME = 'PCI\\VEN_1B36&DEV_0010&SUBSYS_11001AF4&REV_02\\7&2&0&0000'

    # The tunnel port whose chain is numbered (bus 2, dev 0, fn 0), read
    # from the outcome record's high bits; the re-open is tied to it.
    BDF = 0x0200
    # The NVMe function the NT filter gives an interrupt (bus 7, dev 1, fn 0).
    NVME_BDF = 0x0708

    # The plug phase of the 9x leg: the worker numbered a two-bridge chain
    # behind the tunnel port, wrote its windows and wired its interrupt
    # lines (three functions, three lines newly written).
    RING9_PLUG = ring(('cm.start', 1), ('cm.plat.facts', E.FACTS_VMM), ('cm.profile', 0),
                      ('cm.cfg.ids', 0x24251B21), ('cm.hw.profile', 5), ('cm.bridge.numbering', 0x101),
                      ('cm.brnum.9x.outcome', (BDF << 8) | E.BRNUM_DONE),
                      ('cm.brnum.9x.win-outcome', E.BRWIN_DONE),
                      ('cm.brnum.9x.irq', E.BRIRQ_DONE | (0x0B << 8) | (1 << 16)),
                      ('cm.brnum.9x.irq-counts', 3 | (3 << 8)), *FLUSH)

    # The re-plug phase: the emulator preserved the configuration, so the
    # chain is re-opened (outcome 12) and its three lines are kept, none
    # newly written.
    RING9_REPLUG = ring(('cm.brnum.9x.outcome', (BDF << 8) | E.BRNUM_REOPENED),
                        ('cm.brnum.9x.win-outcome', E.BRWIN_DONE),
                        ('cm.brnum.9x.irq', E.BRIRQ_DONE | (0x0B << 8) | (1 << 16)),
                        ('cm.brnum.9x.irq-counts', 3 | (3 << 16)), *FLUSH)

    SNAP = ('CM SNAPU plug BEGIN \n'
            '[HKEY_DYN_DATA\\Config Manager\\Enum\\C1234]\n'
            '"HardWareKey"="PCI\\\\VEN_1B21&DEV_2463&SUBSYS_24631B21&REV_00\\\\3&1"\n'
            '[HKEY_DYN_DATA\\Config Manager\\Enum\\C5678]\n'
            '"HardWareKey"="PCI\\\\VEN_1B36&DEV_0010&SUBSYS_11001AF4&REV_02\\\\4&2"\n'
            'CM SNAPU plug END \n')
    REPLUG = ('CM SNAPU replug BEGIN \n'
              '[HKEY_DYN_DATA\\Config Manager\\Enum\\C1234]\n'
              '"HardWareKey"="PCI\\\\VEN_1B21&DEV_2463&SUBSYS_24631B21&REV_00\\\\3&1"\n'
              'CM SNAPU replug END \n')

    # The NT leg, plug phase: the child filter added the function's
    # interrupt (issue 19) and stripped it from the start it passed down.
    RINGNT_PLUG = ring(('cm.start', 1), ('cm.plat.facts', E.FACTS_NT), ('cm.profile', 5),
                       ('cm.cfg.ids', 0x24251B21), *FLUSH,
                       ('cm.chain.irq', (0x0B << 16) | NVME_BDF),
                       ('cm.chain.irq.filter', (0x0B << 16) | NVME_BDF),
                       ('cm.chain.irq.start.stripped', (1 << 16) | NVME_BDF), *FLUSH)
    RINGNT_REPLUG = ring(('cm.chain.irq', (0x0B << 16) | NVME_BDF),
                         ('cm.chain.irq.filter', (0x0B << 16) | NVME_BDF),
                         ('cm.chain.irq.start.stripped', (1 << 16) | NVME_BDF), *FLUSH)

    # The old NT fixture: a child filter started (cm.chain.start) and no
    # interrupt-add record. The old judge read that as issue 19's evidence.
    OLD_RINGNT = ring(('cm.start', 1), ('cm.plat.facts', E.FACTS_NT), ('cm.profile', 5),
                      ('cm.cfg.ids', 0x24251B21), *FLUSH, ('cm.chain.start', 0x10100), *FLUSH)

    def serial9(self, snap=SNAP, replug=REPLUG):
        s = 'CM COPY BEGIN \nCM INST copy errorlevel 0 \nCM COPY END \n' + snap
        if replug:
            s += replug
        return s

    def location(self, tag, instance=None, location='PCI bus 7, device 1, function 0'):
        return ('CM NVME-SHOW-BEGIN %s\nCM NVME-SHOW %s errorlevel 0\n'
                'device %s\n  location = %s\nCM NVME-SHOW-END %s\n'
                % (tag, tag, instance or self.ASM_NVME, location, tag))

    def serialnt(self, plug=True, replug=True):
        s = 'CM INST BEGIN\nCM INST nhi errorlevel 0\nCM INST ports errorlevel 0\nCM INST END\n'
        s += tree_block('b0', [(self.ASM_NHI, 0)])
        if plug:
            s += tree_block('plug', [(self.ASM_NHI, 0), (self.ASM_BRIDGE, 1), (self.ASM_NVME, 1)])
            s += self.location('plug')
        if replug:
            s += tree_block('replug', [(self.ASM_NHI, 0), (self.ASM_BRIDGE, 1), (self.ASM_NVME, 1)])
            s += self.location('replug')
        return s

    def checks9(self, plug=None, replug=None, serial=None, events=None):
        p = plug if plug is not None else self.RING9_PLUG
        r = replug if replug is not None else self.RING9_REPLUG
        return E.checks('x17chain', p + r,
                        serial if serial is not None else self.serial9(),
                        events if events is not None else {'plugged': True, 'replugged': True},
                        p)

    def checksnt(self, plug=None, replug=None, serial=None, events=None):
        p = plug if plug is not None else self.RINGNT_PLUG
        r = replug if replug is not None else self.RINGNT_REPLUG
        return E.checks('x17w2k', p + r,
                        serial if serial is not None else self.serialnt(),
                        events if events is not None else {'plugged': True, 'unplugged': True, 'replugged': True},
                        p)

    def test_x17chain_requires_stop_and_function_irq_evidence(self):
        cs = self.checks9()
        self.assertEqual(E.verdict(cs), ('INCOMPLETE', ['accepted-stop', 'reopen-irq-set']))
        self.assertTrue(all(c[1] is True for c in cs if c[0] not in ('accepted-stop', 'reopen-irq-set')), cs)

    def test_x17w2k_passes(self):
        cs = self.checksnt()
        self.assertEqual(E.verdict(cs), ('PASS', []), cs)

    def test_the_asn_controller_is_read_from_its_configuration_space(self):
        bad = self.RING9_PLUG.replace('cm.cfg.ids=24251B21', 'cm.cfg.ids=15BF8086')
        cs = by_name(self.checks9(plug=bad))
        self.assertIs(cs['controller'][1], False)

    def test_the_firmware_cm_profile_fails(self):
        bad = self.RING9_PLUG.replace('cm.hw.profile=00000005', 'cm.hw.profile=00000002')
        cs = by_name(self.checks9(plug=bad))
        self.assertIs(cs['usb4-profile'][1], False)

    def test_9x_reads_the_live_profile_not_the_unread_ids_one(self):
        # On 9x cm.profile is 0 at AddDevice by design; cm.hw.profile is the
        # profile the configuration read chose (the nvme36 lane's mismatch).
        self.assertIn('cm.profile=00000000', self.RING9_PLUG)
        cs = by_name(self.checks9())
        self.assertIs(cs['usb4-profile'][1], True)
        self.assertIn('cm.hw.profile', cs['usb4-profile'][2])

    def test_9x_without_the_live_profile_fails_on_a_whole_capture(self):
        bad = self.RING9_PLUG.replace('cm.hw.profile=00000005\r\n', '')
        self.assertNotIn('cm.hw.profile', bad)
        cs = by_name(self.checks9(plug=bad))
        self.assertIs(cs['usb4-profile'][1], False)

    NVCHK_OK = ('CM NVCHK BEGIN \nCM NVCHK data drive F \n'
                'Comparing files C:\\WINDOWS\\SYSTEM\\IOSUBSYS\\NVMEW9X.MPD and F:\\NVT.BIN\n'
                'FC: no differences encountered\n\n'
                'Comparing files F:\\NVT.BIN and F:\\NVT2.BIN\nFC: no differences encountered\n'
                'CM NVCHK mpd-in-iosubsys \nCM NVCHK END \n')

    def checksnv(self, serial, leg='nv98'):
        return E.checks(leg, self.RING9_PLUG, 'CM COPY BEGIN \nCM INST copy errorlevel 0 \nCM COPY END \n' + serial,
                        {'plugged': True})

    def test_nv_legs_do_not_ask_the_chain_snapshot_or_the_stop(self):
        for leg in ('nv98', 'nvme'):
            cs = by_name(self.checksnv(self.NVCHK_OK, leg))
            for n in ('chain-numbered', 'chain-windows', 'chain-irq', 'chain-irq-set', 'accepted-stop'):
                self.assertNotIn(n, cs, leg)
            self.assertIs(cs['usb4-profile'][1], True)
            self.assertIs(cs['nvchk-mpd'][1], True)
            self.assertIs(cs['nvchk-data'][1], True)

    def test_nv_leg_fails_on_a_differing_compare_or_a_missing_mpd(self):
        bad = self.NVCHK_OK.replace('FC: no differences encountered\n\nComparing', 'FC: ***** differ\n\nComparing', 1)
        self.assertIs(by_name(self.checksnv(bad))['nvchk-data'][1], False)
        bad = self.NVCHK_OK.replace('CM NVCHK mpd-in-iosubsys \n', '')
        self.assertIs(by_name(self.checksnv(bad))['nvchk-mpd'][1], False)
        self.assertIs(by_name(self.checksnv(''))['nvchk-mpd'][1], False)

    def test_nv_leg_reads_the_last_nvchk_step(self):
        first = self.NVCHK_OK.replace('CM NVCHK mpd-in-iosubsys \n', '')
        cs = by_name(self.checksnv(first + self.NVCHK_OK))
        self.assertIs(cs['nvchk-mpd'][1], True)

    NVBDF = 0x0500

    def noirq(self, recs, **kw):
        ev = {'plugged': True, 'nointx': True, 'mpd': 'new', 'nvme_bdf': self.NVBDF}
        ev.update(kw)
        r = ring(('cm.start', 1), ('cm.hw.profile', 5), *(recs + list(FLUSH)))
        return by_name(E.checks('nv98', r, self.NVCHK_OK, ev))['noirq-start'][1]

    def rec(self, name, bdf, state, reason=0):
        return (name, bdf << 16 | state << 8 | reason)

    def test_nv_leg_noirq_admission_of_the_nvme_function(self):
        after = 'cm.reenum.9x.noirq.after'
        ref = 'cm.reenum.9x.noirq.refused'
        for state in (3, 5):
            self.assertIs(self.noirq([self.rec(after, self.NVBDF, state)]), True)
            self.assertIs(self.noirq([self.rec(after, self.NVBDF, state)], mpd='old'), True)
        # another function's admission does not stand for the NVMe's
        self.assertIsNot(self.noirq([self.rec(after, 0x0600, 5)]), True)
        self.assertIs(self.noirq([self.rec(ref, self.NVBDF, 2, 4), self.rec(after, 0x0600, 5)]), False)
        # no record at all, and no BDF read
        self.assertIs(self.noirq([]), False)
        self.assertIsNone(self.noirq([self.rec(after, self.NVBDF, 5)], nvme_bdf=None))
        self.assertNotIn('noirq-start', by_name(E.checks(
            'nv98', ring(('cm.start', 1), ('cm.hw.profile', 5), *FLUSH), self.NVCHK_OK, {'plugged': True})))

    def test_nv_leg_noirq_a_refusal_of_the_nvme_function_fails_whatever_the_reason(self):
        ref = 'cm.reenum.9x.noirq.refused'
        for reason in (3, 4, 5, 7, 15):
            self.assertIs(self.noirq([self.rec(ref, self.NVBDF, 2, reason)]), False, reason)
        # a header refusal of another function (a bridge port) is not the NVMe's
        self.assertIs(self.noirq([self.rec(ref, 0x0400, 2, 3),
                                  self.rec('cm.reenum.9x.noirq.after', self.NVBDF, 5)]), True)

    def test_nv_leg_noirq_a_refusal_before_or_after_the_admission_fails(self):
        after = 'cm.reenum.9x.noirq.after'
        ref = 'cm.reenum.9x.noirq.refused'
        self.assertIs(self.noirq([self.rec(ref, self.NVBDF, 2, 4), self.rec(after, self.NVBDF, 5)]), False)
        self.assertIs(self.noirq([self.rec(after, self.NVBDF, 3), self.rec(ref, self.NVBDF, 2, 15)]), False)

    def test_nv_leg_noirq_a_deadline_timeout_of_the_nvme_function_fails(self):
        tmo = 'cm.reenum.9x.noirq.timeout'
        after = 'cm.reenum.9x.noirq.after'
        self.assertIs(self.noirq([self.rec(after, self.NVBDF, 3), self.rec(tmo, self.NVBDF, 6, 12)]), False)
        self.assertIs(self.noirq([self.rec(tmo, self.NVBDF, 6, 12), self.rec(after, self.NVBDF, 5)]), False)
        # another function's timeout is not the NVMe's
        self.assertIs(self.noirq([self.rec(tmo, 0x0600, 6, 12), self.rec(after, self.NVBDF, 5)]), True)

    def test_nv_leg_noirq_a_failed_state_fails(self):
        self.assertIs(self.noirq([self.rec('cm.reenum.9x.noirq.after', self.NVBDF, 3),
                                  self.rec('cm.reenum.9x.noirq.after', self.NVBDF, 6, 14)]), False)
        self.assertIs(self.noirq([self.rec('cm.reenum.9x.noirq.after', self.NVBDF, 6)]), False)

    def test_nv_leg_a_step_that_wrote_no_end_marker_fails(self):
        r = ring(('cm.start', 1), ('cm.hw.profile', 5), *FLUSH)
        cs = by_name(E.checks('nv98', r, self.NVCHK_OK, {'plugged': True, 'nvchk_ended': False}))
        self.assertIs(cs['nvchk-step'][1], False)
        cs = by_name(E.checks('nv98', r, self.NVCHK_OK, {'plugged': True, 'nvchk_ended': True}))
        self.assertNotIn('nvchk-step', cs)

    def test_nv_cold_leg_does_not_reuse_the_hot_boots_steps(self):
        nl = chr(10)
        hot = 'CM RIG BOOT c' + nl + self.NVCHK_OK
        ev = {'plugged': True, 'cold': True}
        cs = by_name(E.checks('nv98', self.RING9_PLUG, hot, ev))
        self.assertIsNone(cs['nvchk-mpd'][1])
        both = hot + 'CM RIG BOOT d' + nl + self.NVCHK_OK
        cs = by_name(E.checks('nv98', self.RING9_PLUG, both, ev))
        self.assertIs(cs['nvchk-mpd'][1], True)
        # a cold boot whose NVCHK never ran is not saved by the hot boot's
        cold_empty = hot + 'CM RIG BOOT d' + nl + 'CM SNAPU cold BEGIN ' + nl
        cs = by_name(E.checks('nv98', self.RING9_PLUG, cold_empty, ev))
        self.assertIsNot(cs['nvchk-mpd'][1], True)
        # the devnode snapshot of a cold leg is the cold one
        def snap(tag):
            return nl.join(['CM SNAPU %s BEGIN ' % tag, '"HardWareKey"="PCI\\VEN_1B21&DEV_2463"',
                            'CM SNAPU %s END ' % tag, ''])
        cs = by_name(E.checks('nv98', self.RING9_PLUG, both + snap('plug'), ev))
        self.assertIsNone(cs['bridges-present'][1])
        hotsnap = hot + snap('cold') + 'CM RIG BOOT d' + nl + self.NVCHK_OK
        cs = by_name(E.checks('nv98', self.RING9_PLUG, hotsnap, ev))
        self.assertIsNone(cs['bridges-present'][1])
        cs = by_name(E.checks('nv98', self.RING9_PLUG, both + snap('cold'), ev))
        self.assertIs(cs['bridges-present'][1], True)

    def test_nv_leg_with_the_older_miniport_allows_a_drive_or_none(self):
        no = ring(('cm.start', 1), ('cm.hw.profile', 5), ('cm.reenum.9x.noirq.after', 0x0500 << 16 | 3 << 8), *FLUSH)
        bare = 'CM NVCHK BEGIN \nCM NVCHK mpd-in-iosubsys \nCM NVCHK END \n'
        ev = {'plugged': True, 'nointx': True, 'mpd': 'old', 'nvme_bdf': 0x0500}
        cs = by_name(E.checks('nv98', no, bare, ev))
        self.assertIs(cs['nvchk-old-outcome'][1], True)
        self.assertIn('did not appear', cs['nvchk-old-outcome'][2])
        self.assertNotIn('nvchk-data', cs)
        cs = by_name(E.checks('nv98', no, self.NVCHK_OK, ev))
        self.assertIs(cs['nvchk-old-outcome'][1], True)
        self.assertIn('appeared', cs['nvchk-old-outcome'][2])

    def test_nv_leg_needs_the_last_step_to_end(self):
        cut = self.NVCHK_OK.replace('CM NVCHK END ' + chr(10), '')
        cs = by_name(self.checksnv(self.NVCHK_OK + cut))
        self.assertIsNot(cs['nvchk-mpd'][1], True)

    def test_9x_profile_is_read_from_the_last_start_only(self):
        old = ring(('cm.start', 1), ('cm.hw.profile', 5), *FLUSH)
        new = ring(('cm.start', 2), ('cm.profile', 0), *FLUSH)
        cs = by_name(E.checks('nv98', old + new, self.NVCHK_OK, {'plugged': True}))
        self.assertIsNot(cs['usb4-profile'][1], True)

    def test_numbering_off_fails(self):
        bad = self.RING9_PLUG.replace('cm.bridge.numbering=00000101', 'cm.bridge.numbering=00000000')
        cs = by_name(self.checks9(plug=bad))
        self.assertIs(cs['bridge-numbering'][1], False)

    def test_a_numbering_refusal_fails(self):
        bad = self.RING9_PLUG.replace('cm.brnum.9x.outcome=00020001', 'cm.brnum.9x.outcome=00020007')
        cs = by_name(self.checks9(plug=bad))
        self.assertIs(cs['chain-numbered'][1], False)

    def test_windows_not_done_fails(self):
        bad = self.RING9_PLUG.replace('cm.brnum.9x.win-outcome=00000001', 'cm.brnum.9x.win-outcome=00000003')
        cs = by_name(self.checks9(plug=bad))
        self.assertIs(cs['chain-windows'][1], False)

    def test_irq_not_done_fails(self):
        bad = self.RING9_PLUG.replace('cm.brnum.9x.irq=00010B01', 'cm.brnum.9x.irq=00010B03')
        cs = by_name(self.checks9(plug=bad))
        self.assertIs(cs['chain-irq'][1], False)

    def test_no_function_given_the_line_fails(self):
        bad = self.RING9_PLUG.replace('cm.brnum.9x.irq-counts=00000303', 'cm.brnum.9x.irq-counts=00000003')
        cs = by_name(self.checks9(plug=bad))
        self.assertIs(cs['chain-irq-set'][1], False)

    def test_no_replug_is_not_read(self):
        cs = by_name(self.checks9(events={'plugged': True}))
        self.assertIs(cs['chain-reopen'][1], None)

    def test_a_fresh_reopen_counts(self):
        # The emulator reset the chain: a fresh numbering (outcome done) also
        # satisfies the re-open, beside a preserved one (outcome 12).
        fresh = self.RING9_REPLUG.replace('cm.brnum.9x.outcome=0002000C', 'cm.brnum.9x.outcome=00020001')
        cs = by_name(self.checks9(replug=fresh))
        self.assertIs(cs['chain-reopen'][1], True)

    def test_aggregate_kept_irq_is_not_function_evidence(self):
        cs = by_name(self.checks9())
        self.assertIs(cs['chain-reopen'][1], True)
        self.assertIs(cs['reopen-irq-set'][1], None)

    def test_a_kept_irq_must_be_the_same_function_and_line(self):
        # IrqKept may count another function even with identical anchor IRQs.
        # No NVMe function configuration was captured in either phase.
        other = self.RING9_REPLUG.replace('cm.brnum.9x.irq-counts=00030003',
                                         'cm.brnum.9x.irq-counts=00010003')
        cs = by_name(self.checks9(replug=other))
        self.assertIs(cs['reopen-irq-set'][1], None)

    def test_the_initial_assignment_is_required_separately(self):
        # The plug phase wrote no line (IrqSet 0) while the re-plug did: the
        # old check read only the last irq-counts and so passed; the initial
        # assignment must be shown by the plug phase alone.
        bad = self.RING9_PLUG.replace('cm.brnum.9x.irq-counts=00000303', 'cm.brnum.9x.irq-counts=00000003')
        fresh = self.RING9_REPLUG.replace('cm.brnum.9x.irq-counts=00030003', 'cm.brnum.9x.irq-counts=00000303')
        cs = by_name(self.checks9(plug=bad, replug=fresh))
        self.assertIs(cs['chain-irq-set'][1], False)

    def test_the_reopen_is_tied_to_the_same_port(self):
        # An unrelated port's re-open does not satisfy the re-open: the BDF
        # in the outcome's high bits must be the plug phase's tunnel port.
        other = self.RING9_REPLUG.replace('cm.brnum.9x.outcome=0002000C', 'cm.brnum.9x.outcome=0003000C')
        cs = by_name(self.checks9(replug=other))
        self.assertIs(cs['chain-reopen'][1], False)

    def test_a_replug_without_a_numbering_outcome_fails(self):
        none = self.RING9_REPLUG.replace('cm.brnum.9x.outcome=0002000C\r\n', '')
        cs = by_name(self.checks9(replug=none))
        self.assertIs(cs['chain-reopen'][1], False)

    def test_a_reopen_without_windows_fails(self):
        none = self.RING9_REPLUG.replace('cm.brnum.9x.win-outcome=00000001', '')
        cs = by_name(self.checks9(replug=none))
        self.assertIs(cs['reopen-windows'][1], False)

    def test_a_reopen_without_an_irq_fails(self):
        none = self.RING9_REPLUG.replace('cm.brnum.9x.irq=00010B01\r\n', '')
        cs = by_name(self.checks9(replug=none))
        self.assertIs(cs['reopen-irq'][1], False)

    def test_the_accepted_stop_is_not_read_on_98(self):
        cs = by_name(self.checks9())
        self.assertIs(cs['accepted-stop'][1], None)
        self.assertIn('no drivable safe-removal route', cs['accepted-stop'][2])

    def test_a_bridge_absent_from_the_snapshot_fails(self):
        snap = self.SNAP.replace('DEV_2463', 'DEV_FFFF')
        cs = by_name(self.checks9(serial=self.serial9(snap=snap)))
        self.assertIs(cs['bridges-present'][1], False)

    def test_the_nvme_absent_from_the_snapshot_fails(self):
        snap = self.SNAP.replace('DEV_0010', 'DEV_FFFF')
        cs = by_name(self.checks9(serial=self.serial9(snap=snap)))
        self.assertIs(cs['nvme-present'][1], False)

    def test_a_snapshot_without_devnodes_is_not_one(self):
        snap = 'CM SNAPU plug BEGIN \nREGEDIT4\nCM SNAPU plug END \n'
        cs = by_name(self.checks9(serial=self.serial9(snap=snap)))
        self.assertIs(cs['devnodes-read'][1], False)

    def test_no_snapshot_is_not_read(self):
        cs = by_name(self.checks9(serial='CM INST copy errorlevel 0 \n'))
        self.assertIs(cs['devnodes-read'][1], None)
        self.assertIs(cs['bridges-present'][1], None)

    def test_a_started_filter_without_an_added_interrupt_fails(self):
        # Finding 2: the old judge read cm.chain.start as issue 19's
        # evidence; the added interrupt is the evidence now.
        cs = by_name(self.checksnt(plug=self.OLD_RINGNT))
        self.assertIs(cs['irq-added'][1], False)
        self.assertNotIn('filter-role', cs)

    def test_a_refused_interrupt_fails(self):
        refused = ring(('cm.start', 1), ('cm.plat.facts', E.FACTS_NT), ('cm.profile', 5),
                       ('cm.cfg.ids', 0x24251B21), *FLUSH,
                       ('cm.chain.irq.no', (2 << 16) | self.NVME_BDF), *FLUSH)
        cs = by_name(self.checksnt(plug=refused))
        self.assertIs(cs['irq-added'][1], False)

    def test_a_refusal_after_an_add_fails(self):
        bad = self.RINGNT_PLUG + ring(('cm.chain.irq.start.refused', self.NVME_BDF), *FLUSH)
        cs = by_name(self.checksnt(plug=bad))
        self.assertIs(cs['irq-refused'][1], False)

    def test_a_mismatched_strip_fails(self):
        bad = self.RINGNT_PLUG.replace('cm.chain.irq.start.stripped=00010708',
                                       'cm.chain.irq.start.stripped=00000501')
        cs = by_name(self.checksnt(plug=bad))
        self.assertIs(cs['irq-stripped'][1], None)

    def test_the_plug_irq_is_tied_to_the_nvme_bdf(self):
        # An interrupt added for an unrelated BDF does not satisfy
        # issue 19; the records must be for the NVMe function the tree names
        # (1B36:0010 at its own location).
        bad = self.RINGNT_PLUG.replace('0708', '0501')
        cs = by_name(self.checksnt(plug=bad))
        self.assertIs(cs['irq-added'][1], False)

    def test_the_replug_irq_is_tied_to_the_nvme_bdf(self):
        # An unrelated BDF added after the re-plug does not satisfy the
        # re-plug's interrupt evidence either; it is for the re-plug tree's
        # own NVMe location.
        bad = self.RINGNT_REPLUG.replace('0708', '0501')
        cs = by_name(self.checksnt(replug=bad))
        self.assertEqual(E.verdict(list(cs.values()))[0], 'FAIL')

    def test_a_replug_refusal_fails(self):
        # The re-plug phase rejects a refusal/allocation-failure
        # for the NVMe, as the plug phase does.
        bad = self.RINGNT_REPLUG + ring(('cm.chain.irq.start.refused', self.NVME_BDF), *FLUSH)
        cs = by_name(self.checksnt(replug=bad))
        self.assertEqual(E.verdict(list(cs.values()))[0], 'FAIL')

    def test_a_replug_strip_replaced_by_a_refusal_fails(self):
        # The re-plug's start exercised and refused (its strip replaced by a
        # refusal): the re-plug fails on the refusal, as the plug phase does.
        bad = self.RINGNT_REPLUG.replace('cm.chain.irq.start.stripped=00010708',
                                         'cm.chain.irq.start.refused=00000708')
        cs = by_name(self.checksnt(replug=bad))
        self.assertEqual(E.verdict(list(cs.values()))[0], 'FAIL')

    def test_all_nvme_refusals_fail_in_both_phases(self):
        for label in ('cm.chain.irq.no', 'cm.chain.irq.nomem',
                      'cm.chain.irq.start.refused', 'cm.chain.irq.start.nomem'):
            for phase in ('plug', 'replug'):
                with self.subTest(label=label, phase=phase):
                    original = self.RINGNT_PLUG if phase == 'plug' else self.RINGNT_REPLUG
                    bad = original + ring((label, (2 << 16) | self.NVME_BDF), *FLUSH)
                    self.assertEqual(E.verdict(self.checksnt(**{phase: bad}))[0], 'FAIL')

    def test_missing_nvme_strips_are_not_read(self):
        for phase in ('plug', 'replug'):
            original = self.RINGNT_PLUG if phase == 'plug' else self.RINGNT_REPLUG
            bad = original.replace('cm.chain.irq.start.stripped=00010708', '')
            cs = by_name(self.checksnt(**{phase: bad}))
            key = 'irq-stripped' if phase == 'plug' else 'replug-irq-stripped'
            self.assertIs(cs[key][1], None)
            self.assertEqual(E.verdict(list(cs.values()))[0], 'INCOMPLETE')

    def test_unrelated_irq_records_do_not_hide_nvme_evidence(self):
        unrelated = ring(('cm.chain.irq.start.stripped', 0x00010501),
                         ('cm.chain.irq.start.refused', 0x0501))
        self.assertEqual(E.verdict(self.checksnt(plug=unrelated + self.RINGNT_PLUG,
                                               replug=unrelated + self.RINGNT_REPLUG)), ('PASS', []))

    def test_each_phase_uses_its_own_nvme_location(self):
        serial = self.serialnt().replace(self.location('replug'),
                                         self.location('replug', location='PCI bus 8, device 1, function 0'))
        replug = self.RINGNT_REPLUG.replace('0708', '0808')
        self.assertEqual(E.verdict(self.checksnt(serial=serial, replug=replug)), ('PASS', []))

    def test_missing_or_invalid_location_is_not_read(self):
        for text in ('', 'PCI bus 256, device 1, function 0',
                     'PCI bus 7, device 32, function 0', 'PCI bus 7, device 1, function 8'):
            serial = self.serialnt().replace(self.location('plug'), self.location('plug', location=text))
            cs = by_name(self.checksnt(serial=serial))
            self.assertIs(cs['irq-added'][1], None)
            self.assertEqual(E.verdict(list(cs.values()))[0], 'INCOMPLETE')

    def test_instance_suffix_is_not_a_location(self):
        serial = self.serialnt().replace(self.location('plug'), '')
        self.assertIsNone(E.nvme_bdf(serial, 'plug'))

    def test_location_must_belong_to_the_tree_nvme(self):
        serial = self.serialnt().replace(self.location('plug'), self.location('plug', instance=self.ASM_NHI))
        self.assertIsNone(E.nvme_bdf(serial, 'plug'))

    def test_nvme_must_be_below_the_asm_switch(self):
        serial = self.serialnt().replace('DEV_2463', 'DEV_FFFF')
        self.assertIsNone(E.nvme_bdf(serial, 'plug'))

    def test_the_nt_replug_is_judged(self):
        cs = by_name(self.checksnt())
        self.assertIs(cs['device-replug'][1], True)
        self.assertIs(cs['replug-irq-added'][1], True)
        self.assertIs(cs['replug-irq-refused'][1], True)
        self.assertIs(cs['replug-irq-stripped'][1], True)

    def test_no_replug_evidence_is_not_read(self):
        # Finding 4: the old judge ignored the re-plug and passed with none.
        cs = by_name(self.checksnt(serial=self.serialnt(replug=False), events={'plugged': True}))
        self.assertIs(cs['device-replug'][1], None)
        self.assertIs(cs['replug-irq-added'][1], None)
        self.assertIs(cs['replug-irq-refused'][1], None)
        self.assertIs(cs['replug-irq-stripped'][1], None)

    def test_the_replug_tree_must_have_the_chain_and_the_nvme(self):
        s = 'CM INST BEGIN\nCM INST nhi errorlevel 0\nCM INST ports errorlevel 0\nCM INST END\n'
        s += tree_block('b0', [(self.ASM_NHI, 0)])
        s += tree_block('plug', [(self.ASM_NHI, 0), (self.ASM_NVME, 1)])
        s += tree_block('replug', [(self.ASM_NHI, 0), (self.ASM_BRIDGE, 1)])
        cs = by_name(self.checksnt(serial=s))
        self.assertIs(cs['device-replug'][1], False)

    def test_the_nvme_appears_on_the_nt_leg(self):
        s = self.serialnt().replace('problem=1 | ' + self.ASM_NVME, 'problem=28 | ' + self.ASM_NVME)
        cs = by_name(self.checksnt(serial=s))
        self.assertIs(cs['device-appears'][1], True)

    def test_a_drive_before_the_plug_is_not_an_appearance(self):
        s = 'CM INST nhi errorlevel 0\nCM INST ports errorlevel 0\n'
        s += tree_block('b0', [(self.ASM_NHI, 0), (self.ASM_NVME, 1)])
        s += tree_block('plug', [(self.ASM_NHI, 0), (self.ASM_NVME, 1)])
        s += tree_block('replug', [(self.ASM_NHI, 0), (self.ASM_BRIDGE, 1), (self.ASM_NVME, 1)])
        cs = by_name(self.checksnt(serial=s))
        self.assertIs(cs['device-appears'][1], False)

    def test_the_u4_legs_do_not_ask_the_icm_checks(self):
        cs = by_name(self.checks9())
        for n in ('client-ready', 'no-failure', 'no-filter-role', 'filter-role',
                  'irq-added', 'device-replug'):
            self.assertNotIn(n, cs, n)
        cs = by_name(self.checksnt())
        for n in ('client-ready', 'chain-numbered', 'filter-role', 'accepted-stop',
                  'bridges-present'):
            self.assertNotIn(n, cs, n)


class X18Legs(unittest.TestCase):
    PORT = 0x200
    BRIDGES = {
        'usp': (0x300, 0x80708000),
        'dsp': (0x400, 0x80308030),
        'dsp2': (0x408, 0x80708040),
        'dsp3': (0x410, 0x80208020),
    }

    def fixture(self, case):
        options = {'x-x98-sib': '4M,1M'}
        aperture = [0x80000000, 0x80800000]
        functions = {name: {'present': True, 'bdf': bdf, 'mem-window': raw}
                     for name, (bdf, raw) in self.BRIDGES.items()}
        for name, address in [('ep', 0x80300000), ('ep2', 0x80400000), ('ep3', 0x80200000)]:
            functions[name] = {'present': True, 'bar0': address}
        if case != 'alignment':
            upstream = case == 'budget'
            options = {'x-x98-sib': '4M', 'x-x98-bar': 'usp:16K' if upstream else 'dsp:16K'}
            aperture[1] = 0x80c00000
            if upstream:
                functions['usp']['bar0'] = 0x80800000
            else:
                functions['usp']['mem-window'] = 0x80b08000
                functions['dsp']['bar0'] = 0x80800000
            functions['dsp2']['mem-window'] = 0x80708040
            functions['ep2']['bar0'] = 0x80400000
            del functions['dsp3'], functions['ep3']
        return {'plugged': True, 'case': case, 'x18': {
            'options': options, 'aperture': aperture, 'port': self.PORT,
            'nvme-bar-size': 0x4000, 'final': {'functions': functions},
        }}

    def capture(self, *entries, outcome=1, port=PORT):
        return ring(('cm.brnum.9x.outcome', (port << 8) | outcome),
                    *(('cm.brnum.9x.' + name, value) for name, value in entries), *FLUSH)

    def placement_log(self, case='alignment', *, omit=None, outcome=1, need=0xc00000, extra=()):
        ev = self.fixture(case)['x18']
        entries = [('win-outcome', 1)]
        if case == 'alignment':
            entries.append(('port-window', 0x80708000))
        elif need is not None:
            entries.append(('win-need', need))
        for name, fn in ev['final']['functions'].items():
            if 'mem-window' in fn:
                entries.extend([('bridge', fn['bdf']), ('buses', 0x060504)])
                if name != omit:
                    entries.append(('window', fn['mem-window']))
        return self.capture(*entries, *extra, outcome=outcome)

    def check(self, events, capture, plug=None):
        return E.verdict(E.checks('x18place', capture, '', events, plug))[0]

    def test_alignment_pass_uses_the_plug_and_matches_windows_by_bdf(self):
        plug = self.capture(('win-outcome', 3), ('win-where', 0x408), port=0x208) + self.placement_log()
        later = self.capture(('win-outcome', 3), ('win-where', 0x408))
        self.assertEqual(self.check(self.fixture('alignment'), plug + later, plug), 'PASS')

    def test_alignment_requires_fresh_numbering_and_an_in_range_bar(self):
        ev = self.fixture('alignment')
        self.assertEqual(self.check(ev, self.placement_log(outcome=12)), 'FAIL')
        ev['x18']['final']['functions']['ep']['bar0'] = 0x803ffff0
        self.assertEqual(self.check(ev, self.placement_log()), 'FAIL')

    def test_alignment_no_room_requires_the_recorded_location(self):
        ev = self.fixture('alignment')
        ev['x18'].pop('final')
        self.assertEqual(self.check(ev, self.capture(('win-outcome', 3), ('win-where', 0x408))), 'FAIL')
        self.assertEqual(self.check(ev, self.capture(('win-outcome', 3))), 'INCOMPLETE')

    def test_alignment_mismatched_or_missing_window(self):
        ev = self.fixture('alignment')
        self.assertEqual(self.check(ev, self.placement_log(omit='dsp2')), 'INCOMPLETE')
        wrong = self.placement_log().replace('cm.brnum.9x.window=80208020', 'cm.brnum.9x.window=80108010')
        self.assertEqual(self.check(ev, wrong), 'FAIL')

    def test_alignment_unproved_preflight_is_unread(self):
        mib = 1 << 20
        floor, top = self.fixture('alignment')['x18']['aperture']
        self.assertTrue(E.x18_fits((4 * mib, mib, mib), floor, top))
        self.assertFalse(E.x18_fits((mib, 4 * mib, mib), floor, top))
        self.assertTrue(E.x18_fits((mib, mib, 4 * mib), floor, top))
        ev = self.fixture('alignment')
        ev['x18']['aperture'][0] += 0x100000
        self.assertEqual(self.check(ev, self.placement_log()), 'INCOMPLETE')
        ev = self.fixture('alignment')
        ev['x18']['options']['x-x98-sib'] = '1M,4M'
        self.assertEqual(self.check(ev, self.placement_log()), 'INCOMPLETE')
        ev = self.fixture('alignment')
        wrong = self.placement_log().replace('cm.brnum.9x.port-window=80708000',
                                             'cm.brnum.9x.port-window=80B08000')
        self.assertEqual(self.check(ev, wrong), 'INCOMPLETE')

    def test_alignment_lost_capture_is_unread(self):
        ev = self.fixture('alignment')
        torn = self.placement_log().replace('flush.dropped=00000000', 'flush.dropped=00000001')
        self.assertEqual(self.check(ev, torn), 'INCOMPLETE')

    def test_budget_requires_rounded_need_numbering_windows_and_endpoint_bars(self):
        for case in ('budget', 'budget-dsp'):
            with self.subTest(case=case):
                ev = self.fixture(case)
                log = self.placement_log(case)
                self.assertEqual(self.check(ev, log), 'PASS')
                self.assertEqual(self.check(ev, self.placement_log(case, need=0x804000)), 'FAIL')
                self.assertEqual(self.check(ev, self.placement_log(case, need=None)), 'INCOMPLETE')
                self.assertEqual(self.check(ev, self.placement_log(case, outcome=12)), 'FAIL')
                self.assertEqual(self.check(ev, self.placement_log(case, omit='dsp2')), 'INCOMPLETE')
                self.assertEqual(self.check(ev, self.capture(('win-outcome', 3))), 'FAIL')
                ev['x18']['final']['functions']['ep']['bar0'] = 0x803ffff0
                self.assertEqual(self.check(ev, log), 'FAIL')

    def test_placement_rejects_extra_and_duplicate_bridge_windows(self):
        for case in ('alignment', 'budget', 'budget-dsp'):
            for bdf in (0x400, 0x418):
                with self.subTest(case=case, bdf=bdf):
                    log = self.placement_log(case, extra=(('bridge', bdf), ('window', 0x80308030)))
                    self.assertEqual(self.check(self.fixture(case), log), 'FAIL')

    def test_budget_overlap_fails_for_both_bar_locations(self):
        for case, target, overlap in [('budget', 'usp', 0x807fc000), ('budget-dsp', 'dsp', 0x80400000)]:
            with self.subTest(case=case):
                ev = self.fixture(case)
                ev['x18']['final']['functions'][target]['bar0'] = overlap
                self.assertEqual(self.check(ev, self.placement_log(case)), 'FAIL')

    def test_budget_active_upstream_bar_leaves_the_case_unread(self):
        self.assertEqual(self.check(self.fixture('budget'), self.capture(('win-outcome', 4))), 'INCOMPLETE')

    def test_x18_phase_registration(self):
        self.assertFalse(E.LEGS['x18place']['replug'])
        self.assertTrue(E.LEGS['x18reopen']['replug'])

    def reopen(self, case, log, state=None, serial='', trace='', before=None, plug=None):
        if plug is None:
            plug = self.capture(('win-outcome', 1))
        ev = {'case': case, 'replugged': True, 'x18': {'port': self.PORT},
              'x98_state': state, 'x98_state_before': before}
        cs = E.checks('x18reopen', plug + log, serial, ev, plug, trace)
        self.assertEqual([check[0] for check in cs], [E.X18_REOPEN[case]])
        return {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[cs[0][1]]

    def test_reopen_overlap_requires_inconsistent_at_dsp2_without_bus_writes(self):
        state = {'functions': {name: {'bdf': bdf} for name, (bdf, _) in self.BRIDGES.items()}}
        trace = 'pci_cfg_read dsp2 04:01.0 @0x18 -> 0x050504\n'
        log = self.capture(('where', 0x408), outcome=9)
        self.assertEqual(self.reopen('overlap', log, state, trace=trace), 'PASS')
        self.assertEqual(self.reopen('overlap', self.capture(outcome=12)), 'FAIL')
        self.assertEqual(self.reopen('overlap', log, state), 'NOT READ')
        self.assertEqual(self.reopen('overlap', self.capture(('where', 0x400), outcome=9),
                                     state, trace=trace), 'NOT READ')
        trace += 'pci_cfg_write tp0 02:00.0 @0x19 <- 0x03\n'
        self.assertEqual(self.reopen('overlap', log, state, trace=trace), 'NOT READ')

    def test_reopen_hidden_endpoint_uses_low_byte_of_seen_and_replug_devnodes(self):
        start = 'CM SNAPU replug BEGIN\nREGEDIT4\n'
        section = '[HKEY_DYN_DATA\\Config Manager\\Enum\\C1234]\n'
        end = 'CM SNAPU replug END\n'
        present = start + section + '"HardWareKey"="PCI\\\\VEN_1B36&DEV_0010&REV_02"\n' + end
        absent = present.replace('VEN_1B36&DEV_0010', 'VEN_1B21&DEV_2463')
        retry = self.capture(('seen', 0x030202), outcome=12)
        first = self.capture(('seen', 0x030201), outcome=12)
        self.assertEqual(self.reopen('hide', retry, serial=present), 'PASS')
        self.assertEqual(self.reopen('hide', first, serial=absent), 'FAIL')
        self.assertEqual(self.reopen('hide', retry, serial=absent), 'FAIL')
        self.assertEqual(self.reopen('hide', first, serial=present), 'NOT READ')
        self.assertEqual(self.reopen('hide', first, serial=start + end), 'NOT READ')
        self.assertEqual(self.reopen('hide', retry, serial=present.replace('replug', 'plug')), 'NOT READ')
        self.assertEqual(self.reopen('hide', self.capture(outcome=12), serial=present), 'NOT READ')

    def test_reopen_active_bar_checks_trace_and_cumulative_write_counter(self):
        log = self.capture(('win-outcome', 4), ('win-where', 0x400), outcome=12)
        dsp = {'bdf': None, 'BDF': 0x400, 'BAR0': 0x80000004, 'BAR-writes-while-MEM': 0}
        state = {'functions': {'dsp': dsp}}
        trace = 'pci_cfg_read dsp 04:00.0 @0x10 -> 0x80000004\n'
        self.assertEqual(self.reopen('active', log, state, trace=trace), 'PASS')
        self.assertEqual(self.reopen('active', log, state), 'NOT READ')
        self.assertEqual(self.reopen('active', log, state, trace=trace.replace('@0x10', '@0x04')),
                         'NOT READ')
        self.assertEqual(self.reopen('active', log, state, trace=trace +
                                     'pci_cfg_write dsp 04:00.0 @0x14 <- 0x00\n'), 'NOT READ')
        before = {'functions': {'dsp': dict(dsp)}}
        dsp['BAR-writes-while-MEM'] = 1
        self.assertEqual(self.reopen('active', log, state, before=before), 'FAIL')
        self.assertEqual(self.reopen('active', log, state, trace=trace), 'NOT READ')
        before['functions']['dsp']['BAR-writes-while-MEM'] = 1
        self.assertEqual(self.reopen('active', log, state, trace=trace, before=before), 'PASS')

    def test_reopen_missing_restore_checks_mem_and_undo_failed_high_word(self):
        log = self.capture(('win-outcome', 5), ('win-where', 0x400), ('undone', 0x10000), outcome=12)
        dsp = {'bdf': 0x400, 'Command': 4}
        state = {'trigger-count': 1, 'functions': {'dsp': dsp}}
        self.assertEqual(self.reopen('norestore', log, state), 'PASS')
        for where, undone in [(0x400, 1), (self.PORT, 0x10000)]:
            wrong = self.capture(('win-outcome', 5), ('win-where', where), ('undone', undone), outcome=12)
            self.assertEqual(self.reopen('norestore', wrong, state), 'NOT READ')
        dsp['Command'] = 6
        self.assertEqual(self.reopen('norestore', log, state), 'FAIL')
        state['trigger-count'] = 0
        self.assertEqual(self.reopen('norestore', log, state), 'NOT READ')

    def test_reopen_id_swap_requires_zero_command_writes_after_trigger(self):
        log = self.capture(('win-outcome', 5), ('win-where', 0x400), ('undone', 0x20001), outcome=12)
        dsp = {'bdf': 0x400, 'cmd-writes-after-idswap': 0}
        state = {'trigger-count': 1, 'functions': {'dsp': dsp}}
        self.assertEqual(self.reopen('idswap', log, state), 'PASS')
        wrong = self.capture(('win-outcome', 5), ('win-where', self.PORT), ('undone', 0x20001), outcome=12)
        self.assertEqual(self.reopen('idswap', wrong, state), 'NOT READ')
        missing = self.capture(('win-outcome', 5), ('undone', 0x20001), outcome=12)
        self.assertEqual(self.reopen('idswap', missing, state), 'NOT READ')
        dsp['cmd-writes-after-idswap'] = 1
        self.assertEqual(self.reopen('idswap', log, state), 'FAIL')
        del dsp['cmd-writes-after-idswap']
        self.assertEqual(self.reopen('idswap', log, state), 'NOT READ')

    def test_reopen_ignores_plug_other_ports_and_lossy_captures(self):
        plug = self.capture(outcome=12)
        other_port = self.capture(outcome=12, port=0x208)
        self.assertEqual(self.reopen('overlap', other_port, plug=plug), 'NOT READ')
        self.assertEqual(self.reopen('overlap', self.capture(outcome=12), plug=''), 'NOT READ')
        lossy = plug.replace('flush.dropped=00000000', 'flush.dropped=00000001')
        self.assertEqual(self.reopen('overlap', lossy, plug=plug), 'NOT READ')
        unflushed = ring(('cm.brnum.9x.outcome', (self.PORT << 8) | 12))
        self.assertEqual(self.reopen('overlap', unflushed, plug=plug), 'NOT READ')


class NtControlFlow(unittest.TestCase):
    """The NT leg's control flow (run_cm.leg_nt) with the guest operations
    mocked: the plug, the re-plug and the spec's unplug key. A spec must name
    unplug (the KeyError the old leg raised mid-run at its unplug line), and
    a leg with unplug False pulls once for the re-plug and reads no 'pull'
    tree."""

    def flow(self, leg):
        spec = dict(E.LEGS[leg])
        calls = []
        r = R.Reading.__new__(R.Reading)
        r.leg = leg
        r.spec = spec
        r.events = {}
        r.notes = []
        r.debugcon = os.path.join('no', 'such', 'file')
        r.read_ring = ''
        r.start = lambda tag: calls.append(('start', tag))
        r.wait_desktop = lambda mn, mx: calls.append(('wait_desktop', mn, mx)) or True
        r.note = lambda s: calls.append(('note', s))
        r.shot = lambda n: calls.append(('shot', n))
        r.step = lambda *a: calls.append(('step', a[0], a[1])) or True
        r.tree = lambda tag: calls.append(('tree', tag)) or True
        r.plug = lambda: calls.append(('plug',))
        r.replug = lambda: calls.append(('replug',))
        r.unplug = lambda: calls.append(('unplug',))
        r.off = lambda *a: calls.append(('off',))
        r.wait_off = lambda s=300: calls.append(('wait_off',))

        class Watcher(object):
            def cancel_fnh(self):
                calls.append(('cancel_fnh',))
                return ''
        r.watcher = Watcher()

        old_sleep = time.sleep
        old_read = R.q._read
        time.sleep = lambda s: calls.append(('sleep', s))
        R.q._read = lambda p: ''
        try:
            R.Reading.leg_nt(r)
        finally:
            time.sleep = old_sleep
            R.q._read = old_read
        return calls

    def test_each_u4_leg_names_unplug(self):
        for leg in ('x17chain', 'x17w2k'):
            self.assertIs(E.LEGS[leg]['unplug'], False, leg)

    def test_the_nt_u4_leg_replugs_and_pulls_once(self):
        calls = self.flow('x17w2k')
        ops = [c for c in calls if c[0] in ('plug', 'unplug', 'replug', 'tree')]
        self.assertEqual(ops, [('tree', 'b0'), ('plug',), ('tree', 'plug'),
                               ('unplug',), ('replug',), ('tree', 'replug')])
        self.assertNotIn(('tree', 'pull'), ops)


class Verdict(unittest.TestCase):
    def test_kinds(self):
        self.assertEqual(E.verdict([['a', True, '']]), ('PASS', []))
        self.assertEqual(E.verdict([['a', True, ''], ['b', None, '']]), ('INCOMPLETE', ['b']))
        self.assertEqual(E.verdict([['a', None, ''], ['b', False, '']]), ('FAIL', ['a', 'b']))

    def test_l6_is_named_and_not_a_leg(self):
        self.assertIn('L6', E.NOT_QUEUEABLE)
        self.assertNotIn('L6', E.LEGS)
        self.assertEqual(sorted(E.LEGS), ['L1', 'L10', 'L11', 'L12', 'L2', 'L3', 'L4', 'L5', 'L7', 'L8', 'L9',
                                          'nv98', 'nvme', 'prep98', 'prepme',
                                      'x17chain', 'x17route', 'x17w2k', 'x18place', 'x18reopen', 'x21line'])

    def test_facts_are_the_records(self):
        # rdcuplat.h: answer in bits 0-7, form in 8-15, selector in 16-31.
        self.assertEqual(E.FACTS_NT, (0x0008 << 16) | (2 << 8) | 2)
        self.assertEqual(E.FACTS_VMM, (0x0028 << 16) | (1 << 8) | 1)
        self.assertEqual(E.NHI_CFG_IDS, 0x15BF8086)


class Medium(unittest.TestCase):
    INF = (b'[Cm.Values]\r\nHKR,,RdcUsbCmLogVerbosity,0x00010003,2\r\n'
           b'HKR,,RdcUsbCmLogDebugView,0x00010003,0\r\nHKR,,RdcUsbCmNet,0x00010003,0\r\n')

    def test_inf_values(self):
        out = R.patch_inf(self.INF, 4)
        # Written over an earlier value (0x00010001, a plain DWORD, with no
        # no-clobber bit), the rest of the file untouched.
        self.assertIn(b'RdcUsbCmLogVerbosity,0x00010001,4\r\n', out)
        self.assertIn(b'RdcUsbCmLogDebugView,0x00010001,1\r\n', out)
        self.assertIn(b'RdcUsbCmNet,0x00010003,0\r\n', out)
        self.assertEqual(len(out), len(self.INF))

    def test_inf_without_the_values_is_a_rig_fault(self):
        with self.assertRaises(R.RigFault):
            R.patch_inf(b'[Cm.Values]\r\nHKR,,RdcUsbCmNet,0x00010003,0\r\n', 2)

    def make_images(self, root, hlpr=True):
        cm = os.path.join(root, 'x86', 'qemu', 'cm')
        os.makedirs(cm)
        for f, d in (('rdcucm.sys', b'MZ'), ('rdcucm.inf', self.INF), ('rdcucmf.inf', b'; f\r\n')):
            with open(os.path.join(cm, f), 'wb') as h:
                h.write(d)
        if hlpr:
            with open(os.path.join(root, 'x86', 'qemu', 'rdcuhlpr.sys'), 'wb') as h:
                h.write(b'MZ')

    def test_medium(self):
        with tempfile.TemporaryDirectory() as t:
            img = os.path.join(t, 'img')
            self.make_images(img)
            tool = os.path.join(t, 'RDCUDEV.EXE')
            with open(tool, 'wb') as h:
                h.write(b'MZ')
            med = os.path.join(t, 'medium')
            R.make_medium(img, tool, med, E.LEGS['L2'])
            names = sorted(os.listdir(med))
            self.assertIn('CMLEG.CMD', names)
            self.assertIn('CMLEG9.BAT', names)
            self.assertIn('RDCUDEV.EXE', names)
            self.assertEqual(sorted(os.listdir(os.path.join(med, 'CM'))),
                             ['rdcucm.inf', 'rdcucm.sys', 'rdcucmf.inf', 'rdcuhlpr.sys'])
            with open(os.path.join(med, 'CM', 'rdcucm.inf'), 'rb') as h:
                self.assertIn(b'RdcUsbCmLogVerbosity,0x00010001,4', h.read())

    def test_medium_of_98_has_no_guest_tool(self):
        with tempfile.TemporaryDirectory() as t:
            img = os.path.join(t, 'img')
            self.make_images(img)
            med = os.path.join(t, 'medium')
            R.make_medium(img, None, med, E.LEGS['L3'])
            self.assertNotIn('RDCUDEV.EXE', os.listdir(med))

    def test_missing_image_is_a_rig_fault(self):
        with tempfile.TemporaryDirectory() as t:
            img = os.path.join(t, 'img')
            self.make_images(img, hlpr=False)
            with self.assertRaises(R.RigFault):
                R.make_medium(img, None, os.path.join(t, 'm'), E.LEGS['L3'])


class Folders(unittest.TestCase):
    """What the runner may delete: a folder it made, and no other."""

    def test_an_existing_work_folder_is_refused_and_left_alone(self):
        with tempfile.TemporaryDirectory() as t:
            work = os.path.join(t, 'work')
            leg = os.path.join(work, 'L1')
            os.makedirs(leg)
            keepme = os.path.join(leg, 'result.json')
            with open(keepme, 'w') as f:
                f.write('earlier evidence')
            keep = os.path.join(t, 'keep')
            code = R.main(['--leg', 'L1', '--images', t, '--rdcudev', t, '--nvment', t, '--launcher', t,
                           '--qemu-dll', t, '--work', work, '--port', '46999', '--keep', keep])
            self.assertEqual(code, 3)
            self.assertTrue(os.path.exists(keepme))
            self.assertFalse(os.path.exists(keep))

    def test_keep_and_work_must_not_overlap(self):
        with tempfile.TemporaryDirectory() as t:
            for work, keep in ((t, t), (t, os.path.join(t, 'k')), (os.path.join(t, 'w'), t)):
                with self.assertRaises(SystemExit):
                    R.main(['--leg', 'L1', '--images', t, '--rdcudev', t, '--nvment', t, '--launcher', t,
                            '--qemu-dll', t, '--work', work, '--port', '46999', '--keep', keep])

    def test_the_overlap_guard_ignores_case_on_windows(self):
        self.assertTrue(R.overlap('/a/b', '/a/b/c'))
        self.assertTrue(R.overlap('/a/b/c', '/a/b'))
        self.assertTrue(R.overlap('/a/b', '/a/b'))
        self.assertFalse(R.overlap('/a/b', '/a/bc'))
        self.assertFalse(R.overlap('/a/b', '/c/b'))
        if os.name == 'nt':
            self.assertTrue(R.overlap('C:\\Scratch\\Rig', 'c:\\scratch\\rig\\L1\\keep'))
            self.assertTrue(R.overlap('c:\\scratch\\rig\\L1\\keep', 'C:\\SCRATCH\\RIG'))

    def test_l6_is_refused(self):
        self.assertEqual(R.main(['--leg', 'L6', '--images', '.', '--launcher', '.', '--qemu-dll', '.',
                                 '--work', 'w', '--port', '1']), 3)


class GuestScripts(unittest.TestCase):
    def read(self, name):
        with open(os.path.join(GUEST, name), 'rb') as f:
            return f.read()

    def test_ascii_and_crlf(self):
        for n in ('CMLEG.CMD', 'CMLEG9.BAT'):
            d = self.read(n)
            self.assertTrue(all(c < 128 for c in d), n)
            self.assertEqual(d.count(b'\r\n'), d.count(b'\n'), n)

    def test_markers_the_host_waits_for_are_sent(self):
        nt = self.read('CMLEG.CMD').decode('ascii')
        nine = self.read('CMLEG9.BAT').decode('ascii')
        for m in ('CM INST BEGIN', 'CM INST END', 'CM TREE-BEGIN', 'CM TREE-END', 'CM TREE %2 errorlevel',
                  'CM INST nhi errorlevel', 'CM INST ports errorlevel', 'CM NVME-SHOW-BEGIN',
                  'CM NVME-SHOW-END', 'CM NVME-SHOW %2 errorlevel'):
            self.assertIn(m, nt, m)
        for m in ('CM COPY BEGIN', 'CM COPY END', 'CM SNAP BEGIN', 'CM SNAP END', 'CM INST copy errorlevel',
                  'CM SNAPU %3 BEGIN', 'CM SNAPU %3 END'):
            self.assertIn(m, nine, m)

    def test_the_host_types_steps_the_scripts_have(self):
        with open(os.path.join(HERE, 'run_cm.py')) as f:
            src = f.read()
        nt = self.read('CMLEG.CMD').decode('ascii')
        nine = self.read('CMLEG9.BAT').decode('ascii')
        for step in re.findall(r"self\.step\('CMLEG\.CMD', '(\w+)", src) + ['off']:
            self.assertIn('if "%1"=="' + step + '"', nt, step)
        for step in ('copy', 'snap', 'snapu', 'off'):
            self.assertIn('if "%2"=="' + step + '"', nine, step)
        self.assertIn("'tree ' + tag", src)

    def test_no_digit_before_a_redirection(self):
        # "echo ... 0>COM1" redirects handle 0, not the text: a space before ">".
        for n in ('CMLEG.CMD', 'CMLEG9.BAT'):
            for l in self.read(n).decode('ascii').splitlines():
                if l.startswith('echo ') and '>COM1' in l:
                    self.assertNotRegex(l, r'[0-9%]>COM1')

    def test_every_leg_names_the_medium_letters(self):
        for k, spec in E.LEGS.items():
            self.assertEqual(sorted(spec['letters']), ['D', 'E'], k)

    def test_the_install_ids_are_the_models(self):
        nt = self.read('CMLEG.CMD').decode('ascii')
        self.assertIn('PCI\\VEN_8086^&DEV_15BF', nt)
        self.assertIn('PCI\\VEN_8086^&DEV_15C0', nt)
        self.assertIn('PCI\\VEN_1B21^&DEV_2425', nt)
        self.assertIn('PCI\\VEN_1B21^&DEV_2423', nt)
        self.assertEqual(E.NHI_ID, 'PCI\\VEN_8086&DEV_15BF')
        self.assertEqual(E.ASM_NHI_ID, 'PCI\\VEN_1B21&DEV_2425')


if __name__ == '__main__':
    unittest.main(verbosity=1)
