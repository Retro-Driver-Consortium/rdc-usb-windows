"""The host self-test of the Thunderbolt and USB4 readings' checks
(tb_eval.py), of inst_run.py --tb's and tb_9x.py's switches and machine,
and of the guest legs' names (guest/TLEG.CMD, guest/TLEG9.BAT,
guest/T9RUN.BAT, guest/T9ST.BAT). No guest, no QEMU. Python 3, standard
library only.

  python test_tb_eval.py
"""

import argparse
import contextlib
import io
import os
from pathlib import Path
import re
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import tb_eval as T   # noqa: E402

GUEST = os.path.join(HERE, 'guest')
E0_GUEST = os.path.join(HERE, '..', 'guest')

VER_XP = 'Microsoft Windows XP [Version 5.1.2600]\narch x86'
VER_2000 = 'Microsoft Windows 2000 [Version 5.00.2195]\narch x86'
VER_7X64 = 'Microsoft Windows [Version 6.1.7601]\narch AMD64'
VER_VISTA = 'Microsoft Windows [Version 6.0.6002]\narch x86'
VER_81 = 'Microsoft Windows [Version 6.3.9600]\narch x86'
VER_10OLD = 'Microsoft Windows [Version 10.0.18363.418]\narch x86'
VER_10 = 'Microsoft Windows [Version 10.0.19045.2965]\narch x86'
VER_98 = 'Windows 98 [Version 4.10.2222]'
VER_ME = 'Windows Millennium [Version 4.90.3000]'

TREE = ('0 | status=0180200A | problem=0 | HTREE\\ROOT\\0 | root\n'
        '1 | status=0180200A | problem=0 | PCI\\VEN_8086&DEV_7000&SUBSYS_00000000&REV_00\\3&13C0B0C5&0&08 | ISA\n'
        '1 | status=0180200A | problem=0 | PCI\\VEN_1B36&DEV_0001&SUBSYS_00000000&REV_00\\3&13C0B0C5&0&48 | Bridge\n'
        '1 | status=01806400 | problem=28 | PCI\\VEN_1AF4&DEV_1002\\3&13C0B0C5&0&20 | Unknown\n'
        '1 | status=0180200A | problem=0 | PCI\\VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01\\3&20 | USB 3 Controller (Red Hat QEMU xHCI) (RDC)\n'
        '2 | status=0180200A | problem=0 | USB\\RDCUXHCI_ROOT_HUB\\5&1 | Root Hub\n'
        '3 | status=0180200A | problem=0 | USB\\VID_0627&PID_0001\\5&2 | Keyboard\n')


def svc_text(name, state, image='x'):
    if state is None:
        return 'service %s: not opened, error 1060\n' % name
    return ('service %s: state %d (1 stopped, 4 running), win32 exit 0, service exit 0\n'
            'service %s: type 1, start 0, error control 1, image %s, display name y\n'
            % (name, state, name, image))


def bridge_text(section, problem=0, started=True):
    t = ('device PCI\\VEN_1B36&DEV_0001&SUBSYS_00000000&REV_00\\3&13C0B0C5&0&48\n'
         '  status = %s, problem = %d (%s)\n'
         '  service = pci\n' % ('0180200A' if started else '01802400', problem,
                                'started' if started else 'not started'))
    t += '  driver key HKLM\\SYSTEM\\CurrentControlSet\\Control\\Class\\{x}\\0003:\n'
    if section:
        t += '    InfSection = "%s"\n' % section
    t += '    InfPath = "oem7.inf"\n'
    return t + 'RDCUDEV: no present device starts with PCI\\VEN_1B36&DEV_000C\n'


MK_NONE = ('ERROR: The system was unable to find the specified registry key or value.\n'
           'marks-exit 1\nERROR: The system was unable to find the specified registry key or value.\n'
           'params-exit 1\n')
MK_DENIED = 'ERROR: Access is denied.\nmarks-exit 1\nERROR: Access is denied.\nparams-exit 1\n'
MK_MARKED = ('HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\rdcumark\\Marks\n'
             '    RDCUCM1    REG_SZ    x\nmarks-exit 0\n'
             'HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\rdcumark\\Parameters\n'
             '    RdcUsbMarkLogBytes    REG_DWORD    0x40000\nparams-exit 0\n')
# The uninstall left the Parameters key with the service's other value and
# no log bound: the key is there still, though RdcUsbMarkLogBytes is not.
PARAMS_RESTART = ('HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\rdcumark\\Parameters\n'
                  '    RdcUsbMarkRestart    REG_DWORD    0x1\n')
MK_PARAMS_RESTART = ('ERROR: The system was unable to find the specified registry key or value.\n'
                     'marks-exit 1\n' + PARAMS_RESTART + 'params-exit 0\n')
MK_LOGSIZE = 'mark-log-size 1024\n'


def tb_nt(svcs, bridge=None, oem=(), drivers=(), store=(), folder=(), local=(), mk=MK_NONE,
          mkexe='RDCUMARK.EXE'):
    t = ''
    for n in ('rdcucm', 'rdcupfw', 'rdcupff', 'rdcumark', 'rdcunet'):
        img = 'C:\\WINDOWS\\system32\\' + mkexe if n == 'rdcumark' else 'x'
        t += '--- svc %s\n%s' % (n, svc_text(n, svcs.get(n), img))
    t += '--- bridge\n' + (bridge if bridge is not None else bridge_text(''))
    t += '--- oem\n' + ''.join(x + '\n' for x in oem or ('File Not Found',))
    t += '--- drivers\n' + ''.join(x + '\n' for x in drivers or ('File Not Found',))
    t += '--- store rdcunet\n' + ''.join(x + '\n' for x in store or ('File Not Found',))
    t += '--- install folder\n' + ''.join(x + '\n' for x in folder or ('File Not Found',))
    t += '--- local copy\n' + ''.join(x + '\n' for x in local or ('File Not Found',))
    t += '--- mk\n' + mk + '--- marklog\n' + MK_LOGSIZE
    return t


LIST_XP = (
    'Experimental support for Thunderbolt / USB4\n'
    '  /thunderbolt: installed without asking.\n\n'
    'Find controllers and devices above 4 GB (RDCUPFW.SYS): Windows 2000 and\nXP\n\n'
    'Thunderbolt networking\n\nSupported devices:\n'
    '  PCI standard PCI-to-PCI bridge\n    PCI\\VEN_1B36&DEV_0001&SUBSYS_0\\3&0&48\n'
    '    INF rdcucmf.inf; driver pci 5.1.2600.5512; Add tunnel-port filter\n'
    '  Universal Serial Bus (USB) Controller\n    PCI\\VEN_1B36&DEV_000D\\3&0&50\n'
    '    INF rdcuxhci.inf; driver none; Install\n')
LIST_X64 = LIST_XP.replace('Find controllers and devices above 4 GB (RDCUPFW.SYS): Windows 2000 and\nXP\n\n', '')
LIST_9X = (
    'Experimental support for Thunderbolt / USB4\n'
    '  /thunderbolt: installed without asking.\n\n'
    'Find controllers and devices above 4 GB (RDCUPFW.VXD): Windows 98 SE and ME\n\n'
    'Thunderbolt networking\n\nSupported devices:\n'
    '  PCI Universal Serial Bus\n    PCI\\VEN_1B36&DEV_000D\\BUS_00&DEV_03&FUNC_00\n'
    '    INF rdcuxhci.inf; driver none; Install\n')


OUT_INSTALL_NT = (
    'Package: D:\\PKG\\\nFolder:  D:\\PKG\\nt-x86\n\n'
    'Experimental support for Thunderbolt / USB4\n'
    '  No Thunderbolt / USB4 controller found. Some machines only activate the\n'
    '  controller if a device is plugged in or via a BIOS setting. Answer Y only\n'
    '  /thunderbolt: installed without asking.\n\n'
    'Staged rdcuxhci.inf as oem5.inf.\nStaged rdcucm.inf as oem6.inf.\n'
    'The Thunderbolt safe-removal mark service rdcumark is installed and running:\n  "C:\\x"\n'
    '\nThe Thunderbolt driver is staged: when the controller appears, Windows\n'
    'installs it automatically. Then run INSTALL.BAT again so the Thunderbolt\nports get their filter too.\n')
LOG_INSTALL_NT = ('thunderbolt: present 0, router not listed 0, installed 0, asked 0, default 0, include 1, intel 0\n'
                  'rdcupfw: chosen 1\n'
                  'mark service: end-of-run action 1 (RdcUsbCmSafeEject in force 1)\n')
OUT_UPDATE_NT = 'rdcuxhci.inf is already staged, as oem5.inf.\nrdcucm.inf is already staged, as oem6.inf.\n'


def install_nt(ver=VER_XP, pfw='rdcupfw', tbnet=False):
    """A whole install reading on NT as the guest sends it, every check
    passing."""
    up = {'rdcucm': 4, 'rdcumark': 4}
    if pfw:
        up[pfw] = 4
    drv = ['rdcucm.sys', 'rdcuxhci.sys'] + (['rdcupfw.sys'] if pfw else [])
    lines = ['R PHASE 1 tb-install', 'R EXIT install 3', 'R PHASE 2 tb-update-uninstall', 'R EXIT selftest 0',
             'R EXIT update 0', 'R EXIT uninstall 3', 'R PHASE 3 tb-afterrestart', 'R END']
    x64 = T.system(ver)[4] == 'amd64'
    local = ['C:\\WINDOWS\\RDCUSB\\FCA0479D\\rdcuxhci.sys',
             'C:\\WINDOWS\\RDCUSB\\FCA0479D\\rdcuhlpr.sys',
             'C:\\WINDOWS\\RDCUSB\\FCA0479D\\nt\\rdcucmf.inf'] if not x64 else [
             'C:\\WINDOWS\\RDCUSB\\FCA0479D\\rdcuxhci.sys']
    whole = LIST_X64 if x64 else LIST_XP
    exe = 'RDCUMK64.EXE' if x64 else 'RDCUMARK.EXE'
    out_install = OUT_INSTALL_NT
    log_install = LOG_INSTALL_NT if pfw else LOG_INSTALL_NT.replace('rdcupfw: chosen 1\n', '')
    oem_ins = ['oem1.inf', 'oem5.inf', 'oem6.inf']
    store = []
    if tbnet:
        out_install += ('Staged rdcunet.inf as oem8.inf.\n'
                        'Thunderbolt networking turned on (RdcUsbCmNet 1): the network adapter appears\n'
                        'after restart.\n')
        oem_ins.append('oem8.inf')
        up['rdcunet'] = None
        img = T.net_image(T.system(ver))
        store = ['C:\\WINDOWS\\System32\\DriverStore\\FileRepository\\rdcunet.inf_x86_neutral_1\\' + img]
    logs = {
        'ver': ver,
        'tree-before': TREE, 'tree-boot': TREE, 'tree-update': TREE, 'tree-afterrestart': TREE,
        'out-install': out_install, 'log-install': log_install,
        'out-list-whole': whole, 'out-selftest': 'RDCUMARK 0.1.0.0 self-test\nok  a\n\n12 checks, 0 failures\n',
        'tb-install': tb_nt({'rdcucm': 1, 'rdcumark': 4}, bridge_text('CmF.Dev'), oem_ins, drv, store,
                            local=local, mkexe=exe),
        'tb-boot': tb_nt(up, bridge_text('CmF.Dev'), oem_ins, drv, store, local=local, mkexe=exe),
        'out-update': OUT_UPDATE_NT,
        'tb-update': tb_nt(up, bridge_text('CmF.Dev'), oem_ins, drv, store),
        'tb-afterrestart': tb_nt({}, bridge_text('PCI_DRV'), ['oem1.inf'], ['rdcuxhci.sys.bak'][:0]),
        'setupapi-install': ('[2026/01/01 10:00:00 1234.5]\n#-199 Executing "x" with command line: y\n'
                             '#I022 Found "x" in C:\\WINDOWS\\inf\\oem8.inf; rdcunet.inf\n'),
    }
    if tbnet:
        lines = ['R EXIT list-e2-plain 0', 'R EXIT list-e2-tbnet 0'] + lines
        logs.update({
            'out-list-e2-plain': 'Thunderbolt networking\n  /list: it would be asked:\n',
            'log-list-e2-plain': 'tbnet: asked 0, chosen 0, include 0\n',
            'out-list-e2-tbnet': 'Thunderbolt networking\n  /tbnet: turned on without asking.\n',
            'log-list-e2-tbnet': 'tbnet: asked 0, chosen 1, include 1\n',
        })
    return lines, logs


