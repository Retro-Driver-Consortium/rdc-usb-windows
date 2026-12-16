"""Host self-test of the matrix's legs (README.md, "The legs"): the leg
table and its choice per system, the files put on the medium, the tone
and its analysis, the readers of the driver's start record and of the
cancel program's lines, the summary of a made-up reading, and MLEG.CMD's
labels. No guest, no QEMU.

  python test_legs.py
"""

import argparse
import json
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import wave
from pathlib import Path
from unittest.mock import Mock, patch

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import legs as L           # noqa: E402
import run_matrix as M     # noqa: E402

GUEST = os.path.join(HERE, 'guest')


def trace_line(kind, fdo, seq, number, fields):
    """XhciMsiTraceFormat of src/wdm/xhci_msi.c, written again here."""
    s = 'M86 %s %04X %04X %04X' % (kind, fdo & 0xFFFF, seq & 0xFFFF, number & 0xFFFF)
    for f in fields:
        s += ' %08X' % (f & 0xFFFFFFFF)
    return s + ' c%02X' % (sum(s.encode('ascii')) & 0xFF)


class Table(unittest.TestCase):
    def test_every_leg_in_order(self):
        self.assertEqual(sorted(L.ORDER), sorted(L.LEGS))
        for n in L.LEGS:
            self.assertRegex(n, L.NAME)

    def test_kinds_have_guest_helpers(self):
        text = Path(os.path.join(GUEST, 'MLEG.CMD')).read_bytes().decode('ascii')
        for leg in L.LEGS.values():
            self.assertIn('\r\n:lk-%s\r\n' % leg['kind'], text)

    def test_select_xp(self):
        plan, skipped = L.select('all', 'xp', set(['rdcudev', 'ctllen', 'ftdi', 'dbgview', 'qemu']))
        names = [l['name'] for l in plan]
        self.assertIn('im4', names)
        self.assertNotIn('im3', names)
        self.assertIn('cancel', names)
        self.assertEqual(names[-1], 'inj06')
        self.assertEqual([l['nn'] for l in plan], ['%02d' % (i + 1) for i in range(len(plan))])
        self.assertIn(('im3', 'not for xp'), skipped)

    def test_select_10(self):
        plan, skipped = L.select('all', '10', {'ftdi', 'dbgview', 'ctllen', 'rdcudev', 'qemu'})
        names = [l['name'] for l in plan]
        self.assertIn('im3', names)
        self.assertIn('dbgview', names)
        self.assertNotIn('im4', names)
        self.assertIn(('cancel', 'not for 10'), skipped)
        self.assertIn('"DEFAULT"=dword:0000000f', L.leg_reg('dbgview', '10'))

    def test_select_needs(self):
        plan, skipped = L.select('all', '7', set())
        names = [l['name'] for l in plan]
        for n in ('ftdi', 'dbgview', 'cancel', 'inj01', 'inj06'):
            self.assertNotIn(n, names)
        self.assertIn('im3', names)
        self.assertNotIn('im4', names)
        why = dict(skipped)
        self.assertEqual(why['ftdi'], 'needs --ftdi, --rdcudev')
        self.assertIn('qemu flavour', why['inj08'])

    def test_select_x64_and_9x(self):
        plan, skipped = L.select('cancel,im2', '764', set(['ctllen', 'rdcudev']))
        self.assertEqual([l['name'] for l in plan], ['im2'])
        self.assertEqual(dict(skipped)['cancel'], 'not for 764')
        plan, skipped = L.select('im2', '98se', set())
        self.assertEqual(plan, [])
        self.assertIn('MLEG.BAT', skipped[0][1])
        with self.assertRaises(ValueError):
            L.select('nosuch', 'xp', set())


class Medium(unittest.TestCase):
    def test_legs_txt(self):
        plan, _ = L.select('im2,stage1', 'xp', set())
        self.assertEqual(L.legs_txt(plan), 'im2 dev 01 -\r\nstage1 dev 02 big\r\n')

    def test_regs(self):
        r = L.reset_reg()
        self.assertTrue(r.startswith('REGEDIT4\r\n\r\n[HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\RdcUsb]\r\n'))
        for leg in L.LEGS.values():
            for k in leg.get('values', {}):
                self.assertIn('"%s"=-\r\n' % k, r)
        self.assertIn('"RdcUsbQemuInject"=-\r\n', r)
        self.assertIn('"DEFAULT"=-\r\n', r)
        self.assertIn('"RdcUsbInterruptMode"=dword:00000002\r\n', L.leg_reg('im2', 'xp'))
        self.assertIn('"RdcUsbStagePoolKiB"=dword:00004000\r\n', L.leg_reg('stage16', 'xp'))
        self.assertNotIn('Debug Print Filter', L.leg_reg('dbgview', 'xp'))
        self.assertIn('"DEFAULT"=dword:0000000f', L.leg_reg('dbgview', '7'))
        self.assertIsNone(L.leg_reg('audio', 'xp'))
        self.assertIn('"RdcUsbQemuInject"=dword:01080000\r\n', L.fire_reg('inj08'))
        self.assertIn('"RdcUsbQemuInject"=dword:01260000\r\n', L.fire_reg('inj26'))
        for t in (r, L.leg_reg('im2', 'xp'), L.fire_reg('inj06')):
            self.assertNotIn('\n', t.replace('\r\n', ''))
            t.encode('ascii')

    def test_inj_value(self):
        # XHCI_INJ_VALUE(seq, fault, port, arg) of xhci_inj.h.
        self.assertEqual(L.inj_value(0x12, 0x34, 0x56, 0x78), 0x12345678)
        self.assertEqual(L.inj_value(0x112, 0x134, 0x156, 0x178), 0x12345678)

    def test_prepare_legs(self):
        t = tempfile.mkdtemp()
        try:
            pkg = os.path.join(t, 'pkg')
            os.makedirs(pkg)
            bins = os.path.join(t, 'bin')
            for arch in ('x86', 'amd64'):
                os.makedirs(os.path.join(bins, arch))
                Path(os.path.join(bins, arch, 'RDCUDEV.EXE')).write_text(arch)
            ctl = os.path.join(t, 'ctl')
            os.makedirs(ctl)
            for f in ('ctllen.sys', 'ctllen.inf'):
                Path(os.path.join(ctl, f)).write_text(f)
            a = argparse.Namespace(guest='xp', base='b', package=pkg, e0cm='e', work=os.path.join(t, 'w'),
                                   port=48990, cdrom=None, qemu=os.path.join(t, 'qemu.exe'), layout=None,
                                   legs='im2,cancel,inj08,audio', legs_only=True, flavour='qemu',
                                   rdcudev=bins, ftdi=None, dbgview=None, ctllen=ctl)
            r = M.Matrix(a)
            m = os.path.join(r.dir, 'medium')
            os.makedirs(os.path.join(m, 'E0DATA'))
            r.note = lambda text: None
            r.prepare_legs(m)
            d = os.path.join(m, 'E0DATA')
            self.assertEqual(Path(os.path.join(d, 'LEGS.TXT')).read_bytes(),
                             b'im2 dev 01 -\r\ncancel cancel 02 -\r\ninj08 inject 03 -\r\naudio audio 04 -\r\n')
            for f in ('LRESET.REG', 'L-im2.REG', 'F-inj08.REG', 'TONE.WAV', 'LEGSONLY.ON'):
                self.assertTrue(os.path.exists(os.path.join(d, f)), f)
            self.assertFalse(os.path.exists(os.path.join(d, 'L-audio.REG')))
            self.assertEqual(Path(m, 'RDCUDEV.EXE').read_text(), 'x86')
            self.assertTrue(os.path.exists(os.path.join(m, 'CTL', 'ctllen.sys')))
            j = json.loads(Path(r.dir, 'legs.json').read_text())
            self.assertEqual([l['name'] for l in j['plan']], ['im2', 'cancel', 'inj08', 'audio'])
            r.load_legs()
            r.disk = os.path.join(r.dir, 'disk.qcow2')
            r.medium = m
            # The start after "E0 LEG cancel armed" runs the cancel leg, with
            # the UHCI controller; after its "begin" no leg is armed.
            r.boots = ['b1']
            serial = os.path.join(r.dir, 'serial-b1.log')
            with open(serial, 'w') as f:
                f.write('E0 LEG im2 begin dev 01 -\r\nE0 LEG im2 end\r\nE0 LEG cancel armed\r\n')
            r.cur_leg = r.armed_leg()
            self.assertEqual(r.cur_leg['name'], 'cancel')
            self.assertIn('piix3-usb-uhci,id=uh', r.qemu_args('b2'))
            with open(serial, 'a') as f:
                f.write('E0 LEG cancel begin cancel 02 -\r\n')
            self.assertIsNone(r.armed_leg())
            with open(serial, 'a') as f:
                f.write('E0 LEG audio armed\r\n')
            r.cur_leg = r.armed_leg()
            args = r.qemu_args('b3')
            self.assertTrue(any(x.startswith('wav,id=e0snd,path=') and x.endswith(
                'audio-b3.wav,out.frequency=48000,out.channels=2,out.format=s16') for x in args))
            self.assertNotIn('none,id=e0snd', args)
            self.assertEqual(M.leg_boots(r.dir, ['b1']), {'im2': 'b1', 'cancel': 'b1'})
        finally:
            shutil.rmtree(t)


