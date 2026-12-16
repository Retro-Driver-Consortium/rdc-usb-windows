"""UASP rig checks only; no driver host test or guest reading."""
import copy
import os
import unittest
from unittest.mock import patch
import uasp
import plan


def evidence():
    lines=['E0 EXIT signing-cert 0 0','E0 EXIT signing-bcdedit 0','E0 EXIT install 0',
           'E0 EXIT uasp-update 0','E0 LEG x50uasp begin','E0 LOG-BEGIN tree-x50uasp-cold',
           'E0 LOG-END tree-x50uasp-cold','E0 EXIT x50uasp-probe 0',
           'E0 LOG-BEGIN x50uasp-probe','E0 LOG-END x50uasp-probe','E0 LEG x50uasp end']
    text=['OS 6.1.7601 64','HCD rdcuxhci STARTED','UAS UASPStor STARTED',
          'DISK UASPTEST01 VERIFIED','FORMAT PASS']
    text+=['ROUND %d 16777216 PASS' % n for n in range(1,5)]
    text+=['PROBE COMPLETE']
    rows=['1 | status=00000008 | problem=0 | PCI\\VEN_1B36&DEV_000D\\0 | HCD',
          '3 | status=00000008 | problem=0 | USB\\VID_174C&PID_5106\\UASPTEST01 | UAS']
    return dict(lines=lines), {'x50uasp-probe':'\n'.join(text), 'tree-x50uasp-cold':'\n'.join(rows)}


class UaspTests(unittest.TestCase):
    def test_complete(self):
        rec,logs=evidence()
        self.assertEqual(uasp.judge(rec,logs)['verdict'],'PASS')

    def test_missing_each_marker(self):
        rec,logs=evidence()
        for marker in logs['x50uasp-probe'].splitlines():
            with self.subTest(marker=marker):
                changed=dict(logs)
                changed['x50uasp-probe']=changed['x50uasp-probe'].replace(marker,'')
                self.assertNotEqual(uasp.judge(rec,changed)['verdict'],'PASS')
        for line in rec['lines']:
            self.assertNotEqual(uasp.judge(dict(lines=[v for v in rec['lines'] if v!=line]),logs)['verdict'],'PASS')

    def test_no_disk_code10_compare(self):
        rec,logs=evidence()
        for reason in ('no unique UASP disk','UAS not started on UASPStor (including Code 10)', 'compare round 2 failed'):
            changed=dict(logs, **{'x50uasp-probe':'FAIL '+reason})
            self.assertEqual(uasp.judge(rec,changed)['verdict'],'FAIL')
        for problem in (10,31):
            changed=dict(logs)
            changed['tree-x50uasp-cold']=logs['tree-x50uasp-cold'].replace('problem=0','problem=%d'%problem)
            self.assertEqual(uasp.judge(rec,changed)['verdict'],'FAIL')

    def test_silent(self):
        self.assertEqual(uasp.judge({}, {})['verdict'],'NOT READ')

    def test_refusals(self):
        rec,logs=evidence()
        logs['x50uasp-report']='USB host controller (0)\nInstance ID: PCI\\VEN_1B36&DEV_000D\\0\nOpened as: door\nUsbdxV1Answered 1\nXferShortRefused 7\n(2 of 320 nonzero.)'
        self.assertEqual(uasp.judge(rec,logs)['verdict'],'FAIL')
        logs['x50uasp-report']=logs['x50uasp-report'].replace('XferShortRefused 7','XferShortRefused 0')
        self.assertEqual(uasp.judge(rec,logs)['verdict'],'PASS')

    def test_unified_report_uses_only_the_selected_controller_log(self):
        rec, logs = evidence()
        report = (
            'RDC USB Tree 0.1.8.0 - report\r\nMade by: /report\r\n\r\n'
            'USB host controllers (2)\r\n========================\r\n'
            'Controller 1 of 2: QEMU xHCI\r\n'
            '  Instance ID: PCI\\VEN_1B36&DEV_000D\\0\r\nrdcuxhci driver log\r\n'
            '    UsbdxV1Answered 1\r\n    (1 of 320 nonzero.)\r\n'
            'Controller 2 of 2: Other xHCI\r\n'
            '  Instance ID: PCI\\VEN_1B36&DEV_000E\\0\r\nrdcuxhci driver log\r\n'
            '    XferShortRefused 7\r\n    (1 of 320 nonzero.)\r\n'
            "Setup's log\r\n===========\r\n    XferShortRefused 8\r\n"
            'The device tree\r\n===============\r\nEnd of the report.\r\n'
        )
        logs['x50uasp-report'] = report
        reading = uasp.judge(rec, logs)
        self.assertEqual(reading['verdict'], 'PASS')
        self.assertTrue(reading['counters']['readable'])
        self.assertEqual(reading['counters']['UsbdxV1Answered'], 1)
        logs['x50uasp-report'] = report.replace('    UsbdxV1Answered 1', '    XferShortRefused 1')
        self.assertEqual(uasp.judge(rec, logs)['verdict'], 'FAIL')

    def test_plan_and_script(self):
        self.assertEqual(plan.plan('764','x50uasp'),('x50uasp',))
        for system in plan.SYSTEMS:
            with self.assertRaises(ValueError): plan.plan(system,'x50uasp')
        self.assertIn('p3=4',plan.controller_args('x50uasp')[0])
        text=uasp.script()
        self.assertIn('update %XC%:\\PKG\\nt-x64\\rdcuxhci.inf',text)
        self.assertIn('testsigning on',text)
        self.assertIn('uasp_bind.ps1 %XC%',text)
        with open(os.path.join(os.path.dirname(__file__),'uasp_bind.ps1')) as f:
            self.assertIn(uasp.HWID,f.read())
        self.assertLess(text.index(':bind'),text.index(':read'))
        self.assertIn('usb-uas-storejet',uasp.devices('run.raw')[-1])
        self.assertNotIn('scsi-hd',uasp.devices('run.raw'))

    def test_cold_args(self):
        import run_x98os as r
        from types import SimpleNamespace
        rig=object.__new__(r.OsLegs)
        rig.a=SimpleNamespace(guest='764',controller='x50uasp')
        rig.qemu,rig.dir='MODEL/qemu-system-x86_64.exe','WORK'
        base=['-device','qemu-xhci,id=xh,p2=4,p3=0']
        with patch.object(r.rm.Matrix,'qemu_args',return_value=base):
            args=rig.qemu_args('cold')
        self.assertIn('qemu-xhci,id=xh,p2=4,p3=4',args)
        self.assertIn(uasp.devices(os.path.join('WORK','uas.raw'))[-1],args)

    def test_missing_cli(self):
        import run_x98os as r
        argv=['run_x98os.py','one','--guest','764','--controller','x50uasp',
              '--base','missing','--package','missing','--e0cm','missing',
              '--work','unused','--port','47400']
        with patch('sys.argv',argv), patch.object(r,'OsLegs') as rig, patch('builtins.print'):
            self.assertEqual(r.main(),4)
            rig.assert_not_called()

    def test_missing_inputs(self):
        from types import SimpleNamespace
        a=SimpleNamespace(base='base',qemu='model',package='pkg',rdcudev='tools',uasp_pack=None)
        self.assertIn('external UASP pack missing',uasp.missing(a))
        a.uasp_pack='pack'
        with patch('os.path.isdir',return_value=True), patch('os.path.isfile',return_value=False):
            self.assertIn('base missing',uasp.missing(a))
            self.assertIn('UASP driver missing',uasp.missing(a))
