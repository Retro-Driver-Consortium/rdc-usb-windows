# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
"""Host checks for the restore fixture's arguments and evidence."""

import contextlib
import io
import sys
import unittest
from unittest.mock import patch

import inst_run as rig


class RestoreFixture(unittest.TestCase):
    def test_cli(self):
        class ReachedInstall(Exception):
            pass

        cases = (
            ('10', ['--native-restore'], True),
            ('8164pc', ['--native-restore'], True),
            ('10pc', ['--missing-restore-source'], True),
            ('1064pc', ['--manual-rollback'], True),
            ('10', ['--native-restore', '--take'], False),
            ('10pc', ['--missing-restore-source', '--take'], False),
            ('10pc', ['--missing-restore-source', '--native-restore'], False),
            ('1064pc', ['--manual-rollback', '--missing-restore-source'], False),
            ('1064pc', ['--manual-rollback', '--native-restore'], False),
        )
        for guest, flags, allowed in cases:
            argv = ['inst_run.py', '--guest', guest, '--base', 'x', '--package', 'x',
                    '--bin', 'x', '--work', 'x', '--port', '1'] + flags
            with self.subTest(guest=guest, flags=flags), patch.object(sys, 'argv', argv), \
                    patch.object(rig, 'Install', side_effect=ReachedInstall), \
                    contextlib.redirect_stderr(io.StringIO()):
                with self.assertRaises(ReachedInstall if allowed else SystemExit):
                    rig.main()

    def test_missing_source(self):
        device = r'PCI\VEN_1B36&DEV_000D\1'
        started = 'device ' + device + '\n  status = 00000008, problem = 0 (started)\n'
        record = '    ' + device + '    REG_SZ    saved;rdtother;oem42.inf;0\n'
        logs = {'ctrl-other': 'device ' + device + '\n  service = rdtother',
                'ctrl-take-boot': started + '  service = rdcuxhci',
                'ctrl-take-afterrestart': started + '  service = usbxhci',
                'out-take-uninstall': ('No driver of oem42.inf matches it.\n'
                                       'Controller: has no driver. Setup keeps its record.')}
        for phase in ('take-boot', 'take-uninstalled', 'take-afterrestart'):
            logs['rec-' + phase] = record
        lines = ['R NOTE removed restore source oem42.inf']
        self.assertTrue(all(rig.missing_source_checks(logs, lines).values()))
        logs['ctrl-take-afterrestart'] = started + '  service = rdtother'
        self.assertFalse(rig.missing_source_checks(logs, lines)['final-binding'])
        logs['rec-take-afterrestart'] = record.replace('oem42.inf', 'oem43.inf')
        self.assertFalse(rig.missing_source_checks(logs, lines)['restoration-record-kept'])


if __name__ == '__main__':
    unittest.main()