class Tone(unittest.TestCase):
    def setUp(self):
        self.t = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self.t)

    def write(self, name, samples, rate=48000):
        p = os.path.join(self.t, name)
        w = wave.open(p, 'wb')
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(b''.join(struct.pack('<hh', v, v) for v in samples))
        w.close()
        return p

    def test_tone_heard(self):
        p = os.path.join(self.t, 'tone.wav')
        L.tone_wav(p, seconds=3)
        a = L.analyse_wav(p)
        self.assertEqual((a['rate'], a['channels'], a['width']), (48000, 2, 2))
        self.assertEqual(a['seconds'], 3.0)
        self.assertGreaterEqual(a['tone_s'], 2.9)
        self.assertTrue(a['heard'])

    def test_tone_after_silence(self):
        rate = 48000
        x = [0] * (rate * 2) + [int(8000 * math.sin(2 * math.pi * 1000 * i / rate)) for i in range(rate * 3)]
        a = L.analyse_wav(self.write('late.wav', x))
        self.assertEqual(a['sound_s'], 3.0)
        self.assertTrue(a['heard'])

    def test_silence_and_other_tone(self):
        rate = 48000
        self.assertFalse(L.analyse_wav(self.write('quiet.wav', [0] * rate * 3))['heard'])
        x = [int(8000 * math.sin(2 * math.pi * 2500 * i / rate)) for i in range(rate * 3)]
        a = L.analyse_wav(self.write('other.wav', x))
        self.assertEqual(a['sound_s'], 3.0)
        self.assertEqual(a['tone_s'], 0)
        self.assertFalse(a['heard'])

    def test_short_tone(self):
        rate = 48000
        x = [int(8000 * math.sin(2 * math.pi * 1000 * i / rate)) for i in range(rate)] + [0] * rate * 2
        a = L.analyse_wav(self.write('short.wav', x))
        self.assertEqual(a['tone_s'], 1.0)
        self.assertFalse(a['heard'])

    def test_unclosed_capture(self):
        # QEMU's wav backend fills the RIFF and data sizes in only when it
        # closes the file.
        p = os.path.join(self.t, 'open.wav')
        L.tone_wav(p, seconds=3)
        b = bytearray(Path(p).read_bytes())
        self.assertEqual(bytes(b[36:40]), b'data')
        b[4:8] = b[40:44] = b'\0\0\0\0'
        Path(p).write_bytes(bytes(b))
        a = L.analyse_wav(p)
        self.assertEqual(a['seconds'], 3.0)
        self.assertTrue(a['heard'])
        Path(p).write_bytes(b'<html>')
        with self.assertRaises(ValueError):
            L.analyse_wav(p)

    def test_44100(self):
        rate = 44100
        x = [int(8000 * math.sin(2 * math.pi * 1000 * i / rate)) for i in range(rate * 3)]
        self.assertTrue(L.analyse_wav(self.write('cd.wav', x, rate))['heard'])


