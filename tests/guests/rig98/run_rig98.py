"""One scripted install-and-use reading on Windows 98 SE or ME for one
controller type (README.md):

  python run_rig98.py one --guest 98se|me --controller ich9|xhci|uhci|ohci [--driver rdcu|xhci98|winusb]
         --base <image> --package <folder> --work <folder> --port N
         [--cdrom <iso>] [--qemu <exe>] [--flavour qemu|release]
         [--stick-rw drive|none] [--layout qwerty|dvorak] [--real rtl8157]

The machine and the guest scripts are tests/guests/rdcu-9x/vm9x.py's (the
hand-driven readings), driven here by the host: the package's driver put on
the controller through the system's own Add New Hardware wizards by keys, a
restart, a start with the USB keyboard and the stick present from power-on,
the keyboard read through its token, the stick written and compared, and
the stick image read back on the host. The judging is rig98_eval.py's.

--real puts a real device, passed by QEMU's usb-host by its vendor and
product ids alone, in place of the stick on xhci (a SuperSpeed root port,
p3=4 in every start) or ich9 (high speed on EHCI port 4), and reads its
enumeration (README.md, "A real device").

Exit: 0 every required check passed, 2 the reading ended and a check failed
or was not read, 1 it did not end, 4 a file is missing or an argument is not
taken.
"""

import argparse
import importlib.util
import json
import os
import shutil
import subprocess
import sys
import threading
import time
import types

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..'))
import qemuguest as q          # noqa: E402
import screens                 # noqa: E402
import rig98_eval as ev        # noqa: E402
import rig98_plan as plan      # noqa: E402


def load_vm9x():
    spec = importlib.util.spec_from_file_location('vm9x', os.path.join(HERE, '..', 'rdcu-9x', 'vm9x.py'))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    # the two controllers vm9x does not know: a PIIX3 UHCI and an OHCI, each
    # the machine's only USB controller, as the bus xh
    m.CONTROLLERS.setdefault('uhci', ['-device', 'piix3-usb-uhci,id=xh'])
    m.CONTROLLERS.setdefault('ohci', ['-device', 'pci-ohci,id=xh'])
    return m


V = load_vm9x()
TOKEN = 'K123456'
LOOK_S = 4          # seconds between looks at the screen


