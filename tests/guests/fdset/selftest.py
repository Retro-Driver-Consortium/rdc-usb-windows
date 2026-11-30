"""Host-only checks for evidence parsing and phase generation."""
import argparse
from contextlib import redirect_stderr, redirect_stdout
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
from types import SimpleNamespace
from tempfile import TemporaryDirectory
import textwrap
import unittest
from unittest.mock import Mock, patch

import fdset_eval as ev
import lifecycle_eval as life
import run_lifecycle as lifecycle
import run_fdset as rig

PCI = r'pci\ven_1b36&dev_000d\a'
PACKAGE = None
PACKAGE_X64 = None
# These literals are the strings and format templates in the wt/wi1130
# package's installer binaries. --package checks them against those binaries.
UAS_REASON = 'copied, staged and bound'
SKIP_REASON = 'not selected'
OUT_REASON = 'left out: not for this system'
SERVED_FORMAT = '%s: copied, not installed (%.64s has a driver)'
STAGE_FORMAT = '%s: copied, staged and installed (no driver here serves it)'
GATE_FORMAT = '%s: copied only: no passing reading for this system'
STORAGE_TEXT = 'No USB storage driver was found; the RDC storage driver will be installed.'
NUSB_KEPT = "NUSB's USB storage found and kept"
NUSB_BOT = r'USB\VID_46F4&PID_0001\FDBOT01'
NUSB_DISK = r'USBSTOR\DISK&VEN_QEMU&PROD_QEMU_HARDDISK&REV_2.5+\FDBOT01&0'
FN_RESULT_FORMAT = '%s: %s%s.'
FN_RECOVERY_SUFFIX = '; recovery remains'
OEM_KEEP_FORMAT = "  %s %s: it is kept in the driver store, with %s's folder."
OEM_KEEP_REASONS = ('is used by a device', 'may be used by a device (a driver key cannot be read)')


def row(prefix, driver, inf='oem1.inf', port='-', problem=0, flags=None):
    return 'node | %s | status=%s | problem=%d | %s | %s | %s' % (
        prefix, flags or ('00002002' if problem else '0000200a'), problem, driver, inf, port)


def report(facts, *nodes):
    return '\n'.join([*nodes, *('%s=%s' % item for item in facts.items()), 'complete'])


def reading(leg, basic_stages=False):
    guest, kind = ev.CASES[leg]
    old = guest == '98se'
    decisions = {
        'uas': 'rdcuas: ' + UAS_REASON,
        'nusb-kept': 'rdcuas: ' + UAS_REASON,
        'nouas': 'rdcuas: ' + SKIP_REASON,
        'excluded': 'rdcuas: ' + OUT_REASON,
        'own': SERVED_FORMAT % ('rdcuflpn.inf', 'FDOWN.INF'),
        'none': (STAGE_FORMAT if basic_stages else GATE_FORMAT) % 'rdcuflpn.inf',
    }
    before = {'uas-image': '0', 'uas-local': '0', 'target-inf-staged': '0',
              'target-inf-copy': '0'}
    after = dict(before)
    before_nodes = []
    nodes = [row(PCI, 'rdcuxhci.sys' if old else 'rdcuxhci')]
    plan = [decisions[kind]]
    if kind in ('uas', 'nusb-kept'):
        after.update({'uas-image': '1', 'target-inf-staged': '1'})
        nodes.append(row(ev.UAS + 'FDUAS01', 'rdcuas.sys' if old else 'rdcuas', 'rdcuas.inf'))
        if old:
            after['uas-bridge-image'] = '1'
            nodes.append(row(r'rdcuuas\iosdisk\0', '-', port='rdcuasio.pdr'))
            if kind == 'nusb-kept':
                plan.append(NUSB_KEPT)
                preserved = {'bot-image': '0', 'bot-inf': '0', 'bot-bridge-image': '0',
                             'bot-bridge-inf': '0', 'nusb-bot-image': '1', 'nusb-bot-inf': '1'}
                before.update(preserved)
                after.update(preserved)
                before_nodes += [row(NUSB_BOT, 'usbstor.sys', 'usbstor.inf'),
                                 row(NUSB_DISK, '-', 'usbntmap.inf', 'usbmphlp.pdr')]
                nodes += before_nodes
            else:
                plan += [STORAGE_TEXT.rsplit(' be installed.', 1)[0], 'be installed.']
                after.update({'bot-image': '1', 'bot-bridge-image': '1'})
                nodes += [row(r'rdcums\gendisk\0', '-', port='rdcumsio.pdr'),
                          row(ev.BOT + 'FDBOT01', 'rdcumsc.sys')]
    elif kind == 'nouas':
        nodes.append(row(ev.NOXPORT + 'FDUAS01', '-', '-', problem=28))
    elif kind == 'excluded':
        nodes.append(row(ev.UAS + 'FDUAS01', 'uaspstor', 'uaspstor.inf'))
    else:
        after.update({'target-inf-copy': '1', 'target-inf-staged': str(int(basic_stages))})
        if kind == 'own':
            nodes.append(row(ev.UFI + 'FDUFI01', 'usbstor', 'fdown.inf'))
            before_nodes.append(nodes[-1])
        elif basic_stages:
            nodes.append(row(ev.UFI + 'FDUFI01', 'usbstor', 'rdcuflpn.inf'))
        else:
            nodes.append(row(ev.UFI + 'FDUFI01', '-', '-', problem=28))
    uas = int(kind not in ev.UAS_OFF)
    log = ['==== rdcuinst fake ====', 'usb drivers: kind 1, offered 1, include 1, uas %d' % uas,
           *plan, 'Install the drivers - continuing (/yes).',
           'Staged rdcuxhci.inf as oem1.inf.', 'exit 3']
    if kind == 'nusb-kept':
        log[1:1] = [
            'nusb: supported and coherent; profile 3.3; storage whole, usb2 whole, usb11 absent',
            'nusb: storage: nothing of it is changed by this run (the driver is carried; '
            'the cleanly-absent install stages it)',
        ]
    blocks = {
        'install-log': '\r\n'.join('[12:34:56.789] ' + line for line in log),
        'install-summary': '\r\n'.join(plan),
        'before-state': report(before, *before_nodes),
        'after-state': report(after, *nodes),
        'before-tree': 'mock before tree',
        'after-tree': 'mock after tree',
        'post-poll': 'mock post poll tree',
    }
    serial = ['E0 EXIT install 3', 'E0 INSTALL END', 'E0 EXIT post 0', 'E0 END']
    if old:
        blocks['wizard'] = '\n'.join(['wizard-page=Components', 'wizard-xhci=1', 'wizard-uas=1',
                                      'wizard-storage=1', 'wizard-summary', '- ' + decisions[kind],
                                      'wizard-summary-end', 'wizard-complete'])
        blocks['bind-poll'] = r'USB\RDCUXHCI_ROOT_HUB\0'
        serial[2:2] = ['E0 EXIT bind 0', 'E0 BIND END']
    if kind == 'nusb-kept':
        blocks['wizard'] = blocks['wizard'].replace(
            'wizard-storage=1', 'wizard-storage-visible=0\nwizard-storage-text=' + NUSB_KEPT)
        blocks['wizard'] = blocks['wizard'].replace(
            'wizard-summary-end', NUSB_KEPT + '\nwizard-summary-end\nwizard-function-storage-visible=0')
        blocks['native-poll'] = blocks['before-tree']
        serial[:0] = ['E0 EXIT native 0', 'E0 WIZARD COMPONENTS', 'E0 WIZARD SUMMARY']
    if kind == 'own':
        blocks['native-poll'] = 'mock native poll tree'
        blocks['native-default'] = ev.BASIC_SERVED_DEFAULT + '\n/list: nothing was changed.'
        serial.insert(0, 'E0 EXIT native 0')
    return blocks, serial