class Records(unittest.TestCase):
    def test_start_record(self):
        line = trace_line('S', 1, 0, 7, [2, 1, 0, 0, 0, 2, 8, 0])
        text = 'rdcuxhci: something\r\nrdcuxhci: %s\r\nother\r\n' % line
        r = L.start_records(text)
        self.assertEqual(len(r), 1)
        self.assertEqual((r[0]['mode'], r[0]['delivery'], r[0]['reason'], r[0]['status'], r[0]['check']),
                         (2, 2, 8, '00000000', True))
        self.assertEqual(L.say_start(r), 'mode 2 poll (delivery 2) reason 8 status 00000000')
        bad = line[:-2] + '%02X' % ((int(line[-2:], 16) + 1) & 0xFF)
        self.assertFalse(L.start_records(bad)[0]['check'])
        self.assertIn('BADCHECK', L.say_start(L.start_records(bad)))
        refused = trace_line('S', 1, 0, 9, [4, 2, 0, 0, 0, 4, 26, 0xC0000182])
        self.assertEqual(L.start_records(refused)[0]['status'], 'C0000182')
        self.assertEqual(L.say_start([]), 'no start record')

    def test_cancel_blocks(self):
        text = '\r\n'.join([
            'rdcuxhci: x', 'CT BEGIN', 'CT IDS 08E64433',
            'CT CANCEL SELECTCONFIG irp=00000000 usbd=00000000 count=3 ep=00000081/3 ep=00000082/2 ep=00000003/2',
            'CT CANCEL cancel-bulk pipe=00000082 by=IoCancelIrp ret=1 ended-ms=10 irp=C0000120 usbd=C0010000 count=0',
            'CT CANCEL abort-bulk pipe=00000082 by=ABORT_PIPE abort-irp=00000000 abort-usbd=00000000 abort-ms=5 '
            'ended-ms=5 irp=C0000120 usbd=C0010000 count=0',
            'CT CANCEL READY-FOR-UNPLUG', 'CT CANCEL unplug-bulk pipe=00000082 waiting',
            'CT CANCEL unplug-bulk pipe=00000082 ended-after=31000 irp=C000009D usbd=C0000004 count=0',
            'CT END', 'CT BEGIN', 'CT CANCEL cancel-bulk pipe=00000082 NOTPENDING', 'CT STUCK'])
        b = L.cancel_blocks(text)
        self.assertEqual(len(b), 2)
        self.assertEqual(b[0][1], ('cancel-bulk', {'pipe': '00000082', 'by': 'IoCancelIrp', 'ret': '1',
                                                   'ended-ms': '10', 'irp': 'C0000120', 'usbd': 'C0010000',
                                                   'count': '0'}))
        cut = text.index('CT BEGIN', text.index('CT BEGIN') + 1)
        segs = {'ccid': [0, cut, 'while unplug-bulk waited'], 'uccid': [cut, len(text), 'after CT STUCK']}
        s = L.say_cancel(L.cancel_runs(text, segs))
        self.assertTrue(s.startswith('root port: cancel-bulk irp=C0000120 usbd=C0010000 ended-ms=10, '))
        self.assertIn('unplug-bulk irp=C000009D usbd=C0000004 ended-after=31000', s)
        self.assertIn('END (unplugged while unplug-bulk waited); UHCI: cancel-bulk irp=- usbd=- '
                      'flags=NOTPENDING, STUCK (unplugged after CT STUCK)', s)
        # A root port with no run does not take the UHCI run's place.
        segs = {'ccid': [0, 10, 'after 240 s with unplug-bulk not waiting'], 'uccid': [cut, len(text), '']}
        s = L.say_cancel(L.cancel_runs(text, segs))
        self.assertTrue(s.startswith('root port: no run (after 240 s with unplug-bulk not waiting); UHCI: '
                                     'cancel-bulk irp=- usbd=- flags=NOTPENDING'), s)
        self.assertEqual(L.say_cancel(L.cancel_runs(text, {})),
                         'root port: no run (not plugged); UHCI: no run (not plugged)')

    def test_ct_ready(self):
        t = tempfile.mkdtemp()
        try:
            a = argparse.Namespace(guest='xp', base='b', package=t, e0cm='e', work=t, port=48990, cdrom=None,
                                   qemu=os.path.join(t, 'qemu.exe'), layout=None, legs=None, legs_only=False,
                                   flavour='release', rdcudev=None, ftdi=None, dbgview=None, ctllen=None)
            r = M.Matrix(a)
            os.makedirs(r.dir)
            r.boots = ['b9']
            log = os.path.join(r.dir, 'debugcon-b9.log')
            Path(log).write_text('CT CANCEL unplug-bulk pipe=00000082 waiting\r\n')
            n = r.debugcon_size()
            self.assertEqual(r.ct_ready(0, 1), 'while unplug-bulk waited')
            with open(log, 'a') as f:
                f.write('CT BEGIN\r\nCT STUCK\r\n')
            self.assertEqual(r.ct_ready(n, 1), 'after CT STUCK, before unplug-bulk waited')
            self.assertEqual(r.ct_ready(r.debugcon_size(), 1), 'after 1 s with unplug-bulk not waiting')
            # An IN that waited and then ended, before the unplug, is not
            # taken as still waiting.
            n = r.debugcon_size()
            with open(log, 'a') as f:
                f.write('CT BEGIN\r\nCT CANCEL unplug-bulk pipe=00000082 waiting\r\n'
                                 'CT CANCEL unplug-bulk pipe=00000082 ended-after=3 irp=C0000001\r\n')
            self.assertEqual(r.ct_ready(n, 1), 'after 1 s with unplug-bulk not waiting')
            self.assertEqual(r.ct_done(n, 1), 'no CT END in 1 s')
            with open(log, 'a') as f:
                f.write('CT END\r\n')
            self.assertEqual(r.ct_ready(n, 1), 'after CT END, before unplug-bulk waited')
            self.assertEqual(r.ct_done(n, 1), 'CT END')
            self.assertEqual(M.Matrix.ct_state('rdcuxhci: CT CANCEL unplug-bulk pipe=00000082 waiting\r\n'),
                             'waiting')
        finally:
            shutil.rmtree(t)


class Summary(unittest.TestCase):
    def test_evaluate_legs(self):
        t = tempfile.mkdtemp()
        try:
            plan, _ = L.select('im2,audio,ftdi,cancel', 'xp', set(['ftdi', 'rdcudev', 'ctllen']))
            lines = ['E0 LEG im2 begin dev 01 -', 'E0 CHECK im2-kbd PASS token K1 after 5 s',
                     'E0 CHECK im2-stick-write PASS D:\\L01.BIN', 'E0 CHECK im2-stick-read PASS',
                     'E0 LEG im2 end', 'E0 LEG audio armed']
            Path(os.path.join(t, 'serial-b6.log')).write_text('\r\n'.join(lines) + '\r\n')
            Path(os.path.join(t, 'debugcon-b6.log')).write_text(
                trace_line('S', 1, 0, 3, [2, 1, 0, 0, 0, 2, 8, 0]) + '\r\n')
            l7 = ['E0 LEG audio begin audio 02 -', 'E0 EXIT audio-play 0', 'E0 LEG audio end']
            Path(os.path.join(t, 'serial-b7.log')).write_text('\r\n'.join(l7) + '\r\n')
            L.tone_wav(os.path.join(t, 'audio-b7.wav'), seconds=3)
            l8 = ['E0 LEG ftdi begin ftdi 03 -', 'E0 NOTE ftdi token S123 to COM3', 'E0 LEG ftdi end']
            Path(os.path.join(t, 'serial-b8.log')).write_text('\r\n'.join(l8) + '\r\n')
            Path(os.path.join(t, 'usbser-b8.log')).write_text('E0SER S123\r\n')
            rec = {'legs': plan, 'leg_boots': M.leg_boots(t, ['b6', 'b7', 'b8']), 'lines': lines + l7 + l8}
            checks = {'im2-kbd': ('PASS', 'token K1'), 'im2-stick-write': ('PASS', ''),
                      'im2-stick-read': ('PASS', '')}
            exits = {'audio-play': '0'}
            out = M.evaluate_legs(t, rec, checks, exits, {'audio-play': 'wmplayer playState 1'},
                                  lambda n: 'host=equal')
            self.assertEqual(out['im2'], 'kbd PASS; stick-read PASS; stick-write PASS; stick L01.BIN host=equal; '
                                         'start: mode 2 poll (delivery 2) reason 8 status 00000000')
            self.assertTrue(out['audio'].startswith('play exit 0; capture 3.0 s, sound 3.0 s, 1000 Hz tone 3.0 s: heard'))
            self.assertEqual(out['ftdi'], 'token S123 arrived')
            self.assertEqual(out['cancel'], 'not begun')
        finally:
            shutil.rmtree(t)