def named(cs):
    return dict((c[0], c[1]) for c in cs)


class Parts(unittest.TestCase):
    def test_system(self):
        self.assertEqual(T.system(VER_XP), ('nt', 5, 1, 2600, 'x86'))
        self.assertEqual(T.system(VER_2000), ('nt', 5, 0, 2195, 'x86'))
        self.assertEqual(T.system(VER_7X64), ('nt', 6, 1, 7601, 'amd64'))
        self.assertEqual(T.system(VER_98), ('9x', 4, 10, 2222, 'x86'))
        self.assertEqual(T.system(VER_ME)[0], '9x')
        self.assertIsNone(T.system('no version here'))

    def test_pfw_expect(self):
        self.assertEqual(T.pfw_expect(T.system(VER_98)), 'vxd')
        self.assertEqual(T.pfw_expect(T.system(VER_ME)), 'vxd')
        self.assertEqual(T.pfw_expect(T.system(VER_2000)), 'rdcupfw')
        self.assertEqual(T.pfw_expect(T.system(VER_XP)), 'rdcupfw')
        self.assertEqual(T.pfw_expect(T.system('Microsoft Windows [Version 6.1.7601]\narch x86')), 'rdcupfw')
        self.assertEqual(T.pfw_expect(T.system('Microsoft Windows [Version 6.2.9200]\narch x86')), 'rdcupff')
        self.assertEqual(T.pfw_expect(T.system(VER_81)), 'rdcupff')
        self.assertEqual(T.pfw_expect(T.system(VER_10)), 'rdcupff')
        self.assertIsNone(T.pfw_expect(T.system(VER_10OLD)))
        self.assertIsNone(T.pfw_expect(T.system(VER_7X64)))
        self.assertIsNone(T.pfw_expect(T.system('Microsoft Windows [Version 5.2.3790]\narch x86')))
        self.assertIsNone(T.pfw_expect(None))

    def test_mark_system_and_net_image(self):
        self.assertTrue(T.mark_system(T.system(VER_2000)))
        self.assertTrue(T.mark_system(T.system(VER_7X64)))
        self.assertTrue(T.mark_system(T.system(VER_10)))
        self.assertFalse(T.mark_system(T.system(VER_98)))
        self.assertFalse(T.mark_system(T.system('Microsoft Windows [Version 10.1.1]\narch x86')))
        self.assertEqual(T.net_image(T.system(VER_XP)), 'rdcunet.sys')
        self.assertEqual(T.net_image(T.system(VER_7X64)), 'rdcunet.sys')
        self.assertEqual(T.net_image(T.system(VER_81)), 'rdcunet6.sys')
        self.assertEqual(T.net_image(T.system(VER_10)), 'rdcunet6.sys')
        self.assertEqual(T.net_image(T.system(VER_98)), 'rdcunet.sys')

    def test_svc(self):
        self.assertEqual(T.svc(svc_text('rdcucm', None)), 'absent')
        self.assertEqual(T.svc(svc_text('rdcucm', 4)), 4)
        self.assertEqual(T.svc(svc_text('rdcucm', 1)), 1)
        self.assertEqual(T.svc('service x: not opened, error 5'), 'error 5')
        self.assertIsNone(T.svc(''))
        self.assertTrue(T.present(1))
        self.assertFalse(T.present('absent'))

    def test_problems(self):
        p = T.problems(TREE)
        self.assertEqual(len(p), 7)
        self.assertEqual(p['PCI\\VEN_1AF4&DEV_1002\\3&13C0B0C5&0&20'], 28)
        worse = TREE.replace('problem=0 | PCI\\VEN_1B36&DEV_0001', 'problem=39 | PCI\\VEN_1B36&DEV_0001')
        self.assertEqual(len(T.new_problems(TREE, worse)), 1)
        self.assertEqual(T.new_problems(TREE, TREE), [])
        new = TREE + '2 | status=01806400 | problem=10 | ROOT\\NEW\\0000 | New\n'
        self.assertEqual(T.new_problems(TREE, new), ['ROOT\\NEW\\0000=10'])
        self.assertIsNone(T.new_problems(None, TREE))
        self.assertIsNone(T.new_problems('nothing', TREE))

    def test_staged(self):
        s = T.staged(OUT_INSTALL_NT + 'rdcunet.inf is already staged, as oem9.inf.\n')
        self.assertEqual(s['rdcucm.inf'], 'oem6.inf')
        self.assertEqual(s['rdcunet.inf'], 'oem9.inf')
        self.assertEqual(T.already_staged(OUT_UPDATE_NT)['rdcucm.inf'], 'oem6.inf')
        self.assertEqual(T.already_staged(OUT_INSTALL_NT), {})
        self.assertEqual(T.oem_list('oem1.inf\nOEM6.INF\nFile Not Found\n'), set(['oem1.inf', 'oem6.inf']))

    def test_bridge(self):
        b = T.bridge(bridge_text('CmF.Dev'))
        self.assertEqual(len(b), 1)
        self.assertEqual(b[0][1:], (0, True, 'CmF.Dev'))
        b = T.bridge(bridge_text('', problem=39, started=False))
        self.assertEqual(b[0][1:], (39, False, ''))
        self.assertEqual(T.bridge('RDCUDEV: no present device starts with PCI\\VEN_1B36&DEV_0001\n'), [])

    def test_setupapi(self):
        xp = '[a]\n#I1 x\n[b]\n#E361 rdcunet.inf failed\n[c]\n#I2 rdcunet.inf\n'
        secs = T.setupapi_sections(xp, 'rdcunet')
        self.assertEqual(len(secs), 2)
        self.assertEqual(len([l for s in secs for l in T.setupapi_errors(s)]), 1)
        v = ('>>>  [Setup Import Driver Package - C:\\x\\rdcunet.inf]\n!!!  sto: failed\n'
             '<<<  [Exit status: FAILURE(0x1)]\n>>>  [Other]\n<<<  [Exit status: SUCCESS]\n')
        secs = T.setupapi_sections(v, 'rdcunet')
        self.assertEqual(len(secs), 1)
        self.assertEqual(len(T.setupapi_errors(secs[0])), 2)

    def test_text(self):
        self.assertTrue(T.has('a  b\nc', 'a b c'))
        self.assertTrue(T.has_path('x C:\\TBV\\nopfw\\nt-x86\\cm\\RDCUP\nFW.SYS', 'nt-x86\\cm\\RDCUPFW.SYS'))
        self.assertFalse(T.has_path('nt-x86\\cm\\RDCUPFW.VXD', 'nt-x86\\cm\\RDCUPFW.SYS'))
        self.assertEqual(T.static_vxd('"StaticVxD"="RDCUPFW.VXD"\npfw-read\n'), (True, 'RDCUPFW.VXD'))
        self.assertEqual(T.static_vxd('pfw-read\n'), (True, None))
        self.assertEqual(T.static_vxd('"StaticVxD"="RDCUPFW.VXD"\n'), (False, 'RDCUPFW.VXD'))
        self.assertEqual(T.static_vxd(''), (False, None))
        self.assertIsNone(T.listing('--- a\n--- b\nx\n', 'a'))
        self.assertIsNone(T.listing('--- b\nx\n', 'a'))
        self.assertEqual(T.listing('--- a\nFile Not Found\n', 'a'), ['file not found'])
        self.assertEqual(T.listing('--- a\nC:\\RDCUSB\\98-ME\\RDCUCM.INF\nRDCUPFW.VXD\noem5.inf\n', 'a'),
                         ['c:\\rdcusb\\98-me\\rdcucm.inf', 'rdcupfw.vxd', 'oem5.inf'])
        self.assertIsNone(T.listing('--- a\nAccess is denied.\n', 'a'))
        self.assertIsNone(T.listing('--- a\noem5.inf\nParameter format not correct - "x".\n', 'a'))
        t = '--- a\n1\n--- b\n2\n3\n'
        self.assertEqual(T.section(t, 'b'), '2\n3')
        self.assertTrue(T.has_section(t, 'a'))
        self.assertFalse(T.has_section(t, 'c'))
        self.assertEqual(T.exit_code(['R EXIT install 1', 'R EXIT install 3'], 'nt', 'install'), '3')
        self.assertEqual(T.exit_code(['E0 EXIT pkg-nopfw 1 '], '9x', 'pkg-nopfw'), '1')
        self.assertIsNone(T.exit_code(['R EXIT install-xhci 0'], 'nt', 'install'))

    def test_vxd(self):
        self.assertEqual(T.values('"RdcUsbPfwResult"="1"\n"RdcUsbPfwVersion"="RDCUPFW.VXD 0.1.0.0"\n'),
                         {'rdcusbpfwresult': 1, 'rdcusbpfwversion': 'RDCUPFW.VXD 0.1.0.0'})
        self.assertTrue(T.vxd_step('--- pfw\n' + VXD_STEP + 'pfw-read\n'))
        self.assertIsNone(T.vxd_step('--- pfw\npfw-read\n'))
        self.assertFalse(T.vxd_step(VXD_STEP.replace('"RdcUsbPfwResult"="1"', '"RdcUsbPfwResult"="5"')))
        self.assertFalse(T.vxd_step(VXD_STEP.replace('"RdcUsbPfwFunctions"="31"', '"RdcUsbPfwFunctions"="0"')))
        self.assertFalse(T.vxd_step(VXD_STEP.replace('RDCUPFW.VXD 0.1.0.0', 'OTHER.VXD')))

    def test_mark(self):
        mk = T.reader(MK_NONE)
        self.assertFalse(T.marks_listed(mk))
        self.assertTrue(T.key_gone(mk, 'marks'))
        self.assertTrue(T.key_gone(mk, 'params'))
        self.assertEqual(T.log_limit(mk), T.MARK_LOG_DEFAULT)
        # Any other failure (access denied) is not the key being absent: it
        # may hide marks, a key left behind or a bound not read.
        mk = T.reader(MK_DENIED)
        self.assertIsNone(T.marks_listed(mk))
        self.assertIsNone(T.key_gone(mk, 'marks'))
        self.assertIsNone(T.log_limit(mk))
        mk = T.reader('marks-exit 1\nparams-exit 1\n')
        self.assertIsNone(T.marks_listed(mk))
        self.assertIsNone(T.key_gone(mk, 'params'))
        self.assertIsNone(T.log_limit(mk))
        # A key read whole that is there and holds no value is still there:
        # the uninstall is to remove the key, not only its values.
        mk = T.reader('HKEY_LOCAL_MACHINE\\x\nmarks-exit 0\nHKEY_LOCAL_MACHINE\\y\nparams-exit 0\n')
        self.assertFalse(T.marks_listed(mk))
        self.assertFalse(T.key_gone(mk, 'marks'))
        self.assertFalse(T.key_gone(mk, 'params'))
        # A key left behind with another value is not gone either, though
        # the value the reading once asked about is: the whole key is read.
        mk = T.reader(MK_PARAMS_RESTART)
        self.assertTrue(T.key_gone(mk, 'marks'))
        self.assertFalse(T.key_gone(mk, 'params'))
        self.assertEqual(T.log_limit(mk), T.MARK_LOG_DEFAULT)
        # XP's reg.exe writes the not-found answer this way (capital E, two
        # spaces, no full stop), as the E5 smoke's reading sent it.
        mk = T.reader('Error:  The system was unable to find the specified registry key or value\n'
                      'marks-exit 1\nError:  Access is denied.\nparams-exit 1\n')
        self.assertFalse(T.marks_listed(mk))
        self.assertIsNone(T.log_limit(mk))
        self.assertIsNone(T.reader(''))
        self.assertEqual(T.reader('reg-not-there\n'), {})
        mk = T.reader(MK_MARKED)
        self.assertTrue(T.marks_listed(mk))
        self.assertEqual(T.log_limit(mk), 0x40000)
        self.assertFalse(T.key_gone(mk, 'params'))
        self.assertIsNone(T.marks_listed(None))
        self.assertEqual(T.log_size('--- marklog\nmark-log-size 1024\n'), 1024)
        self.assertEqual(T.log_size('--- marklog\nmark-log-size -1\n'), -1)
        self.assertIsNone(T.log_size('--- marklog\n'))
        self.assertTrue(T.selftest_ok('ok  a\n12 checks, 0 failures\n'))
        self.assertFalse(T.selftest_ok('FAIL a\n12 checks, 1 failures\n'))
        self.assertFalse(T.selftest_ok('FAIL a\n12 checks, 0 failures\n'))
        self.assertEqual(T.image_of('service rdcumark: type 1, start 0, error control 1, image C:\\x\\RDCUMK64.EXE, '
                                    'display name y\n'), 'C:\\x\\RDCUMK64.EXE')
        self.assertIsNone(T.image_of('service rdcumark: not opened, error 1060\n'))

    def test_rows(self):
        b = T.bus_rows(TREE)
        self.assertEqual(len(b), 3)
        self.assertEqual(b['USB\\RDCUXHCI_ROOT_HUB\\5&1'], (2, '0180200A', 0))
        self.assertEqual(T.rows_changed(TREE, TREE), [])
        self.assertEqual(len(T.rows_changed(TREE, TREE.replace('problem=0 | USB\\VID_0627', 'problem=10 | USB\\VID_0627'))), 1)
        gone = TREE.replace('3 | status=0180200A | problem=0 | USB\\VID_0627&PID_0001\\5&2 | Keyboard\n', '')
        self.assertEqual(len(T.rows_changed(TREE, gone)), 1)
        self.assertIsNone(T.rows_changed('', TREE))
        self.assertIsNone(T.rows_changed('nothing', TREE))

    def test_list_parts(self):
        self.assertEqual(T.list_parts(LIST_XP, T.system(VER_XP)),
                         {'cm': True, 'bus': True, 'filter': True, 'pfw': True})
        self.assertEqual(T.list_parts(LIST_X64, T.system(VER_7X64)),
                         {'cm': True, 'bus': True, 'filter': True, 'pfw': True})
        self.assertEqual(T.list_parts(LIST_9X, T.system(VER_98)),
                         {'cm': True, 'bus': True, 'filter': True, 'pfw': True})
        self.assertFalse(T.list_parts(LIST_9X.replace('Experimental support', 'x'), T.system(VER_98))['cm'])
        self.assertFalse(T.list_parts(LIST_XP.replace('Add tunnel-port filter', 'x'), T.system(VER_XP))['filter'])
        self.assertFalse(T.list_parts(LIST_9X + '    INF rdcucmf.inf; driver pci; Add tunnel-port filter\n',
                                      T.system(VER_98))['filter'])
        self.assertFalse(T.list_parts(LIST_X64 + 'Find controllers and devices above 4 GB (RDCUPFW.SYS)\n',
                                      T.system(VER_7X64))['pfw'])
        self.assertIsNone(T.list_parts(None, T.system(VER_XP)))
        self.assertEqual(T.helper_count('--- local copy\nC:\\W\\R\\rdcuhlpr.sys\nC:\\W\\R\\nt\\x.inf\n'), 1)
        self.assertEqual(T.helper_count('--- local copy\nFile Not Found\n'), 0)
        self.assertIsNone(T.helper_count('--- local copy\n'))

    def test_verdict(self):
        self.assertEqual(T.verdict([['a', True, ''], ['b', True, '']]), ('PASS', []))
        self.assertEqual(T.verdict([['a', True, ''], ['b', None, ''], ['c', False, '']]), ('FAIL', ['b', 'c']))


