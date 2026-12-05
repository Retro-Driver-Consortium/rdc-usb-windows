"""Host self-test of msbv_eval.py: python -B test_msbv_eval.py"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import msbv_eval as E  # noqa: E402

E9 = ('rdcumsbv: sys-critical-init t=0 state=00000000\n'
      'rdcumsbv: device-init t=115 state=10000000 vm=c2920074 sysvm=c2920074 thr=c29202b0\n'
      'rdcumsbv: scan-begin t=117 state=10000000 disks=2 stack=7700:1000 buffers=yes\n'
      'rdcumsbv: hooked t=245 state=10000000 int13=yes semaphore=c1455aa0 poll=c14147c0\n'
      'rdcumsbv: i13 t=304 state=10000000 n=1 fn=read\n'
      'rdcumsbv: init-complete t=4000 state=30000000\n'
      'rdcumsbv: vxdinit-completed t=5078 state=40000000 from=poll calls=149\n')
SIZE = 619273
INI_BODY = ('[boot]\r\nshell=Explorer.exe\r\n\r\n[386Enh]\r\nwoafont=dosapp.fon\r\n'
            'device=C:\\WINDOWS\\SYSTEM\\RDCUMSBV.VXD\r\n\r\n[drivers]\r\n')
LISTING = ' RDCUMSBV VXD       619,273 01-01-99  1:00a RDCUMSBV.VXD\r\n'
SERIAL = 'CHK-BEGIN\r\n' + INI_BODY + LISTING + 'CHK-END\r\n'


class Judge(unittest.TestCase):
    def test_pass(self):
        self.assertTrue(E.judge(E9, SERIAL, SIZE)[0])

    def test_each_stage_needed(self):
        for s in E.REQUIRED:
            text = ''.join(l + '\n' for l in E9.splitlines() if ' %s ' % s not in l)
            ok, rows = E.judge(text, SERIAL, SIZE)
            self.assertFalse(ok, s)
            self.assertFalse(rows['stage ' + s])

    def test_trace_cut_at_first_int13_fails(self):
        cut = E9[:E9.index('rdcumsbv: i13 ')]
        self.assertFalse(E.judge(cut, SERIAL, SIZE)[0])

    def test_ini_line_needed(self):
        for ini in (INI_BODY.replace('device=C:\\WINDOWS\\SYSTEM\\RDCUMSBV.VXD\r\n', ''),
                    '[boot]\r\ndevice=C:\\WINDOWS\\SYSTEM\\RDCUMSBV.VXD\r\n[386Enh]\r\n'):
            ser = 'CHK-BEGIN\r\n' + ini + LISTING + 'CHK-END\r\n'
            self.assertFalse(E.judge(E9, ser, SIZE)[0])

    def test_capture_must_be_whole(self):
        self.assertFalse(E.judge(E9, SERIAL.replace('CHK-END', ''), SIZE)[0])
        self.assertFalse(E.judge(E9, INI_BODY + LISTING, SIZE)[0])

    def test_image_size_must_be_listed(self):
        self.assertFalse(E.judge(E9, SERIAL.replace('619,273', '600,000'), SIZE)[0])

    def test_hook_failure(self):
        self.assertFalse(E.judge(E9 + 'rdcumsbv: INT 13h not hooked: no controller taken\n', SERIAL, SIZE)[0])

    def test_same_words_ignores_times(self):
        other = E9.replace('t=115', 't=999').replace('c1455aa0', 'c0000000')
        self.assertTrue(E.same_words(E9, other))

    def test_same_words_sees_a_changed_line(self):
        self.assertFalse(E.same_words(E9, E9.replace('disks=2', 'disks=3')))


if __name__ == '__main__':
    unittest.main()