class Windows81(unittest.TestCase):
    """The 8164 profile: Windows 8.1 x64 on the i440FX machine of the 10 x64
    base (1064pc), with a different name and set-up elevation method."""

    def test_profile_is_the_10_x64_machine(self):
        p = M.run_e0.PROFILES['8164']
        t = M.run_e0.PROFILES['1064pc']
        self.assertEqual(p['hw'], t['hw'])
        for k in ('family', 'layout', 'watch', 'arch', 'vga'):
            self.assertEqual(p[k], t[k], k)
        self.assertEqual(p['watch'], 'nt6')
        self.assertEqual(p['elevated'], 'winx')
        self.assertEqual(t['elevated'], 'runbox')
        self.assertEqual(p['arch'], 'amd64')
        self.assertEqual(p['hw'][p['hw'].index('-m') + 1], '4096')
        self.assertEqual(p['hw'][p['hw'].index('-machine') + 1], 'pc')
        self.assertEqual(p['hw'][p['hw'].index('-cpu') + 1], 'qemu64')
        self.assertIn('8.1', p['name'])

    def test_listed_once_in_each_table(self):
        self.assertEqual(M.ORDER.count('8164'), 1)
        self.assertEqual(M.ORDER[-1], '8164')
        for t in (L.NT6, L.AMD64, L.NT):
            self.assertEqual(t.count('8164'), 1)
        self.assertNotIn('8164', L.NT5)
        for g in M.ORDER:
            self.assertIn(g, M.run_e0.PROFILES)

    def test_legs_as_for_10_x64(self):
        need = {'ftdi', 'dbgview', 'ctllen', 'rdcudev', 'qemu'}
        plan, skipped = L.select('all', '8164', need)
        ref, _ = L.select('all', '1064pc', need)
        self.assertEqual([l['name'] for l in plan], [l['name'] for l in ref])
        names = [l['name'] for l in plan]
        self.assertIn('im3', names)
        self.assertNotIn('im4', names)
        self.assertIn(('cancel', 'not for 8164'), skipped)
        self.assertIn('"DEFAULT"=dword:0000000f', L.leg_reg('dbgview', '8164'))

    def test_guest_replaces_inbox_xhci_on_8_1(self):
        """Windows 8.1 (ver 6.3) binds its own USBXHCI as 10 does: the
        install and the reinstall after a removal pass /xhci on both."""
        text = Path(os.path.join(GUEST, 'MLEG.CMD')).read_bytes().decode('ascii').replace('\r\n', '\n')
        m = re.search(r'set "XI="\n(.*?)"%XP%" /yes %XI% ', text, re.S)
        self.assertIsNotNone(m)
        self.assertIn('ver | find " 10." >NUL\nif not errorlevel 1 set "XI=/xhci"\n', m.group(1))
        self.assertIn('ver | find " 6.3." >NUL\nif not errorlevel 1 set "XI=/xhci"\n', m.group(1))
        m = re.search(r'^:rebind\n(.*?)^:rebind1\n(.*?)goto :eof', text, re.S | re.M)
        self.assertIsNotNone(m)
        self.assertIn('ver | find " 10." >NUL\nif not errorlevel 1 goto rebind1\n', m.group(1))
        self.assertIn('ver | find " 6.3." >NUL\nif errorlevel 1 goto :eof\n', m.group(1))
        self.assertIn('/yes /xhci ', m.group(2))

    def test_guest_runs_the_64_bit_installer_on_64_bit_windows(self):
        """The installer refuses its 32-bit program on 64-bit Windows, so the
        program every phase runs is RDCUIN64.EXE there, chosen before phase 1."""
        text = Path(os.path.join(GUEST, 'MLEG.CMD')).read_bytes().decode('ascii').replace('\r\n', '\n')
        line = ('if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" if exist %XC%:\\PKG\\tools\\rdcuinst\\RDCUIN64.EXE '
                'set "XP=%XC%:\\PKG\\tools\\rdcuinst\\RDCUIN64.EXE"\n')
        self.assertIn(line, text)
        self.assertLess(text.index('set "XP=%XC%:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE"'), text.index(line))
        self.assertLess(text.index(line), text.index('"%XP%" /list'))
        # a 32-bit command processor names the real architecture elsewhere
        wow = line.replace('%PROCESSOR_ARCHITECTURE%', '%PROCESSOR_ARCHITEW6432%')
        self.assertIn(wow, text)
        self.assertLess(text.index(line), text.index(wow))
        self.assertLess(text.index(wow), text.index('"%XP%" /list'))


