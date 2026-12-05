"""Host self-test of kept_eval.py: a made-up passing run, then each required
piece removed or a contrary value put in (python test_kept_eval.py)."""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'cmrig'))
import kept_eval as K          # noqa: E402
import cm_eval as E            # noqa: E402

TREE_OK = ('0 | status=0180000A | problem=0 | PCI\\VEN_8086&DEV_15BF&SUBSYS_1&REV_01\\3&1 | NHI |\n'
           '1 | status=0180000A | problem=0 | PCI\\VEN_8086&DEV_15C0&SUBSYS_1&REV_01\\3&2 | Bridge |\n')
TREE_NVME = TREE_OK + '2 | status=0180000A | problem=0 | PCI\\VEN_1B36&DEV_0010&SUBSYS_1&REV_01\\3&3 | NVMe |\n'
VQ = ('Flags: 0x000609BF\nVerified drivers:\nName: rdcucm.sys, loads: 1, unloads: 0\n'
      'AllocationsFailedDeliberately: 7\n')


def rec(label, value):
    return '%s=%08X\n' % (label, value)


def note(event, irql, depth, bdf):
    return (event << 28) | (irql << 24) | (depth << 16) | bdf


def ring(made=4, inline=3, queued=1, allocfail=0, zero=0, work_extra=0):
    t = rec('cm.start', 1) + rec('cm.plat.facts', E.FACTS_NT) + rec('flush.dropped', 0) + rec('flush.truncated', 0)
    for i in range(allocfail):
        t += rec('cm.kept.allocfail', note(0, 0, 3, 0xFFFF))
    for i in range(made):
        t += rec('cm.kept.made', note(0, 0, 3, 0xFFFF))
    for i in range(inline):
        t += rec('cm.kept.final', note(1, 0, 3, 0x0100 + i))
    for i in range(queued):
        v = note(1, 2, 3, 0x0200 + i)
        t += rec('cm.kept.queued', v) + rec('cm.kept.work', note(1, 0, 3, 0x0200 + i)) + \
            rec('cm.kept.final', note(1, 0, 3, 0x0200 + i))
    for i in range(zero):
        t += rec('cm.kept.zero', 0)
    for i in range(work_extra):
        t += rec('cm.kept.work', 0)
    return t


def cycles(n=3, size=1000):
    return [{'n': i + 1, 'plug': True, 'pull': True, 'removed': True,
             'ring_start': 0, 'ring_end': 10 ** 6} for i in range(n)]


def host(**kw):
    h = {'cycles': cycles(), 'want_cycles': 3, 'scenario_error': None, 'ended': True, 'bugcheck': False,
         'scenario_alive': False}
    h.update(kw)
    return h


LINES = ['R SNAP %d nvme=%d rdcucm=1' % (i, i % 2) for i in range(1, 5)] + ['R END']
LOGS = {'tree-final': TREE_OK, 'events-final': '--- bugcheck 1001\n--- kernel-power 41\n--- dumps\nFile Not Found\n',
        'verifier-query-end': VQ}


def run(text=None, lines=LINES, logs=LOGS, h=None, verify=False):
    cs = K.checks(text if text is not None else ring(), lines, logs, h or host(), verify)
    return dict((c[0], c[1]) for c in cs), K.verdict(cs)[0]