class Checks(unittest.TestCase):
    def test_every_leg(self):
        for leg in ev.CASES:
            with self.subTest(leg=leg):
                blocks, serial = reading(leg)
                checks = ev.evaluate(leg, blocks, serial)
                failed = [key for key, passed in checks.items() if not passed]
                if leg == 'xp-basic-none':
                    self.assertTrue(ev.basic_gate_observed(leg, blocks))
                    self.assertFalse(any(ev.future_basic_checks(blocks).values()))
                self.assertEqual(failed, [])
        blocks, serial = reading('xp-basic-none', True)
        self.assertFalse(all(ev.evaluate('xp-basic-none', blocks, serial).values()))
        self.assertTrue(all(ev.future_basic_checks(blocks).values()))

    def test_package_contains_fixture_strings(self):
        if PACKAGE is None:
            self.skipTest('supply --package to check the built installer')
        for name in ('RDCUINST.EXE', 'RDCUWIZ.EXE'):
            binary = (PACKAGE / 'tools' / 'rdcuinst' / name).read_bytes()
            for phrase in (UAS_REASON, SKIP_REASON, OUT_REASON, SERVED_FORMAT, STAGE_FORMAT,
                           GATE_FORMAT, STORAGE_TEXT, NUSB_KEPT):
                with self.subTest(binary=name, phrase=phrase):
                    self.assertIn(phrase.encode('ascii') + b'\0', binary)
            for phrase in ('left out: a driver already serves this', '/list: nothing was changed.'):
                with self.subTest(binary=name, phrase=phrase):
                    self.assertIn(phrase.encode('ascii'), binary)
            if name == 'RDCUWIZ.EXE':
                self.assertIn(b'No USB storage driver found;', binary)

    def test_lifecycle_package_contains_fixture_strings(self):
        if PACKAGE is None:
            self.skipTest('supply --package to check the built installer')
        # The engine assembles some lines from a format, row ID and reason.
        phrases = (
            life.RESIDENT, life.UNINSTALL, life.REMOVE_YES,
            'Cannot continue: %s%s', life.CAT.split(': ', 1)[1].rsplit(' ', 1)[0] + ' ',
            'rdcuas.cat', '%s: %s', life.UAS.split(': ', 1)[1],
            life.UPDATE_IF_REPLACEABLE.split(': ', 1)[1],
            life.REALTEK_STAGED.split(': ', 1)[1],
            '%s: ' + life.RECOVERY.split(': ', 1)[1],
            'rdcuas', 'rdcuflpn', 'rdcurtsm', life.UAS_WITHDRAWN_9X,
        )
        # Check the format, status and suffix separately as C strings.
        result_parts = (
            FN_RESULT_FORMAT + '\n', 'completed', 'kept', 'removed', FN_RECOVERY_SUFFIX,
            OEM_KEEP_FORMAT + '\n', *OEM_KEEP_REASONS,
        )
        for package, name in ((PACKAGE, 'RDCUINST.EXE'),
                              (PACKAGE_X64 or PACKAGE, 'RDCUIN64.EXE')):
            binary = (package / 'tools/rdcuinst' / name).read_bytes().lower()
            for phrase in phrases:
                with self.subTest(binary=name, phrase=phrase):
                    self.assertIn(phrase.encode('ascii').lower(), binary)
            for part in result_parts:
                with self.subTest(binary=name, part=part):
                    self.assertIn(b'\0' + part.encode('ascii') + b'\0', binary)

    def test_package_requires_approved_manifest_and_matching_files(self):
        with TemporaryDirectory() as work:
            package = Path(work) / 'package'
            package.mkdir()
            inf = package / 'example.inf'
            inf.write_bytes(b'current')
            manifest = Path(work) / 'manifest.json'

            def write_manifest(branch, commit):
                manifest.write_text(json.dumps(dict(branch=branch, commit=commit,
                                                    files={inf.name: rig.q.sha256_file(inf)})),
                                    encoding='ascii')
                return rig.q.sha256_file(manifest)

            for branch in ('wt/wi1130-stage', 'wt/wi1130-fix',
                           'wt/wi1130-stage2', 'wt/wi1130-nusbline', 'wt/wi1130-combo'):
                with self.subTest(branch=branch):
                    digest = write_manifest(branch, '1' * 40)
                    self.assertEqual(rig.verify_package(package, manifest, digest),
                                     (branch, '1' * 40))
            unrelated = write_manifest('wt/unrelated', '1' * 40)
            with self.assertRaisesRegex(ValueError, 'full build commit'):
                rig.verify_package(package, manifest, unrelated)

            approved = write_manifest('wt/wi1130-fix', '1' * 40)
            inf.write_bytes(b'earlier')
            with self.assertRaisesRegex(ValueError, 'package file differs'):
                rig.verify_package(package, manifest, approved)
            write_manifest('wt/wi1130-stage', '2' * 40)
            with self.assertRaisesRegex(ValueError, 'manifest SHA-256 differs'):
                rig.verify_package(package, manifest, approved)

    def test_changed_decision_is_rejected(self):
        for leg, old, new in (
            ('xp-uas', UAS_REASON, 'selected for installation'),
            ('10-no-uas', 'rdcuas: ' + OUT_REASON, ''),
            ('xp-basic-none', 'no passing reading', 'service could not be read'),
        ):
            with self.subTest(leg=leg):
                blocks, serial = reading(leg)
                for key in ('install-summary', 'install-log'):
                    blocks[key] = blocks[key].replace(old, new)
                checks = ev.evaluate(leg, blocks, serial)
                self.assertFalse(checks['decision in console summary'])
                self.assertFalse(checks['decision in log before confirmation and staging'])

    def test_nusb_leg_rejects_missing_or_conflicting_evidence(self):
        leg = '98se-nusb-kept'
        blocks, serial = reading(leg)
        changes = (
            ('install-summary', NUSB_KEPT, 'NUSB storage kept'),
            ('wizard', '\n' + NUSB_KEPT, ''),
            ('wizard', 'wizard-storage-text=', 'other-text='),
            ('wizard', 'wizard-storage-visible=0', 'wizard-storage-visible=1'),
            ('wizard', 'wizard-storage-visible=0', 'wizard-storage-visible=0\nwizard-storage=0'),
            ('wizard', 'wizard-function-storage-visible=0', 'wizard-function-storage-visible=1'),
            ('wizard', 'wizard-uas=1', 'wizard-uas=0'),
            ('wizard', 'wizard-summary-end', 'wizard-summary'),
            ('install-summary', NUSB_KEPT, NUSB_KEPT + '\nrdcumsc: not selected'),
            ('install-log', NUSB_KEPT, 'NUSB storage kept'),
            ('install-log', 'profile 3.3', 'profile 3.6'),
            ('install-log', 'nothing of it is changed', 'it is changed'),
            ('install-log', 'exit 3', 'Copied rdcumsc.sys to SYSTEM32\\DRIVERS.\nexit 3'),
            ('before-state', 'usbstor.sys', 'rdcumsc.sys'),
            ('after-state', 'usbstor.inf', 'oem1.inf'),
            ('after-state', NUSB_DISK, NUSB_DISK.replace('FDBOT01', 'OTHER')),
            ('after-state', 'bot-image=0', 'bot-image=1'),
            ('after-state', 'bot-inf=0', 'bot-inf=1'),
            ('after-state', 'bot-bridge-image=0', 'bot-bridge-image=1'),
            ('after-state', 'bot-bridge-inf=0', 'bot-bridge-inf=1'),
            ('after-state', 'nusb-bot-image=1', 'nusb-bot-image=0'),
            ('before-state', 'usbntmap.inf', 'ntmap.inf'),
            ('after-state', 'usbmphlp.pdr', 'other.pdr'),
            ('after-state', 'rdcuasio.pdr', 'other.pdr'),
            ('after-state', 'rdcuxhci.sys', 'other.sys'),
            ('after-state', 'rdcuas.sys', 'other.sys'),
        )
        for block, original, changed in changes:
            with self.subTest(block=block, changed=changed):
                self.assertIn(original, blocks[block])
                altered = {**blocks, block: blocks[block].replace(original, changed)}
                self.assertFalse(all(ev.evaluate(leg, altered, serial).values()))
        for marker in ('E0 EXIT native 0', 'E0 WIZARD COMPONENTS',
                       'E0 WIZARD SUMMARY', 'E0 EXIT bind 0', 'E0 EXIT post 0'):
            with self.subTest(marker=marker):
                self.assertFalse(all(ev.evaluate(leg, blocks, [line for line in serial
                                                               if line != marker]).values()))
        self.assertFalse(all(ev.evaluate(leg, blocks, serial + ['E0 EXIT post 1']).values()))

    def test_native_alias_in_decision_requires_identical_inf_evidence(self):
        blocks, serial = reading('xp-basic-own')
        for key in ('install-log', 'install-summary'):
            blocks[key] = blocks[key].replace('FDOWN.INF', 'oem7.inf')
        self.assertFalse(ev.evaluate('xp-basic-own', blocks, serial)['decision in console summary'])
        blocks['before-state'] = blocks['before-state'].replace('complete', 'native-inf-oem7.inf=1\ncomplete')
        self.assertTrue(all(ev.evaluate('xp-basic-own', blocks, serial).values()))

    def test_out_of_order_and_missing_confirmation(self):
        blocks, serial = reading('xp-uas')
        log = blocks['install-log'].splitlines()
        log.insert(2, log.pop(4))
        blocks['install-log'] = '\n'.join(log)
        self.assertFalse(ev.evaluate('xp-uas', blocks, serial)[
            'decision in log before confirmation and staging'])
        self.assertFalse(ev.before_change(['rdcuas: not selected'], 'rdcuas: not selected'))

    def test_incomplete_and_duplicate(self):
        blocks, serial = reading('7-uas')
        blocks['after-state'] = blocks['after-state'].replace('complete', '')
        blocks['install-log#2'] = blocks['install-log']
        result = ev.evaluate('7-uas', blocks, serial[:-1])
        self.assertFalse(result['one copy of each evidence block'])
        self.assertFalse(result['both phases completed'])
        self.assertFalse(result['pre and post device evidence'])
        self.assertFalse(ev.state('uas-image=0\nuas-image=1\ncomplete')[0])
        self.assertFalse(ev.node([['x', 'status=00002000', 'problem=0', '-', '-', '-']], 'x'))

    def test_other_checks_fail_with_decoy_evidence(self):
        for leg, change, key in (
            ('98se-uas', ('rdcuasio.pdr', 'rdcumsio.pdr'), '98 SE UAS disk child and IOS bridge'),
            ('98se-uas', ('rdcumsc.sys', 'usbstor.sys'), '98 SE Bulk-Only front end and IOS bridge'),
            ('xp-uas', (' | rdcuas | ', ' | usbstor | '), 'UAS image installed and live device bound'),
            ('xp-uas', (' | rdcuas.inf | ', ' | oem4.inf | '), 'UAS image installed and live device bound'),
            ('7-nouas', ('uas-image=0', 'uas-image=1'), 'no RDC UAS install copy or image'),
            ('xp-nouas', ('problem=28', 'problem=10'), 'UAS-only device unbound or assigned to the inbox driver'),
            ('10-no-uas', ('uaspstor', 'rdcuas'), 'UAS-only device unbound or assigned to the inbox driver'),
            ('xp-basic-own', ('target-inf-staged=0', 'target-inf-staged=1'), 'staging matches Basic decision'),
            ('xp-basic-none', ('problem=28 | - | -', 'problem=0 | usbstor | usbstor.inf'),
             'UFI present and unbound after the reading gate'),
        ):
            with self.subTest(leg=leg, key=key):
                blocks, serial = reading(leg)
                blocks['after-state'] = blocks['after-state'].replace(*change)
                self.assertFalse(ev.evaluate(leg, blocks, serial)[key])

    def test_wizard_default_is_read(self):
        blocks, serial = reading('98se-uas')
        for old, new in (('wizard-uas=1', 'wizard-uas=0'), ('Components', 'Class'),
                         ('- rdcuas: ' + UAS_REASON, '- rdcuas: ' + SKIP_REASON)):
            altered = dict(blocks, wizard=blocks['wizard'].replace(old, new))
            self.assertFalse(ev.evaluate('98se-uas', altered, serial)[
                '98 SE wizard defaults and pre-install Summary'])

    def test_previous_reading_devnode_states(self):
        for leg, reported, expected in (
            ('xp-nouas', 'problem=1 | - | -', True),
            ('xp-nouas', 'problem=1 | - | ?', False),
            ('xp-nouas', 'problem=1 | rdcuas | -', False),
            ('7-nouas', 'problem=1 | - | -', False),
            ('xp-basic-none', 'problem=1 | - | -', True),
            ('10-no-uas', 'problem=10 | uaspstor | uaspstor.inf', True),
            ('10-no-uas', 'problem=10 | uaspstor | oem9.inf', False),
        ):
            with self.subTest(leg=leg, reported=reported):
                blocks, serial = reading(leg)
                blocks['after-state'] = blocks['after-state'].replace(
                    'problem=0 | uaspstor | uaspstor.inf' if leg == '10-no-uas' else
                    'problem=28 | - | -', reported).replace(
                        'status=0000200a | problem=10', 'status=00002002 | problem=10')
                self.assertEqual(all(ev.evaluate(leg, blocks, serial).values()), expected)
                self.assertFalse(ev.native_uas_started(blocks))

    def test_fixture_identity_and_status_are_unambiguous(self):
        for leg, change, check in (
            ('xp-uas', ('FDUAS01', 'FDUAS01-extra'), 'UAS image installed and live device bound'),
            ('10-no-uas', ('complete', row(ev.NOXPORT + 'FDUAS01', '-', '-', problem=28) + '\ncomplete'),
             'UAS-only device unbound or assigned to the inbox driver'),
            ('xp-nouas', ('00002002 | problem=28', '0000200a | problem=1'),
             'UAS-only device unbound or assigned to the inbox driver'),
            ('xp-basic-none', ('FDUFI01', 'FDUFI02'), 'UFI present and unbound after the reading gate'),
        ):
            with self.subTest(leg=leg, change=change):
                blocks, serial = reading(leg)
                blocks['after-state'] = blocks['after-state'].replace(*change)
                self.assertFalse(ev.evaluate(leg, blocks, serial)[check])
                self.assertFalse(ev.native_uas_started(blocks))

    def test_bind_and_poll_require_evidence(self):
        blocks, serial = reading('98se-uas')
        serial.remove('E0 EXIT bind 0')
        serial.remove('E0 EXIT post 0')
        checks = ev.evaluate('98se-uas', blocks, serial)
        self.assertFalse(checks['98 SE controller root hub after binding'])
        self.assertFalse(checks['post-restart fixture poll completed'])

    def test_script_keeps_default_and_makes_one_install(self):
        for leg, (guest, kind) in ev.CASES.items():
            install = '\n'.join(rig.leg_script(leg, 'install'))
            after = '\n'.join(rig.leg_script(leg, 'boot-check'))
            self.assertEqual(install.count('RDCUINST.EXE'), 2 if kind == 'own' else 1)
            self.assertNotIn('RDCUINST.EXE', after)
            self.assertIn(' /usb ', install)
            self.assertNotIn(' /uas ', install)
            self.assertEqual(' /nouas ' in install, kind in ('nouas', 'own', 'none'))
            self.assertEqual(' /drv:rdcuflpn ' in install, kind == 'own')
            self.assertIn('E0 END', after)
            tree = after.split(r'%FD%:\E0CM.EXE tree >C:\E0\FDPOLL.TXT')[1]
            self.assertTrue(tree.startswith('\nif errorlevel 1 goto treefail'))
            self.assertIn(':treefail\necho E0 TREE FAILED>COM1', after)
            self.assertIn('FDREAD.VBS %FD% C:\\E0\\FDPOLL.TXT ' + kind + ' post', after)
            self.assertNotIn('E0 EXIT install 3>COM1', install)
            if kind == 'own':
                self.assertLess(install.index(' /list '), install.index(' /yes '))
                self.assertIn('if errorlevel 1 goto copyfail', install)
                self.assertIn(':copyfail\necho E0 FDOWN COPY FAILED>COM1\ngoto poweroff', install)
                self.assertIn('FDREAD.VBS %FD% C:\\E0\\FDPOLL.TXT own native', install)
            if guest == '98se':
                gate = 'goto nusbfailed' if kind == 'nusb-kept' else 'goto stockfail'
                self.assertLess(install.index(gate), install.index(' /yes '))
                for phase in ('install', 'bind', 'boot-check'):
                    lines = rig.leg_script(leg, phase)
                    self.assertLess(max(len(line.replace('%XN%', 'x' * 44)) for line in lines), 127)
                self.assertIn('E0CM.EXE find', '\n'.join(rig.leg_script(leg, 'bind')))
                if kind == 'nusb-kept':
                    native = '\n'.join(rig.leg_script(leg, 'native'))
                    self.assertNotIn('PKG', native)
                    self.assertIn('FDREAD.VBS %FD% C:\\E0\\FDPOLL.TXT nusb-kept native', native)
                    self.assertLess(native.index('if "%FDWAIT%"=="1" goto poweroff'),
                                    native.index('E0 NATIVE END'))
                    self.assertLess(install.index('FDTREE.TXT nusb-kept native >NUL'),
                                    install.index('goto nusblost'))
                    self.assertLess(install.index('goto nusblost'), install.index('FDWIZ.EXE'))
                    self.assertNotIn('E0 EXIT native', install)
            else:
                log = r'%windir%\setupapi.log' if guest == 'xp' else r'%windir%\INF\setupapi.dev.log'
                self.assertIn('setupapi "' + log + '"', install)
                self.assertIn('setupapi "' + log + '"', after)

    def test_devices_are_only_on_their_expected_boots(self):
        for leg, (guest, kind) in ev.CASES.items():
            a = SimpleNamespace(leg=leg, guest=guest, kind=kind, cdrom=None, qemu='qemu',
                                layout=None, work='work', port=47000)
            r = rig.Reading(a)
            r.medium, r.disk, r.storage, r.bot = 'medium', 'disk.qcow2', Path('test'), Path('bot')
            for phase in ('setup', 'install'):
                devices = [dev for dev in r.qemu_args(phase) if dev.startswith(('usb-uas', 'usb-ufi'))]
                self.assertEqual(devices, [])
            devices = r.qemu_args('boot-check')
            if kind == 'nusb-kept':
                setup = r.qemu_args('setup')
                self.assertFalse(any(dev.startswith(('qemu-xhci,', 'piix3-usb-uhci,', 'usb-storage,'))
                                     for dev in setup))
                bot = [dev for dev in r.qemu_args('install') if dev.startswith('usb-storage,')]
                self.assertEqual(len(bot), 1)
                self.assertIn('bus=native.0', bot[0])
                self.assertIn('serial=FDBOT01', bot[0])
                uhci = 'piix3-usb-uhci,id=native,addr=0x5'
                for phase in ('native', *rig.RESTART_BOOTS['native']):
                    native = r.qemu_args(phase)
                    self.assertFalse(any(dev.startswith('qemu-xhci,') for dev in native))
                    self.assertIn(uhci, native)
                    self.assertIn(bot[0], native)
                self.assertIn(uhci, r.qemu_args('install'))
                self.assertIn(uhci, devices)
                self.assertIn(bot[0].replace('bus=native.0,port=1', 'bus=xh.0,port=4'), devices)
                self.assertFalse(any(dev.startswith('usb-storage,') for dev in r.qemu_args('bind')))
            if guest == '98se':
                for tag in rig.RESTART_BOOTS['boot-check']:
                    self.assertEqual([item for item in r.qemu_args(tag) if item.startswith(
                        ('usb-uas,', 'usb-storage,', 'scsi-hd,'))],
                        [item for item in devices if item.startswith(
                            ('usb-uas,', 'usb-storage,', 'scsi-hd,'))])
            self.assertEqual(any(dev.startswith('usb-ufi,') for dev in devices),
                             kind in ('own', 'none'))
            self.assertEqual(any(dev.startswith('usb-uas,') for dev in devices),
                             kind not in ('own', 'none'))

    def test_98_wizard_restarts_resume_the_same_phase_and_overlay(self):
        for step, retry, markers in (
            ('native', 'native-retry', 'E0 EXIT native 0\nE0 NATIVE END\nE0 POWEROFF\n'),
            ('bind', 'bind-retry', 'E0 EXIT bind 0\nE0 BIND END\nE0 POWEROFF\n'),
            ('boot-check', 'boot-check-retry', 'E0 EXIT post 0\nE0 END\nE0 POWEROFF\n'),
        ):
            for code, requested in ((0, True), (1, True), (0, False)):
                with self.subTest(step=step, code=code, requested=requested):
                    with TemporaryDirectory() as work:
                        leg = '98se-nusb-kept' if step == 'native' else '98se-uas'
                        a = SimpleNamespace(leg=leg, guest='98se', qemu='qemu',
                                            layout=None, work=work, port=47000, timeout=10)
                        reading = rig.Reading(a)
                        Path(reading.dir).mkdir()
                        reading.medium, reading.disk = work, 'same.qcow2'
                        starts = []
                        proc = SimpleNamespace(code=None)
                        proc.poll = lambda: proc.code

                        def start(tag):
                            starts.append((tag, reading.disk))
                            reading.boots.append(tag)
                            if tag == retry:
                                Path(reading.dir, 'serial-' + tag + '.log').write_text(
                                    markers, encoding='ascii')
                                proc.code = 0
                            return proc

                        def look(watcher):
                            self.assertEqual(watcher.restart_key, 'ret')
                            if step == 'native':
                                self.assertEqual(watcher.copy_dirs[watcher.copy_typed], r'E:\WIN98')
                            watcher.restart_requested = requested
                            proc.code = code

                        with patch.object(reading, 'start', side_effect=start), \
                                patch.object(rig.Wizard98, 'look', look), \
                                patch.object(rig.Wizard98, 'escape98') as escape, \
                                patch.object(rig.time, 'sleep'), \
                                patch.object(rig.q, 'stop_qemu'):
                            resumed = code == 0 and requested
                            self.assertEqual(reading.run_phase(step), resumed)
                            escape.assert_not_called()
                        self.assertEqual(starts, [(step, 'same.qcow2')] +
                                         ([(retry, 'same.qcow2')] if resumed else []))
                        self.assertEqual(reading.boots, [retry if resumed else step])
                        self.assertEqual(reading.restarts, [step] if resumed else [])
                        self.assertEqual(Path(work, 'E0LEG.BAT').read_text(encoding='ascii').splitlines(),
                                         rig.leg_script(a.leg, step))

    def test_nusb_native_poll_exports_registry_values(self):
        batch = rig.leg_script('98se-nusb-kept', 'native')
        read = next(i for i, line in enumerate(batch) if 'FDREAD.VBS' in line)
        self.assertTrue(batch[read].endswith(r' >C:\E0\FDREG.TXT'))
        save = batch.index(':nativesave')
        export = batch.index(r'call %FD%:\E0SEND.BAT native-poll-state C:\E0\FDREG.TXT')
        self.assertLess(save, export)
        self.assertLess(export, batch.index('if "%FDWAIT%"=="1" goto poweroff'))

    def test_nusb_preview_needs_live_screens_before_install_completion(self):
        early = ['E0 BOOT 9x', 'E0 CD E', 'E0 WANT quiet', 'E0 WIZARD BEGIN']
        components = 'E0 WIZARD COMPONENTS'
        summary = 'E0 WIZARD SUMMARY'
        done = ['E0 WIZARD END', 'E0 INSTALL END', 'E0 POWEROFF']
        cases = (
            ('r9b', [['E0 WIZARD FAILED', 'E0 POWEROFF']], False, []),
            ('walk', [[components], [summary], done], True,
             ['install-nusb-components', 'install-nusb-summary']),
            ('coalesced', [[components, summary], done], False, ['install-nusb-summary']),
            ('late', [[components, summary, *done]], False, []),
        )
        for name, tail, complete, shots in cases:
            with self.subTest(name=name), TemporaryDirectory() as work:
                a = SimpleNamespace(leg='98se-nusb-kept', guest='98se', kind='nusb-kept',
                                    qemu='qemu', layout=None, work=work, port=47000,
                                    timeout=10)
                reading = rig.Reading(a)
                Path(reading.dir).mkdir()
                reading.medium = work
                serial = Path(reading.dir, 'serial-install.log')
                frames = iter([early, *tail])
                proc = Mock()
                proc.poll.return_value = None

                def tick(*args):
                    with serial.open('a', encoding='ascii') as out:
                        out.write('\n'.join(next(frames)) + '\n')

                def poweroff(_):
                    proc.poll.return_value = 0
                    return True

                with patch.object(reading, 'start', return_value=proc), \
                        patch.object(reading, 'wait_off', side_effect=poweroff), \
                        patch.object(reading, 'shot', return_value=object()) as shot, \
                        patch.object(rig.Wizard98, 'escape98') as escape, \
                        patch.object(rig.Wizard98, 'look') as look, \
                        patch.object(rig.time, 'sleep', side_effect=tick), \
                        patch.object(rig.q, 'stop_qemu'):
                    if not complete and name != 'r9b':
                        with self.assertRaisesRegex(RuntimeError, 'Components and Summary screenshots'):
                            reading.run_phase('install')
                    else:
                        self.assertEqual(reading.run_phase('install'), complete)
                    self.assertEqual([call.args[0] for call in shot.call_args_list], shots)
                    # The only r9b install screen was the initial PCI hardware dialog.
                    escape.assert_called_once_with()
                    look.assert_not_called()

    def test_post_tree_failure_stops_the_phase(self):
        with TemporaryDirectory() as work:
            a = SimpleNamespace(leg='xp-uas', guest='xp', qemu='qemu',
                                layout=None, work=work, port=47000, timeout=10)
            reading = rig.Reading(a)
            Path(reading.dir).mkdir()
            reading.medium = work
            Path(reading.dir, 'serial-boot-check.log').write_text(
                'E0 TREE FAILED\nE0 POWEROFF\n', encoding='ascii')
            with patch.object(reading, 'start', return_value=SimpleNamespace(poll=lambda: 0)), \
                    patch.object(rig.q, 'stop_qemu'):
                with self.assertRaisesRegex(RuntimeError, 'could not read the live device tree'):
                    reading.run_phase('boot-check')

    def test_qmp_refusal_needs_guest_shutdown_and_successful_qemu_exit(self):
        for markers, code, complete in (
            ('E0 END\nE0 POWEROFF\n', 0, True),
            ('E0 END\n', 0, False),
            ('E0 END\nE0 POWEROFF\n', 1, False),
        ):
            with self.subTest(markers=markers, code=code), TemporaryDirectory() as work:
                args = SimpleNamespace(leg='xp-uas', guest='xp', qemu='qemu', layout=None,
                                       work=work, port=47000, timeout=10)
                reading = rig.Reading(args)
                folder = Path(reading.dir)
                folder.mkdir()
                reading.medium = work
                proc = SimpleNamespace(code=None)
                proc.poll = lambda: proc.code

                def finish(timeout):
                    (folder / 'serial-boot-check.log').write_text(markers, encoding='ascii')
                    proc.code = code
                    return code

                proc.wait = finish
                with patch.object(reading, 'start', return_value=proc), \
                        patch.object(rig.e0.screens.Watcher, 'look', side_effect=ConnectionRefusedError), \
                        patch.object(rig.q, 'stop_qemu'):
                    self.assertEqual(reading.run_phase('boot-check'), complete)
                self.assertEqual(reading.qemu_runs[0]['exit_before_cleanup'], code)

    def test_host_ends_only_supported_98_boots_with_completed_polls(self):
        markers = 'E0 EXIT post 0\nE0 END\nE0 POWEROFF\n'
        native = 'E0 EXIT native 0\nE0 NATIVE END\nE0 POWEROFF\n'
        for guest, step, serial, qemu_exit, host_quit, complete in (
            ('98se', 'boot-check', markers, 0, True, True),
            ('98se', 'boot-check', markers, 1, True, False),
            ('98se', 'boot-check', markers.replace('post 0', 'post 1'), 0, False, False),
            ('98se', 'boot-check', markers.replace('E0 END\n', ''), 0, False, False),
            ('98se', 'boot-check', markers.replace('E0 END\n', '') + 'E0 END\n', 0, False, False),
            ('98se', 'native', native, 0, True, True),
            ('98se', 'native', native.replace('native 0', 'native 1'), 0, False, False),
            ('98se', 'bind', 'E0 EXIT bind 0\nE0 BIND END\nE0 POWEROFF\n', 0, False, False),
            ('xp', 'boot-check', markers, 0, False, False),
        ):
            with self.subTest(guest=guest, step=step, serial=serial, qemu_exit=qemu_exit), \
                    TemporaryDirectory() as work:
                leg = '98se-nusb-kept' if step == 'native' else guest + '-uas'
                args = SimpleNamespace(leg=leg,
                                       guest=guest, qemu='qemu', layout=None,
                                       work=work, port=47000, timeout=10)
                reading = rig.Reading(args)
                folder = Path(reading.dir)
                folder.mkdir()
                reading.medium = work
                (folder / ('serial-' + step + '.log')).write_text(serial, encoding='ascii')
                proc = SimpleNamespace(code=None)
                proc.poll = lambda: proc.code

                def quit_qemu(timeout):
                    proc.code = qemu_exit
                    return qemu_exit

                proc.wait = quit_qemu
                with patch.object(reading, 'start', return_value=proc), \
                        patch.object(reading, 'wait_off', return_value=False), \
                        patch.object(reading, 'shot'), patch.object(rig.q, 'qmp') as qmp, \
                        patch.object(rig.q, 'stop_qemu', side_effect=lambda *_: setattr(
                            proc, 'code', 0 if proc.code is None else proc.code)):
                    self.assertEqual(reading.run_phase(step), complete)
                if host_quit:
                    qmp.assert_called_once_with(reading.qmp, 'quit', timeout=5.0)
                else:
                    qmp.assert_not_called()
                self.assertEqual(reading.qemu_runs[0]['host_ended'], complete)
                self.assertIsNone(reading.qemu_runs[0]['exit_before_cleanup'])

    def test_host_quit_failure_leaves_the_98_post_boot_incomplete(self):
        qmp_error = rig.q.QmpError('QMP closed while waiting for quit')
        wait_error = subprocess.TimeoutExpired('qemu', 15)
        for qmp_failure, wait_failure, expected in (
            (qmp_error, None, rig.q.QmpError),
            (None, wait_error, subprocess.TimeoutExpired),
        ):
            with self.subTest(error=expected), TemporaryDirectory() as work:
                args = SimpleNamespace(leg='98se-uas', guest='98se', qemu='qemu',
                                       layout=None, work=work, port=47000, timeout=10)
                reading = rig.Reading(args)
                folder = Path(reading.dir)
                folder.mkdir()
                reading.medium = work
                (folder / 'serial-boot-check.log').write_text(
                    'E0 EXIT post 0\nE0 END\nE0 POWEROFF\n', encoding='ascii')
                proc = SimpleNamespace(code=None, wait=Mock(side_effect=wait_failure))
                proc.poll = lambda: proc.code

                with patch.object(reading, 'start', return_value=proc), \
                        patch.object(reading, 'wait_off', return_value=False), \
                        patch.object(reading, 'shot'), \
                        patch.object(rig.q, 'qmp', side_effect=qmp_failure) as qmp, \
                        patch.object(rig.q, 'stop_qemu', side_effect=lambda *_: setattr(proc, 'code', 0)):
                    with self.assertRaises(expected):
                        reading.run_phase('boot-check')

                qmp.assert_called_once_with(reading.qmp, 'quit', timeout=5.0)
                if qmp_failure is None:
                    proc.wait.assert_called_once_with(timeout=15)
                else:
                    proc.wait.assert_not_called()
                self.assertFalse(reading.qemu_runs[0]['host_ended'])
                self.assertIsNone(reading.qemu_runs[0]['exit_before_cleanup'])
                self.assertEqual(reading.qemu_runs[0]['exit_code'], 0)

    def test_qemu_port_count_can_change_upstream(self):
        a = SimpleNamespace(leg='xp-uas', guest='xp', kind='uas', cdrom=None,
                            qemu='qemu', layout=None, work='work', port=47000)
        reading = rig.Reading(a)
        with patch.object(rig.e0.Reading, 'qemu_args',
                          return_value=['-device', 'qemu-xhci,p3=0,p2=8,id=xh']):
            self.assertIn('qemu-xhci,id=xh,p2=4,p3=4', reading.qemu_args('setup'))

    def test_98_setup_retries_only_shutdown_hang(self):
        for failure in (rig.SETUP_OFF_ERROR, 'poller failed'):
            with self.subTest(failure=failure), TemporaryDirectory() as work:
                a = SimpleNamespace(guest='98se', qemu='qemu', layout=None, work=work, port=47000)
                reading = rig.Reading(a)
                with patch.object(rig.e0.Reading, 'setup_boot', side_effect=[RuntimeError(failure), None]) as setup, \
                        patch.object(reading, 'new_disk') as new_disk:
                    if failure == rig.SETUP_OFF_ERROR:
                        reading.setup_boot()
                        self.assertEqual(setup.call_count, 2)
                        new_disk.assert_called_once_with('disk-setup-retry.qcow2')
                    else:
                        with self.assertRaisesRegex(RuntimeError, failure):
                            reading.setup_boot()
                        self.assertEqual(setup.call_count, 1)
                        new_disk.assert_not_called()
                    self.assertEqual(reading.dir, str(Path(work) / '98se'))