class AudioOn98(unittest.TestCase):
    """98 SE binds QEMU's usb-audio to the test set's uac1 (docs/issues/0019,
    0032): it is plugged only where the package carries that driver, the
    driver is staged on the medium and in the guest, and the summary says
    which driver bound; with none to stage the device stays unplugged and
    the summary reads it as not plugged rather than missing."""

    def reading(self, t, guest, uac1=False, cdrom=None):
        pkg = os.path.join(t, 'pkg')
        if uac1:
            d = os.path.join(pkg, 'USBDRV', 'test', 'uac1', '98-me')
            os.makedirs(d, exist_ok=True)
            for n in ('rdcuuac1.inf', 'rdcuuac1.sys'):
                with open(os.path.join(d, n), 'wb') as f:
                    f.write(n.encode('ascii'))
        else:
            os.makedirs(pkg, exist_ok=True)
        a = argparse.Namespace(guest=guest, base='b', package=pkg, e0cm='e', work=os.path.join(t, 'w'),
                               port=48990, cdrom=cdrom, qemu=os.path.join(t, 'qemu.exe'), layout=None,
                               legs=None, legs_only=False, flavour='release',
                               rdcudev=None, ftdi=None, dbgview=None, ctllen=None)
        r = M.Matrix(a)
        r.notes = []
        r.note = r.notes.append
        return r

    def plugs(self, guest, what, e0=False, uac1=False):
        sent = []
        keep = (M.q.qmp, M.q.hmp, M.time.sleep)
        M.q.qmp = lambda port, cmd, args=None, allow_error=False: sent.append((cmd, args)) or {}
        M.q.hmp = lambda port, cmd: ''
        M.time.sleep = lambda s: None
        t = tempfile.mkdtemp()
        try:
            r = self.reading(t, guest, uac1)
            if uac1:
                # The guest has said its staging is in place (E0UAC1.BAT, before
                # the first plug); without that line the audio device is not plugged.
                r.dir = os.path.join(t, 'run')
                os.makedirs(r.dir)
                r.boots = ['b2']
                with open(os.path.join(r.dir, 'serial-b2.log'), 'w') as f:
                    f.write('E0 CHECK audio-uac1-stage PASS\r\n')
            if e0:
                # E0's own plug (tests/guests/run_e0.py), which the
                # matrix's replaces.
                M.run_e0.Reading.plug(r, what)
            else:
                r.plug(what)
        finally:
            M.q.qmp, M.q.hmp, M.time.sleep = keep
            shutil.rmtree(t)
        return r, sent

    def test_98se_audio_plugged_with_uac1(self):
        for guest in ('98se', '98se-sl'):
            for what in ('audio', 'haudio'):
                r, sent = self.plugs(guest, what, uac1=True)
                self.assertEqual([c for c, _ in sent], ['device_add'], (guest, what))
                self.assertEqual(sent[0][1]['driver'], 'usb-audio')
                self.assertEqual(r.not_plugged, set())
                self.assertIn(what, r.plugged)

    def test_98se_audio_not_plugged_without_uac1(self):
        for guest in ('98se', '98se-sl'):
            for what in ('audio', 'haudio'):
                r, sent = self.plugs(guest, what)
                self.assertEqual(sent, [], (guest, what))
                self.assertEqual(r.not_plugged, {what})
                self.assertNotIn(what, r.plugged)
                self.assertTrue(any('docs/issues/0019' in n and 'no test uac1' in n for n in r.notes))

    def test_e0_plug(self):
        r, sent = self.plugs('98se', 'audio', e0=True)
        self.assertEqual(sent, [])
        self.assertEqual(r.not_plugged, {'audio'})
        r, sent = self.plugs('98se', 'audio', e0=True, uac1=True)
        self.assertEqual([c for c, _ in sent], ['device_add'])
        self.assertEqual(r.not_plugged, set())
        r, sent = self.plugs('xp', 'audio', e0=True)
        self.assertEqual([c for c, _ in sent], ['device_add'])
        self.assertEqual(r.not_plugged, set())

    def test_profile_that_leaves_audio_out_still_does(self):
        # usbaudio=False, kept as a profile setting: the device is not
        # plugged whatever the package carries.
        M.run_e0.PROFILES['noaudio'] = dict(M.run_e0.PROFILES['me'], usbaudio=False)
        try:
            r, sent = self.plugs('noaudio', 'audio', uac1=True)
        finally:
            del M.run_e0.PROFILES['noaudio']
        self.assertEqual(sent, [])
        self.assertEqual(r.not_plugged, {'audio'})

    def test_guest_that_did_not_stage_gets_no_audio_device(self):
        t = tempfile.mkdtemp()
        try:
            r = self.reading(t, '98se', True)
            r.dir = os.path.join(t, 'run')
            os.makedirs(r.dir)
            r.boots = ['b2']
            ser = os.path.join(r.dir, 'serial-b2.log')
            for lines, left_out in (([], True), (['E0 CHECK audio-uac1-stage FAIL no INF'], True),
                                    (['E0 CHECK audio-uac1-stage FAIL no INF', 'E0 CHECK audio-uac1-stage PASS'], False),
                                    (['E0 CHECK audio-uac1-stage PASS'], False)):
                with open(ser, 'w') as f:
                    f.write(''.join(l + '\r\n' for l in lines))
                self.assertEqual(bool(r.audio_left_out()), left_out, lines)
        finally:
            shutil.rmtree(t)

    def test_98se_other_devices_plugged(self):
        r, sent = self.plugs('98se', 'kbd')
        self.assertEqual([c for c, _ in sent], ['device_add'])
        self.assertEqual(r.not_plugged, set())

    def test_other_systems_plug_audio(self):
        for guest in ('me', 'xp', '7'):
            r, sent = self.plugs(guest, 'audio', uac1=True)
            self.assertEqual([c for c, _ in sent], ['device_add'], guest)
            self.assertEqual(sent[0][1]['driver'], 'usb-audio')
            self.assertEqual(r.not_plugged, set())

    def stage(self, guest, uac1=True):
        t = tempfile.mkdtemp()
        try:
            r = self.reading(t, guest, uac1)
            m = os.path.join(t, 'medium')
            os.makedirs(m)
            r.stage_uac1(m)
            d = os.path.join(m, 'UAC1')
            return r, (sorted(os.listdir(d)) if os.path.isdir(d) else None)
        finally:
            shutil.rmtree(t)

    def test_uac1_staged_on_the_medium_of_98_se_only(self):
        self.assertEqual(self.stage('98se')[1], ['rdcuuac1.inf', 'rdcuuac1.sys'])
        self.assertEqual(self.stage('98se-sl')[1], ['rdcuuac1.inf', 'rdcuuac1.sys'])
        for guest in ('me', 'xp', '2000', '7'):
            self.assertIsNone(self.stage(guest)[1], guest)
        self.assertIsNone(self.stage('98se', uac1=False)[1])

    def test_uac1_folder_needs_both_files(self):
        t = tempfile.mkdtemp()
        try:
            self.assertIsNone(M.run_e0.uac1_folder(None))
            self.assertIsNone(M.run_e0.uac1_folder(t))
            with open(os.path.join(t, 'rdcuuac1.inf'), 'w') as f:
                f.write('x')
            self.assertIsNone(M.run_e0.uac1_folder(t))
            with open(os.path.join(t, 'rdcuuac1.sys'), 'w') as f:
                f.write('x')
            self.assertEqual(M.run_e0.uac1_folder(t), os.path.abspath(t))
        finally:
            shutil.rmtree(t)

    def test_copy_prompt_is_offered_the_staging_folder(self):
        t = tempfile.mkdtemp()
        try:
            r = self.reading(t, '98se', True)
            self.assertIn('C:\\RDCUUAC1', r.copy_dirs())
        finally:
            shutil.rmtree(t)

    def test_capture_kept_only_where_uac1_is_bound(self):
        t = tempfile.mkdtemp()
        try:
            r = self.reading(t, '98se', True)
            self.assertTrue(r.audiodev('b3').startswith('wav,id=e0snd,path='))
            self.assertTrue(r.audiodev('b3').endswith('audio-b3.wav,out.frequency=48000,out.channels=2,out.format=s16'))
            self.assertEqual(self.reading(t, 'me', True).audiodev('b3'), 'none,id=e0snd')
        finally:
            shutil.rmtree(t)
        t = tempfile.mkdtemp()
        try:
            self.assertEqual(self.reading(t, '98se', False).audiodev('b3'), 'none,id=e0snd')
        finally:
            shutil.rmtree(t)

    def test_wav_sound(self):
        t = tempfile.mkdtemp()
        try:
            p = os.path.join(t, 'a.wav')
            with open(p, 'wb') as f:
                f.write(b'\0' * 44 + struct.pack('<4h', 0, 5, 0, -7))
            self.assertEqual(M.run_e0.wav_sound(p), (8, 2))
            self.assertIsNone(M.run_e0.wav_sound(os.path.join(t, 'none.wav')))
        finally:
            shutil.rmtree(t)

    def test_guest_scripts_stage_before_the_plug_and_check_after(self):
        for path in (os.path.join(GUEST, 'MLEG.BAT'), os.path.join(HERE, '..', 'guest', 'E0LEG.BAT')):
            with open(path, 'rb') as f:
                text = f.read().decode('ascii').replace('\r\n', '\n')
            stage = text.index('E0UAC1.BAT stage')
            plug = text.index('echo E0 WANT plug audio>COM1')
            check = text.index('E0UAC1.BAT check')
            self.assertLess(stage, plug, path)
            self.assertLess(plug, check, path)
            # riguac1-98se-1: a check straight after the plug ran while the
            # host was still answering the copy prompt (file not yet there).
            self.assertLess(text.index('SNAP.BAT enabled'), check, path)

    def test_uac1_script_stages_the_inf_where_windows_searches(self):
        with open(os.path.join(HERE, '..', 'guest', 'E0UAC1.BAT'), 'rb') as f:
            text = f.read().decode('ascii').replace('\r\n', '\n')
        self.assertIn('copy %XC%:\\UAC1\\RDCUUAC1.INF C:\\WINDOWS\\INF\\RDCUUAC1.INF', text)
        self.assertIn('copy %XC%:\\UAC1\\RDCUUAC1.SYS C:\\RDCUUAC1\\RDCUUAC1.SYS', text)
        self.assertIn('echo E0 CHECK audio-uac1-stage PASS>COM1', text)
        self.assertIn('echo E0 CHECK audio-uac1-file PASS>COM1', text)
        self.assertIn('echo E0 CHECK audio-uac1-file FAIL', text)
        # Nothing happens where the host put no uac1 on the medium.
        self.assertIn('if not exist %XC%:\\UAC1\\RDCUUAC1.INF goto end', text)

    def test_cd_source(self):
        with tempfile.TemporaryDirectory() as t, patch.object(M.Watch, 'dirs', None):
            for guest, first in (('98se', 'F'), ('98se-sl', 'E')):
                with self.subTest(guest=guest, first=first):
                    r = self.reading(t, guest, cdrom='windows.iso')
                    source = first + r':\WIN98'
                    w = r.make_watcher('9x')
                    self.assertEqual(w.setup_media_dir, r'E:\WIN98')
                    w.copy_typed = 2
                    r.on_line('E0 CD ' + first, w)
                    r.on_line('E0 CD G', w)
                    self.assertEqual(w.setup_media_dir, source)
                    self.assertEqual(w.copy_dirs[:4],
                                     [source, source, r'C:\RDCUSB', r'C:\RDCUUAC1'])
                    self.assertEqual(w.copy_typed, 2)
                    next_boot = r.make_watcher('9x')
                    # Reading.leg sets its default list after creating the
                    # watcher. The matrix's profile list takes precedence.
                    ordinary = r.copy_dirs_9x()
                    self.assertNotEqual(ordinary, w.copy_dirs)
                    next_boot.copy_dirs = ordinary
                    self.assertEqual(next_boot.setup_media_dir, source)
                    self.assertEqual(next_boot.copy_dirs, w.copy_dirs)
                    self.assertIsNot(next_boot.copy_dirs, w.copy_dirs)
                    r = self.reading(t, guest)
                    w = r.make_watcher('9x')
                    r.on_line('E0 CD F', w)
                    self.assertIsNone(w.setup_media_dir)
                    self.assertEqual(w.copy_dirs[:3],
                                     [r'C:\RDCUSB', r'C:\RDCUUAC1', r'C:\WINDOWS\OPTIONS\CABS'])

    def test_me_uses_ordinary_copy_paths(self):
        with tempfile.TemporaryDirectory() as t, patch.object(M.Watch, 'dirs', None):
            for cdrom in (None, 'windows.iso'):
                with self.subTest(cdrom=cdrom):
                    r = self.reading(t, 'me', cdrom=cdrom)
                    w = r.make_watcher('9x')
                    r.on_line('E0 CD F', w)
                    self.assertIsNone(w.setup_media_dir)
                    self.assertEqual(w.copy_dirs[:3],
                                     [r'C:\RDCUSB', r'C:\RDCUUAC1', r'C:\WINDOWS\OPTIONS\CABS'])

    def test_audio_fixture_requires_a_pending_post_rescan_source_prompt(self):
        with tempfile.TemporaryDirectory() as t, patch.object(M.Watch, 'dirs', None), \
                patch.object(M.run_e0.screens, 'dialog98') as dialog:
            r = self.reading(t, '98se', uac1=True)
            w = r.make_watcher('9x')
            w.prefix = 'b2-'
            r.shot = Mock()
            r.on_line('E0 NOTE audio-setup pre-cycle pending KS.SYS absent', w)
            r.shot.assert_not_called()
            self.assertIsNone(r.fixture_failure)
            pending = 'E0 NOTE audio-setup post-rescan pending SysAudio not started'
            w.source_prompt_turns = 3
            r.on_line('E0 NOTE audio-setup post-rescan waiting', w)
            dialog.return_value = 'insert-disk-copy'
            w.source_prompt_turns += 1
            r.on_line(pending, w)
            self.assertIsNone(r.fixture_failure)
            w.source_prompt_turns += 1
            dialog.return_value = 'other'
            r.on_line(pending, w)
            self.assertIsNone(r.fixture_failure)
            dialog.return_value = 'insert-disk-copy'
            r.on_line(pending, w)
            r.shot.assert_called_with('b2-pending-install')
            self.assertEqual(r.fixture_failure,
                             'SysAudio not started (source prompt in b2-pending-install.png)')

    def test_fixture_verdict_and_summary(self):
        with tempfile.TemporaryDirectory() as t:
            r = Mock(dir=os.path.join(t, '98se'))
            os.makedirs(r.dir)
            path = os.path.join(r.dir, 'result.json')
            reason = 'KS.SYS absent (source prompt in b2-pending-install.png)'
            old = {'lines': ['E0 CHECK fixture-pending-install FAIL KS.SYS absent']}
            cases = (
                ({'lines': ['E0 NOTE audio-setup pre-cycle pending KS.SYS absent']}, False, 1, None),
                ({'lines': ['E0 CHECK kbd-enable FAIL', 'E0 END']}, False, 2, None),
                ({'lines': ['E0 END']}, False, 0, None),
                ({'lines': ['E0 END'], 'fixture_failure': reason}, False, 3, reason),
                ({'lines': ['E0 CHECK kbd-enable FAIL', 'E0 END'], 'fixture_failure': reason},
                 False, 2, reason),
                ({'lines': ['E0 CHECK stick-rescan-read FAIL', 'E0 END'], 'fixture_failure': reason},
                 False, 2, reason),
                ({'lines': ['E0 END'], 'fixture_failure': reason, 'rand_sha256': 'expected',
                  'stick_readback_sha256': {'RAND3.BIN': 'actual'}}, False, 2, reason),
                ({'lines': ['E0 CHECK kbd-enable FAIL'], 'fixture_failure': reason}, False, 1, reason),
                ({'lines': [], 'fixture_failure': reason}, False, 1, reason),
                (old, True, 3, 'KS.SYS absent'),
                (old, False, 1, 'KS.SYS absent'),
                ({'lines': ['E0 CHECK stick-enable-read FAIL', *old['lines']]},
                 True, 1, 'KS.SYS absent'),
            )
            for rec, stopped, code, failure in cases:
                with self.subTest(rec=rec, stopped=stopped):
                    with open(path, 'w') as f:
                        json.dump(rec, f)
                    self.assertEqual(M.verdict(r, 'E0 END' in rec['lines'], stopped), code)
                    self.assertEqual(M.evaluate(r.dir)[1].get('fixture_failure'), failure)
            with patch('builtins.print'):
                M.summary(t)
            with open(os.path.join(t, 'matrix.txt')) as f:
                self.assertIn('Fixture failure: KS.SYS absent', f.read())

    def test_all_fixture_and_reading_failures(self):
        cases = (
            (['E0 END'], 3, None, 3, None),
            (['E0 CHECK kbd-enable FAIL', 'E0 END'], 2, None, 1, '98se'),
            ([], 1, None, 1, '98se'),
            (['E0 END'], 3, 2, 1, 'xp'),
        )
        for lines, code, xp_code, expected, bad in cases:
            with self.subTest(lines=lines, xp_code=xp_code), tempfile.TemporaryDirectory() as t:
                bases = os.path.join(t, 'bases.txt')
                with open(bases, 'w') as f:
                    f.write('98se base.qcow2\nxp xp.qcow2\n')
                work = os.path.join(t, 'work')
                for guest, rec in (('98se', {'lines': lines, 'fixture_failure': 'pending setup'}),
                                   ('xp', {'lines': ['E0 CHECK kbd FAIL', 'E0 END']})):
                    os.makedirs(os.path.join(work, guest))
                    with open(os.path.join(work, guest, 'result.json'), 'w') as f:
                        json.dump(rec, f)
                a = self.reading(t, '98se').a
                a.bases, a.work, a.jobs = bases, work, 2
                a.guests = '98se' if xp_code is None else '98se,xp'
                children = [Mock(returncode=c, poll=Mock(return_value=c))
                            for c in (code, xp_code) if c is not None]
                with patch.object(M.subprocess, 'Popen', side_effect=children), \
                        patch.object(M.time, 'sleep'), patch('builtins.print') as report:
                    self.assertEqual(M.run_all(a), expected)
                self.assertIn('fixture failures: 98se', [c.args[0] for c in report.call_args_list])
                failures = [c.args[0] for c in report.call_args_list
                            if c.args[0].startswith('failed or incomplete readings:')]
                self.assertEqual(failures, ['failed or incomplete readings: ' + bad] if bad else [])

    def test_audio_poll_deadline_and_cycle_paths_in_guest_batch(self):
        with open(os.path.join(GUEST, 'MLEG.BAT'), encoding='ascii') as f:
            script = f.read()
        with open(os.path.join(HERE, '..', 'guest', 'E0NAP.BAT'), encoding='ascii') as f:
            pause = int(re.search(r'/t:x,(\d+)', f.read())[1])
        limit = re.search(r'^set XL=(x+)$', script, re.M)[1]
        poll_pause = re.search(r'E0NAP\.BAT (x+)\nset XA=%XA%x\ngoto audwait', script)[1]
        self.assertEqual(len(limit) * len(poll_pause) * pause, 120)
        pre = script[script.index('E0 WANT plug audio'):script.index(':cycle\n')]
        self.assertIn(r'if not exist %XC%:\UAC1\RDCUUAC1.INF goto cycle', pre)
        self.assertIn(r'if exist C:\E0\AUDREADY.ON goto audready', pre)
        self.assertIn('if "%XA%"=="%XL%" goto audpending', pre)
        launch = next(line for line in pre.splitlines() if line.startswith('start /w cscript'))
        self.assertLess(len(launch.replace('%XC%', 'D').replace('%XP%', 'post-rescan')), 127)
        self.assertIn('goto audnext\n:audready', pre)
        self.assertIn('goto cycle\n', pre[pre.index(':audnext\n'):])
        post = script[script.index('E0CM.EXE rescan'):]
        self.assertIn('echo E0 NOTE audio-setup post-rescan waiting>COM1\ngoto audstart', post)

    @unittest.skipUnless(shutil.which('cscript'), 'requires Windows Script Host')
    def test_audio_setup_tree_gate(self):
        audio = ('6 | status=19806AEE | problem=0 | '
                 r'USB\VID_46F4&PID_0002&MI_00\port4 | USB Audio 1.0 for testing (RDC)')
        sysaudio = ('2 | status=28000628 | problem=0 | '
                    r'SW\{A7C7A5B0-5AF3-11D1-9CED-00A024BF0407}\{9B365890-165F-11D0-A195-0020AFD156E4} | ')
        pending = sysaudio.replace('28000628 | problem=0', '28000620 | problem=1')
        cases = (
            ([audio, sysaudio], False, 'KS.SYS absent'),
            ([audio], True, 'SysAudio not started'),
            ([audio, pending], True, 'SysAudio not started'),
            ([audio, sysaudio.replace('28000628', '28000620')], True, 'SysAudio not started'),
            ([audio.replace('19806AEE', '19806AE6'), sysaudio], True, 'USB audio not started'),
            ([audio, sysaudio], True, None),
        )
        for lines, has_ks, reason in cases:
            with self.subTest(lines=lines, has_ks=has_ks), tempfile.TemporaryDirectory() as t:
                tree, ks, ready, status = (os.path.join(t, f) for f in ('AUDTREE.TXT', 'ks.sys', 'AUDREADY.ON', 'AUDSTAT.TXT'))
                if has_ks:
                    open(ks, 'wb').close()
                with open(tree, 'w', encoding='ascii') as f:
                    f.write('\n'.join(lines) + '\n')
                subprocess.run(['cscript', '//nologo', os.path.join(GUEST, 'M9AUDIO.VBS'),
                                t, ks, 'pre-cycle'],
                               check=True, capture_output=True, timeout=15)
                self.assertEqual(os.path.isfile(ready), reason is None)
                if reason is not None:
                    with open(status, encoding='ascii') as f:
                        self.assertEqual(f.read().strip(), 'E0 NOTE audio-setup pre-cycle pending ' + reason)

    def test_e0_copy_prompt_is_offered_the_staging_folder(self):
        t = tempfile.mkdtemp()
        try:
            r = self.reading(t, '98se', True)
            r.source_path = lambda: r'D:\WIN98'
            self.assertEqual(M.run_e0.Reading.copy_dirs_9x(r), [
                r'C:\RDCUSB', r'C:\XHCI98', r'C:\RDCUUAC1',
                r'C:\WINDOWS\SYSTEM32\DRIVERS', r'C:\WINDOWS\SYSTEM',
                r'D:\WIN98', r'C:\WINDOWS\OPTIONS\CABS',
            ])
        finally:
            shutil.rmtree(t)

    def test_record_names_the_staged_driver_and_the_capture(self):
        t = tempfile.mkdtemp()
        try:
            r = self.reading(t, '98se', True)
            r.dir = os.path.join(t, 'run')
            os.makedirs(r.dir)
            r.boots = ['b1', 'b2']
            with open(os.path.join(r.dir, 'audio-b2.wav'), 'wb') as f:
                f.write(b'\0' * 44 + struct.pack('<3h', 0, 9, 0))
            self.assertEqual(r.audio_record(), {'audio_driver': 'uac1',
                                                'audio_capture': {'b2': {'bytes': 6, 'nonzero_samples': 1}}})
            self.assertIsNone(self.reading(t, 'me', True).audio_record()['audio_driver'])
        finally:
            shutil.rmtree(t)
        t = tempfile.mkdtemp()
        try:
            self.assertEqual(self.reading(t, '98se', False).audio_record(),
                             {'audio_driver': None, 'audio_capture': {}})
        finally:
            shutil.rmtree(t)

    def test_prepare_puts_uac1_on_the_medium(self):
        keep = (M.q.image_format, M.q.new_overlay, M.q.make_fat_image, M.BIG_MIB)
        M.q.image_format = lambda qimg, base: 'qcow2'
        M.q.new_overlay = lambda *a: None
        M.q.make_fat_image = lambda *a: None
        M.BIG_MIB = 0
        t = tempfile.mkdtemp()
        try:
            with open(os.path.join(t, 'E0CM.EXE'), 'wb') as f:
                f.write(b'x')
            r = self.reading(t, '98se', True)
            r.a.e0cm = os.path.join(t, 'E0CM.EXE')
            r.prepare()
            d = os.path.join(r.dir, 'medium', 'UAC1')
            self.assertEqual(sorted(os.listdir(d)), ['rdcuuac1.inf', 'rdcuuac1.sys'])
            self.assertTrue(os.path.isfile(os.path.join(r.dir, 'medium', 'E0UAC1.BAT')))
            self.assertTrue(os.path.isfile(os.path.join(r.dir, 'medium', 'PKG', 'USBDRV', 'test', 'uac1', '98-me', 'rdcuuac1.sys')))
        finally:
            M.q.image_format, M.q.new_overlay, M.q.make_fat_image, M.BIG_MIB = keep
            shutil.rmtree(t)

    def summary(self, rec, tree_devices=None, tree_hub=None, tree_enabled=None, report_start=None):
        t = tempfile.mkdtemp()
        try:
            d = os.path.join(t, 'r')
            os.makedirs(os.path.join(d, 'logs'))
            with open(os.path.join(d, 'result.json'), 'w') as f:
                json.dump(rec, f)
            for k, v in (('tree-devices', tree_devices), ('tree-hub', tree_hub), ('tree-enabled', tree_enabled),
                         ('report-start', report_start)):
                if v is not None:
                    with open(os.path.join(d, 'logs', k + '.txt'), 'w') as f:
                        f.write(v)
            return M.evaluate(d)[1]
        finally:
            shutil.rmtree(t)

    def test_summary_reads_platform_notes_in_both_report_layouts(self):
        legacy = ('      Driver log (rdcuxhci)\n'
                  '          | RDC USB driver log\n'
                  '          | plat.facts=00000001\n'
                  '          | plat.wdm=00000002\n')
        unified = ('RDC USB Tree 0.1.8.0 - report\nMade by: /report\n\n'
                   'USB host controllers (1)\n========================\n'
                   'Controller 1 of 1: QEMU xHCI\nrdcuxhci driver log\n'
                   'plat.facts=00000001\nplat.wdm=00000002\n'
                   "Setup's log\n===========\nplat.facts=00000003\n"
                   'The device tree\n===============\nEnd of the report.\n')
        for report in (legacy, unified):
            with self.subTest(report=report):
                result = self.summary({'lines': ['E0 EXIT report-start 0']}, report_start=report)
                self.assertIn('start (exit 0): plat.facts=00000001 plat.wdm=00000002', result['notes'])

    def test_summary_reports_both_certificate_store_exits(self):
        phase0 = 'E0 PHASE 0 signing'
        self.assertEqual(self.summary({'lines': [phase0]})['signing_cert'],
                         'no certificate result reported')
        res = self.summary({'lines': [phase0, 'E0 EXIT signing-cert 0 1']})
        self.assertEqual(res['signing_cert'], 'store exits (Root, TrustedPublisher) 0 1')
        self.assertNotIn('signing_cert', self.summary({'lines': []}))

    def test_summary_says_not_plugged(self):
        for skipped, audio, hub in ((['audio', 'haudio'], 'not plugged (docs/issues/0019)', 'audio not plugged'),
                                    ([], 'not in tree', 'audio -')):
            res = self.summary({'lines': [], 'not_plugged': skipped})
            self.assertEqual(res['audio'], audio)
            self.assertTrue(res['hubdev'].endswith(hub), res['hubdev'])

    def audio_tree(self, name):
        return ('3 | status=0180200A | problem=0 | USB\\VID_46F4&PID_0002&MI_00\\C | %s\r\n' % name)

    def test_summary_says_which_driver_bound(self):
        res = self.summary({'lines': ['E0 CHECK audio-uac1-file PASS'], 'audio_driver': 'uac1',
                            'audio_capture': {'b3': {'bytes': 100, 'nonzero_samples': 40}}},
                           self.audio_tree('USB Audio 1.0 for testing (RDC)'))
        self.assertEqual(res['audio'], 'USB Audio 1.0 for testing (RDC) problem=0; '
                         "driver: the test set's uac1 (rdcuuac1.sys); rdcuuac1.sys in SYSTEM32\\DRIVERS PASS; "
                         'capture b3 40 samples not 0')

    def test_summary_reads_the_uac1_from_the_tree_after_the_enable(self):
        # riguac1-98se-1: after the plug the copy prompt was not yet answered
        # (problem 1, "Audio Device"); the uac1 was bound after the enable.
        res = self.summary({'lines': [], 'audio_driver': 'uac1'},
                           self.audio_tree('Audio Device').replace('problem=0', 'problem=1'),
                           tree_enabled=self.audio_tree('USB Audio 1.0 for testing (RDC)'))
        self.assertEqual(res['audio'], 'USB Audio 1.0 for testing (RDC) problem=0; '
                         "driver: the test set's uac1 (rdcuuac1.sys)")

    def test_summary_flags_usbaudio_where_uac1_was_staged(self):
        res = self.summary({'lines': [], 'audio_driver': 'uac1'}, self.audio_tree('USB Audio Device'))
        self.assertIn("driver: Windows' own usbaudio.sys (the test uac1 was staged and not every audio function bound to it)",
                      res['audio'])

    def test_summary_names_usbaudio_where_none_was_staged(self):
        res = self.summary({'lines': []}, self.audio_tree('USB Audio Device'))
        self.assertEqual(res['audio'], "USB Audio Device problem=0; driver: Windows' own usbaudio.sys")