class Kept(unittest.TestCase):
    def test_pass_with_queued(self):
        rows, v = run()
        self.assertEqual(rows['kept-made'], True)
        self.assertEqual(rows['kept-destroyed'], True)
        self.assertEqual(rows['queued-route'], True)
        self.assertEqual(v, 'PASS', rows)

    def test_queued_split_from_inline(self):
        counts, queued, inline = K.kept_counts(E.ring_records(ring(made=4, inline=3, queued=1)))
        self.assertEqual((counts['cm.kept.final'], queued, inline), (4, 1, 3))

    def test_no_queued_is_not_read(self):
        rows, v = run(ring(made=3, inline=3, queued=0))
        self.assertIsNone(rows['queued-route'])
        self.assertEqual(v, 'INCOMPLETE')

    def test_item_that_never_ran(self):
        text = ring(made=1, inline=0, queued=0) + rec('cm.kept.queued', note(1, 2, 3, 0x300))
        rows, _ = run(text)
        self.assertFalse(rows['queued-route'])

    def test_leak(self):
        rows, v = run(ring(made=5, inline=3, queued=1))
        self.assertFalse(rows['kept-destroyed'])
        self.assertEqual(v, 'FAIL')

    def test_zero_release(self):
        rows, _ = run(ring(zero=1))
        self.assertFalse(rows['kept-destroyed'])

    def test_none_made(self):
        rows, _ = run(ring(made=0, inline=0, queued=0))
        self.assertFalse(rows['kept-made'])

    def test_cycle_without_a_child(self):
        h = host()
        h['cycles'][1]['ring_start'], h['cycles'][1]['ring_end'] = 0, 0
        rows, _ = run(h=h)
        self.assertFalse(rows['kept-made'])

    def test_cycles_stopped(self):
        rows, v = run(h=host(cycles=cycles(1), scenario_error="RuntimeError('x')"))
        self.assertFalse(rows['cycles-done'])
        self.assertEqual(v, 'FAIL')

    def test_alloc_failure_handled(self):
        rows, v = run(ring(made=4, inline=3, queued=1, allocfail=1), verify=True)
        self.assertTrue(rows['alloc-failure-path'])
        self.assertTrue(rows['verifier-on'])
        self.assertTrue(rows['kept-destroyed'], rows)
        self.assertEqual(v, 'PASS', rows)

    def test_alloc_failure_not_reached(self):
        rows, v = run(verify=True)
        self.assertIsNone(rows['alloc-failure-path'])
        self.assertEqual(v, 'INCOMPLETE')

    def test_alloc_failure_with_bugcheck(self):
        rows, _ = run(ring(allocfail=1), verify=True, h=host(bugcheck=True))
        self.assertFalse(rows['alloc-failure-path'])
        self.assertFalse(rows['no-bugcheck'])

    def test_verifier_flags(self):
        logs = dict(LOGS, **{'verifier-query-end': 'Flags: 0x000209BB\nName: rdcucm.sys, loads: 1\n'})
        rows, _ = run(ring(allocfail=1, made=4), logs=logs, verify=True)
        self.assertFalse(rows['verifier-on'])
        logs = dict(LOGS, **{'verifier-query-end': 'Flags: 0x000609BF\nVerified drivers:\nName: rdcunet6.sys\n'})
        rows, _ = run(ring(allocfail=1, made=4), logs=logs, verify=True)
        self.assertFalse(rows['verifier-on'])
        logs = {k: v for k, v in LOGS.items() if k != 'verifier-query-end'}
        rows, _ = run(ring(allocfail=1, made=4), logs=logs, verify=True)
        self.assertIsNone(rows['verifier-on'])

    def test_bugcheck_in_log(self):
        logs = dict(LOGS, **{'events-final': '--- bugcheck 1001\nEvent ID: 1001\n--- kernel-power 41\n--- dumps\n'})
        rows, v = run(logs=logs)
        self.assertFalse(rows['system-log'])
        self.assertEqual(v, 'FAIL')

    def test_guest_did_not_end(self):
        rows, _ = run(h=host(ended=False, bugcheck=True))
        self.assertFalse(rows['no-bugcheck'])

    def test_nvme_left_in_final_tree(self):
        rows, _ = run(logs=dict(LOGS, **{'tree-final': TREE_NVME}))
        self.assertFalse(rows['final-tree'])
        rows, _ = run(logs={k: v for k, v in LOGS.items() if k != 'tree-final'})
        self.assertIsNone(rows['final-tree'])

    def test_driver_stopped_in_a_snapshot(self):
        rows, _ = run(lines=LINES[:2] + ['R SNAP 3 nvme=0 rdcucm=0'] + LINES[3:])
        self.assertFalse(rows['driver-running'])

    def test_no_log(self):
        rows, v = run(text='')
        self.assertIsNone(rows['log-read'])
        self.assertEqual(v, 'FAIL' if rows.get('cycles-done') is False else 'INCOMPLETE')

    def test_cm_failed(self):
        rows, _ = run(ring() + rec('cm.failed', 5))
        self.assertFalse(rows['no-failure'])

    def test_wrong_platform(self):
        rows, _ = run(ring().replace('cm.plat.facts=%08X' % E.FACTS_NT, 'cm.plat.facts=00280101'))
        self.assertFalse(rows['platform-facts'])


    def test_work_item_found_through_other_records(self):
        text = (rec('cm.kept.queued', note(1, 2, 3, 0x200)) + rec('cm.kept.work', note(1, 0, 3, 0x200)) +
                rec('cm.ms', 5) + rec('cm.kept.final', note(1, 0, 3, 0x200)))
        counts, queued, inline = K.kept_counts(E.ring_records(text))
        self.assertEqual((queued, inline), (1, 0))

    def test_one_leaked_one_destroyed_twice(self):
        text = rec('cm.start', 1) + rec('cm.plat.facts', E.FACTS_NT) + rec('flush.dropped', 0) + rec('flush.truncated', 0)
        for pdo in (0xA0, 0xB0):
            text += rec('cm.kept.made', note(0, 0, 3, 0xFFFF)) + rec('cm.kept.pdo', pdo)
        for pdo in (0xA0, 0xA0):
            text += rec('cm.kept.final', note(1, 0, 3, 0x100)) + rec('cm.kept.pdo', pdo)
        rows, _ = run(text, h=host(cycles=cycles(2), want_cycles=2))
        self.assertFalse(rows['kept-destroyed'])
        text2 = rec('cm.start', 1) + rec('cm.plat.facts', E.FACTS_NT) + rec('flush.dropped', 0) + rec('flush.truncated', 0)
        for pdo in (0xA0, 0xB0):
            text2 += rec('cm.kept.made', note(0, 0, 3, 0xFFFF)) + rec('cm.kept.pdo', pdo)
        for pdo in (0xB0, 0xA0):
            text2 += rec('cm.kept.final', note(1, 0, 3, 0x100)) + rec('cm.kept.pdo', pdo)
        rows, _ = run(text2, h=host(cycles=cycles(2), want_cycles=2))
        self.assertTrue(rows['kept-destroyed'])

    def test_installed_image_is_the_package_s(self):
        sha = 'ab' * 32
        logs = dict(LOGS, hashes='--- rdcucm.sys\nSHA256 hash of file x:\n%s\nCertUtil: ok\n' % sha)
        rows, _ = run(logs=logs, h=host(image_sha=sha))
        self.assertTrue(rows['image-hash'])
        rows, _ = run(logs=logs, h=host(image_sha='cd' * 32))
        self.assertFalse(rows['image-hash'])
        rows, _ = run(h=host(image_sha=sha))
        self.assertIsNone(rows['image-hash'])

    def test_failed_event_query_is_not_a_pass(self):
        logs = dict(LOGS, **{'events-final': '--- bugcheck 1001\nAccess is denied.\n--- kernel-power 41\n'})
        rows, _ = run(logs=logs)
        self.assertIsNone(rows['system-log'])

    def test_removal_not_confirmed(self):
        h = host()
        h['cycles'][2]['removed'] = False
        rows, _ = run(h=h)
        self.assertFalse(rows['cycles-done'])
        rows, _ = run(h=host(scenario_alive=True))
        self.assertIsNone(rows['cycles-done'])

    def test_unfinished_run_is_not_a_bugcheck(self):
        rows, _ = run(ring(allocfail=1, made=4), verify=True, h=host(ended=False))
        self.assertIsNone(rows['no-bugcheck'])
        self.assertIsNone(rows['alloc-failure-path'])


    def test_switch_note_between_work_and_final(self):
        text = (rec('cm.kept.queued', note(1, 0, 3, 0x200)) + rec('cm.kept.work', note(1, 0, 3, 0x200)) +
                rec('cm.kept.switch', 0x80000002) + rec('cm.kept.final', note(1, 0, 3, 0x200)))
        counts, queued, inline = K.kept_counts(E.ring_records(text))
        self.assertEqual((queued, inline), (1, 0))

    def test_refusals_before_the_cycles_do_not_count(self):
        h = host(fail_alloc=2, cycles=cycles(3), want_cycles=3)
        for c in h['cycles']:
            c.update(ring_start=10 ** 5, ring_end=10 ** 6)       # the cycles begin after the whole log
        rows, _ = run(ring(made=2, inline=2, queued=0, allocfail=2), h=h)
        self.assertFalse(rows['alloc-failure-path'])

    def test_force_queued_every_release_queued(self):
        passive = ring(made=4, inline=0, queued=4).replace('cm.kept.queued=12', 'cm.kept.queued=10')
        rows, v = run(passive, h=host(force_queued=True))
        self.assertTrue(rows['queued-route'])
        self.assertEqual(v, 'PASS', rows)
        # queued at DISPATCH_LEVEL alone does not read the switch's path
        rows, _ = run(ring(made=4, inline=0, queued=4), h=host(force_queued=True))
        self.assertFalse(rows['queued-route'])
        rows, _ = run(ring(made=4, inline=1, queued=3), h=host(force_queued=True))
        self.assertFalse(rows['queued-route'])

    def test_fail_alloc_switch(self):
        text = ring(made=2, inline=2, queued=0, allocfail=2)
        h = host(fail_alloc=2, cycles=cycles(3), want_cycles=3)
        h['cycles'][0].update(ring_start=0, ring_end=len(text))
        for c in h['cycles'][1:]:
            c.update(ring_start=len(text), ring_end=len(text))
        rows, _ = run(text, h=h, verify=False)
        self.assertTrue(rows['alloc-failure-path'], rows)
        # a cycle with neither a child nor a refusal is not excused by another cycle's refusal
        h2 = host(fail_alloc=2, cycles=cycles(3), want_cycles=3)
        h2['cycles'][0].update(ring_start=0, ring_end=0)
        h2['cycles'][1].update(ring_start=0, ring_end=0)
        rows, _ = run(text, h=h2)
        self.assertFalse(rows['kept-made'])
        rows, _ = run(ring(made=2, inline=2, queued=0, allocfail=1), h=h)
        self.assertFalse(rows['alloc-failure-path'])
        rows, _ = run(ring(made=2, inline=2, queued=0, allocfail=2), h=host(fail_alloc=2, ended=False, bugcheck=False))
        self.assertIsNone(rows['alloc-failure-path'])


if __name__ == '__main__':
    unittest.main()