@unittest.skipUnless(shutil.which('cscript'), 'Windows Script Host is required')
class Polls(unittest.TestCase):
    def test_setupapi_sections_match_live_instances(self):
        for encoding, header in (('ascii', '['), ('utf-16', '>>>  [')):
            with self.subTest(encoding=encoding), TemporaryDirectory() as folder:
                work = Path(folder)
                instance = ev.UAS + 'FDUAS01'
                tree = work / 'tree.txt'
                tree.write_text('1 | status=00002002 | problem=28 | ' + instance + ' | fixture\n',
                                encoding='ascii')
                log = work / 'setup.log'
                log.write_text(header + ' first]\n' + instance + '\n#E wanted\n' +
                               header + ' unrelated]\n#E unrelated\n', encoding=encoding)
                result = subprocess.run(['cscript', '//nologo', str(rig.HERE / 'FDREAD.VBS'),
                                         'D', str(tree), 'uas', 'setupapi', str(log)],
                                        capture_output=True, timeout=10, text=True, check=True)
                self.assertEqual(result.stderr, '')
                self.assertIn('Devnode: ' + instance.lower(), result.stdout)
                self.assertIn('#E wanted', result.stdout)
                self.assertNotIn('#E unrelated', result.stdout)

    def probe(self, kind, phase, nodes, nt=True, alias=None, guest='', expected_rows=None):
        with TemporaryDirectory() as folder:
            work = Path(folder)
            (work / 'INF').mkdir()
            native = (rig.HERE / 'FDOWN.INF').read_bytes()
            (work / 'FDOWN.INF').write_bytes(native)
            if alias:
                name, same = alias
                (work / 'INF' / name).write_bytes(native if same else b'different INF')
            tree = []
            registry = []
            for i, (instance, flags, problem, service, inf, port) in enumerate(nodes):
                tree.append('1 | status=%s | problem=%d | %s | fixture' % (flags, problem, instance))
                device = (r'HKLM\SYSTEM\CurrentControlSet\Enum' if nt else r'HKLM\Enum') + '\\' + instance
                driver = (r'HKLM\SYSTEM\CurrentControlSet\Control\Class' if nt else
                          r'HKLM\System\CurrentControlSet\Services\Class') + '\\' + str(i)
                if inf != '-' or not nt:
                    registry += [('"%s\\Driver"' % device, str(i)), ('"%s\\InfPath"' % driver, inf)]
                registry += [('"%s\\Service"' % device, service)] if nt else [
                    ('"%s\\NTMPDriver"' % driver, service), ('"%s\\PortDriver"' % driver, port)]
            (work / 'tree.txt').write_text('\n'.join(tree) + '\n', encoding='ascii')
            # Supply registry snapshots without writing the host registry.
            script = (rig.HERE / 'FDREAD.VBS').read_text(encoding='ascii')
            lookup = '    Select Case LCase(path)\n' + ''.join(
                '        Case %s: v = "%s"\n' % (key.lower(), value) for key, value in registry)
            lookup += '        Case Else: v = "-"\n    End Select'
            script = script.replace('    v = shell.RegRead(path)', lookup)
            script = script.replace('medium = args(0) & ":"', 'medium = args(0)')
            (work / 'FDREAD.VBS').write_text(script, encoding='ascii', newline='\r\n')
            result = subprocess.run(['cscript', '//nologo', str(work / 'FDREAD.VBS'),
                                     folder, str(work / 'tree.txt'), kind, phase,
                                     *([guest] if guest else [])],
                                    env=dict(os.environ, windir=folder,
                                             OS='Windows_NT' if nt else 'Windows_98'),
                                    capture_output=True, timeout=10, text=True)
            self.assertEqual(result.stderr, '')
            if expected_rows is not None:
                self.assertEqual(result.stdout.splitlines(), expected_rows)
            return result.returncode

    def test_nusb_native_poll_reports_registry_rows(self):
        batch = rig.leg_script('98se-nusb-kept', 'native')
        command = next(line for line in batch if line.endswith(r' >C:\E0\FDREG.TXT'))
        kind, phase = 'nusb-kept', 'native-report'
        self.assertEqual(command, r'cscript //nologo %FD%:\FDREAD.VBS %FD% C:\E0\FDPOLL.TXT '
                         f'{kind} {phase}' r' >C:\E0\FDREG.TXT')
        bot = (NUSB_BOT, '19886ACE', 0, 'usbstor.sys', 'usbstor.inf', '-')
        disk = (NUSB_DISK, '18086ACE', 0, '-', 'usbntmap.inf', 'usbmphlp.pdr')
        bot_row = ('node | ' + NUSB_BOT.lower() +
                   ' | status=19886ACE | problem=0 | usbstor.sys | usbstor.inf | -')
        disk_row = ('node | ' + NUSB_DISK.lower() +
                    ' | status=18086ACE | problem=0 | - | usbntmap.inf | usbmphlp.pdr')
        for nodes, rows, code in (([bot, disk], [bot_row, disk_row], 0),
                                  ([bot], [bot_row], 1)):
            with self.subTest(code=code):
                self.assertEqual(self.probe(kind, phase, nodes, nt=False,
                                            expected_rows=[*rows, 'complete']), code)

    def test_native_poll_checks_started_service_and_inf_contents(self):
        for name in ('fdown.inf', 'oem7.inf'):
            for flags, service, same, result in (
                ('0000200A', 'usbstor', True, 0), ('00002002', 'usbstor', True, 1),
                ('0000200A', 'other', True, 1), ('0000200A', 'usbstor', False, 1),
            ):
                with self.subTest(name=name, flags=flags, service=service, same=same):
                    nodes = [(ev.UFI + 'FDUFI01', flags, 0, service, name, '-')]
                    self.assertEqual(self.probe('own', 'native', nodes, alias=(name, same)), result)

    def test_nt_post_poll_checks_controller_and_unbound_or_native_uas(self):
        controller = (PCI, '0000200A', 0, 'rdcuxhci', 'oem1.inf', '-')
        unbound = (ev.NOXPORT + 'FDUAS01', '00002002', 28, '-', '-', '-')
        native = (ev.UAS + 'FDUAS01', '0000200A', 0, 'uaspstor', 'uaspstor.inf', '-')
        self.assertEqual(self.probe('nouas', 'post', [controller, unbound]), 0)
        self.assertEqual(self.probe('nouas', 'post', [unbound]), 1)
        self.assertEqual(self.probe('nouas', 'post', [controller, native]), 1)
        self.assertEqual(self.probe('excluded', 'post', [controller, native]), 0)
        failed = (ev.UAS + 'FDUAS01', '01806400', 10, 'uaspstor', 'uaspstor.inf', '-')
        self.assertEqual(self.probe('excluded', 'post', [controller, failed]), 0)
        self.assertEqual(self.probe('nouas', 'post', [controller, failed]), 1)
        xp = (ev.UAS + 'FDUAS01', '01806400', 1, '-', '-', '-')
        self.assertEqual(self.probe('nouas', 'post', [controller, xp], guest='xp'), 0)
        self.assertEqual(self.probe('nouas', 'post', [controller, xp], guest='7'), 1)

    def test_stock_xp_poll_requires_live_unbound_ufi(self):
        controller = (PCI, '0000200A', 0, 'rdcuxhci', 'oem1.inf', '-')
        unbound = (ev.UFI + 'FDUFI01', '00002002', 28, '-', '-', '-')
        bound = (ev.UFI + 'FDUFI01', '0000200A', 0, 'usbstor', 'oem1.inf', '-')
        self.assertEqual(self.probe('none', 'post', [controller, unbound]), 0)
        self.assertEqual(self.probe('none', 'post', [controller, bound]), 1)
        self.assertEqual(self.probe('none', 'post', [controller]), 1)

    def test_me_poll_requires_started_native_bot_and_uas_bridge(self):
        controller = (PCI, '0000200A', 0, 'rdcuxhci.sys', '-', '-')
        uas = (ev.UAS + 'FDUAS01', '0000200A', 0, 'rdcuas.sys', '-', '-')
        child = (r'rdcuuas\iosdisk\0', '0000200A', 0, '-', '-', 'rdcuasio.pdr')
        bot = (life.ME_NATIVE_BOT, '0000200A', 0, 'usbstor.sys', '-', '-')
        self.assertEqual(self.probe('uas', 'prime', [bot], nt=False), 0)
        self.assertEqual(self.probe('uas', 'prime', [bot[:3] + ('rdcumsc.sys', '-', '-')], nt=False), 1)
        self.assertEqual(self.probe('uas', 'post', [controller, uas, child], nt=False, guest='me'), 0)
        self.assertEqual(self.probe('uas', 'post', [controller, uas], nt=False, guest='me'), 1)

    def test_nusb_poll_requires_started_bot_and_its_disk(self):
        bot = (NUSB_BOT, '19886ACE', 0, 'usbstor.sys', 'usbstor.inf', '-')
        disk = (NUSB_DISK, '18086ACE', 0, '-', 'usbntmap.inf', 'usbmphlp.pdr')
        post = [
            (PCI, '19886ACE', 0, 'rdcuxhci.sys', '-', '-'),
            (ev.UAS + 'FDUAS01', '19886ACE', 0, 'rdcuas.sys', '-', '-'),
            (r'rdcuuas\iosdisk\0', '38086ACE', 0, '-', '-', 'rdcuasio.pdr'),
        ]
        for phase, other in (('native', []), ('post', post)):
            with self.subTest(phase=phase):
                self.assertEqual(self.probe('nusb-kept', phase, [*other, bot, disk], nt=False), 0)
                self.assertEqual(self.probe('nusb-kept', phase, [*other, bot], nt=False), 1)
                self.assertEqual(self.probe('nusb-kept', phase, [*other, disk], nt=False), 1)
                rdc = (*bot[:3], 'rdcumsc.sys', *bot[4:])
                self.assertEqual(self.probe('nusb-kept', phase, [*other, rdc, disk], nt=False), 1)
                wrong_map = (*disk[:4], 'ntmap.inf', disk[5])
                self.assertEqual(self.probe('nusb-kept', phase, [*other, bot, wrong_map], nt=False), 1)

    def test_98_post_poll_requires_all_five_started_nodes(self):
        nodes = [
            (PCI, '0000200A', 0, 'rdcuxhci.sys', '-', '-'),
            (ev.UAS + 'FDUAS01', '0000200A', 0, 'rdcuas.sys', '-', '-'),
            (ev.BOT + 'FDBOT01', '0000200A', 0, 'rdcumsc.sys', '-', '-'),
            (r'rdcuuas\iosdisk\0', '0000200A', 0, '-', '-', 'rdcuasio.pdr'),
            (r'rdcums\gendisk\0', '0000200A', 0, '-', '-', 'rdcumsio.pdr'),
        ]
        self.assertEqual(self.probe('uas', 'post', nodes, nt=False), 0)
        for i, node in enumerate(nodes):
            with self.subTest(instance=node[0]):
                bad = nodes[:]
                bad[i] = (node[0], '00002002', *node[2:])
                self.assertEqual(self.probe('uas', 'post', bad, nt=False), 1)


