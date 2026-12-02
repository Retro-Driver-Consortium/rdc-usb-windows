"""The host self-test of evaluate_e0.py, reading E0's evaluator. It feeds the
evaluator a run folder built from small synthetic inputs (a made-up
result.json and made-up split logs; never a real guest log, never a key),
and checks each item's verdict: the controller's start, the keyboard, the
mouse, the stick, the composite audio device and the disable, enable,
remove and scan. A PASS case, each failure branch, and a missing or
truncated input (which must read 'not read' or 'read failing', never 'read
working') are covered. No guest, no QEMU. Python 3, standard library only.

  python -I test_e0_eval.py
"""

import json
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import evaluate_e0 as E    # noqa: E402

XHC = E.XHC
HID = E.HID
AUDIO = E.AUDIO
SHA = '0' * 64

ROOT = 'HTREE\\ROOT\\0'
XHC_ID = 'PCI\\VEN_1B36&DEV_000D&SUBSYS_00000000&REV_00\\4&1'


def node(depth, i, name, status='0180200A', problem='0'):
    return '%d | status=%s | problem=%s | %s | %s' % (depth, status, problem, i, name)


# A device tree with the xHCI controller, its root hub, a HID keyboard, a
# HID mouse, and the composite audio device with its two functions, every
# node started and problem 0.
DEVICES_TREE = '\n'.join([
    node(0, ROOT, 'root'),
    node(1, XHC_ID, 'RDC xHCI Host Controller'),
    node(2, XHC_ID + '\\USB\\ROOT_HUB', 'USB Root Hub'),
    node(3, 'USB\\' + HID + '\\KB', 'HID Keyboard Device'),
    node(4, 'USB\\' + HID + '\\MS', 'HID-compliant mouse'),
    node(5, 'USB\\' + AUDIO + '\\C', 'USB Composite Device'),
    node(6, 'USB\\' + AUDIO + '&MI_00\\C', 'USB Audio Device'),
    node(7, 'USB\\' + AUDIO + '&MI_01\\C', 'USB Audio Device'),
]) + '\n'

# The controller after the disable: problem 22 (disabled).
TREE_DISABLED = '\n'.join([
    node(0, ROOT, 'root'),
    node(1, XHC_ID, 'RDC xHCI Host Controller', status='01806400', problem='22'),
]) + '\n'

# The controller gone from the tree after the remove.
TREE_REMOVED = node(0, ROOT, 'root') + '\n'


def mouse_reading():
    return {'info_mice': '* QEMU USB Mouse', 'pixels_changed': 120,
            'box': '(1, 2, 3, 4)', 'usb_mouse_active': True}


def result(**over):
    rec = {
        'system': 'Windows XP', 'base': 'xp-base', 'qemu': 'qemu-xhci',
        'boots': ['b1', 'b2', 'b3'], 'seconds': '600',
        'lines': [
            'E0 CHECK kbd PASS',
            'E0 CHECK stick-write PASS', 'E0 CHECK stick-read PASS',
            'E0 CHECK kbd-enable PASS',
            'E0 CHECK stick-enable-write PASS', 'E0 CHECK stick-enable-read PASS',
            'E0 CHECK stick-rescan-write PASS', 'E0 CHECK stick-rescan-read PASS',
            'E0 CHECK kbd-rescan PASS',
            'E0 EXIT install 0',
            'E0 EXIT cm-disable 0', 'E0 EXIT cm-enable 0',
            'E0 EXIT cm-remove 0', 'E0 EXIT cm-rescan 0',
            'E0 EXIT xhcitr-start 0',
            'E0 KBD KTOK', 'E0 KBD KETOK', 'E0 KBD KRTOK',
        ],
        'kbd_tokens': {'kbd': 'KTOK', 'kbd-enable': 'KETOK', 'kbd-rescan': 'KRTOK'},
        'mouse': {'mouse': mouse_reading(), 'mouse-enable': mouse_reading(),
                  'mouse-rescan': mouse_reading()},
        'stick_readback_sha256': {'RAND1.BIN': SHA, 'RAND2.BIN': SHA, 'RAND3.BIN': SHA},
        'rand_sha256': SHA,
    }
    rec.update(over)
    return rec


