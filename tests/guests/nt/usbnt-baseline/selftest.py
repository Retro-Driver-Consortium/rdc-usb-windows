"""The host self-test of summary.py, which reads one baseline run's files
(run.log and the floppy files in out/) into a single row. It builds a run
folder from small synthetic inputs (never a real guest log, never a key)
and holds each field to what the files say: the driver state, the
controllers, the interrupt mode, the mouse, the keyboard, the stick, the
write, the restart, the hub, the audio, the hot plug, the restart and the
shutdown. A missing or truncated run must read '-' for the fields whose
end line never arrived, never a positive reading. No guest, no QEMU.
Python 3, standard library only.

  python -I selftest.py
"""

import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import summary            # noqa: E402

LOG = (
    'baseline: boot 1 started\n'
    'screen changed after mouse_move\n'
    'after boot 1: WRITE.BIN: equal\n'
    'after boot 1: BIGCOPY.BIN: equal\n'
    'after boot 2: WRITE.BIN: equal\n'
    'restart ended with status shutdown\n'
    'shutdown: status shutdown, screen settled\n'
)

C1 = (
    'usbnt: running\n'
    'STICK D:\n'
    'fc: no differences encountered\n'
    'fc: no differences encountered\n'
)

C2 = (
    'usbnt: running\n'
    'fc: no differences encountered\n'
)

T1 = (
    'UHCI (\n'
    'EHCI (\n'
    'usbnt.sys log\n'
    'irq 5 connected\n'
    'Hub - something\n'
    '  Port 1 [something]\n'
    ': Audio - something\n'
)

K1 = 'the KEYS arrived\n'

H1 = 'HOTSTICK E:\nHOT PLUG STICK\n'
H2 = 'HOTSTICK gone\n'


def write_run(d, log=LOG, files=None):
    os.makedirs(os.path.join(d, 'out'))
    with open(os.path.join(d, 'run.log'), 'w') as f:
        f.write(log)
    for name, text in (files or {}).items():
        with open(os.path.join(d, 'out', name), 'w') as f:
            f.write(text)
    return d


def full_files():
    return {'C1.TXT': C1, 'C2.TXT': C2, 'T1.TXT': T1, 'K1.TXT': K1,
            'H1.TXT': H1, 'H2.TXT': H2}


class Row(unittest.TestCase):
    def test_a_whole_run(self):
        with tempfile.TemporaryDirectory() as d:
            r = summary.row(write_run(d, files=full_files()))
        self.assertEqual(r['drv'], 'running')
        self.assertEqual(r['hc'], 'UHCI+EHCI')
        self.assertEqual(r['mode'], 'irq')
        self.assertEqual(r['mouse'], 'yes')
        self.assertEqual(r['kbd'], 'yes')
        self.assertEqual(r['stick'], 'D: fc=2')
        self.assertEqual(r['write'], 'WRITE equal,BIGCOPY equal')
        self.assertEqual(r['rst'], 'C2 fc=1 host equal')
        self.assertEqual(r['hub'], 'yes')
        self.assertEqual(r['audio'], 'yes')
        self.assertEqual(r['hot'], 'in E: text, out gone')
        self.assertEqual(r['restart'], 'reached')
        self.assertEqual(r['off'], 'settled')

    def test_a_polling_run(self):
        with tempfile.TemporaryDirectory() as d:
            files = full_files()
            files['T1.TXT'] = T1.replace('irq 5 connected\n', 'polling\n')
            r = summary.row(write_run(d, files=files))
        self.assertEqual(r['mode'], 'poll (irq failed)')

    def test_an_empty_run_reads_not(self):
        with tempfile.TemporaryDirectory() as d:
            r = summary.row(write_run(d, log=''))
        for k in ('drv', 'hc', 'mode', 'mouse', 'stick', 'write', 'rst',
                  'hub', 'audio', 'hot', 'restart', 'off'):
            self.assertEqual(r[k], '-', k)
        self.assertEqual(r['kbd'], 'no')


class Truncated(unittest.TestCase):
    def test_a_run_cut_before_the_end_is_not_read_as_finished(self):
        # The restart and shutdown lines never arrived: those fields are '-',
        # not 'reached' and 'settled'.
        cut = LOG.split('restart ended')[0]
        with tempfile.TemporaryDirectory() as d:
            r = summary.row(write_run(d, log=cut, files=full_files()))
        self.assertEqual(r['restart'], '-')
        self.assertEqual(r['off'], '-')

    def test_a_missing_floppy_file_is_not_read(self):
        with tempfile.TemporaryDirectory() as d:
            files = full_files()
            del files['K1.TXT']
            r = summary.row(write_run(d, files=files))
        self.assertEqual(r['kbd'], 'no')


if __name__ == '__main__':
    unittest.main(verbosity=1)
