"""Windows 2000 stick readings: what reaches a usb-storage stick's image
after a file is copied to it, by host controller driver, speed and the way
the stick is taken out. See README.md.

  python run_stick.py prep --driver rdcu|xhci98|ehci --base <image>
      --package <folder> --tool <RDCUDEV.EXE> --wstk <WSTK.EXE>
      --work <folder> --name <name> [--port N]
  python run_stick.py session --prep <prep folder> --ctrl hs|ss|ehci
      --how u0|u20|u120|flush|eject|shut --work <folder> --name <name>
      [--port N]

A prep makes an overlay of the installed image (only ever read), puts the
poller on it, installs the driver and plugs a first stick once; a session
makes an overlay of the prep's disk, starts it once, plugs a new stick,
has the guest copy and compare a file and take the stick out as <how>
says, and reads the stick image back. Everything is written under
<work>/<name>.
"""

import argparse
import hashlib
import json
import os
import random
import shutil
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import qemuguest as q          # noqa: E402
import screens                 # noqa: E402

GUEST_DIR = os.path.join(HERE, 'guest')

# tests/guests/run_e0.py's and rdcu-nt's profile of xHCI98's Windows 2000
# SP4 image (Standard PC HAL, US Dvorak).
HW = ['-machine', 'pc,acpi=off', '-cpu', 'pentium3,-apic', '-m', '512', '-rtc', 'base=localtime']
LAYOUT = 'dvorak'
STICK_SERIAL = 'RDCUSTICK001'
STICK_PORT = '4'
# QEMU's trace events of the stick's side (its log backend, -D).
TRACE = ['usb_msd_cmd_submit', 'usb_msd_cmd_complete', 'usb_msd_cmd_cancel', 'usb_msd_reset',
         'usb_msd_fatal_error', 'usb_msd_send_status', 'scsi_req_parsed', 'scsi_req_parsed_lba']

OPS = {0x00: 'TEST UNIT READY', 0x03: 'REQUEST SENSE', 0x12: 'INQUIRY', 0x1A: 'MODE SENSE(6)',
       0x1B: 'START STOP UNIT', 0x1E: 'PREVENT ALLOW', 0x23: 'READ FORMAT CAPACITIES',
       0x25: 'READ CAPACITY', 0x28: 'READ(10)', 0x2A: 'WRITE(10)', 0x2F: 'VERIFY(10)',
       0x35: 'SYNCHRONIZE CACHE', 0x5A: 'MODE SENSE(10)', 0x55: 'MODE SELECT(10)'}


def now():
    return '%.3f' % time.time()