def logs(**over):
    d = {
        'tree-start': DEVICES_TREE, 'tree-devices': DEVICES_TREE,
        'tree-disabled': TREE_DISABLED, 'tree-enabled': DEVICES_TREE,
        'tree-removed': TREE_REMOVED, 'tree-rescanned': DEVICES_TREE,
        'xhcitr-start': 'RDC USB Tree 1.0 report\n          | Status: 0\n',
        'xhcitr-devices': '          | USB devices: 4\n',
        'cm-disable': 'E0CM: disable ok', 'cm-enable': 'E0CM: enable ok',
        'cm-remove': 'E0CM: remove ok', 'cm-rescan': 'E0CM: rescan ok',
        'os': 'Caption=Microsoft Windows XP\nVersion=5.1.2600\n',
        'ver': 'Microsoft Windows XP [Version 5.1.2600]\n',
        'list-before': 'package list\n',
    }
    d.update(over)
    return d


def build(rec_over=None, lg_over=None):
    return result(**(rec_over or {})), logs(**(lg_over or {}))


def write_run(d, rec, lgs):
    with open(os.path.join(d, 'result.json'), 'w') as f:
        json.dump(rec, f)
    os.makedirs(os.path.join(d, 'logs'))
    for k, v in lgs.items():
        with open(os.path.join(d, 'logs', k + '.log'), 'w', encoding='latin-1') as f:
            f.write(v)
    return d


def eval_items(d):
    E.evaluate(d)
    with open(os.path.join(d, 'summary.json')) as f:
        return json.load(f)


class Tree(unittest.TestCase):
    def test_tree_lines(self):
        t = E.tree(DEVICES_TREE)
        self.assertEqual(len(t), 8)
        self.assertEqual(t[1][0], 1)
        self.assertEqual(t[1][1], 0x0180200A)
        self.assertEqual(t[1][2], 0)
        self.assertEqual(t[1][3], XHC_ID)
        # A problem line keeps its code; an unknown problem is None; a line
        # that is not a tree line is skipped.
        self.assertEqual(E.tree(node(1, XHC_ID, 'x', problem='28'))[0][2], 28)
        self.assertIsNone(E.tree(node(1, XHC_ID, 'x', problem='-'))[0][2])
        self.assertEqual(E.tree('not a tree line | a | b | c | d'), [])
        self.assertEqual(E.tree(''), [])

    def test_subtree(self):
        t = E.tree(DEVICES_TREE)
        sub = E.subtree(t, XHC)
        self.assertEqual(sub[0][3], XHC_ID)
        self.assertEqual(sub[1][3], XHC_ID + '\\USB\\ROOT_HUB')
        self.assertEqual(len(sub), 7)      # the controller and every node under it
        self.assertEqual(E.subtree(t, 'NO SUCH ID'), [])

    def test_started(self):
        self.assertTrue(E.started((0, 0x0180200A, 0, 'i', 'n')))
        self.assertFalse(E.started((0, 0x0180200A, 22, 'i', 'n')))
        self.assertFalse(E.started((0, 0x01802400, 0, 'i', 'n')))
        self.assertFalse(E.started(None))

    def test_checks_and_exits(self):
        rec = result()
        c = E.checks(rec)
        self.assertEqual(c['kbd'], 'PASS')
        self.assertEqual(c['stick-write'], 'PASS')
        e = E.exits(rec)
        self.assertEqual(e['cm-disable'], '0')
        self.assertEqual(e['install'], '0')
        self.assertNotIn('kbd', e)