class LifecycleTests(unittest.TestCase):
    OLD_HASH = 'a' * 64
    NEW_HASH = 'b' * 64
    INF_HASH = 'c' * 64

    def make_reading(self, leg):
        guest, kind = life.LEGS[leg]
        old = guest in life.WIN9X
        negative = kind in ('cat-missing', 'cat-empty')
        snapshots = {}
        blocks = {}
        serial = []
        stock = {('file', r'inbox\usbd.sys'): self.INF_HASH}
        selected = dict(stock)
        selected.update({life.IMAGE: self.OLD_HASH,
                         ('file', r'drivers\rdcuxhci.sys'): self.INF_HASH,
                         ('file', r'tool\class\rdcuas.inf'): self.INF_HASH,
                         ('file', r'tool\class\rdcuas.sys'): self.OLD_HASH,
                         life.SELECTION: '3 s abc %s %s c:\\rdcusb\\class\\rdcuas.inf' %
                                         (self.INF_HASH, self.OLD_HASH)})
        if guest == 'me':
            stock.update(dict.fromkeys(life.ME_NATIVE_STORAGE, self.INF_HASH))
            selected.update(stock)
            selected['file', r'ios\rdcuasio.pdr'] = self.INF_HASH
        if old:
            selected['file', r'published-other\rdcuas.inf'] = self.INF_HASH
            selected['file', r'pnf-other\rdcuas.pnf'] = self.INF_HASH
        if not old:
            selected['file', r'oem\oem3.inf'] = self.INF_HASH
        if kind in ('untick', 'uninstall') and not old:
            selected['file', r'tool\class\rdcuflpn.inf'] = self.INF_HASH
            selected[life.BASIC_SELECTION] = '1:' + self.OLD_HASH
        if old and kind == 'uninstall':
            selected['file', r'tool\class\rdcurtsm\abc\rdcurtsm.inf'] = self.INF_HASH
            selected['file', r'tool\class\rdcurtsm\abc\rdcumsc.sys'] = self.INF_HASH

        def phase(name, decisions, code=3, details=(), uninstall=False):
            plan = [*decisions]
            if uninstall:
                plan.append(life.REMOVE_YES)
            log = ['==== rdcuinst example ====', *plan]
            if not uninstall and not negative:
                log.append('Install - continuing (/yes).')
            blocks[name + '-summary'] = '\n'.join(plan)
            blocks[name + '-log'] = '\n'.join([*log, *details, 'exit ' + str(code)])
            serial.extend(['E0 EXIT %s %s' % (name, code), 'E0 FD %s END' % name])

        def live(label):
            rows = [row(PCI, 'rdcuxhci.sys' if old else 'rdcuxhci'),
                    row(ev.UAS + 'FDUAS01', 'rdcuas.sys' if old else 'rdcuas',
                        'rdcuas.inf')]
            if old:
                rows.append(row(r'rdcuuas\iosdisk\0', '-', port='rdcuasio.pdr'))
            if guest == '98se':
                rows.extend([row(ev.BOT + 'FDBOT01', 'rdcumsc.sys'),
                             row(r'rdcums\gendisk\0', '-', port='rdcumsio.pdr')])
            blocks[label + '-state'] = report({'target-inf-staged': '1'}, *rows)
            blocks[label + '-tree'] = 'guest tree'

        def withdrawn(label, xhci=False):
            controller = 'rdcuxhci.sys' if old else 'rdcuxhci'
            rows = [row(PCI, controller) if xhci else row(PCI, '-', '-', problem=28)]
            if guest == '2000' and xhci:
                rows.append(row(ev.NOXPORT + 'FDUAS01', '-', '-', problem=1))
            if guest == '98se' and xhci:
                rows.extend([row(ev.BOT + 'FDBOT01', 'rdcumsc.sys'),
                             row(r'rdcums\gendisk\0', '-', port='rdcumsio.pdr')])
            facts = {'target-inf-staged': '0'}
            if guest == 'me':
                rows.append(row(life.ME_NATIVE_BOT, 'usbstor.sys'))
                facts.update(dict.fromkeys(('uas-image', 'uas-bridge-image', 'uas-local'), '0'))
            blocks[label + '-state'] = report(facts, *rows)
            blocks[label + '-tree'] = 'guest tree'

        initial = 'resume' if kind == 'recover' else 'seed'
        if guest == 'me':
            snapshots['prime'] = stock
            blocks['prime-state'] = report({'uas-image': '0'}, row(life.ME_NATIVE_BOT, 'usbstor.sys'))
            blocks['prime-tree'] = 'guest tree'
            serial.append('E0 FD prime END')
        if old:
            blocks['bind-poll'] = r'USB\RDCUXHCI_ROOT_HUB\1'
            serial.extend(['E0 BIND END', 'E0 EXIT bind 0'])
        if guest == '764':
            blocks['testsigning'] = 'SystemStartOptions REG_SZ TESTSIGNING'
            serial.append('E0 FD trust END')
        decisions = [life.CAT if negative else life.UAS]
        if kind == 'uninstall' or (kind == 'untick' and not old):
            decisions += ['rdcurtsm: staged for windows to bind' if old else
                          'rdcuflpn.inf: copied only: no passing reading for this system']
        if kind == 'recover':
            phase(initial, decisions, details=('rdcuas: completed.',))
            blocks['resume-log'] = blocks['resume-log'].replace(life.UAS, life.RECOVERY + '\n' + life.UAS)
            blocks['cut-summary'] = life.UAS
            blocks['cut-log'] = life.UAS + '\nInstall - continuing (/yes).'
            serial.append('E0 CUT UAS INTENT')
            snapshots['cut-before'] = stock
            snapshots['resume-before'] = {**stock, life.INTENT: '1:' + self.OLD_HASH}
        else:
            phase(initial, decisions, 1 if negative else 3)
            snapshots['seed-before'] = stock
        snapshots[initial + '-after'] = stock if negative else selected
        serial.append('E0 FD result END')
        snapshots['result'] = stock if negative else selected
        if negative:
            withdrawn('result')
        else:
            live('result')
        if kind in ('untick', 'uninstall', 'update'):
            live('installed')
            snapshots['installed'] = snapshots['change-before'] = selected
        if kind == 'untick':
            if old:
                phase('change', [life.UAS_UNTICK], details=(life.UAS_WITHDRAWN_9X,))
            else:
                phase('change', [life.UAS_UNTICK, 'rdcuflpn: not selected'],
                      details=(life.UAS_REMOVED, life.BASIC_REMOVED))
            snapshots['change-after'] = snapshots['result'] = {
                **stock, ('file', r'drivers\rdcuxhci.sys'): self.INF_HASH}
            withdrawn('result', xhci=True)
        if kind == 'uninstall':
            phase('change', [life.UNINSTALL], uninstall=True)
            snapshots['change-after'] = snapshots['result'] = stock
            withdrawn('result')
        if kind == 'update':
            phase('change', [life.UAS, *([life.RESIDENT] if guest == '98se' else [])],
                  details=('rdcuas: completed.',))
            new = {key: value.replace(self.OLD_HASH, self.NEW_HASH) for key, value in selected.items()}
            snapshots.update({name: new for name in (
                'change-after', 'result', 'repeat-before', 'repeat-after', 'final')})
            phase('repeat', [life.UAS if guest == '98se' else life.UAS_REUSE], 0)
            serial.append('E0 FD final END')
            live('final')
        for label, snap in snapshots.items():
            blocks[label + '-snap'] = '\n'.join(
                ['|'.join((*key, value)) for key, value in snap.items()] + ['complete'])
        return blocks, serial, [self.OLD_HASH, self.NEW_HASH]

    def test_each_leg_requires_its_evidence(self):
        for leg, (guest, kind) in life.LEGS.items():
            with self.subTest(leg=leg):
                blocks, serial, hashes = self.make_reading(leg)
                checks = life.evaluate(leg, blocks, serial, hashes)
                self.assertTrue(all(checks.values()), checks)
                for label in blocks:
                    if label.endswith('-after-snap') or label.endswith('-before-snap') or label in (
                            'result-snap', 'seed-summary', 'change-summary', 'cut-log',
                            'resume-summary', 'repeat-log', 'testsigning', 'bind-poll',
                            'prime-snap', 'prime-state', 'prime-tree', 'result-state',
                            'result-tree', 'installed-state', 'installed-tree',
                            'final-state', 'final-tree'):
                        changed = dict(blocks)
                        del changed[label]
                        self.assertFalse(all(life.evaluate(leg, changed, serial, hashes).values()), label)
                if kind == 'update':
                    wrong_image = blocks['result-snap'].replace(self.NEW_HASH, self.OLD_HASH)
                    self.assertFalse(all(life.evaluate(leg, {**blocks, 'result-snap': wrong_image},
                                                       serial, hashes).values()))
                    blocks['repeat-log'] = blocks['repeat-log'].replace('exit 0', 'rdcuas: completed.\nexit 0')
                elif kind == 'recover':
                    blocks['resume-before-snap'] = blocks['cut-before-snap']
                elif kind.startswith('cat-') and kind != 'cat-present':
                    blocks['result-snap'] = r'file|drivers\rdcuas.sys|' + self.NEW_HASH + '\ncomplete'
                else:
                    blocks['result-snap'] += '\ntruncated'
                self.assertFalse(all(life.evaluate(leg, blocks, serial, hashes).values()))

    def test_9x_withdrawal_requires_a_matching_inf_and_removes_its_pnf(self):
        leg = '98se-untick'
        blocks, serial, hashes = self.make_reading(leg)
        checks = life.evaluate(leg, blocks, serial, hashes)
        self.assertTrue(all(checks.values()), checks)

        for bad_before in (
                '\n'.join(line for line in blocks['change-before-snap'].splitlines()
                          if r'published-other\rdcuas.inf|' not in line),
                blocks['change-before-snap'].replace(
                    r'published-other\rdcuas.inf|' + self.INF_HASH,
                    r'published-other\rdcuas.inf|' + self.NEW_HASH)):
            changed = {**blocks, 'change-before-snap': bad_before}
            self.assertFalse(all(life.evaluate(leg, changed, serial, hashes).values()))
        for name in (r'published-other\rdcuas.inf', r'pnf-other\rdcuas.pnf'):
            with self.subTest(name=name):
                left = {**blocks, 'result-snap': 'file|' + name + '|' + self.INF_HASH +
                        '\n' + blocks['result-snap']}
                self.assertFalse(all(life.evaluate(leg, left, serial, hashes).values()))

        left = {**blocks, 'result-snap':
                r'key|system\currentcontrolset\services\rdcuas|present' +
                '\n' + blocks['result-snap']}
        self.assertFalse(all(life.evaluate(leg, left, serial, hashes).values()))

    def test_me_recovery_records_reads_of_both_open_cut_inputs(self):
        leg = 'me-recover'
        blocks, serial, hashes = self.make_reading(leg)
        check = 'Me cut log and Summary read while Setup was suspended'
        self.assertTrue(life.evaluate(leg, blocks, serial, hashes).get(check))
        for label in ('cut-log', 'cut-summary'):
            with self.subTest(label=label):
                incomplete = {**blocks, label: ' \n'}
                self.assertIs(life.evaluate(leg, incomplete, serial, hashes).get(check), False)

    def test_protocol_rejects_crossed_duplicate_and_unclosed_blocks(self):
        from lifecycle_eval import protocol_blocks

        one = 'E0 LOG-BEGIN check\r\nanswer\r\nE0 LOG-END check\r\n'
        self.assertEqual(protocol_blocks([one]), {'check': 'answer'})
        self.assertEqual(protocol_blocks([one, one]), {})
        self.assertEqual(protocol_blocks([one.replace('END check', 'END other')]), {})
        self.assertEqual(protocol_blocks([one.split('E0 LOG-END')[0]]), {})

    def test_withdrawal_retention_requires_matching_oem_and_reason(self):
        leg = 'xp-untick'
        blocks, serial, hashes = self.make_reading(leg)
        blocks['result-snap'] = '\n'.join(line for line in blocks['installed-snap'].splitlines()
                                          if 'rdcuflpn' not in line)
        log = blocks['change-log']
        completion = FN_RESULT_FORMAT % ('rdcuas', 'kept', FN_RECOVERY_SUFFIX)

        def verdict(oem, result=completion):
            # Console out() wraps before the log adds a timestamp to each line.
            wrapped = textwrap.wrap(oem.lstrip(), width=79, initial_indent='  ',
                                    subsequent_indent='    ', break_on_hyphens=False)
            lines = log.splitlines()
            index = lines.index('rdcuas: removed.')
            lines[index:index + 1] = [*wrapped, result]
            stamped = '\r\n'.join('[12:34:56.789] ' + line for line in lines)
            return life.evaluate(leg, {**blocks, 'change-log': stamped}, serial, hashes)

        self.assertTrue(all(verdict(life.UAS_PRESENT).values()))
        refusal = ("oem3.inf could not be removed from the driver store "
                   "(error 3758096957): rdcuas.inf's folder is kept.")
        self.assertTrue(all(verdict(refusal).values()))
        self.assertFalse(all(verdict(refusal.replace('oem3.inf', 'oem13.inf')).values()))

        for reason in OEM_KEEP_REASONS:
            with self.subTest(reason=reason):
                kept = OEM_KEEP_FORMAT % ('oem3.inf', reason, 'rdcuas.inf')
                self.assertGreater(len(kept), 79)
                checks = verdict(kept)
                self.assertTrue(all(checks.values()), checks)
                for wrong in (kept.replace('oem3.inf', 'oem13.inf'),
                              kept.replace('rdcuas.inf', 'other.inf'),
                              kept.replace(reason, 'was kept'), kept.split(', with')[0]):
                    self.assertFalse(all(verdict(wrong).values()), wrong)
                for wrong in ('rdcuas: kept.', 'rdcuas: kept: recovery remains.',
                              'rdcuas: kept: its image could not be replaced.'):
                    self.assertFalse(all(verdict(kept, wrong).values()), wrong)

    def test_basic_withdrawal_requires_prior_selection(self):
        leg = 'xp-untick'
        blocks, serial, hashes = self.make_reading(leg)
        for label in ('installed-snap', 'change-before-snap'):
            with self.subTest(label=label):
                missing = {**blocks, label: '\n'.join(
                    line for line in blocks[label].splitlines()
                    if not line.startswith('|'.join(life.BASIC_SELECTION) + '|'))}
                self.assertFalse(all(life.evaluate(leg, missing, serial, hashes).values()))

    def test_uninstall_allows_only_empty_rdc_containers(self):
        for leg in ('xp-uninstall', '98se-uninstall', 'me-uninstall', '2000-uninstall'):
            blocks, serial, hashes = self.make_reading(leg)
            stock = blocks['result-snap']
            keys = 'key|software\\rdcusb|present\nkey|software\\rdcusb\\class|present\n'
            blocks['result-snap'] = keys + stock
            with self.subTest(leg=leg):
                self.assertTrue(all(life.evaluate(leg, blocks, serial, hashes).values()))
                for leftover in (
                    r'reg|software\rdcusb\dir|1:' + self.OLD_HASH,
                    r'reg|software\rdcusb\class\|1:' + self.OLD_HASH,
                    r'key|software\rdcusb\class\drivers|present',
                    r'file|tool\class\rdcuflpn.inf|' + self.INF_HASH,
                    r'file|oem\oem3.inf|' + self.INF_HASH,
                    r'key|system\currentcontrolset\services\rdcuas|present',
                ):
                    bad = {**blocks, 'result-snap': leftover + '\n' + blocks['result-snap']}
                    self.assertFalse(all(life.evaluate(leg, bad, serial, hashes).values()), leftover)

    def test_9x_uninstall_checks_stock_pnfs(self):
        leg = '98se-uninstall'
        blocks, serial, hashes = self.make_reading(leg)
        for directory in ('pnf-root', 'pnf-other'):
            with self.subTest(directory=directory):
                row = 'file|' + directory + '\\stock.pnf|' + self.INF_HASH + '\n'
                stock = {key: row + value if key.endswith('-snap') else value
                         for key, value in blocks.items()}
                self.assertTrue(all(life.evaluate(leg, stock, serial, hashes).values()))
                results = {
                    'missing': blocks['result-snap'],
                    'changed': stock['result-snap'].replace(row, row.replace(
                        self.INF_HASH, self.OLD_HASH)),
                    'extra': row.replace('stock.pnf', 'extra.pnf') + stock['result-snap'],
                }
                for change, result in results.items():
                    with self.subTest(change=change):
                        bad = {**stock, 'result-snap': result}
                        self.assertFalse(all(life.evaluate(leg, bad, serial, hashes).values()))

        matched = 'file|pnf-other\\rdcuas.pnf|' + self.OLD_HASH + '\n'
        stock = {**blocks, 'seed-before-snap': matched + blocks['seed-before-snap']}
        self.assertTrue(all(life.evaluate(leg, stock, serial, hashes).values()))

    def test_windows_supplied_usbd_survives_withdrawal(self):
        native_digests = {
            '98se': '0118db141d3fd7a51c72ab71d575939794fe5985caf76d7570a352c00af6f56a',
            'xp': 'efca2cfffb8467bac63f5174f125feeffa1f29491285c5bf99b3a2b2a6a25934',
            '2000': '45ee7c3d552e31bd21512e7c1d0190512492a8adc9ee67b4a84d4a5d8eeb8927',
        }
        for leg in ('xp-untick', 'xp-uninstall', '98se-uninstall', '2000-untick', '2000-uninstall'):
            with self.subTest(leg=leg):
                blocks, serial, hashes = self.make_reading(leg)
                guest, _ = life.LEGS[leg]
                old = guest == '98se'
                digest = native_digests[guest]
                native = 'file|inbox\\usbd.sys|'
                for name, content in list(blocks.items()):
                    if not name.endswith('-snap'):
                        continue
                    lines = [line for line in content.splitlines() if not line.startswith(native)]
                    lines.insert(0, 'file|inbox-inf\\usb.inf|' + self.INF_HASH)
                    if name != 'seed-before-snap' and not (old and name == 'seed-after-snap'):
                        lines.insert(0, native + digest)
                    blocks[name] = '\n'.join(lines)
                checks = life.evaluate(leg, blocks, serial, hashes)
                self.assertTrue(all(checks.values()), checks)
                for name in ('change-before-snap', 'change-after-snap', 'result-snap'):
                    for replacement in ('', native + self.NEW_HASH + '\n'):
                        bad = {**blocks, name: blocks[name].replace(native + digest + '\n', replacement)}
                        self.assertFalse(all(life.evaluate(leg, bad, serial, hashes).values()), name)
                bad = {**blocks, 'result-snap': 'file|inbox\\usbhub.sys|' + self.INF_HASH + '\n' +
                       blocks['result-snap']}
                self.assertFalse(all(life.evaluate(leg, bad, serial, hashes).values()))

    def test_repeat_distinguishes_reuse_from_new_staging_and_copies(self):
        blocks, serial, hashes = self.make_reading('xp-update')
        attempt = r'Stage attempt: "C:\WINDOWS\RDCUSB\25BD7AC1\rdcuas.inf" from "C:\WINDOWS\RDCUSB\25BD7AC1"'
        reused = 'rdcuas.inf is already staged, as oem3.inf.'
        check = 'identical repeat exits cleanly without reinstalling UAS'
        for lines, expected in (
            ([attempt, reused], True),
            ([attempt], False),
            ([attempt, reused.replace('oem3', 'oem13')], False),
            ([attempt, reused, r'Copied rdcuas.sys to C:\RDCUSB\CLASS.'], False),
            ([attempt, reused, r'Staged rdcuas.inf as C:\WINDOWS\INF\oem4.inf.'], False),
        ):
            with self.subTest(lines=lines):
                log = blocks['repeat-log'].replace('exit 0', '\n'.join([*lines, 'exit 0']))
                self.assertEqual(life.evaluate('xp-update', {**blocks, 'repeat-log': log},
                                               serial, hashes)[check], expected)

    def make_98se_repeat(self):
        blocks, serial, hashes = self.make_reading('98se-update')
        # Excerpt from the Windows 98 SE owned-update repeat log.
        blocks['repeat-log'] = '\n'.join((
            '==== rdcuinst example ====',
            r'[07:28:58.310] WININIT.INI: C:\WINDOWS\SYSTEM32\DRIVERS\rdcuas.sys has no pending replacement',
            '[07:28:58.590]   rdcuas: copied, staged and bound',
            '[07:29:00.180] and DevicePath now - continuing (/yes).',
            r'[07:29:04.520] WININIT.INI: C:\WINDOWS\SYSTEM32\DRIVERS\rdcuas.sys has no pending replacement',
            r"[07:29:04.520] placed9x: C:\WINDOWS\SYSTEM32\DRIVERS\rdcuas.sys is the package's",
            '[07:29:26.330] No changes were made.',
            '[07:29:26.330] exit 0',
        ))
        return blocks, serial, hashes

    def test_98se_repeat_accepts_negative_wininit_diagnostics(self):
        blocks, serial, hashes = self.make_98se_repeat()
        checks = life.evaluate('98se-update', blocks, serial, hashes)
        self.assertTrue(all(checks.values()), checks)

    def test_98se_repeat_rejects_replacement_and_copy_actions(self):
        blocks, serial, hashes = self.make_98se_repeat()
        check = 'identical repeat exits cleanly without reinstalling UAS'
        for action in (
            r"WININIT.INI: C:\WINDOWS\SYSTEM32\DRIVERS\rdcuas.sys is replaced by this package's at the next start",
            r'Copied rdcuas.sys to C:\RDCUSB\CLASS.',
            'rdcuas.sys: replaced, loaded at next start.',
            'rdcuas: completed.',
            r'WININIT.INI: C:\WINDOWS\SYSTEM32\DRIVERS\rdcuas.sys has no pending replacement; copied rdcuas.sys',
            r'Other: WININIT.INI: C:\WINDOWS\SYSTEM32\DRIVERS\rdcuas.sys has no pending replacement',
        ):
            with self.subTest(action=action):
                log = blocks['repeat-log'].replace('[07:29:26.330] exit 0',
                                                   action + '\n[07:29:26.330] exit 0')
                self.assertFalse(life.evaluate('98se-update', {**blocks, 'repeat-log': log},
                                               serial, hashes)[check])

    def test_nt_batch_uses_shared_exit_marker_and_reports_cut_failure(self):
        # CMD treats the digit adjacent to >COM1 as a file descriptor.
        for step in ('seed', 'change', 'repeat', 'resume'):
            lines = lifecycle.lifecycle_script('xp', 'update', step)
            install = next(i for i, line in enumerate(lines) if ' /log ' in line)
            self.assertEqual(lines[install + 1], r'call %FD%:\E0EXIT.BAT ' + step)
        lines = lifecycle.lifecycle_script('xp', 'recover', 'cut')
        self.assertLess(lines.index('echo E0 WANT quiet>COM1'),
                        next(i for i, line in enumerate(lines) if 'FDSNAP.EXE cut' in line))
        self.assertIn(r'call %FD%:\E0SEND.BAT cut-error C:\E0\FDCUT.ERR', lines)

    def test_nt_exit_needs_a_complete_unambiguous_serial_record(self):
        for code in ('0', '1', '3', '4'):
            log = ['==== rdcuinst example ====', 'exit ' + code]
            end = 'E0 FD seed END'
            marker = 'E0 EXIT seed ' + code
            self.assertTrue(life.status([marker + ' ', end], 'seed', log, (code,)))
            for serial in ([end], ['E0 EXIT seed ', end], ['E0 EXIT seed 5', end],
                           [marker, marker, end], [marker, 'E0 EXIT seed', end],
                           ['E0 EXIT seed interrupted ' + code, end]):
                self.assertFalse(life.status(serial, 'seed', log, (code,)), serial)

    def test_generated_commands_are_unattended_and_use_the_right_payload(self):
        for leg, (guest, kind) in life.LEGS.items():
            with self.subTest(leg=leg):
                step = 'cut' if kind == 'recover' else 'change' if kind in (
                    'untick', 'update', 'uninstall') else 'seed'
                script = '\n'.join(lifecycle.lifecycle_script(guest, kind, step))
                self.assertIn('/yes /nopause', script)
                if kind == 'update':
                    self.assertIn(r'NEW\TOOLS\RDCUINST\RDCUINST.EXE', script)
                if kind == 'untick':
                    self.assertIn('/nouas', script)
                    self.assertEqual('/nodrv:rdcuflpn' in script, guest not in life.WIN9X)
                    if guest in life.WIN9X:
                        self.assertNotIn('/nodrv:', script)
                if kind == 'uninstall':
                    self.assertIn('/uninstall', script)
                    self.assertNotIn('/notray', script)
                if kind == 'recover':
                    self.assertIn('FDSNAP.EXE cut', script)
                    self.assertEqual('cut-batch' in script, guest == 'me')
                if kind.startswith('cat-'):
                    self.assertIn('RDCUIN64.EXE', script)


    def test_98se_commands_fit_command_com(self):
        for kind, extra in (('update', ('repeat', 'final')), ('uninstall', ()), ('untick', ())):
            for step in ('seed', 'bind', 'installed', 'change', 'result', *extra):
                with self.subTest(kind=kind, step=step):
                    for line in lifecycle.lifecycle_script('98se', kind, step):
                        self.assertLess(len(line.replace('%XN%', 'x' * 44)), 127, line)

    def test_me_uses_command_com_and_primes_before_any_installer_run(self):
        for operation in ('update', 'untick', 'uninstall', 'recover'):
            with self.subTest(operation=operation):
                steps = lifecycle.lifecycle_steps('me', operation)
                self.assertEqual(steps[0], 'prime')
                self.assertLess(steps.index('bind'), steps.index('result'))
                for step in steps:
                    lines = lifecycle.lifecycle_script('me', operation, step)
                    self.assertIn('rundll32.exe shell32.dll,SHExitWindowsEx 5', lines)
                    for line in lines:
                        self.assertNotIn('2>', line)
                        self.assertLess(len(line.replace('%XN%', 'x' * 44)), 127, line)

    def test_2000_uses_wmi_shutdown_and_never_enters_9x_phases(self):
        for operation in ('update', 'untick', 'uninstall', 'recover'):
            with self.subTest(operation=operation):
                steps = lifecycle.lifecycle_steps('2000', operation)
                self.assertFalse({'bind', 'prime'} & set(steps))
                for step in steps:
                    lines = lifecycle.lifecycle_script('2000', operation, step)
                    self.assertIn(r'cscript //nologo C:\E0\E0OFF.VBS', lines)
                    self.assertFalse(any('shutdown -s' in line for line in lines))

    def test_me_untick_rejects_a_stale_bridge_or_incomplete_withdrawal(self):
        blocks, serial, hashes = self.make_reading('me-untick')
        for key, content in (
            ('change-log', blocks['change-log'].replace(life.UAS_WITHDRAWN_9X + '\n', '')),
            ('change-log', blocks['change-log'].replace('Install - continuing (/yes).\n' +
                                                       life.UAS_WITHDRAWN_9X,
                                                       life.UAS_WITHDRAWN_9X + '\nInstall - continuing (/yes).')),
            ('change-summary', life.UAS_WITHDRAWN_9X),
            ('result-state', blocks['result-state'].replace('uas-bridge-image=0', 'uas-bridge-image=1')),
            ('result-snap', 'file|ios\\rdcuasio.pdr|' + self.INF_HASH + '\n' + blocks['result-snap']),
            ('result-state', blocks['result-state'].replace('usbstor.sys', '-')),
        ):
            with self.subTest(key=key, content=content):
                self.assertFalse(all(life.evaluate('me-untick', {**blocks, key: content},
                                                   serial, hashes).values()))

    def test_me_repeat_reads_reuse_and_rejects_a_new_install(self):
        blocks, serial, hashes = self.make_reading('me-update')
        check = 'identical repeat exits cleanly without reinstalling UAS'
        # Me repeat in the guest reading round 10c emulator evidence.
        log = '\n'.join((
            '==== RDCUINST repeat ====',
            'rdcuasio.pdr copied to SYSTEM\\IOSUBSYS, rdcuasio.inf to the INF folder',
            '  rdcuas: reuse current selection',
            'All devices are up to date and no setting changes. Check the copied drivers',
            'and DevicePath now - continuing (/yes).',
            r"WININIT.INI: C:\WINDOWS\SYSTEM32\DRIVERS\rdcuas.sys has no pending replacement",
            r"placed9x: C:\WINDOWS\SYSTEM32\DRIVERS\rdcuas.sys is the package's",
            r"UAS bridge: C:\WINDOWS\SYSTEM\IOSUBSYS\rdcuasio.pdr is the package's",
            'exit 0'))
        blocks['repeat-log'] = log
        self.assertTrue(life.evaluate('me-update', blocks, serial, hashes)[check])
        for changes in (
            {'repeat-log': log.replace(life.UAS_REUSE, life.UAS), 'repeat-summary': life.UAS},
            {'repeat-log': log.replace('exit 0', life.UAS_COMPLETED + '\nexit 0')},
            {'repeat-log': log.replace('exit 0', 'rdcuas.sys: replaced.\nexit 0')},
        ):
            with self.subTest(changes=changes):
                self.assertFalse(life.evaluate('me-update', {**blocks, **changes},
                                               serial, hashes)[check])

    def test_2000_uninstall_permits_only_a_reported_unchanged_uas_oem(self):
        leg = '2000-uninstall'
        blocks, serial, hashes = self.make_reading(leg)
        result = blocks['result-snap']
        oem = r'file|oem\oem3.inf|' + self.INF_HASH + '\n'
        report = ("  oem3.inf could not be removed from the driver store (error 0): rdcuas.inf's folder\n"
                  "  is kept.\n")
        log = blocks['change-log'].replace('exit 3', report + 'exit 3')
        blocks.update({'result-snap': oem + result, 'change-log': log})
        self.assertTrue(all(life.evaluate(leg, blocks, serial, hashes).values()))
        for bad in (
            {**blocks, 'change-log': log.replace('oem3.inf', 'oem13.inf')},
            {**blocks, 'result-snap': oem.replace(self.INF_HASH, self.NEW_HASH) + result},
            {**blocks, 'result-snap': r'file|tool\class\rdcuas.inf|' + self.INF_HASH + '\n' + oem + result},
            {**blocks, 'result-snap': r'file|oem\oem4.inf|' + self.INF_HASH + '\n' + oem + result},
            {**blocks, 'result-state': blocks['result-state'].replace(' | - | - | -', ' | rdcuas | - | -')},
        ):
            self.assertFalse(all(life.evaluate(leg, bad, serial, hashes).values()), bad)

    def test_fixture_attaches_only_on_read_boots(self):
        reading = lifecycle.Lifecycle.__new__(lifecycle.Lifecycle)
        reading.a = SimpleNamespace(leg='98se-update')
        for tag in ('installed', 'result', 'final', 'installed-retry', 'result-retry-2'):
            self.assertTrue(reading.fixture_boot(tag), tag)
        for tag in ('setup', 'trust', 'prime', 'bind', 'bind-retry', 'seed', 'change', 'repeat',
                    'cut', 'resume'):
            self.assertFalse(reading.fixture_boot(tag), tag)

    def test_9x_untick_detaches_only_the_uas_fixture(self):
        reading = lifecycle.Lifecycle.__new__(lifecycle.Lifecycle)
        reading.a = SimpleNamespace(leg='98se-untick', guest='98se')
        self.assertTrue(reading.fixture_boot('change'))
        prefix = ['-device', 'qemu-xhci,id=xh', '-device', 'usb-storage,id=fdbotusb']
        args = prefix + ['-device', 'usb-uas,id=fduas,bus=xh.0',
                         '-device', 'scsi-hd,bus=fduas.0,drive=fddisk']
        with patch.object(rig.Reading, 'qemu_args', side_effect=lambda *_: list(args)):
            for tag in ('change', 'installed', 'result-retry'):
                with self.subTest(tag=tag):
                    self.assertEqual(reading.qemu_args(tag), args if tag == 'installed' else prefix)

    def test_windows_7_boot_menu_loop(self):
        reading = lifecycle.Lifecycle.__new__(lifecycle.Lifecycle)
        reading.qmp = 5900
        for guest, polls, calls in (('xp64', [], 0), ('764', [None, 0], 1),
                                    ('764', [None] * 6, 6)):
            with self.subTest(guest=guest, polls=polls):
                reading.a = SimpleNamespace(guest=guest)
                proc = Mock()
                proc.poll.side_effect = polls
                with patch.object(rig.Reading, 'start', return_value=proc), \
                        patch.object(reading, 'boot_menu') as boot_menu, \
                        patch.object(rig.time, 'sleep'):
                    self.assertIs(reading.start('seed'), proc)
                    self.assertEqual(boot_menu.call_count, calls)
        proc.poll.side_effect = None
        proc.poll.return_value = None
        with patch.object(rig.Reading, 'start', return_value=proc), \
                patch.object(reading, 'boot_menu', side_effect=OSError('menu failed')), \
                patch.object(rig.time, 'sleep'), patch.object(rig.q, 'stop_qemu') as stop:
            with self.assertRaisesRegex(OSError, 'menu failed'):
                reading.start('seed')
            stop.assert_called_once_with(proc, reading.qmp)

    def test_cut_requires_single_serial_marker_and_zero_qemu_exit(self):
        marker = 'E0 CUT UAS INTENT'
        for lines, exit_code, should_quit, expected in (
            ([marker], 0, True, 'complete'),
            ([marker], 1, True, 'incomplete'),
            ([marker, marker], 0, False, 'incomplete'),
            (['E0 CUT ERROR CreateProcess: 2', marker], 0, False, 'incomplete'),
            ([marker, 'E0 FD FAILED'], 0, False, 'incomplete'),
            ([marker, 'E0 POWEROFF'], 0, False, 'incomplete'),
            (['E0 LOG-BEGIN cut-before-snap', 'complete', 'E0 LOG-END cut-before-snap',
              'E0 FD FAILED', 'E0 POWEROFF'], 0, False, 'incomplete'),
        ):
            with self.subTest(lines=lines, exit_code=exit_code), TemporaryDirectory() as work:
                a = SimpleNamespace(leg='xp-recover', guest='xp', operation='recover', qemu='qemu',
                                    layout=None, work=work, port=47000)
                reading = lifecycle.Lifecycle(a)
                Path(reading.dir).mkdir()
                reading.medium = work
                serial = Path(reading.dir, 'serial-cut.log')
                serial.write_text('\n'.join(lines) + '\n', encoding='ascii')
                proc = Mock()
                proc.poll.return_value = exit_code
                proc.poll.side_effect = lambda: next(polls, exit_code)
                polls = iter([None])
                proc.wait.return_value = exit_code
                with patch.object(reading, 'start', return_value=proc), \
                        patch.object(reading, 'wait_off', return_value=True), \
                        patch.object(rig.e0.screens, 'Watcher'), \
                        patch.object(rig.q, 'qmp') as qmp, patch.object(rig.q, 'stop_qemu'), \
                        patch.object(rig.time, 'sleep'), patch.object(reading, 'note'):
                    self.assertEqual(reading.phase('cut', 'cut', rig.time.monotonic() + 10), expected)
                    if should_quit:
                        qmp.assert_called_once_with(reading.qmp, 'quit', timeout=5.0)
                    else:
                        qmp.assert_not_called()

    def test_me_resume_restarts_once_on_the_interrupted_overlay(self):
        markers = 'E0 BOOT 9x\nE0 EXIT resume 3\nE0 FD resume END\nE0 POWEROFF\n'
        for dialog, code, late, repeat, retried, complete in (
            ('restart', 0, False, False, True, True),
            ('restart', 1, False, False, False, False),
            ('restart', 0, True, False, False, False),
            ('restart', 0, False, True, True, False),
            ('box', 0, False, False, False, False),
        ):
            with self.subTest(dialog=dialog, code=code, late=late, repeat=repeat), \
                    TemporaryDirectory() as work:
                a = SimpleNamespace(leg='me-recover', guest='me', operation='recover',
                                    qemu='qemu', layout=None, work=work, port=47000, timeout=30)
                reading = lifecycle.Lifecycle(a)
                Path(reading.dir).mkdir()
                reading.medium, reading.disk = work, 'interrupted.qcow2'
                starts, keys = [], []
                proc = Mock()
                proc.poll.return_value = None
                clock = 0

                def sleep(delay):
                    nonlocal clock
                    clock += delay

                def serial(tag):
                    return Path(reading.dir, 'serial-' + tag + '.log')

                def start(tag):
                    starts.append((tag, reading.disk))
                    reading.boots.append(tag)
                    if tag == 'resume-retry' and not repeat:
                        serial(tag).write_text(markers, encoding='ascii')
                        proc.poll.return_value = 0
                    else:
                        proc.poll.return_value = None
                    return proc

                def classify(screen, recognize_restart=False, **kwargs):
                    return 'restart' if dialog == 'restart' and recognize_restart else 'box'

                def send(port, key, layout=None):
                    keys.append(key)
                    if late:
                        serial(starts[-1][0]).write_text('E0 BOOT 9x\n', encoding='ascii')
                    proc.poll.return_value = code

                screen = Mock()
                screens = rig.e0.screens
                with patch.object(reading, 'start', side_effect=start), \
                        patch.object(screens, 'dialog98', side_effect=classify), \
                        patch.object(screens, 'blue_message', return_value=False), \
                        patch.object(rig.q, 'grab', return_value=screen), \
                        patch.object(rig.q, 'write_png'), \
                        patch.object(rig.q, 'send_chord', side_effect=send), \
                        patch.object(rig.q, 'stop_qemu'), \
                        patch.object(rig.time, 'monotonic', side_effect=lambda: clock), \
                        patch.object(rig.time, 'sleep', side_effect=sleep):
                    self.assertEqual(reading.run_phase('resume'), complete)
                self.assertEqual(starts, [(tag, 'interrupted.qcow2') for tag in
                                          (['resume', 'resume-retry'] if retried else ['resume'])])
                self.assertEqual(keys, ['esc'] if dialog == 'box' else ['ret'] * (1 + repeat))
                self.assertEqual(reading.restarts, ['resume'] if retried else [])
                self.assertEqual(reading.all_lines(),
                                 markers.splitlines() if complete else ['E0 BOOT 9x'] if late else [])
                self.assertFalse(reading.fixture_boot('resume-retry'))

    def test_other_lifecycle_initial_phases_escape_restart_question(self):
        for guest, operation, step in (('me', 'update', 'seed'), ('me', 'recover', 'cut'),
                                       ('98se', 'recover', 'resume')):
            with self.subTest(guest=guest, step=step), TemporaryDirectory() as work:
                a = SimpleNamespace(leg=guest + '-' + operation, guest=guest, operation=operation,
                                    qemu='qemu', layout=None, work=work, port=47000, timeout=10)
                reading = lifecycle.Lifecycle(a)
                Path(reading.dir).mkdir()
                reading.medium = work
                proc = Mock()
                proc.poll.side_effect = [None]
                watcher = Mock()
                watcher.restart_requested = False

                def escape(*args, **kwargs):
                    proc.poll.side_effect = None
                    proc.poll.return_value = 0

                watcher.escape98.side_effect = escape
                with patch.object(reading, 'start', return_value=proc), \
                        patch.object(rig, 'Wizard98', return_value=watcher), \
                        patch.object(rig.q, 'stop_qemu'), patch.object(rig.time, 'sleep'):
                    self.assertEqual(reading.phase(step, step, rig.time.monotonic() + 10),
                                     'incomplete')
                watcher.escape98.assert_called_once_with()
                watcher.look.assert_not_called()

    def test_me_round10_cut_timeout_preserves_screen_and_serial(self):
        # Round 10 stopped after the complete cut-before snapshot.
        trail = ['E0 BOOT 9x', 'E0 WANT quiet', 'E0 LOG-BEGIN cut-before-snap',
                 'complete', '', 'E0 LOG-END cut-before-snap']
        with TemporaryDirectory() as work:
            a = SimpleNamespace(leg='me-recover', guest='me', operation='recover',
                                qemu='qemu', layout=None, work=work, port=47000)
            reading = lifecycle.Lifecycle(a)
            Path(reading.dir).mkdir()
            reading.medium = work
            serial = Path(reading.dir, 'serial-cut.log')
            serial.write_text('\n'.join(trail) + '\n', encoding='ascii')
            proc = Mock()
            proc.poll.return_value = None
            with patch.object(reading, 'start', return_value=proc), \
                    patch.object(rig, 'Wizard98'), patch.object(rig.q, 'stop_qemu'), \
                    patch.object(reading, 'shot') as shot, patch.object(reading, 'note') as note:
                self.assertEqual(reading.phase('cut', 'cut', rig.time.monotonic() - 1),
                                 'cut-timeout')
            shot.assert_called_once_with('cut-end')
            self.assertIn('E0 LOG-END cut-before-snap', str(note.call_args_list))
            self.assertEqual(serial.read_text('ascii').splitlines(), trail)

    def test_me_legacy_com1_entry_failure_requests_a_retry(self):
        trail = ('E0 CUT launch\nE0 LOG-BEGIN cut-error\nCOM1: 5\n\n'
                 'E0 LOG-END cut-error\nE0 FD FAILED\nE0 POWEROFF\n')
        with TemporaryDirectory() as work:
            a = SimpleNamespace(leg='me-recover', guest='me', operation='recover',
                                qemu='qemu', layout=None, work=work, port=47000, timeout=10)
            reading = lifecycle.Lifecycle(a)
            Path(reading.dir).mkdir()
            serial = Path(reading.dir, 'serial-cut.log')
            with patch.object(reading, 'phase', return_value='incomplete'):
                for code in (5, 32):
                    with self.subTest(code=code):
                        serial.write_text(trail.replace('COM1: 5', 'COM1: %d' % code),
                                          encoding='ascii')
                        with self.assertRaisesRegex(
                                lifecycle.RetryableCut, r'COM1 at entry \(error %d\)$' % code):
                            reading.run_phase('cut')
                for failure in (
                    trail.replace('COM1: 5', 'CreateProcess: 5'),
                    trail.replace('COM1: 5', 'COM1: 2'),
                    trail.replace('E0 CUT launch', 'E0 CUT launch\nE0 CUT helper entry'),
                    trail.replace('E0 LOG-END cut-error\n', ''),
                ):
                    serial.write_text(failure, encoding='ascii')
                    self.assertFalse(reading.run_phase('cut'))

    def test_2000_round10_seed_runs_installed_only_after_a_valid_seed(self):
        # Round 10 untick had identical snapshots and this complete refusal.
        refusal = ('==== RDCUINST seed ====\n'
                   'Windows changed the devices while Setup waited, so the plan shown is out\n'
                   'of date. Run INSTALL.BAT again to see the new plan.\n'
                   'No changes were made.\nexit 4')
        snap = 'file|inbox-inf\\usb.inf|' + 'a' * 64 + '\ncomplete'
        digest = 'b' * 64
        inf_hash = 'c' * 64
        staged = '\n'.join([
            snap.splitlines()[0],
            'file|drivers\\rdcuxhci.sys|' + 'd' * 64,
            'file|tool\\CLASS\\rdcuas.inf|' + inf_hash,
            'file|tool\\CLASS\\rdcuas.sys|' + digest,
            'selection|rdcuas|3 S CCCCCCCC %s %s C:\\RDCUSB\\CLASS\\rdcuas.inf' % (inf_hash, digest),
            'complete',
        ])
        for first, second, accepted, retried in (
            ('stale', 'valid', True, True),
            ('stale', 'stale', False, True),
            ('generic-4', 'valid', False, False),
            ('changed', 'valid', False, False),
            ('no-gate', 'valid', False, False),
            ('wrong-image', 'valid', False, False),
            ('valid', 'stale', True, False),
        ):
            with self.subTest(first=first, second=second), TemporaryDirectory() as work:
                a = SimpleNamespace(leg='2000-untick', guest='2000', operation='untick',
                                    qemu='qemu', layout=None, work=work, port=47000, timeout=10,
                                    seed_image_hash=digest)
                reading = lifecycle.Lifecycle(a)
                Path(reading.dir).mkdir()

                def phase(step, tag, deadline):
                    reading.boots.append(tag)
                    outcome = first if tag == 'seed' else second
                    valid = outcome in ('valid', 'wrong-image', 'no-gate')
                    code = 0 if valid else 4
                    log = '==== RDCUINST seed ====\nexit 0' if valid else refusal
                    if outcome == 'generic-4':
                        log = '==== RDCUINST seed ====\nNo changes were made.\nexit 4'
                    after = staged if valid or outcome == 'changed' else snap
                    if outcome == 'wrong-image':
                        after = after.replace(digest, 'e' * 64)
                    lines = [] if outcome == 'no-gate' else ['E0 PNP WAIT', 'E0 PNP QUIET']
                    lines += ['E0 EXIT seed %d' % code]
                    for label, body in [('seed-log', log), ('seed-summary', 'seed'),
                                        ('seed-before-snap', snap), ('seed-after-snap', after)]:
                        lines += ['E0 LOG-BEGIN ' + label, body, 'E0 LOG-END ' + label]
                    Path(reading.dir, 'serial-' + tag + '.log').write_text(
                        '\n'.join(lines + ['E0 FD seed END', 'E0 POWEROFF']) + '\n', encoding='ascii')
                    return 'complete'

                with patch.object(reading, 'phase', side_effect=phase), patch.object(reading, 'note'):
                    self.assertEqual(reading.run_phase('seed'), accepted)
                self.assertEqual(reading.restarts, ['seed'] if retried else [])
                self.assertEqual(reading.boots, ['seed-retry'] if retried else ['seed'])

    def test_2000_seed_cancels_wizards_before_and_after_launch(self):
        with TemporaryDirectory() as work:
            a = SimpleNamespace(leg='2000-update', guest='2000', operation='update',
                                qemu='qemu', layout=None, work=work, port=47000)
            reading = lifecycle.Lifecycle(a)
            Path(reading.dir).mkdir()
            reading.medium = work
            proc = Mock()
            proc.poll.side_effect = [None, None, None, 0, 0]
            waiting = ['E0 PNP WAIT']
            launched = waiting + ['E0 PNP QUIET']
            complete = launched + ['E0 EXIT seed 0', 'E0 FD seed END', 'E0 POWEROFF']
            with patch.object(reading, 'start', return_value=proc), \
                    patch.object(reading, 'wait_off', return_value=True), \
                    patch.object(rig.e0.screens, 'Watcher') as watcher, \
                    patch.object(rig.q, 'serial_lines', side_effect=[waiting, launched, complete, complete]), \
                    patch.object(rig.q, 'stop_qemu'), patch.object(rig.time, 'sleep'), \
                    patch.object(rig.time, 'monotonic', side_effect=[0, 0, 0, 6, 6, 6, 12]), \
                    patch.object(reading, 'note'):
                w = watcher.return_value
                w.look.return_value = False
                w.cancel_fnh.side_effect = ['no wizard open (0 cancelled)', 'no wizard open (1 cancelled)']
                self.assertEqual(reading.phase('seed', 'seed', 100), 'complete')
            self.assertFalse(w.fnh)
            self.assertEqual(w.cancel_fnh.call_count, 2)

    def test_2000_seed_commands_wait_for_pnp_before_setup(self):
        lines = lifecycle.lifecycle_script('2000', 'untick', 'seed')
        ready = lines.index('echo E0 PNP QUIET>COM1')
        self.assertIn('pnp-quiet', lines[ready - 2])
        self.assertEqual(lines[ready - 1], 'if errorlevel 1 goto fail')
        self.assertLess(ready, next(i for i, line in enumerate(lines) if 'RDCUINST.EXE /yes' in line))

    def test_me_batch_sends_only_a_published_helper_report(self):
        lines = lifecycle.lifecycle_script('me', 'recover', 'cut')
        launch = lines.index('echo E0 CUT launch>COM1')
        self.assertEqual(lines[launch + 1],
                         r'start /m %FD%:\FDSNAP.EXE cut-batch "%FD%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE'
                         r' /yes /nopause /notray /usb /log C:\E0\FDCUT.LOG"')
        self.assertEqual(lines[launch + 2], 'echo E0 CUT start returned>COM1')
        poll = lines.index(':cut-poll')
        self.assertEqual(lines[poll + 1:poll + 10], [
            r'if "%FDSTAGE%"=="0" if exist C:\E0\FDCUT.IN goto cut-entry',
            r'if "%FDSTAGE%"=="1" if exist C:\E0\FDCUT.RUN goto cut-running',
            r'if "%FDSTAGE%"=="2" if exist C:\E0\FDCUT.STP goto cut-stop',
            r'if "%FDSTAGE%"=="3" if exist C:\E0\FDCUT.VER goto cut-verified',
            r'if exist C:\E0\FDCUT.BAD goto cut-fail',
            r'if exist C:\E0\FDCUT.OK goto cut-ready',
            'if "%XN%"=="' + 'x' * 16 + '" goto cut-timeout',
            'choice /c:x /t:x,15 /n >NUL',
            'set XN=%XN%x',
        ])
        self.assertEqual(lines[poll + 10], 'goto cut-poll')
        for label, stage, marker in (
            ('entry', 1, 'helper entry'), ('running', 2, 'child running'),
            ('stop', 3, 'suspending child'), ('verified', 4, 'child suspended'),
        ):
            index = lines.index(':cut-' + label)
            self.assertEqual(lines[index + 1:index + 4], [
                'echo E0 CUT ' + marker + '>COM1', 'set FDSTAGE=%d' % stage, 'goto cut-poll',
            ])
        ready = lines.index(':cut-ready')
        self.assertEqual(lines[ready + 1:ready + 4], [
            'echo E0 CUT report ready>COM1', r'type C:\E0\FDCUT.PRT>COM1', 'goto cut-held',
        ])
        self.assertEqual(lines.count(r'type C:\E0\FDCUT.PRT>COM1'), 1)
        failure = lines.index(':cut-fail')
        self.assertEqual(lines[failure + 1:failure + 6], [
            r'if not exist C:\E0\FDCUT.ERR goto cut-noerr',
            r'call %FD%:\E0SEND.BAT cut-error C:\E0\FDCUT.ERR',
            ':cut-log',
            r'if exist C:\E0\FDCUT.LOG call %FD%:\E0SEND.BAT cut-failed-log C:\E0\FDCUT.LOG',
            'goto fail',
        ])
        timeout = lines.index(':cut-timeout')
        self.assertEqual(lines[timeout + 1:timeout + 3], [
            'set FDWHY=helper did not publish a result', 'goto cut-note',
        ])
        self.assertEqual(lines[-1], ':cut-held')
        self.assertLess(lines.index('echo E0 POWEROFF>COM1'), lines.index(':cut-held'))
        for line in lines:
            self.assertLess(len(line.replace('%FD%', 'D').replace('%XN%', 'x' * 16)), 127, line)


    def test_me_cut_rejects_stale_files_by_name_before_start(self):
        lines = lifecycle.lifecycle_script('me', 'recover', 'cut')
        launch = lines.index('echo E0 CUT launch>COM1')
        self.assertEqual([line for line in lines if line.endswith(' goto cut-stale')], [
            r'if exist C:\E0\FDCUT.' + ext + ' goto cut-stale'
            for ext in ('IN', 'RUN', 'STP', 'VER', 'BAD', 'OK', 'TXT', 'ERR', 'LOG', 'PRT')
        ])
        for line in lines:
            if line.endswith(' goto cut-stale'):
                self.assertLess(lines.index(line), launch)

    def test_me_cut_note_preserves_available_diagnostics(self):
        lines = lifecycle.lifecycle_script('me', 'recover', 'cut')
        for label, reason in (
            ('cut-timeout', 'helper did not publish a result'),
            ('cut-stale', 'cut output already exists'),
        ):
            with self.subTest(label=label):
                index = lines.index(':' + label)
                self.assertEqual(lines[index + 1:index + 3],
                                 ['set FDWHY=' + reason, 'goto cut-note'])
        note = lines.index(':cut-note')
        self.assertEqual(lines[note + 1:note + 7], [
            'echo E0 LOG-BEGIN cut-error>COM1', 'echo %FDWHY%>COM1',
            r'if exist C:\E0\FDCUT.ERR type C:\E0\FDCUT.ERR>COM1',
            'echo.>COM1', 'echo E0 LOG-END cut-error>COM1', 'goto cut-log',
        ])
        log = lines.index(':cut-log')
        self.assertEqual(lines[log + 1:log + 3], [
            r'if exist C:\E0\FDCUT.LOG call %FD%:\E0SEND.BAT cut-failed-log C:\E0\FDCUT.LOG',
            'goto fail',
        ])

    def test_me_cut_bad_marker_without_error_file_reports_reason(self):
        lines = lifecycle.lifecycle_script('me', 'recover', 'cut')
        self.assertIn(r'if exist C:\E0\FDCUT.BAD goto cut-fail', lines)
        self.assertEqual(lines[lines.index(':cut-fail') + 1],
                         r'if not exist C:\E0\FDCUT.ERR goto cut-noerr')
        noerr = lines.index(':cut-noerr')
        self.assertEqual(lines[noerr + 1:noerr + 3], [
            'set FDWHY=helper failed without a diagnostic', 'goto cut-note',
        ])
        self.assertEqual(lines[lines.index(':cut-note') + 6], 'goto cut-log')