def pkg_nt():
    lines = ['R PHASE 1 tb-pkg', 'R EXIT list-whole 0', 'R EXIT copy-nopfw 0', 'R EXIT pkg-nopfw 1',
             'R EXIT pkg-nomark 1', 'R EXIT pkg-nocm 1', 'R END']
    logs = {
        'ver': VER_XP, 'tree-before': TREE, 'tree-after': TREE,
        'out-list-whole': LIST_XP,
        'out-pkg-nopfw': ("Cannot continue: The Thunderbolt / USB4 driver's PCI-port filter is missing; unzip this\n"
                          "release's package again: C:\\TBV\\nopfw\\nt-x86\\cm\\RDCUPFW.SYS\n"),
        'out-pkg-nomark': ("Cannot continue: The Thunderbolt / USB4 driver's safe-removal mark service is missing; "
                           "unzip this release's package again: C:\\TBV\\nomark\\tools\\rdcumark\\RDCUMARK.EXE\n"),
        'out-pkg-nocm': ("Cannot continue: This package has no Thunderbolt / USB4 driver (rdcucm.sys), but holds a "
                         "file of its support; unzip this release's package again: "
                         "C:\\TBV\\nocm\\tools\\rdcumark\\RDCUMARK.EXE\n"),
        'tb-after': tb_nt({}),
    }
    return lines, logs


def pkg_9x():
    lines = ['E0 PHASE 1 tb-pkg', 'E0 EXIT list-whole 0 ', 'E0 EXIT pkg-nopfw 1 ', 'E0 EXIT list-nocm 0 ', 'E0 END']
    logs = {
        'ver': VER_98, 'tree-before': TREE, 'tree-after': TREE,
        'out-list-whole': LIST_9X,
        'out-pkg-nopfw': ("Cannot continue: The Thunderbolt / USB4 driver's PCI-port filter is missing; unzip this "
                          "release's package again: C:\\TBV\\NOPFW\\98-ME\\CM\\RDCUPFW.VXD\n"),
        'out-list-nocm': 'This package has no Thunderbolt / USB4 driver (rdcucm.sys); continuing\nwithout it.\n',
        'tb-after': '--- pfw\n--- install folder\nFile not found\n--- system\nFile not found\n',
    }
    return lines, logs


class Pkg(unittest.TestCase):
    def test_nt_pass(self):
        lines, logs = pkg_nt()
        cs = T.checks(lines, logs, 'pkg', 'nt')
        self.assertEqual(T.verdict(cs), ('PASS', []), cs)

    def test_nt_failures(self):
        for change, name in (
                (lambda li, lo: li.__setitem__(3, 'R EXIT pkg-nopfw 0'), 'nopfw-exit-1'),
                (lambda li, lo: lo.__setitem__('out-pkg-nopfw', lo['out-pkg-nopfw'].replace('RDCUPFW.SYS', 'X')),
                 'nopfw-refused'),
                (lambda li, lo: lo.__setitem__('out-pkg-nomark', lo['out-pkg-nocm']), 'nomark-refused'),
                (lambda li, lo: lo.__setitem__('out-pkg-nocm', lo['out-pkg-nomark']), 'nocm-refused'),
                (lambda li, lo: li.__setitem__(1, 'R EXIT list-whole 1'), 'whole-list-exit-0'),
                (lambda li, lo: lo.__setitem__('out-list-whole', lo['out-list-whole'] +
                                               'This package has no Thunderbolt / USB4 driver (rdcucm.sys); '),
                 'whole-no-missing-cm-note'),
                (lambda li, lo: lo.__setitem__('out-list-whole',
                                               lo['out-list-whole'].replace('INF rdcuxhci.inf', 'INF x')),
                 'whole-list-parts'),
                (lambda li, lo: lo.__setitem__('tb-after', tb_nt({'rdcucm': 1})), 'nothing-changed-no-cm-service'),
                (lambda li, lo: lo.__setitem__('tb-after', tb_nt({}, folder=['C:\\RDCUSB\\RDCUINST.EXE'])),
                 'nothing-changed-no-install-folder'),
                (lambda li, lo: lo.__setitem__('tree-after', TREE.replace('problem=0 | PCI\\VEN_8086',
                                                                          'problem=10 | PCI\\VEN_8086')),
                 'nothing-changed-no-new-problem'),
                (lambda li, lo: lo.pop('out-pkg-nocm'), 'nocm-refused')):
            lines, logs = pkg_nt()
            change(lines, logs)
            cs = named(T.checks(lines, logs, 'pkg', 'nt'))
            self.assertIsNot(cs[name], True, name)
            self.assertEqual(T.verdict(T.checks(lines, logs, 'pkg', 'nt'))[0], 'FAIL', name)

    def test_x64(self):
        # nt-x64 has no XHCIPFW file and its mark service is RDCUMK64.EXE
        # (inst_part_tb_file): no copy without XHCIPFW is run.
        lines, logs = pkg_nt()
        lines = [l for l in lines if 'nopfw' not in l]
        logs.pop('out-pkg-nopfw')
        logs['ver'] = VER_7X64
        logs['out-list-whole'] = LIST_X64
        for k in ('out-pkg-nomark', 'out-pkg-nocm'):
            logs[k] = logs[k].replace('RDCUMARK.EXE', 'RDCUMK64.EXE')
        cs = T.checks(lines, logs, 'pkg', 'nt')
        self.assertEqual(T.verdict(cs), ('PASS', []), cs)
        self.assertNotIn('nopfw-refused', named(cs))
        logs['out-pkg-nocm'] = logs['out-pkg-nocm'].replace('RDCUMK64.EXE', 'RDCUMARK.EXE')
        self.assertFalse(named(T.checks(lines, logs, 'pkg', 'nt'))['nocm-refused'])
        lines.append('R EXIT pkg-nopfw 0')
        self.assertFalse(named(T.checks(lines, logs, 'pkg', 'nt'))['nopfw-not-run'])

    def test_unread_after(self):
        for after in ('', tb_nt({}).replace('--- install folder\nFile Not Found\n', '--- install folder\n')):
            lines, logs = pkg_nt()
            logs['tb-after'] = after
            self.assertEqual(T.verdict(T.checks(lines, logs, 'pkg', 'nt'))[0], 'FAIL', repr(after[:20]))

    def test_9x_pass_and_fail(self):
        lines, logs = pkg_9x()
        cs = T.checks(lines, logs, 'pkg', '9x')
        self.assertEqual(T.verdict(cs), ('PASS', []), cs)
        self.assertNotIn('nomark-refused', named(cs))
        logs['out-pkg-nopfw'] = logs['out-pkg-nopfw'].replace('RDCUPFW.VXD', 'RDCUPFW.SYS')
        self.assertFalse(named(T.checks(lines, logs, 'pkg', '9x'))['nopfw-refused'])
        lines, logs = pkg_9x()
        logs['out-list-nocm'] = 'Cannot continue: x\n'
        self.assertFalse(named(T.checks(lines, logs, 'pkg', '9x'))['nocm-goes-on'])