class Items(unittest.TestCase):
    def test_controller_working(self):
        rec, lgs = build()
        v, _ = E.item_controller(rec, lgs, None)
        self.assertEqual(v, 'read working')

    def test_controller_not_started_is_failing(self):
        tree = DEVICES_TREE.replace(
            node(1, XHC_ID, 'RDC xHCI Host Controller'),
            node(1, XHC_ID, 'RDC xHCI Host Controller', problem='10'))
        rec, lgs = build(lg_over={'tree-start': tree})
        v, _ = E.item_controller(rec, lgs, None)
        self.assertEqual(v, 'read failing')

    def test_controller_absent_from_tree_is_failing(self):
        tree = node(0, ROOT, 'root') + '\n'
        rec, lgs = build(lg_over={'tree-start': tree})
        v, _ = E.item_controller(rec, lgs, None)
        self.assertEqual(v, 'read failing')

    def test_controller_no_tree_is_not_read(self):
        rec, lgs = build(lg_over={'tree-start': ''})
        v, ev = E.item_controller(rec, lgs, None)
        self.assertEqual(v, 'not read')
        self.assertTrue(any('no device tree' in x for x in ev))

    def test_keyboard_working(self):
        rec, lgs = build()
        self.assertEqual(E.item_kbd(rec, lgs)[0], 'read working')

    def test_keyboard_token_mismatch_is_failing(self):
        rec, lgs = build(rec_over={'kbd_tokens': {'kbd': 'WRONG'}})
        self.assertEqual(E.item_kbd(rec, lgs)[0], 'read failing')

    def test_keyboard_check_absent_is_not_read(self):
        rec, lgs = build(rec_over={'lines': [l for l in result()['lines']
                                             if l != 'E0 CHECK kbd PASS']})
        self.assertEqual(E.item_kbd(rec, lgs)[0], 'not read')

    def test_mouse_working(self):
        rec, lgs = build()
        self.assertEqual(E.item_mouse(rec, lgs)[0], 'read working')

    def test_mouse_not_moved_is_failing(self):
        m = mouse_reading()
        m['pixels_changed'] = 0
        rec, lgs = build(rec_over={'mouse': {'mouse': m}})
        self.assertEqual(E.item_mouse(rec, lgs)[0], 'read failing')

    def test_stick_working(self):
        rec, _ = build()
        self.assertEqual(E.item_stick(rec)[0], 'read working')

    def test_stick_readback_mismatch_is_failing(self):
        rec, _ = build(rec_over={'stick_readback_sha256': {'RAND1.BIN': 'f' * 64}})
        self.assertEqual(E.item_stick(rec)[0], 'read failing')

    def test_stick_not_reported_is_not_read(self):
        rec, _ = build(rec_over={'lines': [l for l in result()['lines']
                                           if 'stick-' not in l]})
        self.assertEqual(E.item_stick(rec)[0], 'not read')

    def test_audio_working(self):
        rec, lgs = build()
        self.assertEqual(E.item_audio(rec, lgs)[0], 'read working')

    def test_audio_missing_is_failing(self):
        tree = '\n'.join(DEVICES_TREE.splitlines()[:5]) + '\n'
        rec, lgs = build(lg_over={'tree-devices': tree})
        self.assertEqual(E.item_audio(rec, lgs)[0], 'read failing')

    def test_audio_no_tree_is_not_read(self):
        rec, lgs = build(lg_over={'tree-devices': ''})
        self.assertEqual(E.item_audio(rec, lgs)[0], 'not read')

    def test_audio_not_plugged_is_not_read(self):
        # 98 SE: the rig keeps usb-audio unplugged (docs/issues/0019,
        # 0032), so its absence is no failure and no working reading.
        tree = '\n'.join(DEVICES_TREE.splitlines()[:5]) + '\n'
        rec, lgs = build(rec_over={'system': 'Windows 98 SE', 'not_plugged': ['audio']},
                         lg_over={'tree-devices': tree})
        v, ev = E.item_audio(rec, lgs)
        self.assertEqual(v, 'not read')
        self.assertTrue(any('not plugged' in x for x in ev))

    def test_audio_missing_with_other_device_unplugged_is_failing(self):
        tree = '\n'.join(DEVICES_TREE.splitlines()[:5]) + '\n'
        rec, lgs = build(rec_over={'not_plugged': ['kbd']}, lg_over={'tree-devices': tree})
        self.assertEqual(E.item_audio(rec, lgs)[0], 'read failing')