class Rig(object):
    def __init__(self, a):
        self.a = a
        self.dir = os.path.join(os.path.abspath(a.work), a.guest)
        self.shots = os.path.join(self.dir, 'screens')
        self.t0 = time.time()
        self.starts = []
        self.sess = plan.Sessions()
        self.pending = None          # what the current wizard session still gets
        self.plan = []
        self.walked = 0
        self.use_hid = []
        self.owns = False
        self.desk_since = None
        self.tag = ''
        self.plan_started = 0
        self.real = getattr(a, 'real', None)
        self.usbinfo = ''
        self.libusb_stopped = False

    # ------------------------------------------------------------ record

    def note(self, text):
        line = '%7.0f s  %s' % (time.time() - self.t0, text)
        print('[%s] %s' % (self.a.guest, line), flush=True)
        with open(os.path.join(self.dir, 'host.log'), 'a') as f:
            f.write(line + '\n')

    # ------------------------------------------------------------ the guest

    def serial_text(self, tag):
        p = os.path.join(self.dir, 'serial-%s.log' % tag)
        try:
            with open(p, 'rb') as f:
                return f.read().decode('latin-1').replace('\x00', '')
        except OSError:
            return ''

    def alive(self):
        try:
            q.qmp(self.a.port, 'query-status', timeout=8)
            return True
        except Exception:
            return False

    def start_options(self, ns):
        return ns

    def start(self, tag, devices):
        a = self.a
        extra = []
        if self.libusb_stopped:
            raise RuntimeError('stopped by the libusb rule; no further start')
        if devices:
            kbd, stick = plan.controller_devices(a.controller)
            stick = [s.replace('{stick}', os.path.join(self.dir, 'stick.qcow2')) for s in stick]
            extra = kbd if self.real else kbd + stick
        ns = types.SimpleNamespace(dir=self.dir, tag=tag, port=a.port, qemu=a.qemu, cdrom=a.cdrom,
                                   controller=a.controller, controller_props=None, qemu_arg=extra,
                                   sleep=False)
        self.owns = False
        self.desk_since = None
        free = q.port_free(a.port)
        try:
            self.proc = V.start(self.start_options(ns))
        except BaseException:
            if free and self.alive():
                q.qmp(a.port, 'quit', allow_error=True)
            raise
        self.owns = True
        self.tag = tag
        self.starts.append(tag)
        self.sess = plan.Sessions()
        self.pending = None
        self.walked = 0
        w = Watch(a.port, a.layout, '9x', self.shots, self.note)
        w.prefix = tag + '-'
        w.rig = self
        # the CD's 98 SE folder twice (the Insert Disk box before the prompt
        # is taken for the prompt and takes one turn), then Windows' own
        # folder; the turn then starts again (matrix's lesson)
        w.copy_dirs = [r'E:\WIN98', r'E:\WIN98', r'C:\WINDOWS\OPTIONS\CABS'] * 10
        # a restart question: Yes in an install start (QEMU ends at the
        # restart, -action reboot=shutdown, and the next start reads the
        # install), No in the use start
        w.question_key = 'alt-n' if tag == 'use' else 'ret'
        self.w = w
        self.note('start %s (devices %s)' % (tag, ('kbd' if self.real else 'kbd+stick') if devices else 'none'))

    def wait(self, cond, limit, what):
        """Look at the screen every few seconds, answering what the plan
        says, until cond() or the guest ended or limit seconds. Returns
        'cond', 'ended' or 'limit'."""
        t = time.time()
        while time.time() - t < limit:
            if cond():
                return 'cond'
            if not self.alive():
                self.note('guest ended while waiting for %s' % what)
                return 'ended'
            self.look()
            time.sleep(LOOK_S)
        self.note('limit %d s waiting for %s' % (limit, what))
        return 'limit'

    def look(self):
        try:
            self.w.look()
        except screens.GuestFault:
            raise
        except Exception as e:
            self.note('look failed: %s' % e)

    def quiet_for(self, seconds):
        """True once no dialog has been in front for `seconds`."""
        return self.sess.quiet * (LOOK_S + 2) >= seconds

    def say(self, token):
        return token in self.serial_text(self.tag)

    def run_line(self, line):
        """Start, Run, the line, Enter, through the PS/2 keyboard."""
        q.send_chord(self.a.port, 'meta_l-r', self.a.layout)
        time.sleep(6)
        q.send_chord(self.a.port, 'ctrl-a', self.a.layout)
        q.send_text(self.a.port, line, self.a.layout)
        time.sleep(1)
        q.send_chord(self.a.port, 'ret', self.a.layout)
        self.note('run: %s' % line)

    def run_and_wait(self, line, marker, limit, tries=3):
        for i in range(tries):
            self.run_line(line)
            r = self.wait(lambda: self.say(marker), limit, marker)
            if r != 'limit':
                return r
            self.shot('retry-%s' % marker.replace(' ', '_'))
        return 'limit'

    def shot(self, what):
        try:
            s = q.grab(self.a.port, os.path.join(self.shots, 'tmp.ppm'))
            q.write_png(os.path.join(self.shots, '%s-%s-%d.png' % (self.tag, what, int(time.time() - self.t0))), s)
        except Exception as e:
            self.note('screen not kept (%s)' % e)

    def walk(self, steps, what):
        self.walked += 1
        self.note('wizard walk %s (session %d)' % (what, self.sess.n))
        for kind, val, wait in steps:
            if not self.alive():
                return
            if kind == 'k':
                q.send_chord(self.a.port, val, self.a.layout)
            else:
                q.send_text(self.a.port, val, self.a.layout)
            time.sleep(wait)
            self.shot('%s-%s' % (what, val.replace('\\', '_').replace(':', '')))

    def shutdown(self):
        if not self.alive():
            return
        self.run_line('rundll32.exe shell32.dll,SHExitWindowsEx 1')
        t = time.time()
        while time.time() - t < 150 and self.alive():
            self.look()
            time.sleep(LOOK_S)
        if self.alive():
            self.note('the guest did not switch off; quit')
            q.qmp(self.a.port, 'quit', allow_error=True)
            time.sleep(3)

    # ------------------------------------------------------------ the phases

    def snapshot(self, name):
        """RDSNAP.BAT on the medium; True when its end line came."""
        r = self.run_and_wait('D:\\RDSNAP.BAT D %s' % name, 'RD SNAP %s end' % name, 420, tries=2)
        return r == 'cond'

    def install_start(self, n):
        a = self.a
        self.start('b%d' % n, devices=False)
        self.plan = plan.install_plan(a.guest, a.controller, n)
        self.note('start %d: wizards %s' % (n, self.plan or ['(none expected)']))
        # the desktop and the wizards: until nothing has been in front for a
        # minute after the last wizard, and at least a boot's time
        need = len(self.plan) if n == 1 else 0
        t = time.time()
        r = self.wait(lambda: time.time() - t > 150 and self.sess.n >= need and self.quiet_for(70)
                      or (time.time() - t > 420 and self.sess.n == 0), 1500, 'the wizards to end')
        if r == 'ended':
            return 'ended'
        if r == 'limit':
            self.shot('install-limit')
        self.note('%d wizard sessions seen, %d driver walks' % (self.sess.n, self.walked))
        if a.controller in ('uhci', 'ohci'):
            self.snapshot('inst%d' % n)
            return 'snapped'
        ok = self.snapshot('inst%d' % n)
        return 'snapped' if ok else 'nosnap'

    def read_install(self, n):
        lines, logs = ev.split_serial(self.serial_text('b%d' % n))
        return ev.snap_logs(logs, 'inst%d' % n)

    def installed(self, n):
        c = ev.CONTROLLERS[self.a.controller]
        if c['desc'] is None:
            return True
        return ev.check_install(self.a.controller, self.read_install(n))['status'] == ev.PASS

    def use_start(self):
        a = self.a
        hot = a.controller in plan.HOT_PLUG
        self.start('use', devices=not hot)
        self.plan = []
        self.use_hid = plan.HID_STEPS[a.guest]
        if hot:
            # qemu-xhci with the devices on the command line: the guest did not
            # reach a working desktop in two readings, so the devices are
            # plugged once the desktop has been in front, with no dialog, for
            # 70 seconds
            self.note('use start: %s plugged after the desktop' % ('keyboard' if self.real else 'keyboard and stick'))
            if self.wait(lambda: self.desk_since is not None and time.monotonic() - self.desk_since >= 70, 400, 'the desktop') != 'cond':
                return 'ended'
            for what in (('kbd',) if self.real else ('kbd', 'stick')):
                V.plug(types.SimpleNamespace(what=what, port=a.port, dir=self.dir, at=None, props=None))
        else:
            self.note('use start: %s present from power-on' % ('keyboard' if self.real else 'keyboard and stick'))
        if self.real:
            self.plug_real()
        t = time.time()
        r = self.wait(lambda: self.quiet_for(70) and (self.sess.n >= 1 or time.time() - t > 300), 900,
                      'the device wizards to end')
        if r == 'ended':
            return 'ended'
        self.note('%d wizard sessions seen' % self.sess.n)
        if not self.snapshot('use'):
            self.shot('use-nosnap')
        # the keyboard, through the USB keyboard alone
        for i in range(3):
            q.console_chord(a.port, 'rdvga', 'meta_l-r', a.layout)
            time.sleep(6)
            q.console_chord(a.port, 'rdvga', 'ctrl-a', a.layout)
            q.console_text(a.port, 'rdvga', 'D:\\RDKBD.BAT ' + TOKEN, a.layout)
            q.console_chord(a.port, 'rdvga', 'ret', a.layout)
            self.note('usb keyboard typed the token (try %d)' % (i + 1))
            if self.wait(lambda: self.say('RD KBD ' + TOKEN), 60, 'the token') == 'cond':
                break
            self.shot('kbd-miss')
        if self.real:
            self.unplug_real()
            self.shot('after-real')
        else:
            self.run_and_wait('D:\\RDSTICK.BAT D stick RAND1.BIN', 'RD CHECK stick-read', 300, tries=2)
            self.shot('after-stick')
        self.run_and_wait('D:\\RDEND.BAT', 'RD END', 90, tries=2)
        self.shutdown()
        return 'done'

    # ------------------------------------------------------------ a real device

    def qemu_text(self):
        """Every start's QEMU output (vm9x.py writes its error output there)."""
        out = []
        for tag in self.starts:
            try:
                with open(os.path.join(self.dir, 'qemu-%s.out' % tag), 'rb') as f:
                    out.append(f.read().decode('latin-1'))
            except OSError:
                pass
        return '\n'.join(out)

    def libusb_watch(self, tag):
        while self.tag == tag and not self.libusb_stopped and self.alive():
            ignored, other = ev.libusb_lines(self.qemu_text())
            if other:
                self.libusb_stopped = True
                self.note('STOP: a libusb line other than the ignored one: %s' % other[0])
                q.qmp(self.a.port, 'device_del', {'id': 'rdreal'}, allow_error=True)
                time.sleep(3)
                q.qmp(self.a.port, 'quit', allow_error=True)
                return
            time.sleep(2)

    def plug_real(self):
        d = ev.REAL_DEVICES[self.real]
        ignored, other = ev.libusb_lines(self.qemu_text())
        self.note('before the plug of %s: libusb ignored %d, other %d' % (d['name'], ignored, len(other)))
        r = q.qmp(self.a.port, 'device_add', {'driver': 'usb-host', 'id': 'rdreal', 'bus': 'xh.0', 'port': '4',
                                              'vendorid': d['vid'], 'productid': d['pid'],
                                              'pcap': os.path.join(self.dir, 'usbhost-%s.pcap' % self.tag)},
                  allow_error=True)
        threading.Thread(target=self.libusb_watch, args=(self.tag,), daemon=True).start()
        time.sleep(5)
        self.usbinfo = q.hmp(self.a.port, 'info usb')
        self.note('plugged %s by usb-host (%s): %s' % (d['name'], r, self.usbinfo.strip().replace('\r\n', ' / ')))

    def unplug_real(self):
        q.qmp(self.a.port, 'device_del', {'id': 'rdreal'}, allow_error=True)
        t = time.time()
        while time.time() - t < 30 and 'rdreal' in q.hmp(self.a.port, 'info usb'):
            time.sleep(1)
        ignored, other = ev.libusb_lines(self.qemu_text())
        self.note('unplugged the real device; libusb ignored %d, other %d' % (ignored, len(other)))

    def readback(self):
        if self.real:
            return ev.NOTREAD, 'no stick: a real device in its place'
        raw = os.path.join(self.dir, 'stick.raw')
        try:
            subprocess.run([V.qemu_img(self.a.qemu), 'convert', '-U', '-O', 'raw',
                            os.path.join(self.dir, 'stick.qcow2'), raw], check=True, capture_output=True)
            want = V.sha256(os.path.join(self.dir, 'medium', 'RDDATA', 'RAND.BIN'))
            b = V.fat_read(raw, 'RAND1.BIN')
            if b is None:
                return ev.FAIL, 'RAND1.BIN is not on the stick'
            import hashlib
            return (ev.PASS if hashlib.sha256(b).hexdigest() == want else ev.FAIL), 'read back %d bytes' % len(b)
        except Exception as e:
            return ev.NOTREAD, str(e)
        finally:
            if os.path.exists(raw):
                os.remove(raw)

    # ------------------------------------------------------------ the reading

    def prepare(self):
        a = self.a
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already: a reading starts from a new folder' % self.dir)
        c = ev.CONTROLLERS[a.controller]
        drv = a.package
        if c['inf'] is not None:
            drv = plan.family_folder(a.package, (c['inf'], c['sys']), os.path.isfile)
            if drv is None:
                raise SystemExit('%s holds no folder with both %s and %s' % (a.package, c['inf'], c['sys']))
        os.makedirs(os.path.dirname(self.dir), exist_ok=True)
        if c['inf'] is None:
            # nothing of the package goes on these controllers; the medium
            # still carries the family folder's files, as for the others
            for cand in (os.path.join(a.package, '98-me'), os.path.join(a.package, '98-ME'), a.package):
                if os.path.isdir(cand) and any(f.lower().endswith(('.sys', '.inf')) for f in os.listdir(cand)):
                    drv = cand
                    break
        ns = types.SimpleNamespace(base=a.base, dir=self.dir, driver=drv, qemu=a.qemu)
        V.new(ns)
        for f in os.listdir(os.path.join(HERE, 'guest')):
            shutil.copy(os.path.join(HERE, 'guest', f), os.path.join(self.dir, 'medium', f))
        self.note('medium made from %s' % drv)

    def reading(self):
        a = self.a
        self.prepare()
        ended = False
        n = 0
        ok = False
        while n < a.max_installs and not ok:
            n += 1
            r = self.install_start(n)
            ok = r != 'ended' and self.installed(n)
            self.note('install start %d: %s, installed %s' % (n, r, ok))
            if not ok and r != 'ended':
                # a restart asked for or not, the next start is cold
                self.shutdown()
            elif ok:
                self.shutdown()
            time.sleep(3)
        try:
            use = self.use_start()
        except screens.GuestFault:
            raise
        except Exception as e:
            self.note('use start failed: %s' % e)
            use = 'failed'
        text = self.serial_text('use')
        lines, logs = ev.split_serial(text)
        ended = any(l.strip() == 'RD END' for l in lines)
        debug = None
        dp = os.path.join(self.dir, 'debugcon-use.log')
        if os.path.exists(dp):
            debug = open(dp, 'rb').read().decode('latin-1')
        host, detail = self.readback()
        self.note('host read-back: %s (%s)' % (host, detail))
        if self.real:
            rows, code = ev.evaluate_real(a.controller, a.flavour, self.real, self.read_install(n),
                                          ev.snap_logs(logs, 'use'), debug, lines, TOKEN, self.usbinfo,
                                          self.qemu_text(), self.libusb_stopped, ended)
        else:
            rows, code = ev.evaluate(a.controller, a.flavour, self.read_install(n), ev.snap_logs(logs, 'use'), debug,
                                     lines, TOKEN, host, a.stick_rw, ended)
        out = ev.summary(a.controller, a.guest, rows, code)
        print(out)
        with open(os.path.join(self.dir, 'summary.txt'), 'w') as f:
            f.write(out + '\n')
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump({'guest': a.guest, 'controller': a.controller, 'flavour': a.flavour, 'driver': a.driver,
                       'base': os.path.basename(a.base), 'cdrom': os.path.basename(a.cdrom) if a.cdrom else None,
                       'installs': n, 'rows': rows, 'exit': code, 'real': self.real,
                       'usbinfo': self.usbinfo,
                       'libusb': dict(zip(('ignored', 'other'), ev.libusb_lines(self.qemu_text())),
                                      stopped=self.libusb_stopped)}, f, indent=1)
        for name, body in logs.items():
            with open(os.path.join(self.dir, 'log-%s.txt' % name), 'w', encoding='latin-1') as f:
                f.write(body)
        return code


