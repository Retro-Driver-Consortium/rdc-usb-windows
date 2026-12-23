"""Synthetic guest evidence and command generation; no guest is launched."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import copy
import json
import os
import subprocess
import tempfile
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, call, patch

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_x98os as r
import judge as j
import plan as p
import scripts


def sample(system, kind, name):
    lines = ['E0 EXIT install 0', 'E0 LEG %s begin' % name]
    if kind in ('ehci', 'mixed') and system in ('2000', 'xp'):
        lines.insert(0, 'E0 EXIT ehci-havedisk 0')
    rec = dict(guest=system, controller=kind, lines=lines, idle_seconds=301,
               rand_sha256='same', os_readback={}, kbd_tokens={}, mouse={}, os_audio={})
    logs = {}
    enum, classes = [], []
    for n, ctrl in enumerate(p.controllers(kind, system)):
        instance = p.pci(ctrl, kind, system) + r'&SUBSYS_00000000&REV_01\C' + str(n)
        enum += ['[HKEY_LOCAL_MACHINE\\ENUM\\' + instance + ']']
        if system in ('98se', 'me'):
            enum += ['"Driver"="USB\\%04d"' % n]
            classes += ['[HKEY_LOCAL_MACHINE\\SYSTEM\\CURRENTCONTROLSET\\SERVICES\\CLASS\\USB\\%04d]' % n,
                        '"NTMPDriver"="%s.sys"' % p.binding(system, ctrl)]
        else:
            enum += ['"Service"="%s"' % p.binding(system, ctrl)]
    logs[name + '-enum'] = '\n'.join(enum)
    logs[name + '-class'] = '\n'.join(classes)

    def row(depth, instance, problem=0):
        return '%d | status=%08X | problem=%d | %s | synthetic' % (
            depth, 0 if problem else 8, problem, instance)

    def check(key):
        lines.append('E0 CHECK %s PASS' % key)

    def function(stage, what):
        tag = name + '-' + stage
        if what == 'storage':
            for suffix in ('-write', '-read'):
                check(tag + suffix)
            rec['os_readback'][tag] = 'same'
        elif what == 'kbd':
            check(tag)
            token = 'K' + stage
            rec['kbd_tokens'][tag] = token
            lines.append('E0 KBD ' + token)
        elif what == 'mouse':
            rec['mouse'][tag] = dict(usb_mouse_active=True, pixels_changed=4)
        elif what == 'audio':
            lines.append('E0 EXIT %s-play 0' % tag)
            rec['os_audio'][tag] = {'heard': True}

    for stage in p.stages(name):
        rows = []
        for n, ctrl in enumerate(p.controllers(kind, system)):
            stopped = stage in ('disabled', 'restarted') and (
                name != 'x20hcd' or ctrl == 'ehci' or (stage == 'restarted' and ctrl == 'xhci'))
            rows.append(row(1, p.pci(ctrl, kind, system) + r'&SUBSYS_00000000&REV_01\C' + str(n), 22 if stopped else 0))
            if n != len(p.controllers(kind, system)) - 1:
                continue
            if stage in ('idle', 'disabled', 'restarted') or name == 'x20hcd':
                continue
            if name in ('x04xp', 'x07ena', 'x05idle'):
                rows.append(row(2, r'USB\VID_46F4&PID_0001\STICK'))
                function(stage, 'storage')
            if name in ('x04xp', 'x07ena'):
                rows += [row(2, r'USB\VID_46F4&PID_0002\COMP'),
                         row(3, r'USB\VID_46F4&PID_0002&MI_00\AUDIO')]
                function(stage, 'audio')
            if name == 'x06fs' and stage in ('hub', 'nested'):
                rows.append(row(2, r'USB\VID_0409&PID_55AA\HUB'))
                if stage == 'nested':
                    rows.append(row(3, r'USB\VID_0409&PID_55AA\INNER'))
            if name in ('x06fs', 'x07ena'):
                rows.append(row(4 if stage == 'nested' else 3, r'USB\VID_0627&PID_0001\KBD'))
                function(stage, 'kbd')
            if name == 'x09reen' or (name == 'x06fs' and stage in ('hub', 'nested')):
                rows.append(row(4 if stage == 'nested' else 3, r'USB\VID_0627&PID_0001\MOUSE'))
                function(stage, 'mouse')
        logs['tree-' + name + '-' + stage] = '\n'.join(rows)
    if name in ('x07ena', 'x09reen'):
        for ctrl in p.controllers(kind, system):
            for op in ('disable', 'enable'):
                lines.append('E0 EXIT %s-%s-%s 0' % (name, op, ctrl))
    if name == 'x20hcd':
        for op in ('disable-ehci', 'restart-disable', 'restart-enable', 'enable-ehci'):
            lines.append('E0 EXIT %s-%s 0' % (name, op))
        for stage in ('before', 'after'):
            lines.append('E0 EXIT report-%s-%s 0' % (name, stage))
            logs['report-' + name + '-' + stage] = '\n'.join(
                'USB host controller (%s)\n Opened as: door%d\n Instance ID: %s\\C%d\n'
                % (p.binding(system, c), n, p.pci(c, kind, system), n) for n, c in enumerate(p.controllers(kind, system)))
    for key in logs:
        lines += ['E0 LOG-BEGIN ' + key, 'E0 LOG-END ' + key]
    lines.append('E0 LEG %s end' % name)
    return rec, logs



def model_sample(system, kind):
    import models
    source = 'x06fs' if kind == 'x13vl805' else ('x07ena' if kind == 'x14uac' else 'x05idle')
    base_system = '7' if source == 'x07ena' else ('98se' if system == '98se' else 'xp')
    rec, logs = sample(base_system, 'xhci', source)
    def rename(text):
        text = text.replace(source, kind)
        if kind == 'x14uac':
            text = text.replace('-before', '-playing')
        return text.replace(p.PCI['xhci'], p.pci('xhci', kind))
    rec['lines'] = [rename(v) for v in rec['lines']]
    logs = {rename(k): rename(v) for k, v in logs.items()}
    for field in ('os_readback', 'os_audio', 'kbd_tokens', 'mouse'):
        rec[field] = {rename(k): v for k, v in rec[field].items()}
    if kind == 'x13vl805':
        logs = {k: v.replace('PID_55AA', 'PID_55AB') for k, v in logs.items()}
    rec.update(guest=system, controller=kind, flavour='release')
    stage = p.stages(kind)[0]
    tag = kind + '-' + stage
    if kind.startswith('x12'):
        rec['mouse'][tag] = dict(usb_mouse_active=True, pixels_changed=4)
    logs['report-' + tag] = 'USB host controller (rdcuxhci)\n Opened as: RDCUXHC0\n Instance ID: ' + p.pci('xhci', kind)
    if kind.endswith('off'):
        logs['report-' + tag] += '\nautomatic: the line interrupt went dead; moved to polling at run time'
    addition = ['E0 EXIT report-' + tag + ' 0', 'E0 LOG-BEGIN report-' + tag, 'E0 LOG-END report-' + tag]
    if kind == 'x14uac':
        logs['x14uac-usbaudio'] = 'STATE : 4 RUNNING'
        addition += ['E0 LOG-BEGIN x14uac-usbaudio', 'E0 LOG-END x14uac-usbaudio']
    rec['lines'][-1:-1] = addition
    usb = ('Device 0: Speed 5000 Mb/s, Product QEMU USB MSD, ID: e0stick\n'
           'Device 1: Speed 12 Mb/s, Product QEMU USB Keyboard, ID: e0hkbd\n'
           'Device 2: Speed 1.5 Mb/s, Product QEMU USB Mouse, ID: e0hmouse\n')
    rec['model'] = dict(controller=models.controller(kind), extra=models.extra(kind),
                        begin=dict(time=10), end=dict(time=200, usb=usb, trace='usb_xhci_cap_read off 0x0010, ret 0x00087001\nslotid 1, root port 1, route 0x00000, slot context speed 4\nslotid 2, root port 5, route 0x00001, slot context speed 1\nslotid 3, root port 5, route 0x00002, slot context speed 2',
                        d20ir_writes=0 if kind.endswith('off') else 1),
                        audio_begin=dict(time=100, stderr=''),
                        audio_end=dict(time=165, stderr='uac: stats out_alt=1 rate=48000 pkts=60000 frames=2880000 pkt=48..48 bad=0 overrun=0 underrun=0 fifo=0 fb=1800 in_alt=0 in_pkts=0 in_frames=0\n'))
    return rec, logs

class RigTests(unittest.TestCase):
    def test_all_judges_and_missing_evidence(self):
        for system in p.SYSTEMS:
            for kind in p.SETS + (('mixed',) if system == '2000' else ()):
                for name in p.plan(system, kind):
                    with self.subTest(system=system, kind=kind, name=name):
                        rec, logs = sample(system, kind, name)
                        self.assertEqual(j.judge(name, rec, logs)['verdict'], 'PASS')
                        self.assertEqual(j.judge(name, dict(rec, lines=[]), {})['verdict'], 'NOT READ')
                        # The installer's 3 (finished, restart asked) is a successful install; 1 is not.
                        for code, want in (('3', 'PASS'), ('1', 'NOT READ'), ('30', 'NOT READ')):
                            other = copy.deepcopy(rec)
                            other['lines'] = ['E0 EXIT install ' + code if v == 'E0 EXIT install 0' else v for v in other['lines']]
                            self.assertEqual(j.judge(name, other, logs)['verdict'], want, code)
                        for marker in ('begin', 'end'):
                            absent = copy.deepcopy(rec)
                            absent['lines'].remove('E0 LEG %s %s' % (name, marker))
                            self.assertNotEqual(j.judge(name, absent, logs)['verdict'], 'PASS')
                        for key in logs:
                            if key.endswith('-class') and system not in ('98se', 'me'):
                                continue
                            missing = dict(logs)
                            del missing[key]
                            self.assertNotEqual(j.judge(name, rec, missing)['verdict'], 'PASS', key)
                        for n, line in enumerate(rec['lines']):
                            if ' CHECK ' not in line and ' EXIT ' not in line:
                                continue
                            bad = copy.deepcopy(rec)
                            bad['lines'][n] = line.replace(' PASS', ' FAIL').removesuffix(' 0') + (' 2' if ' EXIT ' in line else '')
                            self.assertNotEqual(j.judge(name, bad, logs)['verdict'], 'PASS', line)
                        # Reintroduce the guest-visible symptoms: unloaded
                        # composite (Code 2), pinned HCD (31), lost nodes.
                        for code in (2, 31):
                            failed = {k: v.replace('problem=0', 'problem=%d' % code) if k.startswith('tree-') else v
                                      for k, v in logs.items()}
                            self.assertEqual(j.judge(name, rec, failed)['verdict'], 'FAIL')
                        wrong = {k: v.replace('"Service"="', '"Service"="wrong').replace('"NTMPDriver"="', '"NTMPDriver"="wrong')
                                 for k, v in logs.items()}
                        self.assertEqual(j.judge(name, rec, wrong)['verdict'], 'FAIL')

    def test_identity_and_disable(self):
        for system, name in (('xp', 'x04xp'), ('7', 'x07ena'), ('me', 'x09reen')):
            rec, logs = sample(system, 'xhci', name)
            stage = 'replug' if name == 'x04xp' else 'after'
            key = 'tree-' + name + '-' + stage
            failed = dict(logs)
            failed[key] = failed[key].replace('\\COMP', '\\NEWCOMP').replace('\\MOUSE', '\\NEWMOUSE')
            self.assertEqual(j.judge(name, rec, failed)['verdict'], 'FAIL')
            duplicate = dict(logs)
            duplicate[key] += '\n' + duplicate[key].splitlines()[-1]
            self.assertEqual(j.judge(name, rec, duplicate)['verdict'], 'FAIL')
            if name != 'x04xp':
                failed = dict(logs)
                failed['tree-' + name + '-disabled'] = logs['tree-' + name + '-before']
                self.assertEqual(j.judge(name, rec, failed)['verdict'], 'FAIL')

    def test_functional_evidence(self):
        rec, logs = sample('7', 'xhci', 'x07ena')
        for field in ('os_audio', 'os_readback', 'mouse', 'kbd_tokens'):
            if field == 'mouse':
                continue
            self.assertNotEqual(j.judge('x07ena', dict(rec, **{field: [] if field == 'lines' else {}}), logs)['verdict'], 'PASS')
        failed = copy.deepcopy(rec)
        failed['os_audio']['x07ena-after']['heard'] = False
        self.assertEqual(j.judge('x07ena', failed, logs)['verdict'], 'FAIL')
        rec, logs = sample('xp', 'xhci', 'x05idle')
        self.assertEqual(j.judge('x05idle', dict(rec, idle_seconds=45), logs)['verdict'], 'FAIL')
        rec, logs = sample('2000', 'mixed', 'x20hcd')
        for ctrl in p.controllers('mixed'):
            failed = dict(logs)
            failed['report-x20hcd-after'] = failed['report-x20hcd-after'].replace(p.PCI[ctrl], 'ABSENT')
            self.assertNotEqual(j.judge('x20hcd', rec, failed)['verdict'], 'PASS')
        rec, logs = sample('2000', 'ohci', 'x06fs')
        misplaced = dict(logs)
        misplaced['tree-x06fs-hub'] = misplaced['tree-x06fs-hub'].replace(
            '3 | status=00000008 | problem=0 | USB\\VID_0627&PID_0001\\KBD',
            '2 | status=00000008 | problem=0 | USB\\VID_0627&PID_0001\\KBD')
        self.assertNotEqual(j.judge('x06fs', rec, misplaced)['verdict'], 'PASS')
        duplicate = dict(logs, **{'tree-x06fs-hub_2': logs['tree-x06fs-hub']})
        self.assertNotEqual(j.judge('x06fs', rec, duplicate)['verdict'], 'PASS')

    def test_commands_and_scripts(self):
        for system in p.SYSTEMS:
            for kind in p.SETS + (('mixed',) if system == '2000' else ()):
                text, outputs = scripts.generate(system, kind, r.rm.E0_GUEST)
                self.assertEqual(text.count('\n'), text.count('\r\n'))
                self.assertEqual(len(outputs), len(set(outputs.values())))
                for name in p.plan(system, kind):
                    self.assertIn('E0 LEG %s begin' % name, text)
                    self.assertIn('E0 LEG %s end' % name, text)
                    for stage in p.stages(name):
                        self.assertIn('tree-%s-%s ' % (name, stage), text)
                if system == '98se':
                    self.assertNotIn('plug audio', text)
                rig = object.__new__(r.OsLegs)
                rig.a = type('Args', (), dict(guest=system, controller=kind))()
                base = ['-device', 'qemu-xhci,id=xh,p2=4,p3=0', '-smp', '2']
                with patch.object(r.rm.Matrix, 'qemu_args', return_value=list(base)):
                    args = rig.qemu_args('test')
                for ctrl in p.controller_args(kind, system):
                    self.assertIn(ctrl, args)
                if system == '7':
                    self.assertEqual(args[args.index('-smp') + 1], '4')
                for dev in ('kbd', 'hkbd', 'hmouse'):
                    self.assertEqual(p.device(dev, kind, 'x06fs')['usb_version'], 1)
        self.assertEqual(p.binding('2000', 'ohci'), 'openhci')
        self.assertEqual(p.binding('2000', 'u0'), 'uhcd')
        with self.assertRaises(ValueError):
            p.plan('xp', 'mixed')

    def test_9x_ehci_topology_and_hid(self):
        for system in ('98se', 'me'):
            rig = object.__new__(r.OsLegs)
            rig.a = type('Args', (), dict(guest=system, controller='ehci'))()
            base = ['-device', 'qemu-xhci,id=xh,p2=4,p3=0', '-smp', '2']
            with patch.object(r.rm.Matrix, 'qemu_args', return_value=list(base)):
                args = rig.qemu_args('test')
            self.assertEqual(args, ['-smp', '2', '-device', 'usb-ehci,id=xh,addr=05'])
            self.assertEqual(p.controllers('ehci', system), ('ehci',))
            rig.qmp, rig.current, rig.plugged = None, 'x09reen', set()
            for name in ('kbd', 'mouse', 'hkbd', 'hmouse', 'nkbd', 'nmouse'):
                with patch.object(r.q, 'qmp') as qmp, patch.object(rig, 'note'):
                    rig.plug(name)
                spec = qmp.call_args.args[2]
                self.assertEqual(spec.get('usb_version'), 2)
                self.assertEqual(spec['bus'], 'xh.0')
        for system in ('2000', 'xp'):
            self.assertEqual(len(p.controller_args('ehci', system)), 4)
            self.assertTrue(p.controller_args('ehci', system)[0].startswith('ich9-usb-ehci1,'))
            self.assertEqual(p.pci('ehci', 'ehci', system), p.PCI['ehci'])
            text, _ = scripts.generate(system, 'ehci', r.rm.E0_GUEST)
            self.assertIn('havedisk', text)
            self.assertIn('DEV_293A', text)
            self.assertNotIn('usb_version', p.device('mouse', 'ehci', 'x09reen', system))

    def test_9x_ehci_skip(self):
        for system in ('98se', 'me'):
            self.assertIn('x06fs', p.skips(system, 'ehci'))
            self.assertNotIn('x06fs', p.plan(system, 'ehci'))
            text, _ = scripts.generate(system, 'ehci', r.rm.E0_GUEST)
            self.assertNotIn('E0 LEG x06fs', text)
            rec, logs = sample(system, 'ehci', 'x06fs')
            self.assertEqual(j.judge('x06fs', rec, logs)['verdict'], 'NOT READ')
            with tempfile.TemporaryDirectory() as folder:
                with open(os.path.join(folder, 'result.json'), 'w') as f:
                    json.dump(dict(guest=system, controller='ehci'), f)
                with patch('builtins.print'):
                    r.check(folder)
                with open(os.path.join(folder, 'check.json')) as f:
                    result = json.load(f)
                skips = [v for v in result['gaps'] if v['name'] == 'x06fs']
                self.assertEqual(len(skips), 1)
                skip = skips[0]
                self.assertEqual(skip['verdict'], 'NOT READ')
                with open(os.path.join(folder, 'check.txt')) as f:
                    self.assertIn('NOT READ x06fs: NOT READ by design', f.read())
        self.assertIn('x06fs', p.plan('98se', 'uhci'))
        self.assertIn('x06fs', p.plan('2000', 'ehci'))

    def test_9x_ehci_binding(self):
        for system in ('98se', 'me'):
            self.assertEqual(p.pci('ehci', 'ehci', system), r'PCI\VEN_8086&DEV_24CD')
            rec, logs = sample(system, 'ehci', 'x09reen')
            self.assertEqual(j.judge('x09reen', rec, logs)['verdict'], 'PASS')
            text, _ = scripts.generate(system, 'ehci', r.rm.E0_GUEST)
            self.assertIn('DEV_24CD', text)
            self.assertNotIn('DEV_293A', text)
            self.assertIn(' /ehci /yes', text)
            for replacement in ('usbehci', ''):
                wrong = {k: v.replace('rdcuehci', replacement) for k, v in logs.items()}
                self.assertNotEqual(j.judge('x09reen', dict(rec, ehci_driver='usbehci'), wrong)['verdict'], 'PASS')
            absent = {k: v.replace('DEV_24CD', 'DEV_293A') for k, v in logs.items()}
            self.assertNotEqual(j.judge('x09reen', rec, absent)['verdict'], 'PASS')

    def test_models(self):
        import models
        for kind in p.MODELS:
            systems = ('xp', '98se') if kind in ('x11psi', 'x13vl805') else (('7',) if kind == 'x14uac' else ('xp', '764'))
            for system in systems:
                with self.subTest(kind=kind, system=system):
                    rec, logs = model_sample(system, kind)
                    self.assertEqual(j.judge(kind, rec, logs)['verdict'], 'PASS')
                    for field in ('model', 'lines'):
                        self.assertNotEqual(j.judge(kind, dict(rec, **{field: [] if field == 'lines' else {}}), logs)['verdict'], 'PASS')
                    for key in ('begin', 'end'):
                        failed = copy.deepcopy(rec)
                        del failed['model'][key]
                        self.assertNotEqual(j.judge(kind, failed, logs)['verdict'], 'PASS')
                    for log in logs:
                        absent = dict(logs)
                        del absent[log]
                        if log.startswith(('tree-' + kind + '-' + p.stages(kind)[0], 'report-' + kind, kind + '-enum')):
                            self.assertNotEqual(j.judge(kind, rec, absent)['verdict'], 'PASS', log)
                    failed = copy.deepcopy(rec)
                    failed['model']['end'] = dict(usb='', d20ir_writes=0 if kind == 'x12pirq' else 1)
                    if kind != 'x14uac':
                        self.assertNotEqual(j.judge(kind, failed, logs)['verdict'], 'PASS')
                    text, outputs = scripts.generate(system, kind, r.rm.E0_GUEST)
                    self.assertIn('E0 LEG %s begin' % kind, text)
                    self.assertNotIn('RdcUsbQemu', text)
                    self.assertNotIn('plug audio', text if system == '98se' else '')
                    self.assertIn('report-' + kind, text)
                    rig = object.__new__(r.OsLegs)
                    rig.a = type('Args', (), dict(guest=system, controller=kind))()
                    rig.qemu, rig.dir = 'MODEL/qemu-system-x86_64.exe', 'WORK'
                    base = ['-machine', 'pc', '-device', 'qemu-xhci,id=xh,p2=4,p3=0',
                            '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1', '-smp', '2']
                    with patch.object(r.rm.Matrix, 'qemu_args', return_value=list(base)):
                        args = rig.qemu_args('test')
                    self.assertIn(models.controller(kind), args)
                    if kind.startswith('x12'):
                        self.assertEqual(args[args.index('-machine') + 1], 'q35')
                        medium = 'pide.1' if system == 'xp' else 'ide.1'
                        self.assertIn('ide-hd,drive=md0,bus=%s,unit=0' % medium, args)
                    self.assertEqual(text.count('\n'), text.count('\r\n'))
        rec, logs = model_sample('7', 'x14uac')
        for key, value in (('time', 130), ('stderr', '')):
            failed = copy.deepcopy(rec)
            failed['model']['audio_end'][key] = value
            self.assertNotEqual(j.judge('x14uac', failed, logs)['verdict'], 'PASS')
        for old, new in (('fb=1800', 'fb=0'), ('frames=2880000', 'frames=10'), ('bad=0', 'bad=1')):
            failed = copy.deepcopy(rec)
            failed['model']['audio_end']['stderr'] = failed['model']['audio_end']['stderr'].replace(old, new)
            self.assertNotEqual(j.judge('x14uac', failed, logs)['verdict'], 'PASS')
        failed = copy.deepcopy(rec)
        failed['model']['end']['trace'] = failed['model']['end']['trace'].replace('0x00087001', '0x00087801')
        self.assertEqual(j.judge('x14uac', failed, logs)['verdict'], 'FAIL')
        self.assertIn('x-low-speed', p.device('hmouse', 'x13vl805', 'x13vl805'))
        self.assertEqual(p.device('audio', 'x14uac', 'x14uac')['driver'], 'usb-uac')
        # QEMU refuses a usb-uac without a host audio backend: the leg's wav backend must be named.
        self.assertEqual(p.device('audio', 'x14uac', 'x14uac').get('audiodev'), 'e0snd')
        self.assertIn('x-port-speed=1:4', models.controller('x11psi'))
        self.assertIn('x-usb3-psi=0x04E00121+0x09C00122+0x13800123', models.controller('x11psi'))
        self.assertIn('x-psi-check=off', models.controller('x11psi'))
        self.assertEqual(p.device('hub', 'x13vl805', 'x13vl805')['tt'], 'single')
        self.assertIn('msix=off', models.controller('x12pirq'))
        self.assertIn('x-d20ir-reset=0x3210', ' '.join(models.extra('x12pirq')))
        self.assertIn('0x01E00023', models.controller('x13vl805'))

    def test_9x_setup_binding(self):
        for system in p.SYSTEMS:
            for kind in p.SETS + p.MODELS:
                rig = object.__new__(r.OsLegs)
                rig.a = type('Args', (), dict(guest=system, controller=kind))()
                rig.qmp, rig.layout = 1234, 'qwerty'
                rig.shot, rig.note = Mock(), Mock()
                watcher, screen = Mock(), Mock()
                enabled = system in ('98se', 'me') and p.controllers(kind, system) == ('xhci',)
                self.assertEqual(rig.nine_xhci(), enabled)
                with patch.object(r.q, 'send_chord') as key, patch.object(r.q, 'send_text') as text, patch.object(r.time, 'sleep'):
                    rig.setup_dialog(watcher, 'wizard', screen)
                    if enabled:
                        steps = r.rig98_plan.DRIVER_STEPS[system]
                        self.assertEqual([v.args[1] for v in key.call_args_list],
                                         [v for k, v, delay in steps if k == 'k'])
                        text.assert_called_once_with(1234, r'D:\PKG\98-ME', 'qwerty')
                        self.assertEqual(watcher.question_key, 'alt-n')
                        self.assertIn(r'D:\PKG\98-ME', rig.copy_dirs())
                        watcher.look9x.assert_not_called()
                        rig.setup_dialog(watcher, 'wizard', screen)
                        watcher.look9x.assert_called_once_with(screen)
                        text.assert_called_once()
                    else:
                        watcher.look9x.assert_called_once_with(screen)
                        key.assert_not_called()
                        text.assert_not_called()
                # Copy prompts before the first wizard use the watcher.
                rig.setup_walked = False
                with patch.object(r.q, 'send_text') as text:
                    rig.setup_dialog(watcher, 'copy-files', screen)
                    text.assert_not_called()
        # The shared matrix keeps its original default behaviour.
        watcher, screen = Mock(), Mock()
        r.rm.Matrix.setup_dialog(None, watcher, 'wizard', screen)
        watcher.look9x.assert_called_once_with(screen)

    def test_full_speed_hub_ids_published_by_rdc_xhci(self):
        rec, logs = sample('2000', 'xhci', 'x06fs')
        for stage in ('hub', 'nested'):
            key = 'tree-x06fs-' + stage
            logs[key] = logs[key].replace(r'USB\VID_0409&PID_55AA',
                                          r'USB\RDCUXHCI_HUB&VID_0409&PID_55AA')
        self.assertEqual(j.judge('x06fs', rec, logs)['verdict'], 'PASS')

    def test_setup_exit_restarts_to_cold_boot(self):
        for system in ('98se', 'me'):
            for controller in ('xhci', 'x11psi', 'x13vl805'):
                with self.subTest(system=system, controller=controller):
                    rig = object.__new__(r.OsLegs)
                    rig.a = SimpleNamespace(guest=system, controller=controller, cdrom=None)
                    rig.p = r.rm.run_e0.PROFILES[system]
                    rig.dir, rig.qemu = 'WORK', 'MODEL/qemu-system-x86_64.exe'
                    rig.disk, rig.medium = 'disk.qcow2', 'medium'
                    rig.qmp, rig.vnc, rig.capture_port = 1234, 100, 1238
                    rig.cur_leg, rig.cold_hub = None, False
                    for tag in ('setup', 'setup-r1', 'o0'):
                        args = rig.qemu_args(tag)
                        self.assertEqual(args[args.index('-action') + 1], 'reboot=shutdown')
                        for arg in p.controller_args(controller, system):
                            self.assertIn(arg, args)
                    self.assertEqual(rig.setup_exit(), 'rundll32.exe shell32.dll,SHExitWindowsEx 2')

    def test_leg_poweroff_and_qmp_loss(self):
        e0 = r.rm.run_e0
        for runner, watcher_module, watcher_attr in (
                (e0.Reading, e0.screens, 'Watcher'), (r.OsLegs, r.rm, 'Watch')):
            for case, exit_code, marker, advances in (
                    ('marker before watcher', 0, True, True),
                    ('slow clean exit', 0, True, True),
                    ('still running', None, True, False),
                    ('nonzero exit', 1, True, False),
                    ('no current marker', 0, False, False)):
                with self.subTest(runner=runner.__name__, case=case), tempfile.TemporaryDirectory() as work:
                    early = case == 'marker before watcher'
                    short_budget = runner is r.OsLegs and exit_code is None
                    rig = runner.__new__(runner)
                    rig.a = SimpleNamespace(guest='xp', controller='xhci', deadline=22 if short_budget else 300)
                    rig.p = {'family': 'nt', 'watch': 'xp'}
                    rig.names, rig.boots = ['leg'], ['setup']
                    rig.dir, rig.shots, rig.qmp, rig.layout, rig.t0 = work, work, 1234, 'qwerty', 90
                    rig.quiet_done = False
                    rig.max_boots = 2
                    rig.note, rig.shot = Mock(), Mock()
                    rig.copy_dirs = Mock(return_value=[])
                    Path(work, 'serial-setup.log').write_text('E0 POWEROFF\n', encoding='ascii')
                    proc, next_proc = Mock(returncode=None), Mock(returncode=0)
                    proc.poll.side_effect = lambda: proc.returncode
                    next_proc.poll.return_value = 0
                    watcher = Mock()
                    error = (e0.q.QmpError('QMP closed') if runner is e0.Reading
                             else ConnectionRefusedError('QMP closed'))
                    watcher.look.side_effect = error

                    def start(tag):
                        rig.boots.append(tag)
                        first = len(rig.boots) == 2
                        lines = 'E0 BOOT nt\nE0 EXIT install 0\n' if first else 'E0 END\n'
                        if early and first:
                            lines += 'E0 POWEROFF\n'
                        Path(rig.serial).write_text(lines, encoding='ascii')
                        return proc if first else next_proc

                    def wait(timeout):
                        if marker:
                            with open(rig.serial, 'a', encoding='ascii') as log:
                                log.write('E0 POWEROFF\n')
                        if exit_code is None or (case == 'slow clean exit' and timeout < 12):
                            raise subprocess.TimeoutExpired('qemu', timeout)
                        proc.returncode = exit_code
                        return exit_code

                    def wait_off(process, *args):
                        process.returncode = 0

                    rig.start = Mock(side_effect=start)
                    rig.wait_off = Mock(side_effect=wait_off)
                    proc.wait.side_effect = wait
                    with patch.object(watcher_module, watcher_attr, return_value=watcher), \
                            patch.object(e0.q, 'stop_qemu') as stop, \
                            patch.object(r.time, 'time', return_value=100), \
                            patch.object(r.time, 'monotonic', return_value=100), \
                            patch.object(r.time, 'sleep', side_effect=AssertionError('unexpected next poll')):
                        if advances:
                            self.assertTrue(rig.leg())
                            self.assertEqual(rig.start.call_count, 2)
                            self.assertEqual(stop.call_args_list, [call(proc, rig.qmp), call(next_proc, rig.qmp)])
                        else:
                            with self.assertRaises(type(error)) as caught:
                                rig.leg()
                            self.assertIs(caught.exception, error)
                            self.assertEqual(rig.start.call_count, 1)
                            stop.assert_called_once_with(proc, rig.qmp)
                    if early:
                        watcher.look.assert_not_called()
                        proc.wait.assert_not_called()
                        if runner is r.OsLegs:
                            rig.wait_off.assert_called_once_with(proc, 90)
                        else:
                            rig.wait_off.assert_called_once_with(proc)
                    else:
                        watcher.look.assert_called_once_with()
                        proc.wait.assert_called_once_with(timeout=12 if short_budget else 30)
                        rig.wait_off.assert_not_called()

    def test_move_mouse_selects_the_only_usb_mouse(self):
        rig = r.OsLegs.__new__(r.OsLegs)
        rig.qmp = 1234
        for current in (False, True):
            with self.subTest(current=current):
                calls = Mock()
                calls.query.return_value = [
                    dict(name='QEMU PS/2 Mouse', index=1, current=not current),
                    dict(name='QEMU HID Mouse', index=3, current=current)]
                with patch.object(r.q, 'qmp', calls.query), patch.object(r.q, 'hmp', calls.select), \
                        patch.object(r.rm.run_e0.Reading, 'move_mouse', calls.measure):
                    rig.move_mouse('probe')
                expected = [call.query(rig.qmp, 'query-mice')]
                if not current:
                    expected.append(call.select(rig.qmp, 'mouse_set 3'))
                self.assertEqual(calls.mock_calls, expected + [call.measure('probe')])

    def test_move_mouse_rejects_missing_or_ambiguous_usb_mouse(self):
        rig = r.OsLegs.__new__(r.OsLegs)
        rig.qmp = 1234
        for count in (0, 2):
            with self.subTest(count=count):
                mice = [dict(name='QEMU PS/2 Mouse', index=1, current=True)]
                mice += [dict(name='QEMU HID Mouse', index=i, current=False) for i in range(2, 2 + count)]
                with patch.object(r.q, 'qmp', return_value=mice), patch.object(r.q, 'hmp') as select, \
                        patch.object(r.rm.run_e0.Reading, 'move_mouse') as measure:
                    with self.assertRaisesRegex(RuntimeError, '^expected one USB mouse for probe, got %d$' % count):
                        rig.move_mouse('probe')
                select.assert_not_called()
                measure.assert_not_called()

    def test_xp_pirq_install_script_bounds_retry(self):
        for kind in ('x12pirq', 'x12pirqoff'):
            with self.subTest(kind=kind):
                script, _ = scripts.generate('xp', kind, r.rm.E0_GUEST)
                self.assertEqual(script.count('RDCUINST.EXE'), 1)
                self.assertEqual(script.count('shutdown -r -f -t 0'), 1)
                steps = [r'if exist C:\E0\XTRIED.ON goto off',
                         r'ren C:\E0\XRETRY.ON XTRIED.ON',
                         r'set XF=C:\E0\INST2',
                         'RDCUINST.EXE',
                         r'E0EXIT.BAT %XI% save',
                         r'E0SEND.BAT %XI% %XF%.LOG',
                         r'E0SEND.BAT %XI%-out %XF%.TXT',
                         'if "%XRC%"=="0" goto installed',
                         'if "%XRC%"=="3" goto installed',
                         'if "%XI%"=="install-retry" goto off',
                         'if not "%XRC%"=="4" goto off',
                         r'echo x>C:\E0\XRETRY.ON',
                         'E0 RESTART install>COM1',
                         'shutdown -r -f -t 0',
                         ':installed\r\necho x>C:\\E0\\X01.ON']
                positions = [script.index(step) for step in steps]
                self.assertEqual(positions, sorted(positions))

    def test_xp_pirq_install_gates_measurement_boot(self):
        cases = [(code, retry_code, restart, clean, advances, {}) for
                 code, retry_code, restart, clean, advances in (
                     ('0', None, False, True, True), ('3', None, False, True, True),
                     ('2', None, False, True, False), (None, None, False, True, False),
                     ('4', None, False, True, False), ('4', None, True, False, False),
                     ('4', '3', True, True, True), ('4', '0', True, True, True),
                     ('4', '4', True, True, False), ('4', '2', True, True, False),
                     ('4', None, True, True, False))]
        cases += [
            ('4', None, True, True, False, dict(early_retry=True)),
            ('4', None, True, True, False, dict(no_poweroff=True)),
            ('4', None, True, True, False, dict(reversed_markers=True)),
            ('4', '3', True, True, True, dict(qmp_loss=True)),
            ('4', None, True, False, False, dict(qmp_loss=True)),
            ('4', None, True, True, False, dict(restart_exit=1)),
            ('4', '3', True, True, True, dict(restart_delay=120)),
            ('4', None, True, True, False, dict(restart_delay=120, deadline=100)),
            ('4', None, True, True, False, dict(deadline_before_wait=True)),
            ('4', None, True, True, False, dict(restart_delay=100, deadline=100)),
        ]
        for kind in ('x12pirq', 'x12pirqoff'):
            for code, retry_code, restart, clean, advances, options in cases:
                with self.subTest(kind=kind, code=code, retry=retry_code, restart=restart,
                                  clean=clean, **options), tempfile.TemporaryDirectory() as work:
                    early_retry = options.get('early_retry', False)
                    no_poweroff = options.get('no_poweroff', False)
                    reversed_markers = options.get('reversed_markers', False)
                    qmp_loss = options.get('qmp_loss', False)
                    restart_exit = options.get('restart_exit', 0)
                    restart_delay = options.get('restart_delay', 0)
                    deadline = options.get('deadline', 600)
                    deadline_before_wait = options.get('deadline_before_wait', False)
                    restart_wait = min(420, deadline)
                    times_out = not clean or restart_delay > restart_wait
                    waits_for_restart = (restart and not early_retry and not no_poweroff
                                         and not reversed_markers and not deadline_before_wait)
                    starts_retry = (waits_for_restart and not times_out and restart_exit == 0
                                    and restart_delay < deadline)
                    now = 10000
                    rig = object.__new__(r.OsLegs)
                    rig.a = SimpleNamespace(guest='xp', controller=kind, deadline=deadline)
                    rig.p = {'family': 'nt', 'watch': 'xp'}
                    rig.names, rig.boots = [kind], []
                    rig.quiet_done = False
                    rig.dir, rig.shots, rig.qmp, rig.layout = work, work, 1234, 'qwerty'
                    rig.t0 = 10000
                    rig.copy_dirs, rig.note, rig.on_line, rig.shot = Mock(), Mock(), Mock(), Mock()

                    def attempt(name, status, reboot):
                        lines = ['E0 BOOT nt', 'E0 PHASE 1 ' + name]
                        if status is not None:
                            lines.append('E0 EXIT %s %s' % (name, status))
                        for log in (name, name + '-out'):
                            lines += ['E0 LOG-BEGIN ' + log, log + ' contents', 'E0 LOG-END ' + log]
                        if reboot:
                            lines.append('E0 RESTART install')
                        return lines + ['E0 POWEROFF']

                    boots = [attempt('install', code, restart)]
                    if early_retry:
                        boots[0].insert(-1, 'E0 EXIT install-retry 3')
                    if no_poweroff:
                        boots[0].pop()
                    if reversed_markers:
                        boots[0].remove('E0 RESTART install')
                        boots[0].insert(0, 'E0 RESTART install')
                    if starts_retry:
                        boots.append(attempt('install-retry', retry_code, False))
                    if advances:
                        boots.append(['E0 END', 'E0 POWEROFF'])

                    processes = []

                    def start(tag):
                        lines = boots[len(rig.boots)]
                        rig.boots.append(tag)
                        initial = lines[:1] if qmp_loss and tag == 'o0' else lines
                        Path(rig.serial).write_text('\n'.join(initial) + '\n', encoding='ascii')
                        proc = Mock(returncode=None)
                        proc.poll.side_effect = lambda: proc.returncode
                        processes.append(proc)

                        def wait(*, timeout):
                            nonlocal now
                            if restart_delay > timeout or not clean:
                                raise subprocess.TimeoutExpired('qemu', timeout)
                            now += restart_delay
                            proc.returncode = restart_exit
                            return restart_exit

                        proc.wait.side_effect = wait
                        return proc

                    def wait_off(proc, _timeout):
                        proc.returncode = 0

                    def on_line(line, _watcher):
                        nonlocal now
                        if no_poweroff and line == 'E0 RESTART install':
                            processes[0].returncode = 0
                        if deadline_before_wait and line == 'E0 POWEROFF':
                            now = rig.t0 + deadline

                    def look():
                        # The final markers arrive while the watcher is using QMP.
                        Path(rig.serial).write_text('\n'.join(boots[0]) + '\n', encoding='ascii')
                        raise r.q.QmpError('connection closed')

                    def stop_qemu(proc, _qmp):
                        proc.returncode = 0

                    rig.start = Mock(side_effect=start)
                    rig.on_line.side_effect = on_line
                    rig.wait_off = Mock(side_effect=wait_off)
                    watcher = Mock()
                    if qmp_loss:
                        watcher.look.side_effect = look
                        rig.shot.side_effect = r.q.QmpError('connection closed')
                    with (patch.object(r.rm, 'Watch', return_value=watcher),
                          patch.object(r.q, 'stop_qemu', side_effect=stop_qemu) as stop,
                          patch.object(r.time, 'time', side_effect=lambda: now),
                          patch.object(r.time, 'monotonic', return_value=1000),
                          patch.object(r.time, 'sleep')):
                        self.assertEqual(rig.leg(), advances)
                        self.assertEqual(rig.boots, ['o%d' % i for i in range(len(boots))])
                    self.assertEqual(stop.call_args_list, [call(proc, rig.qmp) for proc in processes])
                    if waits_for_restart:
                        processes[0].wait.assert_called_once_with(timeout=restart_wait)
                        self.assertEqual(rig.wait_off.call_count, len(boots) - 1)
                        if times_out:
                            rig.note.assert_called_with(
                                'measurement boot blocked: install restart not observed within %.1f s' % restart_wait)
                        elif restart_exit:
                            rig.note.assert_called_with('measurement boot blocked: install restart did not complete')
                        elif restart_delay == deadline:
                            rig.note.assert_called_with(
                                'measurement boot blocked: run deadline reached before the install retry')
                        elif retry_code is None:
                            rig.note.assert_called_with('measurement boot blocked: ' +
                                                        j.pirq_install_block(rig.all_lines())[1])
                    else:
                        processes[0].wait.assert_not_called()
                        self.assertEqual(rig.wait_off.call_count, len(boots) - int(no_poweroff or deadline_before_wait))
                    if deadline_before_wait:
                        rig.note.assert_called_with(
                            'measurement boot blocked: run deadline reached before waiting for the install restart')
                    if reversed_markers:
                        rig.note.assert_called_with(
                            'measurement boot blocked: install did not report a unique restart after exit 4')
                    if qmp_loss:
                        watcher.look.assert_called_once()
                        rig.shot.assert_not_called()
                    if early_retry:
                        rig.note.assert_called_with(
                            'measurement boot blocked: retry exit reported on the first install boot')
                    if no_poweroff:
                        rig.note.assert_called_with('measurement boot blocked: install restart did not complete')
                    processed = [boots[0][:1]] + boots[1:] if qmp_loss else boots
                    markers = [line for boot in processed for line in boot if line.startswith('E0 ')]
                    self.assertEqual([c.args[0] for c in rig.on_line.call_args_list], markers)
                    tags = ['install', 'install-out']
                    if starts_retry:
                        tags += ['install-retry', 'install-retry-out']
                    self.assertEqual(rig.logs(), {tag: tag + ' contents' for tag in tags})

    def test_xp_pirq_saved_install_block_takes_precedence(self):
        restart = ['E0 EXIT install 4', 'E0 RESTART install', 'E0 POWEROFF']
        for kind in ('x12pirq', 'x12pirqoff'):
            rec, logs = model_sample('xp', kind)
            evidence = rec['lines'][1:]
            for exits, verdict, reason in (
                    (['E0 EXIT install 4'], 'FAIL', 'manual steps remain'),
                    (['E0 EXIT install 2'], 'FAIL', 'install exited 2'),
                    ([], 'NOT READ', 'unique exit code'),
                    (['E0 EXIT install 4', 'E0 EXIT install 0'], 'NOT READ', 'unique exit code'),
                    (['E0 EXIT install 0 unexpected'], 'NOT READ', 'unique exit code'),
                    (['E0 EXIT install 6-or-more'], 'NOT READ', 'unique exit code'),
                    (['E0 EXIT install 0', 'E0 RESTART install'], 'NOT READ', 'unexpected install restart'),
                    (['E0 RESTART install', 'E0 EXIT install 4'], 'NOT READ', 'unique restart after exit 4'),
                    (restart, 'NOT READ', 'no retry exit was recorded'),
                    (restart + ['E0 RESTART install'], 'NOT READ', 'unique restart after exit 4'),
                    (restart + ['E0 EXIT install-retry 3'], 'PASS', None),
                    (restart + ['E0 EXIT install-retry 0'], 'PASS', None),
                    (restart + ['E0 EXIT install-retry 4'], 'FAIL', 'retry exited 4'),
                    (restart + ['E0 EXIT install-retry 2'], 'FAIL', 'retry exited 2'),
                    (restart + ['E0 EXIT install-retry 3 unexpected'], 'NOT READ', 'unique exit'),
                    (restart + ['E0 EXIT install-retry 6-or-more'], 'NOT READ', 'unique exit'),
                    (restart + ['E0 EXIT install-retry 4', 'E0 EXIT install-retry 3'],
                     'NOT READ', 'retry did not report a unique exit'),
                    (['E0 EXIT install-retry 3'] + restart, 'NOT READ', 'did not follow'),
                    (['E0 EXIT install 4', 'E0 EXIT install-retry 3'], 'NOT READ', 'unique restart')):
                with self.subTest(kind=kind, exits=exits):
                    rec['lines'] = exits + evidence
                    result = j.judge(kind, rec, logs)
                    self.assertEqual(result['verdict'], verdict)
                    if reason is not None:
                        self.assertEqual(len(result['detail']), 1)
                        self.assertIn(reason, result['detail'][0])
                    if reason in ('retry exited 4', 'no retry exit was recorded'):
                        for tag in ('install', 'install-out', 'install-retry', 'install-retry-out'):
                            self.assertIn('logs/' + tag + '.txt', result['detail'][0])
                    if verdict == 'PASS':
                        key = 'tree-' + kind + '-plugged'
                        unbound = dict(logs, **{key: logs[key].replace('problem=0', 'problem=28')})
                        self.assertEqual(j.judge(kind, rec, unbound)['verdict'], 'FAIL')

    def test_pirq_stick_and_mouse_on_distinct_ports(self):
        for leg in ('x12pirq', 'x12pirqoff'):
            with self.subTest(leg=leg):
                rig = object.__new__(r.OsLegs)
                rig.a = type('Args', (), dict(guest='xp', controller=leg))()
                rig.qmp, rig.current, rig.stick = 1234, leg, 'STICK'
                rig.plugged, rig.note = set(), Mock()
                with patch.object(r.q, 'qmp') as qmp:
                    rig.plug('stick')
                    rig.plug('mouse')
                devices = [c.args[2] for c in qmp.call_args_list if c.args[1] == 'device_add']
                self.assertEqual([(d['id'], d['bus'], d['port']) for d in devices],
                                 [('e0stick', 'xh.0', '2'), ('e0mouse', 'xh.0', '3')])
                self.assertEqual(rig.plugged, {'stick', 'mouse'})

    def test_rdc_composite_ids_preserve_parent_interface_and_identity_checks(self):
        inbox = r'USB\VID_46F4&PID_0002\COMP'
        rdc = r'USB\RDCUXHCI_COMPOSITE&VID_46F4&PID_0002\COMP'
        for system, name in (('xp', 'x04xp'), ('7', 'x07ena')):
            with self.subTest(system=system):
                rec, logs = sample(system, 'xhci', name)
                rdc_logs = {key: value.replace(inbox, rdc) for key, value in logs.items()}
                self.assertEqual(j.judge(name, rec, rdc_logs)['verdict'], 'PASS')
                stage = 'replug' if system == 'xp' else 'after'
                key = 'tree-' + name + '-' + stage
                tree = rdc_logs[key]
                parent = next(line for line in tree.splitlines() if rdc in line)
                for invalid in (tree + '\n' + parent.replace(rdc, rdc + '2'),
                                tree.replace(rdc, rdc + '2'),
                                tree.replace(rdc, rdc.replace('0002', '0003')),
                                tree.replace(rdc, rdc.replace('0002', '0002&MI_01')),
                                tree.replace('&MI_00', '&REV_0001')):
                    self.assertEqual(j.judge(name, rec, dict(rdc_logs, **{key: invalid}))['verdict'],
                                     'FAIL')

    def test_rdc_vl805_hub_id_preserves_subtree_and_link_checks(self):
        rec, logs = model_sample('xp', 'x13vl805')
        key = 'tree-x13vl805-hub'
        rdc = r'USB\RDCUXHCI_HUB&VID_0409&PID_55AB'
        tree = logs[key].replace(r'USB\VID_0409&PID_55AB', rdc)
        logs[key] = tree
        self.assertEqual(j.judge('x13vl805', rec, logs)['verdict'], 'PASS')
        for invalid in (tree.replace(rdc, rdc.replace('55AB', '55AA')),
                        '\n'.join(line for line in tree.splitlines() if r'\MOUSE |' not in line)):
            self.assertNotEqual(j.judge('x13vl805', rec, dict(logs, **{key: invalid}))['verdict'],
                                'PASS')
        rec['model']['end']['usb'] = rec['model']['end']['usb'].replace('1.5 Mb/s', '12 Mb/s')
        self.assertNotEqual(j.judge('x13vl805', rec, logs)['verdict'], 'PASS')

    def test_exit4_requires_9x_xhci_binding(self):
        cases = [(system, kind, p.plan(system, kind)[0])
                 for system in p.SYSTEMS for kind in p.SETS]
        cases += [('98se', kind, kind) for kind in ('x11psi', 'x13vl805')]
        for system, kind, name in cases:
            rec, logs = model_sample(system, kind) if kind in p.MODELS else sample(system, kind, name)
            rec['lines'][0] = 'E0 EXIT install 4'
            permitted = system in ('98se', 'me') and p.controllers(kind, system) == ('xhci',)
            self.assertEqual(j.judge(name, rec, logs)['verdict'], 'PASS' if permitted else 'NOT READ')
            if permitted:
                for replacement in ('', 'wrong.sys'):
                    bad = {k: v.replace('rdcuxhci.sys', replacement) for k, v in logs.items()}
                    self.assertNotEqual(j.judge(name, rec, bad)['verdict'], 'PASS')
                bad = {k: v.replace('problem=0', 'problem=28') for k, v in logs.items()}
                self.assertEqual(j.judge(name, rec, bad)['verdict'], 'FAIL')

    def test_xp_q35_base_profile(self):
        for kind in ('x12pirq', 'x12pirqoff'):
            rig = object.__new__(r.OsLegs)
            rig.a = type('Args', (), dict(guest='xp', controller=kind))()
            rig.qemu, rig.dir = 'MODEL/qemu-system-x86_64.exe', 'WORK'
            base = ['-machine', 'pc', '-device', 'qemu-xhci,id=xh,p2=4,p3=0',
                    '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
                    '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1',
                    '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
            with patch.object(r.rm.Matrix, 'qemu_args', return_value=base):
                args = rig.qemu_args('test')
            for value in ('q35-pcihost.pci-hole64-size=0',
                          'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off',
                          'piix3-ide,id=pide,bus=pcie.0,addr=0x1e',
                          'ide-hd,drive=hd0,bus=pide.0,unit=0,bootindex=0,lcyls=1024,lheads=255,lsecs=63',
                          'ide-hd,drive=md0,bus=pide.1,unit=0',
                          'ide-cd,drive=cd0,bus=pide.0,unit=1'):
                self.assertIn(value, args)
            self.assertFalse(any('bus=ide.' in v for v in args))
            self.assertLess(args.index('piix3-ide,id=pide,bus=pcie.0,addr=0x1e'),
                            args.index('ide-hd,drive=hd0,bus=pide.0,unit=0,bootindex=0,lcyls=1024,lheads=255,lsecs=63'))

    def test_old_topologies(self):
        import oldlegs
        for kind in ('uhci', 'ohci', 'ich9'):
            for stage in ('rootfs', 'rootls', 'hub'):
                spec = oldlegs.spec(kind, stage)
                self.assertEqual(spec['service'], 'rdcuehci')
                self.assertEqual(spec['inf'], 'rdcuehcw.inf')
                devices = ' '.join(spec['devices'])
                self.assertNotIn('usb-storage', devices)
                if stage in ('rootls', 'hub'):
                    self.assertIn('x-low-speed=on', devices)
                if stage == 'hub':
                    self.assertIn('port=1.1', devices)
                    self.assertIn('port=1.2', devices)
        self.assertEqual(len(oldlegs.spec('mixed', 'names')['ctl']), 6)

    def test_source_format(self):
        for filename in os.listdir(HERE):
            if not filename.endswith(('.py', '.md')):
                continue
            with open(os.path.join(HERE, filename), 'rb') as f:
                data = f.read()
            self.assertTrue(all(b in (9, 10, 13) or 32 <= b < 127 for b in data), filename)
            self.assertEqual(data.count(b'\n'), data.count(b'\r\n'), filename)


from uasp_selftest import UaspTests


if __name__ == '__main__':
    unittest.main()