def uac1_tree(second='QEMU USB Audio test (RDC)'):
    """DEVICES_TREE with the audio functions named as the test set's uac1
    names them (its INF's "USB Audio 1.0 for testing (RDC)", then the
    device's product string with " test (RDC)")."""
    return DEVICES_TREE.replace(
        'USB Audio Device', 'USB Audio 1.0 for testing (RDC)', 1).replace('USB Audio Device', second, 1)


class AudioDriver(unittest.TestCase):
    """Which driver bound to the audio device is read from the names the
    tree gives, and a reading that staged the test set's uac1 for it
    (98 SE, docs/issues/0019, 0032) is working only when uac1 bound."""

    def test_names_say_the_driver(self):
        self.assertEqual(E.audio_driver('USB Audio Device'), 'usbaudio')
        self.assertEqual(E.audio_driver('USB Audio 1.0 for testing (RDC)'), 'uac1')
        self.assertEqual(E.audio_driver('QEMU USB Audio test (RDC)'), 'uac1')
        self.assertEqual(E.audio_driver('Some Audio Thing'), 'other')
        self.assertIsNone(E.audio_driver('USB Composite Device'))
        self.assertIsNone(E.audio_driver('RDC xHCI Host Controller (RDC)'))

    def test_usbaudio_names_without_uac1_are_working(self):
        # No uac1 staged (Windows ME, 2000 and later): usbaudio.sys is the
        # driver and the reading is as it was.
        rec, lgs = build()
        v, ev = E.item_audio(rec, lgs)
        self.assertEqual(v, 'read working')
        self.assertIn("audio driver bound: Windows' own usbaudio.sys", ev)

    def test_uac1_bound_when_staged_is_working(self):
        rec, lgs = build(rec_over={'audio_driver': 'uac1',
                                   'lines': result()['lines'] + ['E0 CHECK audio-uac1-file PASS']},
                         lg_over={'tree-devices': uac1_tree(), 'tree-enabled': uac1_tree()})
        v, ev = E.item_audio(rec, lgs)
        self.assertEqual(v, 'read working', ev)
        self.assertIn("audio driver bound: the test set's uac1 (rdcuuac1.sys)", ev)
        self.assertIn('guest: audio-uac1-file PASS', ev)

    def test_uac1_read_from_the_tree_after_the_enable_not_the_one_after_the_plug(self):
        # riguac1-98se-1: right after the plug the host had not answered the
        # copy prompt (problem 1, Windows' placeholder name); the uac1 was
        # bound by the snapshot after the enable.
        early = chr(10).join(l.replace('USB Audio 1.0 for testing (RDC)', 'Audio Device').replace('problem=0', 'problem=1')
                             if '&MI_00' in l else l for l in uac1_tree().splitlines()) + chr(10)
        rec, lgs = build(rec_over={'audio_driver': 'uac1',
                                   'lines': result()['lines'] + ['E0 CHECK audio-uac1-file PASS']},
                         lg_over={'tree-devices': early, 'tree-enabled': uac1_tree()})
        v, ev = E.item_audio(rec, lgs)
        self.assertEqual(v, 'read working', ev)
        self.assertIn("audio driver bound: the test set's uac1 (rdcuuac1.sys)", ev)

    def test_usbaudio_bound_when_uac1_staged_is_failing(self):
        # The staging did not outrank Windows' own INF: usbaudio.sys took
        # the device, which stops Windows at its first sound.
        rec, lgs = build(rec_over={'audio_driver': 'uac1'})
        v, ev = E.item_audio(rec, lgs)
        self.assertEqual(v, 'read failing')
        self.assertTrue(any('not every audio function bound' in x for x in ev))

    def test_one_function_on_usbaudio_is_failing_and_says_both(self):
        rec, lgs = build(rec_over={'audio_driver': 'uac1'},
                         lg_over={'tree-devices': uac1_tree('USB Audio Device'), 'tree-enabled': uac1_tree('USB Audio Device')})
        v, ev = E.item_audio(rec, lgs)
        self.assertEqual(v, 'read failing', ev)
        self.assertIn("audio driver bound: the test set's uac1 (rdcuuac1.sys) and Windows' own usbaudio.sys", ev)
        self.assertTrue(any('not every audio function bound' in x for x in ev), ev)

    def test_uac1_bound_but_not_started_is_failing(self):
        tree = chr(10).join(l.replace('problem=0', 'problem=10') if '&MI_00' in l else l
                            for l in uac1_tree().splitlines()) + chr(10)
        rec, lgs = build(rec_over={'audio_driver': 'uac1'}, lg_over={'tree-devices': tree, 'tree-enabled': tree})
        self.assertEqual(E.item_audio(rec, lgs)[0], 'read failing')

    def test_capture_is_reported(self):
        rec, lgs = build(rec_over={'audio_driver': 'uac1',
                                   'audio_capture': {'b3': {'bytes': 1764, 'nonzero_samples': 800},
                                                     'b4': {'bytes': 0, 'nonzero_samples': 0}}},
                         lg_over={'tree-devices': uac1_tree(), 'tree-enabled': uac1_tree()})
        v, ev = E.item_audio(rec, lgs)
        self.assertIn('audio capture b3: 1764 bytes, 800 samples not 0', ev)
        self.assertIn('audio capture b4: 0 bytes, 0 samples not 0', ev)

    def test_failed_file_check_is_reported(self):
        rec, lgs = build(rec_over={'audio_driver': 'uac1', 'lines': result()['lines'] + [
            'E0 CHECK audio-uac1-file FAIL no RDCUUAC1.SYS in SYSTEM32\\DRIVERS']},
                         lg_over={'tree-devices': uac1_tree(), 'tree-enabled': uac1_tree()})
        v, ev = E.item_audio(rec, lgs)
        self.assertTrue(any(x.startswith('guest: audio-uac1-file FAIL') for x in ev), ev)

    def test_not_plugged_stays_not_read_with_uac1_named(self):
        rec, lgs = build(rec_over={'audio_driver': 'uac1', 'not_plugged': ['audio']})
        self.assertEqual(E.item_audio(rec, lgs)[0], 'not read')