class InstallNt(unittest.TestCase):
    def test_pass_xp(self):
        lines, logs = install_nt()
        cs = T.checks(lines, logs, 'install', 'nt')
        self.assertEqual(T.verdict(cs), ('PASS', []), cs)
        self.assertIn('boot-pfw-service-rdcupfw', named(cs))

    def test_pass_10_filter_role(self):
        lines, logs = install_nt(VER_10, 'rdcupff')
        cs = T.checks(lines, logs, 'install', 'nt')
        self.assertEqual(T.verdict(cs), ('PASS', []), cs)
        self.assertIn('boot-pfw-service-rdcupff', named(cs))

    def test_pass_x64_no_pfw(self):
        lines, logs = install_nt(VER_7X64, None)
        cs = named(T.checks(lines, logs, 'install', 'nt'))
        self.assertTrue(cs['install-pfw-not-offered'])
        self.assertNotIn('install-pfw-chosen', cs)
        logs['log-install'] += 'rdcupfw: chosen 1\n'
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['install-pfw-not-offered'])

    def test_wrong_pfw_role(self):
        lines, logs = install_nt(VER_10, 'rdcupfw')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['boot-pfw-service-rdcupff'])

    def test_mark_action(self):
        lines, logs = install_nt()
        logs['log-install'] = logs['log-install'].replace('action 1', 'action 2')
        cs = named(T.checks(lines, logs, 'install', 'nt'))
        self.assertFalse(cs['install-mark-action'])
        # rdcucm not registered after the run: the end removes (2), and
        # rdcumark is then to be absent.
        lines, logs = install_nt()
        logs['log-install'] = logs['log-install'].replace('action 1', 'action 2')
        logs['tb-install'] = logs['tb-install'].replace(svc_text('rdcucm', 1), svc_text('rdcucm', None))
        logs['tb-boot'] = logs['tb-boot'].replace(svc_text('rdcumark', 4, 'C:\\WINDOWS\\system32\\RDCUMARK.EXE'),
                                                  svc_text('rdcumark', None))
        cs = named(T.checks(lines, logs, 'install', 'nt'))
        self.assertTrue(cs['install-mark-action'])
        self.assertTrue(cs['boot-mark-absent'])
        self.assertNotIn('boot-mark-running', cs)
        # Installed but not running after the cold start.
        lines, logs = install_nt()
        logs['tb-boot'] = logs['tb-boot'].replace(svc_text('rdcumark', 4, 'C:\\WINDOWS\\system32\\RDCUMARK.EXE'),
                                                  svc_text('rdcumark', 1, 'C:\\WINDOWS\\system32\\RDCUMARK.EXE'))
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['boot-mark-running'])
        # Safe eject off: remove.
        lines, logs = install_nt()
        logs['log-install'] = logs['log-install'].replace('in force 1', 'in force 0')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['install-mark-action'])

    def test_bridge(self):
        for b, why in ((bridge_text(''), 'no InfSection'), (bridge_text('CmF.Dev', 39, False), 'problem'),
                       ('RDCUDEV: no present device starts with PCI\\VEN_1B36&DEV_0001\n', 'none')):
            lines, logs = install_nt()
            logs['tb-boot'] = tb_nt({'rdcucm': 4, 'rdcumark': 4, 'rdcupfw': 4}, b, ['oem1.inf', 'oem5.inf', 'oem6.inf'])
            self.assertIsNot(named(T.checks(lines, logs, 'install', 'nt'))['boot-bridge-filter'], True, why)
        lines, logs = install_nt()
        logs['tb-afterrestart'] = logs['tb-afterrestart'].replace('PCI_DRV', 'CmF.Dev6')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['afterrestart-bridge-unfiltered'])

    def test_e5_e6_e7(self):
        lines, logs = install_nt()
        logs['out-install'] += T.NO_CM_NOTE + '\n'
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['install-no-missing-cm-note'])
        lines, logs = install_nt()
        logs['out-list-whole'] = logs['out-list-whole'].replace('INF rdcuxhci.inf', 'INF x')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['install-list-parts'])
        lines, logs = install_nt()
        logs['tb-install'] = logs['tb-install'].replace('rdcuhlpr.sys', 'x.rdcuhlpr.sys')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['install-local-helper-once'])
        lines, logs = install_nt()
        logs['tb-boot'] = tb_nt({'rdcucm': 4, 'rdcumark': 4, 'rdcupfw': 4}, bridge_text('CmF.Dev'),
                                ['oem1.inf', 'oem5.inf', 'oem6.inf'], mk=MK_MARKED)
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['boot-mark-no-marks'])
        lines, logs = install_nt()
        logs['tb-boot'] = logs['tb-boot'].replace('mark-log-size 1024', 'mark-log-size 999999')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['boot-mark-log-within'])
        # -1 is RINFO.VBS's "log not there": a plain guest writes none, so
        # nothing can exceed the bound.
        lines, logs = install_nt()
        logs['tb-boot'] = logs['tb-boot'].replace('mark-log-size 1024', 'mark-log-size -1')
        self.assertTrue(named(T.checks(lines, logs, 'install', 'nt'))['boot-mark-log-within'])
        lines, logs = install_nt()
        logs['tb-boot'] = logs['tb-boot'].replace('RDCUMARK.EXE', 'RDCUMK64.EXE')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['boot-mark-image'])
        lines, logs = install_nt()
        logs['out-selftest'] = logs['out-selftest'].replace('12 checks, 0 failures', '12 checks, 3 failures')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['boot-mark-selftest'])
        lines, logs = install_nt()
        logs['tb-afterrestart'] = tb_nt({}, bridge_text('PCI_DRV'), ['oem1.inf'], mk=MK_MARKED)
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['afterrestart-mark-keys-gone'])
        lines, logs = install_nt()
        logs['tree-update'] = TREE.replace('problem=0 | USB\\VID_0627', 'problem=10 | USB\\VID_0627')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['update-xhci-rows-unchanged'])
        # The 64-bit system's local copy holds no helper.
        lines, logs = install_nt(VER_7X64, None)
        logs['tb-install'] = logs['tb-install'].replace('--- local copy\n',
                                                        '--- local copy\nC:\\W\\R\\FCA0479D\\rdcuhlpr.sys\n')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['install-local-helper-once'])

    def test_e5_denied_is_not_absent(self):
        # reg.exe's exit 1 can mean access denied, not the key being not
        # there: E5 must not read that as no marks, the default bound or the
        # keys gone, so the reading cannot pass.
        lines, logs = install_nt()
        logs['tb-boot'] = tb_nt({'rdcucm': 4, 'rdcumark': 4, 'rdcupfw': 4}, bridge_text('CmF.Dev'),
                                ['oem1.inf', 'oem5.inf', 'oem6.inf'], mk=MK_DENIED)
        cs = named(T.checks(lines, logs, 'install', 'nt'))
        self.assertIsNone(cs['boot-mark-no-marks'])
        self.assertIsNone(cs['boot-mark-log-within'])
        self.assertEqual(T.verdict(T.checks(lines, logs, 'install', 'nt'))[0], 'FAIL')
        lines, logs = install_nt()
        logs['tb-afterrestart'] = tb_nt({}, bridge_text('PCI_DRV'), ['oem1.inf'], mk=MK_DENIED)
        cs = named(T.checks(lines, logs, 'install', 'nt'))
        self.assertIsNone(cs['afterrestart-mark-keys-gone'])
        self.assertEqual(T.verdict(T.checks(lines, logs, 'install', 'nt'))[0], 'FAIL')

    def test_e5_params_left_behind(self):
        # The uninstall left the Parameters key holding RdcUsbMarkRestart
        # and no log bound. The key the uninstall removes is still there, so
        # the reading fails; a query of RdcUsbMarkLogBytes alone would have
        # answered "not found" and passed.
        lines, logs = install_nt()
        logs['tb-afterrestart'] = tb_nt({}, bridge_text('PCI_DRV'), ['oem1.inf'],
                                        mk=MK_PARAMS_RESTART)
        cs = named(T.checks(lines, logs, 'install', 'nt'))
        self.assertFalse(cs['afterrestart-mark-keys-gone'])
        self.assertEqual(T.verdict(T.checks(lines, logs, 'install', 'nt'))[0], 'FAIL')

    def test_install_lines(self):
        for key, old, new, name in (
                ('out-install', '/thunderbolt: installed', '/yes: Y', 'install-tb-switch'),
                ('out-install', 'No Thunderbolt / USB4 controller found', 'Thunderbolt / USB4 controller found: x',
                 'install-no-controller-found'),
                ('log-install', 'include 1', 'include 0', 'install-log-tb-included'),
                ('log-install', 'rdcupfw: chosen 1', 'rdcupfw: chosen 0', 'install-pfw-chosen'),
                ('out-install', 'Staged rdcucm.inf as oem6.inf.', 'rdcucm.inf could not be staged (error 0x1).',
                 'install-cm-staged'),
                ('out-update', 'as oem6.inf', 'as oem9.inf', 'update-cm-already-staged')):
            lines, logs = install_nt()
            logs[key] = logs[key].replace(old, new)
            self.assertIsNot(named(T.checks(lines, logs, 'install', 'nt'))[name], True, name)

    def test_update_duplicates_and_exit(self):
        lines, logs = install_nt()
        logs['tb-update'] = logs['tb-update'].replace('oem6.inf\n', 'oem6.inf\noem9.inf\n', 1)
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['update-no-new-oem'])
        lines, logs = install_nt()
        lines[lines.index('R EXIT update 0')] = 'R EXIT update 2'
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt'))['update-exit-0-or-3'])

    def test_uninstall_leftovers(self):
        lines, logs = install_nt()
        logs['tb-afterrestart'] = tb_nt({'rdcumark': 1}, bridge_text('PCI_DRV'), ['oem1.inf', 'oem6.inf'],
                                        ['rdcucm.sys'])
        cs = named(T.checks(lines, logs, 'install', 'nt'))
        self.assertFalse(cs['afterrestart-rdcumark-gone'])
        self.assertFalse(cs['afterrestart-oem-gone'])
        self.assertFalse(cs['afterrestart-files-gone'])
        self.assertTrue(cs['afterrestart-rdcucm-gone'])

    def test_unread_is_not_gone(self):
        lines, logs = install_nt()
        logs['tb-afterrestart'] = ''
        cs = named(T.checks(lines, logs, 'install', 'nt'))
        self.assertIsNone(cs['afterrestart-read'])
        lines, logs = install_nt()
        t = logs['tb-afterrestart']
        logs['tb-afterrestart'] = t[:t.index('--- oem')]
        cs = named(T.checks(lines, logs, 'install', 'nt'))
        self.assertIsNone(cs['afterrestart-oem-gone'])
        self.assertIsNone(cs['afterrestart-files-gone'])
        lines, logs = install_nt()
        logs['tb-afterrestart'] = logs['tb-afterrestart'].replace('--- drivers\nFile Not Found\n', '--- drivers\n')
        self.assertIsNone(named(T.checks(lines, logs, 'install', 'nt'))['afterrestart-files-gone'])
        lines, logs = install_nt()
        logs['tb-update'] = ''
        self.assertIsNone(named(T.checks(lines, logs, 'install', 'nt'))['update-no-new-oem'])
        # A listing that failed is not read: an error alone, or beside an
        # entry.
        for bad in ('Access is denied.\n', 'oem1.inf\nAccess is denied.\n', 'The device is not ready.\n'):
            lines, logs = install_nt()
            t = logs['tb-afterrestart']
            logs['tb-afterrestart'] = t.replace('--- oem\noem1.inf\n', '--- oem\n' + bad).replace(
                '--- drivers\nFile Not Found\n', '--- drivers\n' + bad)
            cs = named(T.checks(lines, logs, 'install', 'nt'))
            self.assertIsNone(cs['afterrestart-oem-gone'], bad)
            self.assertIsNone(cs['afterrestart-files-gone'], bad)
            self.assertEqual(T.verdict(T.checks(lines, logs, 'install', 'nt'))[0], 'FAIL', bad)
        # A bridge read without its status or its driver key's InfSection
        # is not read as back on Windows' own INF.
        for b in ('device PCI\\VEN_1B36&DEV_0001\\0\n',
                  bridge_text('').replace('  driver key HKLM', '  driver key not opened HKLM'),
                  'device PCI\\VEN_1B36&DEV_0001\\0\n    InfSection = "PCI_DRV"\n'):
            lines, logs = install_nt()
            t = logs['tb-afterrestart']
            i, j = t.index('--- bridge\n'), t.index('--- oem')
            logs['tb-afterrestart'] = t[:i] + '--- bridge\n' + b + t[j:]
            self.assertIsNone(named(T.checks(lines, logs, 'install', 'nt'))['afterrestart-bridge-unfiltered'], b)

    def test_not_reached(self):
        lines, logs = install_nt()
        lines = lines[:2]
        for k in ('out-update', 'tb-update', 'tb-afterrestart', 'tb-boot', 'tree-boot'):
            logs.pop(k)
        cs = T.checks(lines, logs, 'install', 'nt')
        v, bad = T.verdict(cs)
        self.assertEqual(v, 'FAIL')
        for n in ('update-exit-0-or-3', 'afterrestart-read', 'boot-bridge-filter', 'boot-no-new-problem'):
            self.assertIn(n, bad)
        self.assertIsNone(named(cs)['afterrestart-read'])

    def test_tbnet_pass_and_fail(self):
        for ver in (VER_XP, VER_10, VER_7X64):
            lines, logs = install_nt(ver, T.pfw_expect(T.system(ver)), tbnet=True)
            cs = T.checks(lines, logs, 'install', 'nt', tbnet=True)
            self.assertEqual(T.verdict(cs), ('PASS', []), (ver, cs))
            n = named(cs)
            self.assertEqual('install-net-store-image' in n, ver != VER_XP)
        lines, logs = install_nt(VER_10, 'rdcupff', tbnet=True)
        logs['log-list-e2-tbnet'] = 'tbnet: asked 0, chosen 0, include 0\n'
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['e2-tbnet-include-1'])
        lines, logs = install_nt(VER_10, 'rdcupff', tbnet=True)
        logs['out-list-e2-plain'] += 'Thunderbolt networking: this package has no network driver for this system.\n'
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['e2-plain-package-has-net'])
        lines, logs = install_nt(VER_10, 'rdcupff', tbnet=True)
        logs['tb-install'] = logs['tb-install'].replace('rdcunet6.sys', 'rdcunet.sys')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-store-image'])
        lines, logs = install_nt(VER_XP, 'rdcupfw', tbnet=True)
        logs['setupapi-install'] += '[2026/01/01 10:01:00 1234.6]\n#E361 rdcunet.inf: an error\n'
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'])
        # XP's unsigned-INF line under Policy=Ignore, as the log of the
        # install holds it for the four INFs, is not an error ...
        for inf in ('rdcuxhci', 'rdcucm', 'nt\\rdcucmf', 'rdcunet'):
            lines, logs = install_nt(VER_XP, 'rdcupfw', tbnet=True)
            logs['setupapi-install'] += ('[unsigned-inf-1]\n' + UNSIGNED_OK % inf + '\n'
                                         '[unsigned-inf-2]\n' + UNSIGNED_OK % 'rdcunet' + '\n')
            cs = named(T.checks(lines, logs, 'install', 'nt', tbnet=True))
            self.assertTrue(cs['install-net-setupapi-no-error'], inf)
        # ... but the same line under another policy, another error code or
        # text, or beside a real error, is.
        for bad in (UNSIGNED_OK.replace('Policy=Ignore', 'Policy=Block'),
                    UNSIGNED_OK.replace('0xe000022f', '0xe0000242'),
                    UNSIGNED_OK.replace('does not contain digital signature information', 'is damaged'),
                    UNSIGNED_OK.replace('#E361', '#E362'),
                    UNSIGNED_OK + ' Extra.'):
            lines, logs = install_nt(VER_XP, 'rdcupfw', tbnet=True)
            logs['setupapi-install'] += '[unsigned-inf-1]\n' + bad % 'rdcunet' + '\n'
            self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'], bad)
        lines, logs = install_nt(VER_XP, 'rdcupfw', tbnet=True)
        logs['setupapi-install'] += ('[unsigned-inf-1]\n' + UNSIGNED_OK % 'rdcunet' + '\n'
                                     '#E122 rdcunet.inf: a real error\n')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'])
        # Vista and later write a line for an unsigned 32-bit INF (the INF
        # names no catalog, question 44): not an error on x86, an error on
        # amd64, and a changed line or the line beside a real error is.
        for ver in (VER_VISTA, VER_81):
            lines, logs = install_nt(ver, T.pfw_expect(T.system(ver)), tbnet=True)
            logs['setupapi-install'] += ('>>>  [Setup Import Driver Package - C:\\RDCUSB\\nt-x86\\cm\\tbnet\\rdcunet.inf]\n'
                                         '!!!  sto: Inf file does not contain CatalogFile directive for the specified processor architecture.\n')
            self.assertTrue(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'], ver)
            # Vista writes the same line with the INF's path after it
            lines, logs = install_nt(ver, T.pfw_expect(T.system(ver)), tbnet=True)
            logs['setupapi-install'] += ('>>>  [Setup Import Driver Package - C:\\RDCUSB\\nt-x86\\cm\\tbnet\\rdcunet.inf]\n'
                                         '!!!  sto: Inf file does not contain CatalogFile directive for the specified processor architecture.  Inf = C:\\RDCUSB\\nt-x86\\cm\\tbnet\\rdcunet.inf\n')
            self.assertTrue(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'], ver)
        lines, logs = install_nt(VER_7X64, None, tbnet=True)
        logs['setupapi-install'] += ('>>>  [Setup Import Driver Package - C:\\RDCUSB\\nt-x64\\cm\\tbnet\\rdcunet.inf]\n'
                                     '!!!  sto: Inf file does not contain CatalogFile directive for the specified processor architecture.\n')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'])
        for bad in ('!!!  sto: Inf file does not contain CatalogFile directive for the specified processor architecture. Extra.',
                    '!!!  sto: Inf file does not contain CatalogFile directive for the specified processor architecture.  File = C:\\x.inf',
                    '!!!  sto: Inf file does not contain a CatalogFile directive for the specified processor architecture.'):
            lines, logs = install_nt(VER_VISTA, 'rdcupfw', tbnet=True)
            logs['setupapi-install'] += ('>>>  [Setup Import Driver Package - C:\\RDCUSB\\nt-x86\\cm\\tbnet\\rdcunet.inf]\n' + bad + '\n')
            self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'], bad)
        lines, logs = install_nt(VER_VISTA, 'rdcupfw', tbnet=True)
        logs['setupapi-install'] += ('>>>  [Setup Import Driver Package - C:\\RDCUSB\\nt-x86\\cm\\tbnet\\rdcunet.inf]\n'
                                     '!!!  sto: Inf file does not contain CatalogFile directive for the specified processor architecture.\n'
                                     '#E122 rdcunet.inf: a real error\n')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'])
        lines, logs = install_nt(VER_10, 'rdcupff', tbnet=True)
        logs['setupapi-install'] = ('>>>  [Setup Import Driver Package - C:\\RDCUSB\\nt-x86\\cm\\tbnet\\rdcunet.inf]\n'
                                    '>>>  Section start 2026/01/01 10:00:00.000\n'
                                    '!!!  sto: Failed to import driver package. Error = 0x00000002\n'
                                    '<<<  Section end 2026/01/01 10:00:01.000\n'
                                    '<<<  [Exit status: FAILURE(0x00000002)]\n'
                                    '>>>  [Device Install - ROOT\\X]\n<<<  [Exit status: SUCCESS]\n')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'])
        lines, logs = install_nt(VER_XP, 'rdcupfw', tbnet=True)
        logs['setupapi-install'] = '[x]\nnothing of the network\n'
        self.assertIsNone(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-setupapi-no-error'])
        lines, logs = install_nt(VER_XP, 'rdcupfw', tbnet=True)
        logs['out-install'] = logs['out-install'].replace('turned on (RdcUsbCmNet 1)', 'was not turned on')
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['install-net-on'])
        lines, logs = install_nt(VER_XP, 'rdcupfw', tbnet=True)
        logs['tb-afterrestart'] = logs['tb-afterrestart'].replace(svc_text('rdcunet', None), svc_text('rdcunet', 1))
        self.assertFalse(named(T.checks(lines, logs, 'install', 'nt', tbnet=True))['afterrestart-rdcunet-gone'])


UNSIGNED_OK = ('#E361 An unsigned or incorrectly signed file "C:\\WINDOWS\\RDCUSB\\FCA0479D\\%s.inf" will be '
               'installed (Policy=Ignore). Error 0xe000022f: The third-party INF does not contain digital '
               'signature information.')


VXD_STEP = ('"RdcUsbPfwResult"="1"\n"RdcUsbPfwClosed"="0"\n"RdcUsbPfwRefused"="0"\n'
            '"RdcUsbPfwParked"="0"\n"RdcUsbPfwAcross"="0"\n"RdcUsbPfwBarsInside"="0"\n'
            '"RdcUsbPfwFunctions"="31"\n"RdcUsbPfwXhciHigh"="0"\n'
            '"RdcUsbPfwVersion"="RDCUPFW.VXD 0.1.0.0"\n')


def tb_9x(vxd=None, folder=(), system=(), read=True):
    t = '--- pfw\n' + ('"StaticVxD"="%s"\n' % vxd if vxd else '') + (VXD_STEP if vxd else '') + \
        ('pfw-read\n' if read else '')
    t += '--- install folder\n' + ''.join(x + '\n' for x in folder or ('File not found',))
    t += '--- system\n' + ''.join(x + '\n' for x in system or ('File not found',))
    return t


def install_9x(tbnet=False):
    lines = ['E0 PHASE 1 tb-install', 'E0 EXIT install 0 ', 'E0 PHASE 2 tb-update-uninstall', 'E0 EXIT update 0 ',
             'E0 EXIT uninstall 0 ', 'E0 PHASE 3 tb-afterrestart', 'E0 END']
    out = ('Experimental support for Thunderbolt / USB4\n  No Thunderbolt / USB4 controller found. Some machines\n'
           '  /thunderbolt: installed without asking.\n\nThe Thunderbolt driver is in C:\\RDCUSB\\98-me. When the '
           'controller appears:\n')
    folder = ['C:\\RDCUSB\\98-ME', 'C:\\RDCUSB\\98-ME\\RDCUCM.INF', 'C:\\RDCUSB\\98-ME\\RDCUCM.SYS']
    system = ['RDCUPFW.VXD', 'RDCUXHCI.SYS']
    if tbnet:
        out += 'Thunderbolt networking turned on (RdcUsbCmNet 1): the network adapter appears\n'
        folder.append('C:\\RDCUSB\\98-ME\\RDCUNET.INF')
        system.append('RDCUNET.SYS')
        lines = ['E0 EXIT list-e2-plain 0 ', 'E0 EXIT list-e2-tbnet 0 '] + lines
    logs = {'ver': VER_98, 'tree-before': TREE, 'tree-boot': TREE, 'tree-update': TREE, 'tree-afterrestart': TREE,
            'out-install': out, 'out-list-whole': LIST_9X,
            'log-install': LOG_INSTALL_NT.replace('mark service: end-of-run action 1', 'x'),
            'tb-install': tb_9x('RDCUPFW.VXD', folder, system), 'tb-boot': tb_9x('RDCUPFW.VXD', folder, system),
            'out-update': '', 'tb-update': tb_9x('RDCUPFW.VXD', folder, system), 'tb-afterrestart': tb_9x()}
    if tbnet:
        logs.update({'out-list-e2-plain': '', 'log-list-e2-plain': 'tbnet: asked 0, chosen 0, include 0\n',
                     'out-list-e2-tbnet': '  /tbnet: turned on without asking.\n',
                     'log-list-e2-tbnet': 'tbnet: asked 0, chosen 1, include 1\n'})
    return lines, logs


class Install9x(unittest.TestCase):
    def test_pass(self):
        for net in (False, True):
            lines, logs = install_9x(net)
            cs = T.checks(lines, logs, 'install', '9x', tbnet=net)
            self.assertEqual(T.verdict(cs), ('PASS', []), cs)
            n = named(cs)
            self.assertNotIn('install-mark-action', n)
            self.assertNotIn('boot-bridge-filter', n)

    def test_fail(self):
        lines, logs = install_9x()
        logs['tb-boot'] = tb_9x(None, ['C:\\RDCUSB\\98-ME\\RDCUCM.INF'])
        self.assertFalse(named(T.checks(lines, logs, 'install', '9x'))['boot-pfw-staticvxd'])
        lines, logs = install_9x()
        logs['tb-boot'] = tb_9x('RDCUPFW.VXD').replace('"RdcUsbPfwResult"="1"', '"RdcUsbPfwResult"="5"')
        self.assertFalse(named(T.checks(lines, logs, 'install', '9x'))['boot-pfw-vxd-step'])
        lines, logs = install_9x()
        logs['tb-install'] = tb_9x('RDCUPFW.VXD', ['C:\\RDCUSB\\RDCUCM.INF'])
        self.assertFalse(named(T.checks(lines, logs, 'install', '9x'))['install-cm-placed'])
        lines, logs = install_9x()
        logs['tb-afterrestart'] = tb_9x('RDCUPFW.VXD', (), ['RDCUPFW.VXD'])
        cs = named(T.checks(lines, logs, 'install', '9x'))
        self.assertFalse(cs['afterrestart-staticvxd-gone'])
        self.assertFalse(cs['afterrestart-files-gone'])
        lines, logs = install_9x(True)
        logs['tb-install'] = tb_9x('RDCUPFW.VXD', ['C:\\RDCUSB\\98-ME\\RDCUCM.INF'], ['RDCUPFW.VXD'])
        cs = named(T.checks(lines, logs, 'install', '9x', tbnet=True))
        self.assertFalse(cs['install-net-inf-placed'])
        self.assertFalse(cs['install-net-image-in-system'])

    def test_absent_marker(self):
        # T9ST.BAT sends the line File Not Found for an install folder that
        # is not there: read as absent (a pass after the restart), while the
        # same section left empty, as dir on a missing folder left it on 98
        # SE, is not read.
        self.assertEqual(T.listing('--- install folder\nFile Not Found\n--- system\n', 'install folder'),
                         ['file not found'])
        lines, logs = install_9x()
        logs['tb-afterrestart'] = '--- pfw\npfw-read\n--- install folder\nFile Not Found\n--- system\nFile not found\n'
        cs = named(T.checks(lines, logs, 'install', '9x'))
        self.assertTrue(cs['afterrestart-files-gone'])
        lines, logs = install_9x()
        logs['tb-afterrestart'] = '--- pfw\npfw-read\n--- install folder\n--- system\nFile not found\n'
        cs = named(T.checks(lines, logs, 'install', '9x'))
        self.assertIsNone(cs['afterrestart-files-gone'])

    def test_script_writes_the_marker(self):
        # The guest script tests the folder on a line of its own and writes
        # the marker where it is not there; the dir line is reached only
        # where it is.
        p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'guest', 'T9ST.BAT')
        with open(p, 'rb') as f:
            ls = [l.strip() for l in f.read().decode('ascii').split('\r\n')]
        i = ls.index('if exist C:\\RDCUSB\\NUL goto tbdir')
        self.assertEqual(ls[i + 1:i + 5], ['echo File Not Found>>C:\\E0\\T.TXT', 'goto tbdone', ':tbdir',
                                           'dir /s /b C:\\RDCUSB>>C:\\E0\\T.TXT'])
        self.assertEqual(ls[i + 5], ':tbdone')

    def test_unread_is_not_gone(self):
        # An empty or cut reading after the restart, or a registry reader
        # that left no file, is not read as everything removed.
        for end in ('', '--- pfw\npfw-read\n', '--- pfw\n--- install folder\n--- system\n',
                    tb_9x(read=False)):
            lines, logs = install_9x()
            logs['tb-afterrestart'] = end
            v, bad = T.verdict(T.checks(lines, logs, 'install', '9x'))
            self.assertEqual(v, 'FAIL', repr(end))
        lines, logs = install_9x()
        logs['tb-afterrestart'] = tb_9x(read=False)
        cs = named(T.checks(lines, logs, 'install', '9x'))
        self.assertIsNone(cs['afterrestart-staticvxd-gone'])
        lines, logs = install_9x()
        logs['tb-boot'] = tb_9x('RDCUPFW.VXD', read=False)
        self.assertIsNone(named(T.checks(lines, logs, 'install', '9x'))['boot-pfw-staticvxd'])


def read(path):
    with open(path, 'rb') as f:
        return f.read().decode('ascii')


class Guest(unittest.TestCase):
    """The legs send the names tb_eval.py reads, and each label they jump
    to is there."""

    def labels(self, text):
        return set(m.group(1).lower() for m in re.finditer(r'^:(\w+)', text, re.M))

    def test_tleg_labels(self):
        t = read(os.path.join(GUEST, 'TLEG.CMD'))
        have = self.labels(t)
        for m in re.finditer(r'(?:goto|call) :?(\w+)', t, re.I):
            n = m.group(1).lower()
            if n != 'eof':
                self.assertIn(n, have, n)

    def test_tleg_names(self):
        t = read(os.path.join(GUEST, 'TLEG.CMD'))
        for n in ('send ver', 'send tree-before', 'send tree-boot', 'send tree-update', 'send tree-afterrestart',
                  'send tree-after', 'send tb-%1', 'send setupapi-install', 'call :list e2-plain /thunderbolt',
                  'call :list e2-tbnet /thunderbolt /tbnet', 'call :list whole /thunderbolt',
                  'call :inst install', 'call :inst update', 'call :inst uninstall /uninstall', 'call :tb before',
                  'call :tb install', 'call :tb boot', 'call :tb update', 'call :tb afterrestart', 'call :tb after',
                  'call :pkgrun nopfw', 'call :pkgrun nomark', 'call :pkgrun nocm', 'R EXIT pkg-%1',
                  'R EXIT list-%1', 'R EXIT %1', '--- bridge', '--- oem', '--- drivers', '--- store rdcunet',
                  '--- install folder', '--- local copy', '--- mk', '--- marklog', '--- svc %1',
                  'PCI\\VEN_1B36&DEV_0001', 'echo arch %PROCESSOR_ARCHITECTURE%',
                  'if "%XF%"=="nt-x64" goto pkg2', 'if not "%XF%"=="nt-x64" call :pkgrun nopfw',
                  'call :list whole /thunderbolt', 'call :selftest', 'R EXIT selftest',
                  'RDCUMARK.EXE', 'RDCUMK64.EXE', 'reg query', 'marks-exit', 'params-exit', 'mark-log-size',
                  '>>%XL%\\TB.TXT echo marks-exit %ERRORLEVEL%',
                  '>>%XL%\\TB.TXT echo params-exit %ERRORLEVEL%',
                  'reg query "HKLM\\SYSTEM\\CurrentControlSet\\Services\\rdcumark\\Parameters" '
                  '>>%XL%\\TB.TXT 2>&1',
                  '>COM1 echo R EXIT selftest %ERRORLEVEL%'):
            self.assertIn(n, t, n)
        # The Parameters key is read whole: a value-only query answers "not
        # found" for a key left behind without that value (E5's teardown).
        self.assertNotIn(' /v RdcUsbMarkLogBytes', t)
        # The service writes its log under System32 (rdcumark.c, mk_log_open,
        # from GetSystemDirectory): the size is read there, not under the
        # Windows folder, where an oversized log would read as absent.
        self.assertIn('%SystemRoot%\\System32\\LogFiles\\RdcUsb\\RDCUMARK.LOG', t)
        self.assertNotIn('%SystemRoot%\\LogFiles\\RdcUsb', t)
        # The redirect leads these echoes: trailing, a one-digit exit code
        # would be read as the handle (0> or 1>), and be lost.
        self.assertNotIn('%ERRORLEVEL%>', t)
        for s in ('rdcucm', 'rdcupfw', 'rdcupff', 'rdcumark', 'rdcunet'):
            self.assertRegex(t, r'for %%s in \([^)]*\b' + s + r'\b')

    def test_tleg9_names_and_files(self):
        t = read(os.path.join(GUEST, 'TLEG9.BAT'))
        have = self.labels(t)
        for m in re.finditer(r'goto (\w+)', t, re.I):
            self.assertIn(m.group(1).lower(), have)
        for m in re.finditer(r'%XC%:\\(\w+\.(?:BAT|EXE|VBS))', t + read(os.path.join(GUEST, 'T9RUN.BAT')) +
                             read(os.path.join(GUEST, 'T9ST.BAT'))):
            f = m.group(1).upper()
            there = (os.path.exists(os.path.join(GUEST, f)) or os.path.exists(os.path.join(E0_GUEST, f)) or
                     f == 'E0CM.EXE')
            self.assertTrue(there, f)
        for n in ('send.BAT ver', 'tree-before', 'tree-boot', 'tree-update', 'tree-afterrestart', 'tree-after',
                  'T9ST.BAT before', 'T9ST.BAT install', 'T9ST.BAT boot', 'T9ST.BAT update',
                  'T9ST.BAT afterrestart', 'T9ST.BAT after', ' list-e2-plain /list /thunderbolt',
                  ' list-e2-tbnet /list /thunderbolt /tbnet', ' install /yes', ' update /yes',
                  ' uninstall /uninstall /yes', ' list-whole /list /thunderbolt', ' pkg-nopfw /yes',
                  ' list-nocm /list /thunderbolt', '98-ME\\CM\\RDCUPFW.VXD', 'list-whole /list /thunderbolt'):
            self.assertIn(n.lower(), t.lower(), n)
        s = read(os.path.join(GUEST, 'T9ST.BAT'))
        for n in ('--- pfw', '--- install folder', '--- system', 'Services\\VxD\\RDCUPFW StaticVxD', 'tb-%1',
                  'if exist C:\\E0\\V.TXT del C:\\E0\\V.TXT', 'echo pfw-read>>',
                  'RdcUsbPfwResult', 'RdcUsbPfwFunctions', 'RdcUsbPfwVersion'):
            self.assertIn(n, s, n)
        r = read(os.path.join(GUEST, 'T9RUN.BAT'))
        for n in ('E0EXIT.BAT %2', 'out-%2', 'log-%2', '/nopause'):
            self.assertIn(n, r, n)

    def test_ascii_crlf(self):
        for f in ('TLEG.CMD', 'TLEG9.BAT', 'T9RUN.BAT', 'T9ST.BAT'):
            with open(os.path.join(GUEST, f), 'rb') as h:
                b = h.read()
            self.assertTrue(all(c < 0x80 for c in b), f)
            self.assertEqual(b.count(b'\n'), b.count(b'\r\n'), f)


class HostedConnectionManager(unittest.TestCase):
    def test_older_media_keep_cm_without_a_networking_folder(self):
        import inst_ntw
        import inst_w95

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            pkg = root / 'package'
            sources = {
                '95/cm/rdcucmw.inf', '95/cm/rdcucm.sys', '95/cm/tbnet/obsolete.inf',
                'nt3-4/cm/rdcucmw.inf', 'nt3-4/cm/rdcucm.sys',
                'nt3-4/cm/rdcucmf.inx', 'nt3-4/cm/tbnet/obsolete.inf',
                'nt3-4/rdcuxhci.sys', 'nt3-4/rdcuxhcw.inf',
                'nt3-4/rdcuehci.sys', 'nt3-4/rdcuehcw.inf',
                'nt3-4/rdcuusbd.sys', 'tools/rdcuinst/RDCUINST.EXE',
            }
            for rel in sources:
                path = pkg / rel
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b'fixture')
            kit = root / 'kit' / 'SETUP.EXE'
            kit.parent.mkdir()
            kit.write_bytes(b'fixture')
            medium, _ = inst_ntw.media(
                argparse.Namespace(pkg=str(pkg), wwdm_setup=str(kit)), 'j1t', str(root / 'nt'))
            nt_cm = Path(medium) / 'PKG/NT3-4/CM'
            self.assertEqual({p.name for p in nt_cm.iterdir()},
                             {'RDCUCMW.INF', 'RDCUCM.SYS', 'RDCUCMF.INX'})
            self.assertIn('95\\cm', inst_w95.medium_subs(str(pkg)))
            self.assertNotIn('95\\cm\\tbnet', inst_w95.medium_subs(str(pkg)))

    def test_older_thunderbolt_legs_request_cm(self):
        import inst_ntw
        import inst_w95

        for command in (inst_ntw.run_cmd('j1t', 1), inst_w95.go_bat('t1')):
            self.assertIn('/thunderbolt /yes', command)
            self.assertNotIn('/tbnet', command)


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
        self.assertEqual(c.exception.code, 2)

    def test_inst_run_refusals(self):
        base = ['--guest', 'xp', '--base', 'b', '--package', 'p', '--bin', 'b', '--work', 'w', '--port', '1']
        self.refused(self.inst_run, base + ['--tbnet'])
        self.refused(self.inst_run, base + ['--tb', 'pkg', '--tbnet'])
        self.refused(self.inst_run, base + ['--tb', 'install', '--short'])
        self.refused(self.inst_run, base + ['--tb', 'other'])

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
            tb = 'install'
        r = self.inst_run.Install(A())
        r.disk = 'disk.qcow2'
        r.medium = 'medium'
        a = r.qemu_args('b1')
        self.assertIn('pci-bridge,id=tbbr,chassis_nr=1,addr=0x9', a)
        self.assertIn('qemu-xhci,id=xh,p2=4,p3=2,addr=0xa', a)
        r.a.tb = None
        self.assertNotIn('pci-bridge,id=tbbr,chassis_nr=1,addr=0x9', r.qemu_args('b1'))

    def test_make_pkg_tbnet(self):
        import tempfile
        import make_pkg
        self.refused(make_pkg, ['--out', 'o', '--to', 'p', '--tbnet'])
        with tempfile.TemporaryDirectory() as d:
            out = os.path.join(d, 'out')
            cls = os.path.join(d, 'cls')
            rel = os.path.join(out, 'wdm', 'x86', 'release')
            need = [os.path.join(rel, n) for n in ('rdcuxhci.inf', 'rdcuxhci.sys', 'rdcuhlpr.sys')]
            need += [os.path.join(rel, 'cm', n) for n in ('rdcucm.inf', 'rdcucm.sys', 'rdcucmf.inf')]
            need += [os.path.join(rel, 'net', n) for n in ('rdcunet.inf', 'rdcunet.sys', 'rdcunet6.sys')]
            need += [os.path.join(rel, 'pfw', 'rdcupfw.sys'), os.path.join(out, 'vxd', 'x86', 'RDCUPFW.VXD'),
                     os.path.join(out, 'wdm', 'mark', 'x86', 'RDCUMARK.EXE')]
            for arch, names in (('x86', ('SETUP.EXE', 'RDCUINST.EXE', 'RDCUWIZ.EXE', 'RDCUSCR.EXE', 'RDCUFIN.EXE')),
                                ('win16', ('RDCUDI.EXE',)),
                                ('amd64', ('RDCUIN64.EXE', 'RDCUWZ64.EXE', 'RDCUSC64.EXE', 'RDCUFN64.EXE'))):
                need += [os.path.join(out, 'installer', arch, name) for name in names]
            need += [os.path.join(out, 'basic', 'uas', n) for n in
                     ('rdcuas.inf', 'rdcuas.sys', 'rdcuasio.inf', 'rdcuasio.pdr')]
            need += [os.path.join(out, 'class', 'uac1', n) for n in ('rdcuuac1.inf', 'rdcuuac1.sys', 'README.TXT')]
            need += [os.path.join(cls, 'src', 'class', 'inf', n) for n in
                     ('rdcuflp9.inf', 'rdcuflpm.inf', 'rdcuprnm.inf', 'rdcuptpm.inf', 'rdcuflpn.inf', 'rdcucdc.inf', 'rdcurnds.inf')]
            need.append(os.path.join(cls, 'src', 'manufacturer', 'inf', 'rdcucdcm.inf'))
            for p in need:
                os.makedirs(os.path.dirname(p), exist_ok=True)
                with open(p, 'wb') as f:
                    f.write(os.path.basename(p).encode('ascii'))
            to = os.path.join(d, 'pkg')
            signed = os.path.join(d, 'signed')
            amd64 = os.path.join(signed, 'amd64')
            os.makedirs(amd64)
            for name in ('rdcuxhci.inf', 'rdcuxhci.sys', 'rdcuxhci.cat',
                         'rdcuas.inf', 'rdcuas.sys', 'rdcuas.cat'):
                with open(os.path.join(amd64, name), 'wb') as f:
                    f.write(('signed ' + name).encode('ascii'))
            with open(os.path.join(signed, 'rdcutest.cer'), 'wb') as f:
                f.write(b'guest certificate')
            sys.argv = ['x', '--out', out, '--to', to, '--cm', '--tbnet',
                        '--class', cls, '--signed', signed]
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(make_pkg.main(), 0)
            for rel_name in ('98-me/cm/tbnet/rdcunet.inf', '98-me/cm/tbnet/rdcunet.sys', 'nt-x86/cm/tbnet/rdcunet.inf',
                             'nt-x86/cm/tbnet/rdcunet.sys', 'nt-x86/cm/tbnet/rdcunet6.sys'):
                self.assertTrue(os.path.exists(os.path.join(to, *rel_name.split('/'))), rel_name)
            self.assertFalse(os.path.exists(os.path.join(to, '98-me', 'cm', 'tbnet', 'rdcunet6.sys')))
            with open(os.path.join(to, 'PACKAGE.TXT')) as f:
                self.assertIn('nt-x86/cm/tbnet/rdcunet6.sys', f.read())
            for name in ('rdcuas.inf', 'rdcuas.sys', 'rdcuas.cat'):
                with open(os.path.join(to, 'nt-x64', name), 'rb') as f:
                    self.assertEqual(f.read(), ('signed ' + name).encode('ascii'))

    def test_tb_9x_refusal(self):
        sys.path.insert(0, os.path.join(HERE, '..', 'matrix'))
        sys.path.insert(0, os.path.join(HERE, '..'))
        try:
            import tb_9x
        except ImportError as e:
            self.skipTest('the matrix rig does not import here: %s' % e)
        base = ['--guest', '98se', '--base', 'b', '--package', 'p', '--e0cm', 'e', '--work', 'w', '--port', '1']
        self.refused(tb_9x, base + ['--tb', 'pkg', '--tbnet'])
        self.refused(tb_9x, base)