class Scripts(unittest.TestCase):
    def test_boot_menu_requires_a_fresh_template_before_each_key(self):
        rig = object.__new__(M.Matrix)
        rig.qmp, rig.dir, rig.shot = 1234, 'WORK', Mock()
        with patch.object(M.q, 'grab', side_effect=['first', 'decoy', 'chosen']), \
                patch.object(M.q, 'send_chord') as key, \
                patch.object(M.time, 'sleep'), \
                patch.object(M.run_e0.screens, 'fixed_match', side_effect=lambda frame, kind:
                             (frame in ('first', 'chosen') if kind == 'advanced-boot-options'
                              else frame == 'chosen')):
            self.assertTrue(rig.boot_menu())
            key.assert_called_once_with(1234, 'down')
            self.assertTrue(rig.boot_menu())
            self.assertEqual([c.args[1] for c in key.call_args_list], ['down', 'ret'])

    def test_ascii_crlf(self):
        files = [os.path.join(GUEST, f) for f in os.listdir(GUEST)]
        files += [os.path.join(HERE, f) for f in ('legs.py', 'run_matrix.py', 'test_legs.py', 'README.md')]
        for p in files:
            b = Path(p).read_bytes()
            self.assertFalse(any(c >= 0x80 or (c < 0x20 and c not in (9, 10, 13)) for c in b), p)
            self.assertEqual(b.count(b'\n'), b.count(b'\r\n'), p)

    def test_mleg_labels(self):
        text = Path(os.path.join(GUEST, 'MLEG.CMD')).read_bytes().decode('ascii')
        labels = set(re.findall(r'^:([A-Za-z0-9_-]+)\r?$', text, re.M))
        for m in re.finditer(r'\b(?:goto|call) :?([A-Za-z0-9_-]+)', text, re.I):
            name = m.group(1)
            if name.lower() == 'eof' or '%' in text[m.end():m.end() + 1]:
                continue
            self.assertIn(name, labels, 'MLEG.CMD names a label it lacks: %s' % name)


if __name__ == '__main__':
    unittest.main(verbosity=2)