class Devseq(unittest.TestCase):
    def test_sequence_working(self):
        rec, lgs = build()
        self.assertEqual(E.item_devseq(rec, lgs)[0], 'read working')

    def test_sequence_without_audio_after_scan_is_failing(self):
        tree = '\n'.join(DEVICES_TREE.splitlines()[:5]) + '\n'
        rec, lgs = build(lg_over={'tree-rescanned': tree})
        self.assertEqual(E.item_devseq(rec, lgs)[0], 'read failing')

    def test_sequence_audio_not_plugged_is_working(self):
        tree = '\n'.join(DEVICES_TREE.splitlines()[:5]) + '\n'
        rec, lgs = build(rec_over={'not_plugged': ['audio']}, lg_over={'tree-rescanned': tree})
        v, ev = E.item_devseq(rec, lgs)
        self.assertEqual(v, 'read working')
        self.assertIn('audio after the scan: not plugged', ev)

    def test_sequence_not_run_is_not_read(self):
        rec, lgs = build(rec_over={'lines': [l for l in result()['lines']
                                             if 'cm-disable' not in l]})
        self.assertEqual(E.item_devseq(rec, lgs)[0], 'not read')

    def test_disable_refused_is_failing(self):
        rec, lgs = build(rec_over={'lines': [l.replace('E0 EXIT cm-disable 0',
                                                       'E0 EXIT cm-disable 1')
                                             for l in result()['lines']]})
        self.assertEqual(E.item_devseq(rec, lgs)[0], 'read failing')

    def test_disabled_not_problem_22_is_failing(self):
        tree = TREE_DISABLED.replace('problem=22', 'problem=28')
        rec, lgs = build(lg_over={'tree-disabled': tree})
        self.assertEqual(E.item_devseq(rec, lgs)[0], 'read failing')

    def test_removal_snapshot_missing_is_failing(self):
        # Every other reading of the sequence is successful; only the tree
        # taken after the remove is absent. A missing snapshot is not proof
        # the controller disappeared.
        rec, lgs = build()
        del lgs['tree-removed']
        v, ev = E.item_devseq(rec, lgs)
        self.assertEqual(v, 'read failing')
        self.assertTrue(any('no tree snapshot' in x for x in ev))

    def test_removal_snapshot_empty_is_failing(self):
        # The snapshot's block arrived empty: the tree command gave nothing
        # that could show the controller gone, so the remove is not read.
        rec, lgs = build(lg_over={'tree-removed': ''})
        v, ev = E.item_devseq(rec, lgs)
        self.assertEqual(v, 'read failing')
        self.assertTrue(any('no tree snapshot' in x for x in ev))