class Run(object):
    def __init__(self, a):
        self.a = a
        self.dir = os.path.join(os.path.abspath(a.work), a.name)
        self.shots = os.path.join(self.dir, 'screens')
        self.qmp = a.port
        self.vnc = a.port + 1 - 5900
        self.qemu = a.qemu
        self.qimg = os.path.join(os.path.dirname(a.qemu), 'qemu-img.exe')
        if not os.path.exists(self.qimg):
            self.qimg = 'qemu-img'
        self.boots = []
        self.events = []
        self.stats = []
        self.plugged = False
        self.stick = None
        self.stick_n = 0
        self.t0 = time.time()

    def note(self, text):
        line = '%s %7.0f s  %s' % (now(), time.time() - self.t0, text)
        print('[%s] %s' % (self.a.name, line), flush=True)
        with open(os.path.join(self.dir, 'host.log'), 'a') as f:
            f.write(line + '\n')

    def event(self, what, **kw):
        kw.update({'t': time.time(), 'what': what})
        self.events.append(kw)

    # ------------------------------------------------------------ files

    def make_dirs(self):
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already: a run starts from a new folder' % self.dir)
        os.makedirs(self.shots)

    def make_medium(self, mode, package=None, driver=None, tool=None, wstk=None):
        m = os.path.join(self.dir, 'medium')
        if not os.path.exists(m):
            os.makedirs(os.path.join(m, 'RDATA'))
            for f in os.listdir(GUEST_DIR):
                if f.upper().endswith(('.CMD', '.VBS', '.REG')):
                    shutil.copy(os.path.join(GUEST_DIR, f), m)
            shutil.copy(wstk, os.path.join(m, 'WSTK.EXE'))
            shutil.copy(tool, os.path.join(m, 'RDCUDEV.EXE'))
            if driver == 'rdcu':
                os.makedirs(os.path.join(m, 'PKG'))
                for f in ('rdcuxhci.inf', 'rdcuxhci.sys'):
                    shutil.copy(os.path.join(package, f), os.path.join(m, 'PKG', f))
            elif driver == 'xhci98':
                shutil.copytree(package, os.path.join(m, 'PKG'))
            rnd = random.Random()
            with open(os.path.join(m, 'RDATA', 'RAND.BIN'), 'wb') as f:
                f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
            src = os.path.join(self.dir, 'stick-src')
            os.makedirs(src)
            with open(os.path.join(src, 'TESTDATA.BIN'), 'wb') as f:
                f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
            shutil.copy(os.path.join(src, 'TESTDATA.BIN'), os.path.join(m, 'RDATA'))
        with open(os.path.join(m, 'MODE.TXT'), 'w') as f:
            f.write(mode + '\r\n')
        self.medium = m
        return m

    def new_stick(self):
        self.stick_n += 1
        p = os.path.join(self.dir, 'stick-%d.qcow2' % self.stick_n)
        q.make_fat_image(self.qimg, os.path.join(self.dir, 'stick-src'), p)
        return p

    # ------------------------------------------------------------ QEMU

    def qemu_args(self, tag, ctrl):
        a = list(HW)
        a += ['-name', 'w2kstick-' + self.a.name, '-nic', 'none',
              '-vga', 'none', '-device', 'cirrus-vga,id=rvga,addr=0x2',
              '-display', 'none', '-vnc', '127.0.0.1:%d' % self.vnc,
              '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.qmp,
              '-monitor', 'none', '-parallel', 'none',
              '-serial', 'file:' + os.path.join(self.dir, 'serial-%s.log' % tag),
              '-chardev', 'file,id=dbg,path=' + os.path.join(self.dir, 'debugcon-%s.log' % tag),
              '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
              '-action', 'reboot=shutdown',
              '-D', os.path.join(self.dir, 'qtrace-%s.log' % tag)]
        for t in TRACE:
            a += ['-trace', t]
        a += ['-drive', 'if=none,id=hd0,format=qcow2,file=' + self.disk,
              '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + self.medium,
              '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
              '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1', '-boot', 'order=c']
        if ctrl == 'none':
            pass
        elif ctrl == 'ehci':
            a += ['-device', 'usb-ehci,id=xh']
        else:
            a += ['-device', 'qemu-xhci,id=xh,p2=4,p3=%d' % (4 if ctrl == 'ss' else 0)]
        return a

    def start(self, tag, ctrl):
        for port in (self.qmp, self.vnc + 5900):
            if not q.port_free(port):
                raise RuntimeError('port %d is in use' % port)
        self.plugged = False
        p = q.start_qemu(self.qemu, self.qemu_args(tag, ctrl), self.dir, tag, self.qmp)
        self.note('boot %s started, pid %d, controller %s' % (tag, p.pid, ctrl))
        with open(os.path.join(self.dir, 'pids.txt'), 'a') as f:
            f.write('%d\n' % p.pid)
        self.boots.append(tag)
        return p

    def shot(self, name):
        return q.shot(self.qmp, os.path.join(self.shots, name + '.png'), os.path.join(self.dir, 'g.ppm'))

    def run_box(self, text):
        q.send_chord(self.qmp, 'esc')
        time.sleep(2)
        q.send_chord(self.qmp, 'meta_l-r', LAYOUT)
        time.sleep(5)
        q.send_text(self.qmp, text, LAYOUT)
        time.sleep(1)
        q.send_chord(self.qmp, 'ret')

    def wait_settled(self, proc, minimum, maximum):
        t = time.time()
        while time.time() - t < minimum:
            if proc.poll() is not None:
                return False
            time.sleep(3)
        while time.time() - t < maximum:
            if proc.poll() is not None:
                return False
            if q.settled(self.qmp, os.path.join(self.dir, 'g.ppm'), 8):
                return True
        return True

    def wait_off(self, proc, seconds=600):
        """2000 under the Standard PC HAL stops at "It is now safe to turn
        off your computer": QEMU is ended once its screen and system disk
        are still (as run_e0.py and rdcu-nt's run_rdcu.py)."""
        t = time.time()
        last = None
        quiet = 0
        while time.time() - t < seconds:
            if proc.poll() is not None:
                return True
            time.sleep(5)
            if time.time() - t > 45:
                try:
                    w = [d['stats']['wr_operations'] for d in q.qmp(self.qmp, 'query-blockstats')
                         if d.get('device') == 'hd0' or d.get('qdev', '').endswith('hd0')][0]
                except Exception:
                    w = None
                if w is not None and w == last and q.settled(self.qmp, os.path.join(self.dir, 'g.ppm'), 5):
                    quiet += 1
                else:
                    quiet = 0
                last = w
                if quiet >= 4:
                    self.shot('poweroff-%d' % len(self.boots))
                    q.stop_qemu(proc, self.qmp)
                    self.note('guest still after its shut down: QEMU ended by the host')
                    return True
        return proc.poll() is not None

    # ------------------------------------------------------------ stick

    def stick_stats(self):
        """The stick's block statistics: those of the device's own backend
        (query-blockstats lists it by its qdev path)."""
        try:
            for d in q.qmp(self.qmp, 'query-blockstats'):
                if 'rstick' in d.get('qdev', '') or d.get('node-name') == 'rstk':
                    s = d['stats']
                    return {'t': time.time(), 'rd_ops': s['rd_operations'], 'wr_ops': s['wr_operations'],
                            'wr_bytes': s['wr_bytes'], 'flush_ops': s['flush_operations']}
        except Exception:
            return None
        return None

    def plug(self):
        if self.plugged:
            return
        self.stick = self.new_stick()
        q.qmp(self.qmp, 'blockdev-add', {'node-name': 'rstk', 'driver': 'qcow2',
                                         'file': {'driver': 'file', 'filename': self.stick}})
        pcap = os.path.join(self.dir, 'stick-%d.pcap' % self.stick_n)
        r = q.qmp(self.qmp, 'device_add', {'driver': 'usb-storage', 'id': 'rstick', 'bus': 'xh.0',
                                           'port': STICK_PORT, 'drive': 'rstk', 'removable': True,
                                           'serial': STICK_SERIAL, 'pcap': pcap}, allow_error=True)
        self.plugged = True
        self.event('plug', stick=os.path.basename(self.stick))
        time.sleep(2)
        self.note('plugged %s (%s): %s' % (os.path.basename(self.stick), r,
                                            q.hmp(self.qmp, 'info usb').strip().replace('\r\n', ' / ')))

    def unplug(self):
        if not self.plugged:
            return
        before = self.stick_stats()
        self.event('unplug-asked', stats=before)
        q.qmp(self.qmp, 'device_del', {'id': 'rstick'}, allow_error=True)
        t = time.time()
        while time.time() - t < 30 and 'rstick' in q.hmp(self.qmp, 'info usb'):
            time.sleep(0.5)
        after = self.stick_stats()
        self.event('unplugged', stats=after)
        # The image closed by QEMU (its node deleted, which flushes it)
        # before the host reads it.
        r = q.qmp(self.qmp, 'blockdev-del', {'node-name': 'rstk'}, allow_error=True)
        self.event('blockdev-del', answer=str(r))
        self.plugged = False
        self.note('unplugged; stick stats before %s, after %s; blockdev-del %s' % (before, after, r))
        self.unplug_read = analyse_stick(self.qimg, self.stick, self.rand(), self.dir)
        self.note('stick read at the unplug: %s' % summary(self.unplug_read))

    def rand(self):
        with open(os.path.join(self.medium, 'RDATA', 'RAND.BIN'), 'rb') as f:
            return f.read()

    # ------------------------------------------------------------ boots

    def setup_boot(self):
        self.make_medium('setup', self.a.package, self.a.driver, self.a.tool, self.a.wstk)
        proc = self.start('setup', 'ss' if self.a.driver != 'ehci' else 'none')
        serial = os.path.join(self.dir, 'serial-setup.log')
        try:
            self.wait_settled(proc, 120, 1200)
            w = screens.Watcher(self.qmp, LAYOUT, 'xp', self.shots, self.note)
            w.prefix = 'setup-'
            if self.a.driver != 'ehci':
                self.note('setup: ' + w.cancel_fnh())
            else:
                for _ in range(10):
                    w.look()
                    time.sleep(6)
            ok = False
            for letter in ('D', 'E', 'F'):
                self.run_box('%s:\\WSETUP.CMD %s' % (letter, letter))
                t = time.time()
                while time.time() - t < 120:
                    if any(l.startswith('R SETUP') for l in q.serial_lines(serial, 'R ')):
                        break
                    time.sleep(3)
                if any(l.startswith('R SETUP OK') for l in q.serial_lines(serial, 'R ')):
                    ok = True
                    break
                self.shot('setup-try-%s' % letter)
            if not ok:
                raise RuntimeError('WSETUP did not say OK on COM1')
            self.note('setup: poller set up')
            if not self.wait_off(proc):
                raise RuntimeError('the guest did not switch off after the set-up')
        finally:
            q.stop_qemu(proc, self.qmp)

    def boot(self, tag, ctrl, before_poller, deadline=3600):
        """One start; the guest's lines answered until it switches off.
        before_poller: 'cancel' (the Found New Hardware wizard of a
        controller with no driver is cancelled) or 'walk'."""
        self.serial = os.path.join(self.dir, 'serial-%s.log' % tag)
        proc = self.start(tag, ctrl)
        w = screens.Watcher(self.qmp, LAYOUT, 'xp', self.shots, self.note)
        w.prefix = tag + '-'
        w.fnh = before_poller == 'walk'
        seen = 0
        booted = False
        t = time.time()
        last_look = 0
        last_stat = 0
        ended_by = 'qemu exit'
        try:
            while proc.poll() is None:
                lines = q.serial_lines(self.serial, 'R ')
                for l in lines[seen:]:
                    if l.startswith('R BOOT'):
                        booted = True
                    self.note('guest: ' + l)
                    self.event('guest', line=l)
                    if l.startswith('R WANT quiet'):
                        if before_poller == 'cancel':
                            self.note('quiet: ' + w.cancel_fnh())
                        w.fnh = True
                    elif l.startswith('R WANT plug stick'):
                        self.plug()
                    elif l.startswith('R WANT unplug stick'):
                        self.unplug()
                seen = len(lines)
                if self.plugged and time.time() - last_stat >= 1.0:
                    s = self.stick_stats()
                    if s:
                        self.stats.append(s)
                    last_stat = time.time()
                if time.time() - last_look > 8:
                    if before_poller == 'cancel' and not booted and time.time() - t > 90:
                        self.note('before the poller: ' + w.cancel_fnh(2))
                    else:
                        w.look()
                    last_look = time.time()
                if any(l.startswith('R POWEROFF') for l in lines):
                    t_off = time.time()
                    self.event('poweroff-seen', stats=self.stick_stats() if self.plugged else None)
                    self.wait_off(proc)
                    self.note('%s: off %d s after POWEROFF' % (tag, time.time() - t_off))
                    ended_by = 'poweroff'
                    break
                if not booted and time.time() - t > 900:
                    self.shot('%s-noboot' % tag)
                    self.note('%s: no BOOT line in 900 s' % tag)
                    ended_by = 'no boot'
                    break
                if time.time() - t > deadline:
                    self.shot('%s-deadline' % tag)
                    self.note('%s: deadline' % tag)
                    ended_by = 'deadline'
                    break
                time.sleep(0.5)
        finally:
            if proc.poll() is None:
                self.shot('%s-end' % tag)
            q.stop_qemu(proc, self.qmp)
        self.event('qemu-exit', code=proc.returncode)
        self.note('boot %s ended (%s, exit %s)' % (tag, ended_by, proc.returncode))
        return ended_by