class HostedNetworkingUpgrade(unittest.TestCase):
    def assert_checks(self, checks, failing=None):
        failed = [name for name, passed in checks if not passed]
        if failing is None:
            self.assertEqual(failed, [])
        else:
            self.assertTrue(any(failing in name for name in failed), failed)

    def test_win95_upgrade_evidence_and_leftovers(self):
        import inst_w95 as rig

        node = rig.NET_ENUM + r"\RDCUTEST"
        driver = rig.NET_CLASS + r"\9876"
        cm_key = rig.SERVICES_KEY + r"\Class\System\0001"
        inst = r"PCI\VEN_106B&DEV_003F\BUS_00&DEV_05&FUNC_00"
        net_value = '"rdcusbcMneT"=dword:00000001\n'
        enum = "REGEDIT4\n[%s]\n" % rig.ENUM_KEY
        services = "REGEDIT4\n[%s]\n[%s]\n[%s]\n" % (rig.SERVICES_KEY, rig.NET_CLASS, cm_key)
        old_enum = enum + '[%s]\n"HardwareID"="RDCUCM\\\\TBNET"\n"Driver"="Net\\\\9876"\n' % node
        ledgers = {
            "1-ver": "Windows 95. [Version 4.00.1111]",
            "1-previnstall-text": "  [x] Thunderbolt networking",
            "B-drivers": "RDCUNET SYS\nRDCUCM SYS",
            "B-other": "RDCUNETW INF",
            "B-svc": services + "[%s]\n%s[%s]\n" % (rig.RDCUSB_KEY, net_value, driver),
            "B-enum": old_enum,
            "2-enum": enum,
            "2-svc": services,
            "2-upgrade-text": ("USB host controllers (Windows 95, under rdc-winwdm):\n"
                               "  [x] Thunderbolt / USB4\n"
                               "C:\\WINDOWS\\INF\\OTHER\\RDCUNETW.INF: removed\n"
                               "C:\\WINDOWS\\SYSTEM32\\DRIVERS\\RDCUNET.SYS: removed\n"
                               "HKLM\\Services\\RdcUsb\\RdcUsbCmNet: the saved value was deleted.\n"),
            "3-drivers": "RDCUCM SYS",
            "3-other": "Directory of C:\\WINDOWS\\INF\\OTHER\nRDCUCMW INF",
            "3-inf": "Directory of C:\\WINDOWS\\INF\nUSB INF",
            "3-svc": services,
            "3-enum": enum,
        }
        pci = ('REGEDIT4\n\n[%s\\PCI]\n\n[%s\\%s]\n"Driver"="USB\\\\0000"\n'
               % (rig.ENUM_KEY, rig.ENUM_KEY, inst))
        cls = ('REGEDIT4\n\n[%s\\Class\\USB]\n\n[%s\\Class\\USB\\0000]\n'
               '"DevLoader"="*WDMKIT"\n"NTMPDriver"="rdcuehci.sys"\n'
               % (rig.SERVICES_KEY, rig.SERVICES_KEY))
        mutations = [
            ("3-pci", None, "after restart: the OHCI controller is served"),
            ("3-cls", None, "after restart: the OHCI controller is served"),
            ("3-drivers", "\nrdcunet.sys", "rdcunet.sys gone"),
            ("3-inf", "\nRDCUNETW INF", "rdcunetw.inf gone"),
            ("3-other", "\nRDCUNETW INF", "rdcunetw.inf gone"),
            ("2-svc", net_value, "networking is off"),
            ("3-svc", net_value, "networking is off"),
            ("3-svc", net_value.replace("dword:00000001", "hex:01,00,00,00"), "networking is off"),
            ("3-svc", "[%s]\n%s" % (rig.RDCUSB_KEY, net_value), "networking is off"),
            ("2-enum", old_enum, "devnodes gone"),
            ("3-enum", old_enum, "devnodes gone"),
            ("3-svc", "[%s]\n" % driver, "linked Class\\Net keys gone"),
            ("2-upgrade-text", "\n  [x] Thunderbolt networking", "omit the networking choice"),
            ("B-drivers", None, "before upgrade: previous miniport"),
            ("3-svc", None, "networking is off"),
            ("2-upgrade-text", None, "console reports removal"),
        ]
        with tempfile.TemporaryDirectory() as work:
            run = Path(work)
            (run / "start3-debugcon.log").write_text(
                "WINWDM PnP: %s: START_DEVICE 00000000\n" % inst, encoding="ascii")

            def judge(values, restart="3"):
                for n in range(1, 4):
                    packets = {"%d-dyn" % n: "REGEDIT4", "%d-pci" % n: pci,
                               "%d-cls" % n: cls, "%d-other" % n: "Directory of X",
                               "%d-drivers" % n: "RDCUCM SYS"}
                    packets.update({k: v for k, v in values.items() if k.startswith(str(n) + "-") or
                                    n == 2 and k.startswith("B-")})
                    if n == 1:
                        packets["0-reg-wdmkit"] = '"StaticVxD"="WINWDM.386"'
                    serial = ["RD START %d end u1" % n]
                    serial += ["RD EXIT 1 previnstall 3"] if n == 1 else []
                    serial += ["RD EXIT 2 upgrade " + restart] if n == 2 else []
                    serial += ["RD LOG-BEGIN %s\n%s\nRD LOG-END %s" % (k, v, k)
                               for k, v in packets.items() if v is not None]
                    (run / ("start%d-serial.log" % n)).write_text("\n".join(serial) + "\n", encoding="ascii")
                return rig.checks("u1", work)[0]

            self.assert_checks(judge(ledgers))
            zero = net_value.replace("dword:00000001", "dword:00000000")
            binary_zero = zero.replace("dword:00000000", "hex:00,00,00,00")
            self.assert_checks(judge(dict(ledgers, **{
                "2-svc": services + binary_zero,
                "3-svc": services + binary_zero + "[%s]\n%s" % (rig.RDCUSB_KEY, zero),
            })))
            self.assert_checks(judge(ledgers, restart="0"), "requested a restart")
            for key, extra, failing in mutations:
                with self.subTest(key=key, extra=extra):
                    changed = dict(ledgers)
                    changed[key] = changed[key] + extra if extra is not None else None
                    self.assert_checks(judge(changed), failing)

    def test_nt_upgrade_evidence_and_leftovers(self):
        import inst_ntw as rig

        root = rig.O.HOST_KEY
        cm = root + r"\Drivers\rdcucm"
        net = root + r"\Drivers\rdcunet"
        addreg = cm + r"\AddReg\PCI\Driver"
        other_addreg = cm + r"\AddReg\OTHER\Driver"
        val = '"rDcUsBcMnEt"=dword:00000001\n'
        installed = "REGEDIT4\n[%s]\n[%s]\n" % (root, cm)
        old = installed + "[%s]\n[%s\\Parameters]\n%s[%s]\n%s[%s]\n%s" % (
            net, cm, val, addreg, val, rig.RDCUSB_KEY, val)
        listing = "10/02/00  11:49a           123,456 "
        first = {"DONE": "DONE", "WWSETX": "0", "INSTX": "0"}
        second = {"DONE": "DONE", "UPGX": "0", "SERVICES": old,
                  "DRIVERS": listing + "rdcunet.sys\n", "OLD": listing + "rdcunetw.inf\n"}
        third = {"DONE": "DONE", "SERVICES": installed, "OLD": "File Not Found",
                 "NEW": listing + "rdcuwwnt.txt\n       1 File(s)\n",
                 "DRIVERS": listing + "rdcucm.sys\n",
                 "RDCUSB": 'REGEDIT4\n[%s]\n"InstallDir"="C:\\\\RDCNEW"\n' % rig.SW,
                 "START4X": "0", "TREE4X": "0",
                 "TREE4": "1 started rdcuxhci %s\\1\n" % rig.XHCI_CTL["pci"]}
        mutations = [
            ("DRIVERS", listing + "rdcunet.sys\n", "rdcunet.sys gone"),
            ("OLD", "\n" + listing + "rdcunetw.inf\n", "rdcunetw.inf gone"),
            ("NEW", listing + "rdcunetw.inf\n", "rdcunetw.inf gone"),
            ("SERVICES", "[%s]\n" % net, "rdcunet key gone"),
            ("SERVICES", "[%s\\Parameters]\n%s" % (cm, val), "networking is off"),
            ("SERVICES", "[%s]\n%s" % (addreg, val), "networking is off"),
            ("SERVICES", "[%s]\n%s" % (rig.RDCUSB_KEY, val), "networking is off"),
            ("SERVICES", None, "networking is off"),
            ("TREE4", None, "HOSTCTL tree shows"),
        ]
        with tempfile.TemporaryDirectory() as work:
            for n in range(1, 4):
                (Path(work) / ("floppy%d" % n)).mkdir()

            def judge(after):
                for n, values in enumerate((first, second, after), 1):
                    out = Path(work) / ("floppy%d" % n)
                    for name, value in values.items():
                        (out / (name + ".TXT")).write_text(value or "", encoding="ascii")
                return rig.checks("uj1", work)[0]

            self.assert_checks(judge(third))
            zero = val.replace("dword:00000001", "dword:00000000")
            disabled = installed + "[%s\\Parameters]\n%s[%s]\n%s" % (cm, zero, addreg, zero)
            self.assert_checks(judge(dict(third, SERVICES=disabled)))
            self.assert_checks(judge(dict(third, SERVICES=disabled + "[%s]\n%s" % (rig.RDCUSB_KEY, zero))))
            self.assert_checks(judge(dict(third, SERVICES=disabled + "[%s]\n%s" % (other_addreg, val))),
                               "networking is off")
            for key, extra, failing in mutations:
                with self.subTest(key=key, extra=extra):
                    changed = dict(third)
                    changed[key] = changed[key] + extra if extra is not None else None
                    self.assert_checks(judge(changed), failing)
            second["SERVICES"] = installed
            self.assert_checks(judge(third), "before upgrade: the RdcUsbCmNet")


if __name__ == '__main__':
    unittest.main(verbosity=1)