class Evaluate(unittest.TestCase):
    def items(self, rec_over=None, lg_over=None):
        with tempfile.TemporaryDirectory() as d:
            write_run(d, result(**(rec_over or {})), logs(**(lg_over or {})))
            return eval_items(d)

    def test_a_whole_reading_passes(self):
        with tempfile.TemporaryDirectory() as d:
            rec = result()
            rec['lines'][1:1] = [
                'E0 HB 400 00:00:00',
                'E0 SD HELPER TREELEG capture exit 0',
                'E0 SD HELPER TREELEG quick launch failed 2',
                'E0 SD HELPER TREELEG snapshot status failed 6',
            ]
            write_run(d, rec, logs())
            out = eval_items(d)
            for name in ('controller starts', 'keyboard', 'mouse', 'stick',
                         'composite audio device', 'disable, enable, remove, scan'):
                self.assertEqual(out[name], 'read working', name)
            with open(os.path.join(d, 'summary.txt')) as f:
                self.assertIn('controller starts: read working', f.read())

    def test_a_truncated_reading_is_not_working(self):
        # The run ended before the device tree and the disable, enable,
        # remove and scan were read: every later item must read 'not read'
        # or 'read failing', never 'read working' without its input.
        rec = result()
        rec['lines'] = [l for l in rec['lines'] if not l.startswith('E0 EXIT cm-')]
        rec['kbd_tokens'] = {}
        rec['mouse'] = {}
        rec['stick_readback_sha256'] = {}
        lgs = logs()
        for k in ('tree-devices', 'tree-disabled', 'tree-enabled',
                  'tree-removed', 'tree-rescanned'):
            lgs[k] = ''
        with tempfile.TemporaryDirectory() as d:
            write_run(d, rec, lgs)
            out = eval_items(d)
            for name in ('keyboard', 'mouse', 'composite audio device',
                         'disable, enable, remove, scan'):
                self.assertNotEqual(out[name], 'read working', name)

    def test_a_missing_log_is_not_read_not_working(self):
        with tempfile.TemporaryDirectory() as d:
            rec = result()
            lgs = logs()
            del lgs['tree-start']
            write_run(d, rec, lgs)
            out = eval_items(d)
            self.assertEqual(out['controller starts'], 'not read')

    def test_a_reading_without_the_removal_snapshot_is_not_working(self):
        # The passing reading with only the tree taken after the remove
        # absent: the sequence must not read working without it.
        lgs = logs()
        del lgs['tree-removed']
        with tempfile.TemporaryDirectory() as d:
            write_run(d, result(), lgs)
            out = eval_items(d)
            self.assertEqual(out['disable, enable, remove, scan'], 'read failing')

    def test_a_reading_with_an_empty_removal_snapshot_is_not_working(self):
        lgs = logs()
        lgs['tree-removed'] = ''
        with tempfile.TemporaryDirectory() as d:
            write_run(d, result(), lgs)
            out = eval_items(d)
            self.assertEqual(out['disable, enable, remove, scan'], 'read failing')


if __name__ == '__main__':
    unittest.main(verbosity=1)
