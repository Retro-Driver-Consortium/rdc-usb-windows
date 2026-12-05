"""Host tests of cmrig's NVCHK attempt tokens and of judging a leg whose QEMU ended (no emulator started).

  python tests/guests/cmrig/test_nvchk.py

P1: each NVCHK attempt carries its own token on its begin and end lines, so a late end marker of an attempt that
timed out can neither end the retry's wait nor be read as the end of the step the judge reads. P2a: when QEMU
ends during or after NVCHK (or at any later step) the leg is judged on what was captured and fails cleanly,
where it used to end as a rig fault with no judgement.
"""

import os
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

import run_cm as R
import cm_eval as E

q = R.q


def checks(serial, **events):
    ev = {'plugged': True}
    ev.update(events)
    out = {}
    E.nvchk_checks(lambda name, ok, text: out.__setitem__(name, (ok, text)), serial, True)
    return out


STEP = ('CM NVCHK BEGIN %(t)s \nCM NVCHK data drive F \nFC: no differences encountered\n\n'
        'FC: no differences encountered\n\nFC: no differences encountered\n'
        'CM NVCHK mpd-in-iosubsys \nCM NVCHK END %(t)s \n')


class Evaluator(unittest.TestCase):
    def test_an_attempt_with_its_own_token_passes(self):
        got = checks(STEP % {'t': 'A1'})
        self.assertIs(got['nvchk-mpd'][0], True)
        self.assertIs(got['nvchk-data'][0], True)

    def test_a_late_end_of_an_earlier_attempt_does_not_end_the_retry(self):
        # attempt 1 timed out; attempt 2 began; attempt 1's end line arrived late, inside attempt 2's span
        serial = 'CM NVCHK BEGIN A1 \n' + 'CM NVCHK BEGIN A2 \nCM NVCHK END A1 \n'
        got = checks(serial)
        self.assertIsNone(got['nvchk-mpd'][0])
        self.assertIn('did not end', got['nvchk-mpd'][1])
        self.assertNotIn('nvchk-data', got)

    def test_the_last_attempt_is_the_one_judged(self):
        bad = STEP.replace('CM NVCHK mpd-in-iosubsys \n', '')
        serial = (bad % {'t': 'A1'}) + (STEP % {'t': 'A2'})
        self.assertIs(checks(serial)['nvchk-mpd'][0], True)
        serial = (STEP % {'t': 'A1'}) + (bad % {'t': 'A2'})
        self.assertIs(checks(serial)['nvchk-mpd'][0], False)

    def test_a_step_without_a_token_is_read_as_before(self):
        got = checks(STEP % {'t': ''})
        self.assertIs(got['nvchk-mpd'][0], True)
        self.assertIs(got['nvchk-data'][0], True)

    def test_carriage_returns_in_the_capture_are_tolerated(self):
        got = checks((STEP % {'t': 'A1'}).replace('\n', '\r\n'))
        self.assertIs(got['nvchk-mpd'][0], True)

    def test_the_guest_script_writes_the_token_on_both_lines(self):
        text = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'guest', 'CMLEG9.BAT')).read()
        self.assertIn('echo CM NVCHK BEGIN %3 >COM1', text)
        self.assertIn('echo CM NVCHK END %3 >COM1', text)


def reading(leg='nv98', folder=None):
    a = SimpleNamespace(leg=leg, case=None, work=folder or 'unused', port=4210, images='images',
                        rdcudev=None, nvment=None)
    return R.Reading(a)


class Runner(unittest.TestCase):
    def test_each_attempt_asks_for_its_own_end_marker(self):
        r = reading()
        r.proc = Mock(poll=Mock(return_value=None))
        r.step = Mock(side_effect=[False, False, True])
        with patch.object(R.time, 'sleep'):
            r.nvchk_steps()
        asked = [(c.args[1], c.args[2]) for c in r.step.call_args_list]
        self.assertEqual(asked, [('{L} nvchk A1', 'CM NVCHK END A1'), ('{L} nvchk A2', 'CM NVCHK END A2'),
                                 ('{L} nvchk A3', 'CM NVCHK END A3')])
        self.assertIs(r.events['nvchk_ended'], True)

    def test_three_failed_attempts_are_recorded_as_not_ended(self):
        r = reading()
        r.proc = Mock(poll=Mock(return_value=None))
        r.step = Mock(return_value=False)
        with patch.object(R.time, 'sleep'):
            r.nvchk_steps()
        self.assertEqual(r.step.call_count, 3)
        self.assertIs(r.events['nvchk_ended'], False)

    def test_a_late_marker_of_an_earlier_attempt_does_not_satisfy_the_wait(self):
        with tempfile.TemporaryDirectory() as d:
            r = reading(folder=d)
            r.proc = Mock(poll=Mock(return_value=None))
            r.serial = os.path.join(d, 'serial.log')
            open(r.serial, 'w').write('CM NVCHK BEGIN A1 \r\nCM NVCHK BEGIN A2 \r\nCM NVCHK END A1 \r\n')
            with patch.object(R.time, 'sleep'):
                self.assertFalse(r.wait_serial('CM NVCHK END A2', 1, look=False))
            open(r.serial, 'a').write('CM NVCHK END A2 \r\n')
            self.assertTrue(r.wait_serial('CM NVCHK END A2', 1, look=False))

    def test_qemu_ending_during_nvchk_is_recorded_and_not_retried(self):
        r = reading()
        r.proc = Mock(poll=Mock(return_value=0))        # QEMU has ended
        r.step = Mock(side_effect=q.QmpError('connection refused'))
        with patch.object(R.time, 'sleep') as slept:
            r.nvchk_steps()
        self.assertEqual(r.step.call_count, 1)
        slept.assert_not_called()
        self.assertIs(r.events['nvchk_ended'], False)
        self.assertIs(r.events['crashed'], True)

    def test_a_fault_with_the_guest_still_running_is_still_raised(self):
        r = reading()
        r.proc = Mock(poll=Mock(return_value=None))
        r.step = Mock(side_effect=q.QmpError('bad command'))
        with self.assertRaises(q.QmpError):
            r.nvchk_steps()

    def run_with(self, leg_error, alive):
        with tempfile.TemporaryDirectory() as d:
            r = reading(folder=d)
            r.proc = Mock(poll=Mock(return_value=None if alive else 0))
            r.stop = Mock()
            r.judge = Mock(return_value=2)
            r.leg_9x = Mock(side_effect=leg_error)
            with patch.object(R, 'make_medium'):
                try:
                    code = r.run()
                except Exception as e:
                    return r, e
            return r, code

    def test_qemu_gone_after_nvchk_the_leg_is_judged(self):
        r, code = self.run_with(q.QmpError('connection refused'), alive=False)
        self.assertEqual(code, 2)
        r.judge.assert_called_once()
        self.assertIs(r.events['crashed'], True)
        self.assertTrue(any('judging what was read' in n for n in r.notes))
        r.stop.assert_called()

    def test_a_rig_fault_with_the_guest_running_is_not_judged(self):
        r, err = self.run_with(R.RigFault('no enclosure spec'), alive=True)
        self.assertIsInstance(err, R.RigFault)
        r.judge.assert_not_called()


if __name__ == '__main__':
    unittest.main(verbosity=2)