# ---------------------------------------------------------------- the stick image

def analyse_stick(qimg, image, rand, work):
    """The stick image read back: its FAT16 layout, the root directory's
    entries, RANDS.BIN's entry and data, and where RAND.BIN's first cluster
    lies on it when its entry is missing."""
    raw = os.path.join(work, os.path.basename(image) + '.raw')
    subprocess.run([qimg, 'convert', '-U', '-O', 'raw', image, raw], check=True, capture_output=True)
    out = {'image': os.path.basename(image)}
    try:
        with open(raw, 'rb') as f:
            data = f.read()
    finally:
        os.remove(raw)
    mbr = data[:512]
    start = 0
    if mbr[510:512] == b'\x55\xaa' and mbr[0x1c2] in (1, 4, 6, 0x0e):
        start = struct.unpack_from('<I', mbr, 0x1c6)[0]
    bs = data[start * 512:start * 512 + 512]
    bps, spc, rsv, nfat, nroot = struct.unpack_from('<HBHBH', bs, 11)
    spf = struct.unpack_from('<H', bs, 22)[0]
    fat_lba = start + rsv
    root_lba = fat_lba + nfat * spf
    data_lba = root_lba + (nroot * 32 + bps - 1) // bps
    out['layout'] = {'part_lba': start, 'fat_lba': fat_lba, 'fats': nfat, 'fat_sectors': spf,
                     'root_lba': root_lba, 'root_sectors': (nroot * 32 + bps - 1) // bps,
                     'data_lba': data_lba, 'sectors_per_cluster': spc, 'fs': bs[54:62].decode('ascii', 'replace')}
    fat = data[fat_lba * bps:(fat_lba + spf) * bps]
    entries = []
    rands = None
    for i in range(nroot):
        e = data[root_lba * bps + i * 32:root_lba * bps + (i + 1) * 32]
        if e[0] == 0:
            break
        if e[11] == 0x0f:
            continue
        n = e[0:8].decode('ascii', 'replace').rstrip()
        x = e[8:11].decode('ascii', 'replace').rstrip()
        clus = struct.unpack_from('<H', e, 26)[0]
        size = struct.unpack_from('<I', e, 28)[0]
        name = (n + ('.' + x if x else ''))
        deleted = e[0] == 0xe5
        entries.append({'name': name, 'deleted': deleted, 'attr': e[11], 'cluster': clus, 'size': size})
        if not deleted and name.upper() == 'RANDS.BIN':
            rands = (clus, size)
    out['root'] = entries
    csize = spc * bps

    def chain(c, size):
        b = bytearray()
        n = 0
        while 2 <= c < 0xfff8 and len(b) < size and n < 100000:
            off = (data_lba + (c - 2) * spc) * bps
            b.extend(data[off:off + csize])
            c = struct.unpack_from('<H', fat, c * 2)[0]
            n += 1
        return bytes(b[:size])
    want = hashlib.sha256(rand).hexdigest()
    if rands:
        b = chain(rands[0], rands[1])
        out['rands'] = {'entry': True, 'size': rands[1], 'sha256_equal': hashlib.sha256(b).hexdigest() == want}
    else:
        out['rands'] = {'entry': False}
    # Where RAND.BIN's first and last clusters are on the image, and what
    # the FAT says of the clusters between them.
    first = rand[:csize]
    last = rand[(len(rand) // csize - 1) * csize:(len(rand) // csize) * csize]
    ncl = (len(data) // bps - data_lba) // spc
    hits_first = []
    hits_last = []
    for c in range(2, ncl + 2):
        off = (data_lba + (c - 2) * spc) * bps
        blk = data[off:off + csize]
        if blk == first:
            hits_first.append(c)
        elif blk == last:
            hits_last.append(c)
    out['rand_first_cluster_at'] = hits_first
    out['rand_last_cluster_at'] = hits_last
    if hits_first:
        c0 = hits_first[0]
        n = len(rand) // csize
        vals = [struct.unpack_from('<H', fat, c * 2)[0] for c in range(c0, c0 + n)]
        out['fat_of_those_clusters'] = {'first': c0, 'count': n, 'free': sum(1 for v in vals if v == 0),
                                        'chained': sum(1 for i, v in enumerate(vals[:-1]) if v == c0 + i + 1),
                                        'last_value': '%04X' % vals[-1]}
    return out


def summary(a):
    if not a:
        return 'none'
    return 'root %s; RANDS.BIN %s; RAND.BIN first cluster at %s; FAT %s' % (
        [e['name'] + ('(deleted)' if e['deleted'] else '') for e in a.get('root', [])],
        a.get('rands'), a.get('rand_first_cluster_at'), a.get('fat_of_those_clusters'))


# ---------------------------------------------------------------- the pcap

def read_pcap(path, *, raw=False):
    """The stick's packets as QEMU's pcap writes them (usbmon records,
    link type 220 or 189): the CBWs with their opcode, LBA and blocks, the
    data stages' lengths and the CSWs, in order, with the host's time."""
    out = []
    try:
        with open(path, 'rb') as f:
            data = f.read()
    except OSError:
        return None
    if len(data) < 24:
        return out
    magic = struct.unpack_from('<I', data, 0)[0]
    if magic != 0xa1b2c3d4:
        return {'error': 'magic %08X' % magic}
    link = struct.unpack_from('<I', data, 20)[0]
    if link not in (189, 220):
        return {'error': 'link type %d' % link}
    hl = 64 if link == 220 else 48
    i = 24
    while i + 16 <= len(data):
        ts, tu, incl, orig = struct.unpack_from('<IIII', data, i)
        rec = data[i + 16:i + 16 + incl]
        i += 16 + incl
        if len(rec) < hl or len(rec) != incl:
            break
        typ = chr(rec[8])
        xt = rec[9]
        ep = rec[10]
        status = struct.unpack_from('<i', rec, 28)[0]
        length = struct.unpack_from('<I', rec, 32)[0]
        payload = rec[hl:]
        t = ts + tu / 1e6
        if raw:
            out.append(dict(t=t, type=typ, transfer=xt, ep=ep, status=status,
                            device=(rec[12:14], rec[11]), urb=rec[:8],
                            setup=rec[40:48], payload=payload))
        if xt != 3 or raw:
            continue
        r = {'t': t, 'type': typ, 'ep': ep, 'status': status, 'len': length}
        if typ == 'S' and not ep & 0x80 and len(payload) == 31 and payload[:4] == b'USBC':
            tag, dlen, flags, lun, cbl = struct.unpack_from('<IIBBB', payload, 4)
            cb = payload[15:15 + 16]
            r['cbw'] = {'tag': tag, 'dlen': dlen, 'op': cb[0], 'name': OPS.get(cb[0], '%02X' % cb[0])}
            if cb[0] in (0x28, 0x2A, 0x2F):
                r['cbw']['lba'] = struct.unpack_from('>I', cb, 2)[0]
                r['cbw']['blocks'] = struct.unpack_from('>H', cb, 7)[0]
        elif typ == 'C' and ep & 0x80 and len(payload) == 13 and payload[:4] == b'USBS':
            tag, residue, st = struct.unpack_from('<IIB', payload, 4)
            r['csw'] = {'tag': tag, 'residue': residue, 'status': st}
        out.append(r)
    return out


def commands(pkts, layout):
    """The SCSI commands of the pcap, each with its CSW, the region of the
    stick its LBA falls in."""
    if not isinstance(pkts, list):
        return []
    cmds = []
    open_ = {}
    for p in pkts:
        if 'cbw' in p:
            c = dict(p['cbw'])
            c['t'] = p['t']
            if 'lba' in c and layout:
                lba = c['lba']
                if lba < layout['fat_lba']:
                    c['region'] = 'boot'
                elif lba < layout['root_lba']:
                    c['region'] = 'fat'
                elif lba < layout['data_lba']:
                    c['region'] = 'root'
                else:
                    c['region'] = 'data'
            cmds.append(c)
            open_[c['tag']] = c
        elif 'csw' in p:
            c = open_.pop(p['csw']['tag'], None)
            if c is not None:
                c['csw'] = p['csw']['status']
                c['t_csw'] = p['t']
    return cmds


def debugcon_urbs(path):
    """The test build's per-request log (urb: in / urb: out lines): how
    many came in and went out, those that went out with a status other
    than success, and those that never went out."""
    try:
        with open(path, 'rb') as f:
            lines = f.read().decode('latin-1').splitlines()
    except OSError:
        return None
    n_in = 0
    n_out = 0
    held = {}
    bad = []
    other = []
    for l in lines:
        if 'urb: in seq/irp/pdo/function' in l or 'urb: out seq/irp/ntstatus/usbd' in l:
            w = l.split()[-4:]
            if 'urb: in' in l:
                n_in += 1
                held[w[1]] = held.get(w[1], 0) + 1
            else:
                n_out += 1
                held[w[1]] = held.get(w[1], 0) - 1
                if w[2] != '00000000' or w[3] != '00000000':
                    bad.append(l.strip())
        elif any(k in l.lower() for k in ('port status change', 'detach', 'cancel', 'abort', 'fail', 'error')):
            other.append(l.strip())
    pending = [k for k, v in held.items() if v > 0]
    return {'in': n_in, 'out': n_out, 'not_success': bad[:80], 'never_out': pending,
            'notable': other[:120]}


# ---------------------------------------------------------------- the two commands

def prep(a):
    r = Run(a)
    r.make_dirs()
    fmt = q.image_format(r.qimg, a.base)
    r.disk = os.path.join(r.dir, 'disk.qcow2')
    q.new_overlay(r.qimg, a.base, fmt, r.disk)
    r.note('overlay %s over %s (%s)' % (r.disk, a.base, fmt))
    r.setup_boot()
    ctrl = 'ehci' if a.driver == 'ehci' else 'ss'
    r.make_medium('prep-' + a.driver)
    r.boot('p1', ctrl, 'walk' if a.driver == 'ehci' else 'cancel')
    r.make_medium('warm')
    r.boot('p2', 'ehci' if a.driver == 'ehci' else 'hs', 'walk')
    rec = {'driver': a.driver, 'base': a.base, 'qemu': q.qemu_version(r.qemu), 'boots': r.boots,
           'events': r.events, 'seconds': round(time.time() - r.t0),
           'medium': dict((f, q.sha256_file(os.path.join(r.medium, 'PKG', f)))
                          for f in ('rdcuxhci.inf', 'rdcuxhci.sys') if a.driver == 'rdcu')}
    with open(os.path.join(r.dir, 'prep.json'), 'w') as f:
        json.dump(rec, f, indent=1)
    r.note('prep done')


def session(a):
    r = Run(a)
    r.make_dirs()
    pdir = os.path.abspath(a.prep)
    with open(os.path.join(pdir, 'prep.json')) as f:
        p = json.load(f)
    r.disk = os.path.join(r.dir, 'disk.qcow2')
    q.new_overlay(r.qimg, os.path.join(pdir, 'disk.qcow2'), 'qcow2', r.disk)
    pm = os.path.join(pdir, 'medium')
    r.make_medium('session ' + a.how, None, None, os.path.join(pm, 'RDCUDEV.EXE'), os.path.join(pm, 'WSTK.EXE'))
    r.unplug_read = None
    ended = r.boot('s1', a.ctrl, 'walk', deadline=2400)
    end_read = None
    if r.stick:
        end_read = analyse_stick(r.qimg, r.stick, r.rand(), r.dir)
        r.note('stick read after QEMU ended: %s' % summary(end_read))
    layout = (end_read or {}).get('layout')
    pk = read_pcap(os.path.join(r.dir, 'stick-1.pcap'))
    cmds = commands(pk, layout)
    lines = [e['line'] for e in r.events if e['what'] == 'guest']
    t_copied = [e['t'] for e in r.events if e['what'] == 'guest' and e['line'].startswith('R MARK copied')]
    t_start = [e['t'] for e in r.events if e['what'] == 'guest' and e['line'].startswith('R MARK copy-start')]
    t_unplug = [e['t'] for e in r.events if e['what'] == 'unplug-asked']
    rec = {'driver': p['driver'], 'ctrl': a.ctrl, 'how': a.how, 'name': a.name, 'ended': ended,
           'qemu': q.qemu_version(r.qemu), 'seconds': round(time.time() - r.t0),
           'lines': lines, 'events': r.events, 'stick_stats': r.stats,
           't_copy_start': t_start[0] if t_start else None, 't_copied': t_copied[0] if t_copied else None,
           't_unplug': t_unplug[0] if t_unplug else None,
           'read_at_unplug': r.unplug_read, 'read_at_end': end_read,
           'commands': cmds, 'debugcon': debugcon_urbs(os.path.join(r.dir, 'debugcon-s1.log'))}
    with open(os.path.join(r.dir, 'result.json'), 'w') as f:
        json.dump(rec, f, indent=1)
    r.note('record written')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    for name in ('prep', 'session'):
        s = sub.add_parser(name)
        s.add_argument('--work', required=True)
        s.add_argument('--name', required=True)
        s.add_argument('--port', type=int, default=49800)
        s.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    sp = sub.choices['prep']
    sp.add_argument('--driver', required=True, choices=('rdcu', 'xhci98', 'ehci'))
    sp.add_argument('--base', required=True, help='the installed system image, only read')
    sp.add_argument('--package', help='rdcu: the folder of rdcuxhci.inf and .sys; xhci98: its release folder')
    sp.add_argument('--tool', required=True, help="RDCUDEV.EXE (rdcu-nt's device tool, x86)")
    sp.add_argument('--wstk', required=True, help='WSTK.EXE (build-wstk.cmd)')
    ss = sub.choices['session']
    ss.add_argument('--prep', required=True)
    ss.add_argument('--ctrl', required=True, choices=('hs', 'ss', 'ehci'))
    ss.add_argument('--how', required=True, choices=('u0', 'u20', 'u120', 'flush', 'eject', 'shut'))
    a = ap.parse_args()
    if a.cmd == 'prep':
        prep(a)
    else:
        session(a)


if __name__ == '__main__':
    main()