class Watch(screens.Watcher):
    """screens.Watcher with the wizard of a session answered as the plan
    says: the package's driver walk, or 98 SE's HID walk, from the wizard's
    first stable look; the plain Enter after it, as the base's."""
    rig = None
    prev = None

    def look(self):
        # a failed grab ends the run of desktop looks (the base would return silently)
        try:
            s = q.grab(self.port, self.scratch)
        except Exception:
            if self.rig is not None:
                self.rig.desk_since = None
            return
        self.look9x(s)

    def look9x(self, s):
        if screens.blue_message(s):
            # a text-mode message ("Disk Write Error ...") is the base's to
            # answer with Escape; it breaks the dialog's and the desktop's
            # staying the same
            self.prev = None
            if self.rig is not None:
                self.rig.desk_since = None
            return super().look9x(s)
        d = screens.dialog98(s)
        if d in ('wizard', 'copy-files', 'box') and not plan.window_body(s.px, screens.titlebar(s)):
            d = 'other'     # a navy desktop is not a title bar
        if d in ('copy-files', 'box') and plan.dos_window(screens.titlebar(s)):
            d = 'other'     # the guest's own batch window, in the top left corner
        dig = s.digest() if s is not None else None
        stable = dig is not None and dig == self.prev
        self.prev = dig
        r = self.rig
        begin = r.sess.look(d)
        if d == 'other' and s is not None and plan.desktop_up(s.px, s.w, s.h):
            if r.desk_since is None:
                r.desk_since = time.monotonic()
        else:
            r.desk_since = None
        if d == 'other':
            self.last = None
            return
        if begin:
            r.pending = None if r.a.guest in plan.MARKS else (plan.kind_of(r.plan, begin) if r.plan else ('hid' if r.tag == 'use' else 'def'))
            r.note('wizard session %d begins (%s), plan %s' % (begin, d, r.pending))
        fp = plan.first_page(r.a.guest, s.px, screens.titlebar(s)) if (d == 'wizard' and s is not None) else None
        if fp is not None and stable and r.tag != 'use':
            if fp == 'other' and r.walked == 0 and ev.CONTROLLERS[r.a.controller]['inf']:
                r.pending = 'drv'
            elif fp == 'companion':
                r.pending = None
        if fp is not None and stable and r.tag == 'use':
            r.pending = 'hid' if fp == 'other' else None
        if d == 'box' and stable and not plan.is_restart_box(s.px, screens.titlebar(s)):
            # any other box (Insert Disk, a copy error) is answered Enter
            q.send_chord(r.a.port, 'ret', r.a.layout)
            r.note('box: ret (%s)' % self.keep(s, 'box'))
            self.last = None
            time.sleep(3)
            return
        if d == 'box' and stable and plan.is_restart_box(s.px, screens.titlebar(s)):
            q.send_chord(r.a.port, self.question_key, r.a.layout)
            r.note('restart question: %s (%s)' % (self.question_key, self.keep(s, 'restart')))
            self.last = None
            time.sleep(3)
            return
        if d == 'wizard' and stable and r.pending in ('drv', 'hid'):
            kind, r.pending = r.pending, None
            if kind == 'drv':
                r.walk(plan.DRIVER_STEPS[r.a.guest], 'drv')
            elif r.use_hid:
                r.walk(r.use_hid, 'hid')
            else:
                return super().look9x(s)
            return
        return super().look9x(s)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    p = sub.add_parser('one')
    p.add_argument('--guest', choices=('98se', 'me'), required=True)
    p.add_argument('--controller', choices=sorted(ev.CONTROLLERS), required=True)
    p.add_argument('--base', required=True)
    p.add_argument('--package', required=True, help="a folder with the controller's INF and SYS, or its parent holding 98-me")
    p.add_argument('--work', required=True)
    p.add_argument('--port', type=int, required=True)
    p.add_argument('--cdrom')
    p.add_argument('--qemu', default=os.environ.get('RDCU_QEMU') or shutil.which('qemu-system-x86_64')
                   or 'qemu-system-x86_64')
    p.add_argument('--flavour', choices=('qemu', 'release'), default='qemu')
    p.add_argument('--stick-rw', dest='stick_rw', choices=('drive', 'none'), default=None,
                   help='default: none for 98 SE (no storage class driver in the system or the package), else drive')
    p.add_argument('--layout', choices=('qwerty', 'dvorak'), default='qwerty')
    p.add_argument('--max-installs', dest='max_installs', type=int, default=3)
    p.add_argument('--driver', choices=('rdcu', 'xhci98', 'winusb'), default='rdcu',
                   help="the control reading: xHCI98's own driver (--package is its release folder, 98-me inside) "
                        "on the xhci controller, judged by the same rows; winusb: WINUSB's own 9x driver "
                        "(--package is its bin/WIN9X) on ich9 or xhci")
    p.add_argument('--real', choices=sorted(ev.REAL_DEVICES),
                   help='a real device by usb-host in place of the stick: a SuperSpeed root port (xhci), or port 4 of the EHCI at high speed (ich9)')
    a = ap.parse_args()
    if a.real:
        if a.controller not in ('xhci', 'ich9'):
            print('--real is for --controller xhci or ich9')
            return 4
        if a.controller == 'xhci':
            # SuperSpeed root ports in every start, so the controller is the
            # same at the install as at the use start; bus port 4 pairs a USB 2.0
            # and a USB 3 port, and the real device takes the faster.
            V.CONTROLLERS['xhci'] = ['-device', 'qemu-xhci,id=xh,p2=4,p3=4']
        # ich9: QEMU's EHCI with its companions; port 4 is free of the keyboard
        # and the stick, and the device falls back to high speed (480 Mb/s)
    if a.driver == 'xhci98':
        if a.controller != 'xhci':
            print('--driver xhci98 is for --controller xhci')
            return 4
        ev.use_driver('xhci98')
    if a.driver == 'winusb':
        if a.controller not in ('ich9', 'xhci'):
            print('--driver winusb is for --controller ich9 or xhci')
            return 4
        ev.use_driver('winusb', a.controller)
    if a.stick_rw is None:
        a.stick_rw = 'none' if a.guest == '98se' else 'drive'
    for f in (a.base, a.qemu, a.package, a.cdrom or a.base):
        if not os.path.exists(f):
            print('missing: %s' % f)
            return 4
    inf = ev.CONTROLLERS[a.controller]['inf']
    if inf is not None and plan.family_folder(a.package, (inf, ev.CONTROLLERS[a.controller]['sys']), os.path.isfile) is None:
        print('missing: no folder of %s holds both %s and %s' % (a.package, inf, ev.CONTROLLERS[a.controller]['sys']))
        return 4
    if not os.path.exists(V.qemu_img(a.qemu)) and shutil.which(V.qemu_img(a.qemu)) is None:
        print('missing: qemu-img beside %s' % a.qemu)
        return 4
    if a.guest == '98se' and not a.cdrom:
        print('98 SE needs --cdrom (its HID and storage files)')
        return 4
    rig = Rig(a)
    try:
        return rig.reading()
    except screens.GuestFault as e:
        rig.note(str(e))
        return 1
    finally:
        if rig.owns and rig.alive():
            q.qmp(a.port, 'quit', allow_error=True)


if __name__ == '__main__':
    sys.exit(main())