class LifecyclePreflightTests(unittest.TestCase):
    def setUp(self):
        work = TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.args = ['--check', '--work', str(self.root / 'unused'), '--port', '5900']
        for name in ('base', 'qemu', 'e0cm', 'snap', 'dev', 'cdrom'):
            self.args += ['--' + name, str(self.write(name, b'fixture'))]
        self.write('qemu-img.exe', b'fixture')
        base_pins = dict.fromkeys(lifecycle.BASE_HASHES, rig.q.sha256_file(self.root / 'base'))
        pin_patch = patch.object(lifecycle, 'BASE_HASHES', base_pins)
        pin_patch.start()
        self.addCleanup(pin_patch.stop)

    def write(self, name, data):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def package(self, name, family, catalog=None, image=b'old', omit=''):
        uas = 'USBDRV/uas/' + family
        files = {uas + '/rdcuas.sys': image, uas + '/rdcuas.inf': b'inf'}
        if family == 'nt-x64':
            for leaf in ('rdcutest.cer', 'rdcuxhci.cat', 'cm/rdcucm.cat',
                         'cm/rdcucmf.cat', 'cm/tbnet/rdcunet.cat'):
                files[family + '/' + leaf] = b'input'
            if catalog is not None:
                files[uas + '/rdcuas.cat'] = catalog
        installer = 'RDCUIN64.EXE' if family == 'nt-x64' else 'RDCUINST.EXE'
        files['tools/rdcuinst/' + installer] = b'installer'
        hashes = {path: rig.q.sha256_file(self.write(name + '/' + path, data))
                  for path, data in files.items() if path != omit}
        manifest = self.write(name + '.json', json.dumps(dict(
            branch='wt/wi1130-fix', commit='1' * 40, files=hashes)).encode('ascii'))
        package, pin = ('--new-package', '--new-manifest') if name == 'update' else (
            '--package', '--package-manifest')
        return [package, str(self.root / name), pin, str(manifest),
                pin + '-sha256', rig.q.sha256_file(manifest)]

    def check(self, leg, args, error=None):
        argv = [*self.args, '--leg', leg, *args]
        with redirect_stderr(io.StringIO()) as stderr, redirect_stdout(io.StringIO()) as stdout:
            if error is None:
                self.assertEqual(lifecycle.main(argv), 0)
                self.assertIn('Inputs verified for ' + leg, stdout.getvalue())
            else:
                with self.assertRaises(SystemExit) as raised:
                    lifecycle.main(argv)
                self.assertEqual(raised.exception.code, 2)
                self.assertIn(error, stderr.getvalue())
        self.assertFalse((self.root / 'unused').exists())

    def test_catalog_variants_and_required_inputs(self):
        present = self.package('signed', 'nt-x64', catalog=b'catalog')
        absent = self.package('missing', 'nt-x64')
        empty = self.package('empty', 'nt-x64', catalog=b'')
        for guest in ('764', 'xp64'):
            with self.subTest(guest=guest):
                self.check(guest + '-cat-present', present)
                self.check(guest + '-cat-missing', absent)
                self.check(guest + '-cat-empty', empty)
                self.check(guest + '-cat-missing', present, 'still has rdcuas.cat')
                self.check(guest + '-cat-empty', present, 'has nonempty rdcuas.cat')
                self.check(guest + '-cat-present', empty, 'has empty rdcuas.cat')
        package = self.package('incomplete', 'nt-x64', catalog=b'catalog', omit='USBDRV/uas/nt-x64/rdcuas.inf')
        self.check('764-cat-present', package, 'rdcuas.inf')
        self.check('764-cat-present', [*present, '--dev', str(self.root / 'missing.exe')], 'missing input')

    def test_update_requires_different_pinned_image_on_pinned_base(self):
        original = self.package('release', 'nt-x86')
        self.check('xp-update', original, 'update requires a second pinned package')
        self.check('xp-update', original + self.package('update', 'nt-x86'), 'update image must differ')
        update = self.package('update', 'nt-x86', image=b'new')
        self.check('xp-update', original + update)
        self.write('base', b'wrong')
        self.check('xp-update', original + update, 'base hash differs')

    def test_me_retries_silent_cut_once_from_setup_and_prime(self):
        package = self.package('release', '98-me')
        # The preflight reads these marker files and verifies their manifest.
        manifest = self.root / 'release.json'
        data = json.loads(manifest.read_text('ascii'))
        for leaf in ('rdcuasio.inf', 'rdcuasio.pdr'):
            name = 'USBDRV/uas/98-me/' + leaf
            data['files'][name] = rig.q.sha256_file(self.write('release/' + name, b'fixture'))
        manifest.write_text(json.dumps(data), encoding='ascii')
        package[-1] = rig.q.sha256_file(manifest)
        argv = [arg for arg in self.args if arg != '--check'] + ['--leg', 'me-recover', *package]
        events = []

        def prepare(reading):
            folder = Path(reading.dir)
            self.assertFalse((folder / 'serial-cut.log').exists())
            events.append('fresh overlay')

        def setup(reading):
            events.append('setup')

        def phase(reading, step, tag, deadline):
            events.append(step)
            if step == 'cut':
                Path(reading.dir, 'serial-cut.log').write_text(
                    'E0 LOG-END cut-before-snap\n', encoding='ascii')
                reading.boots.append('cut')
                return 'cut-timeout'
            return 'complete'

        with patch.object(lifecycle.Lifecycle, 'prepare', prepare), \
                patch.object(lifecycle.Lifecycle, 'setup_boot', setup), \
                patch.object(lifecycle.Lifecycle, 'phase', phase), \
                redirect_stdout(io.StringIO()):
            self.assertEqual(lifecycle.main(argv), 1)
        self.assertEqual(events, ['fresh overlay', 'setup', 'prime', 'cut'] * 2)
        work = self.root / 'unused'
        result = json.loads((work / 'me/result.json').read_text('ascii'))
        self.assertEqual(result['verdict'], 'incomplete')
        self.assertIn('silent cut timeout', result['error'])
        self.assertTrue((work / result['cut_retry'] / 'serial-cut.log').is_file())


if __name__ == '__main__':
    args = argparse.ArgumentParser(add_help=False)
    args.add_argument('--package', type=Path)
    args.add_argument('--package-x64', type=Path)
    options, rest = args.parse_known_args()
    PACKAGE = options.package
    PACKAGE_X64 = options.package_x64
    unittest.main(argv=[__file__, *rest])
