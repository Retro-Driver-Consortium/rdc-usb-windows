"""Windows 98 SE and ME guests for the first reading of rdcuxhci.sys: a
qcow2 overlay of an installed image, a medium holding the driver and the
guest scripts, a FAT16 stick, QEMU started headless with QMP, and the
host's side of a reading by hand: keys, text, screendumps, USB devices
plugged and unplugged, the guest's serial and port 0xE9 logs, and the
stick read back. See README.md.

  python vm9x.py [--qemu EXE] new --base IMG --dir DIR --driver FOLDER
  python vm9x.py [--qemu EXE] --port N start --dir DIR --tag TAG [--cdrom ISO]
                        [--controller xhci|ich9|ehci] [--controller-props K=V,...]
                        [--qemu-arg=ARG ...] [--sleep]
  python vm9x.py --port N shot FILE.png
  python vm9x.py --port N keys CHORD [CHORD ...]      (PS/2 keyboard)
  python vm9x.py --port N type TEXT                   (PS/2 keyboard)
  python vm9x.py --port N run TEXT                    (Start, Run)
  python vm9x.py --port N ukeys CHORD [CHORD ...]     (the USB keyboard)
  python vm9x.py --port N utype TEXT                  (the USB keyboard)
  python vm9x.py --port N plug kbd|mouse|stick|hub [--dir DIR] [--at P] [--props K=V,...]
  python vm9x.py --port N unplug kbd|mouse|stick|hub
  python vm9x.py --port N move DX DY                  (relative motion)
  python vm9x.py --port N click                       (left button)
  python vm9x.py --port N hmp "info usb"
  python vm9x.py --port N quit
  python vm9x.py serial   --dir DIR --tag TAG [--logs OUT]
  python vm9x.py [--qemu EXE] readback --dir DIR NAME [NAME ...]

The base image is only read. Everything else is written under DIR, which
should be outside any synchronised folder. Python 3 standard library
only; qemu-system-x86_64 and qemu-img on PATH, or --qemu.

The method follows the guest readings of tests/guests (reading E0): the
same machine, processor, memory and display for each system, qemu-xhci
with four USB 2.0 root ports and no SuperSpeed port, a medium made by
QEMU's vvfat driver over a folder, a stick made from a folder by
qemu-img, the guest reporting on COM1 and the keyboard bound to the
display so that keys sent to that console reach the USB keyboard alone.
"""

import argparse
import hashlib
import json
import os
import random
import shutil
import socket
import struct
import subprocess
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
GUEST_DIR = os.path.join(HERE, 'guest')

# As xHCI98's launchers set them for its 98 SE and ME images, and as
# reading E0 runs them (i440FX, Pentium III, 256 MB, standard VGA).
MACHINE = ['-machine', 'pc', '-cpu', 'pentium3', '-m', '256']

# The USB controller of a start (start --controller), and the bus a device
# is plugged into (plug --bus): xhci, the reading of rdcuxhci.sys; ich9,
# QEMU's ICH9 EHCI with its three UHCI companions at 00:1d.0 to .2 and the
# EHCI at 00:1d.7, as an ICH9 lays them out, the companions' ports routed
# from the EHCI's (masterbus); ehci, QEMU's usb-ehci alone, which has no
# companion (HCSPARAMS N_CC 0). The last two are rdcuehci.sys's readings
# (design record 0015, section 9.2).
CONTROLLERS = {
    'xhci': ['-device', 'qemu-xhci,id=xh,p2=4,p3=0'],
    'ich9': ['-device', 'ich9-usb-ehci1,id=xh,addr=1d.7,multifunction=on',
             '-device', 'ich9-usb-uhci1,masterbus=xh.0,firstport=0,addr=1d.0,multifunction=on',
             '-device', 'ich9-usb-uhci2,masterbus=xh.0,firstport=2,addr=1d.1,multifunction=on',
             '-device', 'ich9-usb-uhci3,masterbus=xh.0,firstport=4,addr=1d.2,multifunction=on'],
    'ehci': ['-device', 'usb-ehci,id=xh,addr=0x7'],
}


# ---------------------------------------------------------------- QMP

def qmp(port, command, arguments=None, timeout=30.0, allow_error=False):
    s = socket.create_connection(('127.0.0.1', port), timeout=10.0)
    try:
        s.settimeout(timeout)
        f = s.makefile('rwb')
        f.readline()
        f.write(b'{"execute":"qmp_capabilities"}\r\n')
        f.flush()
        _answer(f, 'qmp_capabilities', False)
        o = {'execute': command}
        if arguments is not None:
            o['arguments'] = arguments
        f.write(json.dumps(o).encode('ascii') + b'\r\n')
        f.flush()
        return _answer(f, command, allow_error)
    finally:
        s.close()


def _answer(f, command, allow_error):
    while True:
        line = f.readline()
        if not line:
            raise RuntimeError('QMP closed while waiting for ' + command)
        r = json.loads(line.decode('ascii', 'replace'))
        if 'event' in r:
            continue
        if 'error' in r:
            if allow_error:
                return r
            raise RuntimeError('QMP %s refused: %s' % (command, r['error'].get('desc')))
        return r.get('return')


def hmp(port, line):
    return qmp(port, 'human-monitor-command', {'command-line': line})


# ---------------------------------------------------------------- keys

QCODE_OF = {' ': 'spc', '-': 'minus', '=': 'equal', '[': 'bracket_left',
            ']': 'bracket_right', '\\': 'backslash', ';': 'semicolon',
            "'": 'apostrophe', ',': 'comma', '.': 'dot', '/': 'slash',
            '`': 'grave_accent'}
SHIFTED_OF = {'!': '1', '@': '2', '#': '3', '$': '4', '%': '5', '^': '6',
              '&': '7', '*': '8', '(': '9', ')': '0', '_': '-', '+': '=',
              '{': '[', '}': ']', '|': '\\', ':': ';', '"': "'", '<': ',',
              '>': '.', '?': '/', '~': '`'}


def char_codes(c):
    shift = False
    base = c
    if c.isalpha():
        shift = c.isupper()
        base = c.lower()
    elif c in SHIFTED_OF:
        shift = True
        base = SHIFTED_OF[c]
    name = base if base.isalnum() else QCODE_OF.get(base)
    if name is None:
        raise ValueError('cannot type %r' % c)
    return ['shift', name] if shift else [name]


def chord_codes(chord):
    keys = []
    for k in chord.split('-'):
        k = QCODE_OF.get(k, k)
        if k == 'win':
            k = 'meta_l'
        keys.append(k)
    return keys


def send_codes(port, codes):
    qmp(port, 'send-key', {'keys': [{'type': 'qcode', 'data': k} for k in codes], 'hold-time': 80})


def console_codes(port, codes):
    """A chord on the keyboard bound to the display's console: the USB
    keyboard, plugged with display=rdvga, and no other."""
    ev = lambda down, ks: [{'type': 'key', 'data': {'down': down, 'key': {'type': 'qcode', 'data': k}}}
                           for k in ks]
    qmp(port, 'input-send-event', {'device': 'rdvga', 'events': ev(True, codes)})
    time.sleep(0.07)
    qmp(port, 'input-send-event', {'device': 'rdvga', 'events': ev(False, list(reversed(codes)))})
    time.sleep(0.1)


# ---------------------------------------------------------------- screen

def read_ppm(path):
    with open(path, 'rb') as f:
        data = f.read()
    fields = []
    i = 0
    while len(fields) < 4:
        while data[i:i + 1].isspace():
            i += 1
        j = i
        while not data[j:j + 1].isspace():
            j += 1
        fields.append(data[i:j])
        i = j
    i += 1
    w, h = int(fields[1]), int(fields[2])
    return w, h, data[i:i + w * h * 3]


def write_png(path, w, h, rgb):
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw.extend(rgb[y * w * 3:(y + 1) * w * 3])

    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(bytes(raw), 6)) + chunk(b'IEND', b'')
    with open(path, 'wb') as f:
        f.write(png)


def shot(port, path):
    ppm = os.path.abspath(path) + '.ppm'
    qmp(port, 'screendump', {'filename': ppm})
    for _ in range(25):
        try:
            w, h, rgb = read_ppm(ppm)
            if len(rgb) == w * h * 3:
                break
        except (OSError, ValueError, IndexError):
            pass
        time.sleep(0.2)
    write_png(path, w, h, rgb)
    os.remove(ppm)
    return hashlib.sha256(rgb).hexdigest()


# ---------------------------------------------------------------- images

def qemu_img(qemu):
    p = os.path.join(os.path.dirname(qemu), 'qemu-img.exe')
    if os.path.exists(p):
        return p
    p = os.path.join(os.path.dirname(qemu), 'qemu-img')
    return p if os.path.exists(p) else 'qemu-img'


def new(a):
    d = os.path.abspath(a.dir)
    if os.path.exists(d):
        raise SystemExit('%s exists already: a reading starts from a new folder' % d)
    os.makedirs(os.path.join(d, 'screens'))
    qi = qemu_img(a.qemu)
    info = json.loads(subprocess.run([qi, 'info', '--force-share', '--output=json', a.base],
                                     capture_output=True, text=True, check=True).stdout)
    subprocess.run([qi, 'create', '-f', 'qcow2', '-b', os.path.abspath(a.base), '-F', info['format'],
                    os.path.join(d, 'disk.qcow2')], check=True, capture_output=True)
    m = os.path.join(d, 'medium')
    os.makedirs(os.path.join(m, 'RDCU'))
    os.makedirs(os.path.join(m, 'RDDATA'))
    for f in os.listdir(GUEST_DIR):
        shutil.copy(os.path.join(GUEST_DIR, f), m)
    # the installer rig's 98 SE and ME scripts and the one script they read the registry with
    for f in ('NRUN9.BAT', 'NHOLD9.BAT', 'NVAL9.VBS'):
        shutil.copy(os.path.join(HERE, '..', 'installer', 'guest', f), m)
    # the driver: every .sys, .inf, .vxd, .pdr and .dll of the build's folder (rdcuxhci's or
    # rdcuehci's), upper case
    names = os.listdir(a.driver)
    if any(n.upper() == 'WINUSB.INF' for n in names):
        # WINUSB's own 9x driver: its INF also copies programs, a .drv and the rest, all asked for on the medium
        drv = sorted(f for f in names if os.path.isfile(os.path.join(a.driver, f)))
    else:
        drv = sorted(f for f in names if f.lower().endswith(('.sys', '.inf', '.vxd', '.pdr', '.dll')))
    if not drv:
        raise SystemExit('no .sys or .inf in %s' % a.driver)
    for f in drv:
        shutil.copy(os.path.join(a.driver, f), os.path.join(m, 'RDCU', f.upper()))
    rnd = random.Random()
    with open(os.path.join(m, 'RDDATA', 'RAND.BIN'), 'wb') as f:
        f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
    src = os.path.join(d, 'stick-src')
    os.makedirs(src)
    with open(os.path.join(src, 'TESTDATA.BIN'), 'wb') as f:
        f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
    shutil.copy(os.path.join(src, 'TESTDATA.BIN'), os.path.join(m, 'RDDATA'))
    subprocess.run([qi, 'convert', '-f', 'vvfat', '-O', 'qcow2', 'fat:16:' + src,
                    os.path.join(d, 'stick.qcow2')], check=True, capture_output=True)
    rec = {'base': os.path.abspath(a.base), 'base_format': info['format'],
           'driver': os.path.abspath(a.driver),
           'sha256': {n: sha256(os.path.join(m, p)) for n, p in (
               [(f.upper(), 'RDCU\\' + f.upper()) for f in drv] +
               [('RAND.BIN', r'RDDATA\RAND.BIN'), ('TESTDATA.BIN', r'RDDATA\TESTDATA.BIN')])}}
    with open(os.path.join(d, 'new.json'), 'w') as f:
        json.dump(rec, f, indent=1)
    print(json.dumps(rec, indent=1))


def controller_args(name, props):
    # props (start --controller-props) are appended to the controller's
    # own -device: properties a QEMU build may offer beyond its stock set,
    # as a model's test switches.
    args = list(CONTROLLERS[name])
    if props:
        args[1] += ',' + props
    return args


def device_props(text):
    # 'k=v,k=v' (plug --props) as device_add arguments: decimal numbers as
    # numbers, on and off as booleans, anything else as a string.
    r = {}
    for item in (text or '').split(','):
        if not item:
            continue
        k, _, v = item.partition('=')
        if v.isdigit():
            r[k] = int(v)
        elif v in ('on', 'off'):
            r[k] = (v == 'on')
        else:
            r[k] = v
    return r


def start(a):
    d = os.path.abspath(a.dir)
    vnc = a.port + 1 - 5900
    args = list(getattr(a, 'machine', MACHINE)) + [
        '-name', 'rdcu9x-' + os.path.basename(d), '-nic', 'none',
        '-vga', 'none', '-device', 'VGA,id=rdvga,addr=0x2',
        '-display', 'none', '-vnc', '127.0.0.1:%d' % vnc,
        '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % a.port,
        '-monitor', 'none', '-parallel', 'none',
        '-serial', 'file:' + os.path.join(d, 'serial-%s.log' % a.tag),
        '-chardev', 'file,id=dbg,path=' + os.path.join(d, 'debugcon-%s.log' % a.tag),
        '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
        '-action', 'reboot=' + getattr(a, 'reboot', 'shutdown'),
        '-drive', 'if=none,id=hd0,format=qcow2,file=' + os.path.join(d, 'disk.qcow2'),
        '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
        '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + os.path.join(d, 'medium'),
        '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1',
        '-boot', 'order=c'] + controller_args(a.controller, a.controller_props)
    if a.sleep:
        # S3 and S4 offered to the guest through the ACPI tables, set here
        # rather than left to the machine type's default (design record
        # 0015, section 5.4.13, "QEMU's limits"); the guest is woken from
        # S3 by `hmp system_wakeup`.
        args += ['-global', 'PIIX4_PM.disable_s3=0', '-global', 'PIIX4_PM.disable_s4=0']
    if a.cdrom:
        # The system's own CD, read-only, for the files Windows asks for
        # (98 SE's usbd.sys, and its HID and storage class files).
        args += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + os.path.abspath(a.cdrom),
                 '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
    args += a.qemu_arg
    for f in ('serial-%s.log', 'debugcon-%s.log'):
        if os.path.exists(os.path.join(d, f % a.tag)):
            raise SystemExit('start %s was made already' % a.tag)
    for port in (a.port, a.port + 1):
        s = socket.socket()
        try:
            s.bind(('127.0.0.1', port))
        except OSError:
            raise SystemExit('port %d is in use: is the previous start still running?' % port)
        finally:
            s.close()
    with open(os.path.join(d, 'cmdline-%s.txt' % a.tag), 'w') as f:
        f.write(subprocess.list2cmdline([a.qemu] + args) + '\n')
    out = open(os.path.join(d, 'qemu-%s.out' % a.tag), 'wb')
    flags = 0
    if os.name == 'nt' and not getattr(a, 'attached', False):
        flags = 0x00000008 | 0x00000200       # DETACHED_PROCESS, NEW_PROCESS_GROUP
    try:
        p = subprocess.Popen([a.qemu] + args, stdout=out, stderr=subprocess.STDOUT,
                             stdin=subprocess.DEVNULL, creationflags=flags | (0x01000000 if os.name == 'nt' else 0))
    except OSError:
        p = subprocess.Popen([a.qemu] + args, stdout=out, stderr=subprocess.STDOUT,
                             stdin=subprocess.DEVNULL, creationflags=flags)
    finally:
        out.close()
    with open(os.path.join(d, 'qemu.pid'), 'a') as f:
        f.write('%s %d\n' % (a.tag, p.pid))
    t = time.time()
    while time.time() - t < 30:
        try:
            qmp(a.port, 'query-status', timeout=5)
            break
        except Exception:
            if p.poll() is not None:
                raise SystemExit('QEMU ended at start; see qemu-%s.out' % a.tag)
            time.sleep(0.5)
    else:
        p.terminate()
        try:
            p.wait(timeout=10)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait()
        raise SystemExit('QMP did not open; see qemu-%s.out' % a.tag)
    print('started %s pid %d, QMP %d, VNC %d' % (a.tag, p.pid, a.port, a.port + 1))
    return p


def plug(a):
    if a.what == 'kbd':
        args = {'driver': 'usb-kbd', 'id': 'rdkbd', 'bus': 'xh.0', 'port': a.at or '1', 'display': 'rdvga'}
    elif a.what == 'mouse':
        args = {'driver': 'usb-mouse', 'id': 'rdmouse', 'bus': 'xh.0', 'port': a.at or '2'}
    elif a.what == 'stick':
        qmp(a.port, 'blockdev-add', {'node-name': 'rdstk', 'driver': 'qcow2',
                                     'file': {'driver': 'file',
                                              'filename': os.path.join(os.path.abspath(a.dir), 'stick.qcow2')}},
            allow_error=True)
        args = {'driver': 'usb-storage', 'id': 'rdstick', 'bus': 'xh.0', 'port': a.at or '3',
                'drive': 'rdstk', 'removable': True, 'serial': 'RDSTICK0001'}
    elif a.what == 'hub':
        # QEMU's usb-hub; a device behind it is plugged with --at <hub's
        # port>.<its port>, as 1.2
        args = {'driver': 'usb-hub', 'id': 'rdhub', 'bus': 'xh.0', 'port': a.at or '4'}
    else:
        raise SystemExit('kbd, mouse, stick or hub')
    args.update(device_props(a.props))
    print(qmp(a.port, 'device_add', args, allow_error=True))
    time.sleep(2)
    print(hmp(a.port, 'info usb'))


def unplug(a):
    ids = {'kbd': 'rdkbd', 'mouse': 'rdmouse', 'stick': 'rdstick', 'hub': 'rdhub'}
    print(qmp(a.port, 'device_del', {'id': ids[a.what]}, allow_error=True))
    t = time.time()
    while time.time() - t < 30 and ids[a.what] in hmp(a.port, 'info usb'):
        time.sleep(1)
    print(hmp(a.port, 'info usb'))


def serial(a):
    """The guest's lines on COM1 of a start, and its RD LOG-BEGIN ...
    LOG-END blocks written out by name under --logs."""
    p = os.path.join(os.path.abspath(a.dir), 'serial-%s.log' % a.tag)
    with open(p, 'rb') as f:
        text = f.read().decode('latin-1').replace('\x00', '')
    cur = None
    buf = []
    for raw in text.split('\n'):
        line = raw.rstrip('\r')
        if line.startswith('RD LOG-BEGIN '):
            cur = line.split(' ', 2)[2].strip()
            buf = []
            print(line)
        elif line.startswith('RD LOG-END ') and cur is not None:
            if a.logs:
                os.makedirs(a.logs, exist_ok=True)
                n = os.path.join(a.logs, '%s-%s.txt' % (a.tag, cur))
                k = 2
                while os.path.exists(n):
                    n = os.path.join(a.logs, '%s-%s_%d.txt' % (a.tag, cur, k))
                    k += 1
                with open(n, 'w', encoding='latin-1') as f:
                    f.write('\n'.join(buf) + '\n')
            print(line + ' (%d lines)' % len(buf))
            cur = None
        elif cur is not None:
            buf.append(line)
        elif line.startswith('RD '):
            print(line)


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def fat_read(raw, name):
    """A file of the root directory of the first FAT16 partition of a raw
    disk image, or None."""
    with open(raw, 'rb') as f:
        mbr = f.read(512)
        start = 0
        if mbr[510:512] == b'\x55\xaa' and mbr[0x1c2] in (1, 4, 6, 0x0e):
            start = struct.unpack_from('<I', mbr, 0x1c6)[0] * 512
        f.seek(start)
        bs = f.read(512)
        bps, spc, rsv, nfat, nroot = struct.unpack_from('<HBHBH', bs, 11)
        spf = struct.unpack_from('<H', bs, 22)[0]
        fat_off = start + rsv * bps
        root_off = fat_off + nfat * spf * bps
        data_off = root_off + nroot * 32
        f.seek(fat_off)
        fat = f.read(spf * bps)
        f.seek(root_off)
        root = f.read(nroot * 32)
        for i in range(nroot):
            e = root[i * 32:(i + 1) * 32]
            if e[0] == 0:
                break
            if e[0] == 0xe5 or e[11] == 0x0f or e[11] & 0x18:
                continue
            n = e[0:8].decode('ascii', 'replace').rstrip()
            x = e[8:11].decode('ascii', 'replace').rstrip()
            if (n + ('.' + x if x else '')).upper() != name.upper():
                continue
            clus = struct.unpack_from('<H', e, 26)[0]
            size = struct.unpack_from('<I', e, 28)[0]
            out = bytearray()
            while 2 <= clus < 0xfff8 and len(out) < size:
                f.seek(data_off + (clus - 2) * spc * bps)
                out.extend(f.read(spc * bps))
                clus = struct.unpack_from('<H', fat, clus * 2)[0]
            return bytes(out[:size])
    return None


def readback(a):
    d = os.path.abspath(a.dir)
    raw = os.path.join(d, 'stick.raw')
    subprocess.run([qemu_img(a.qemu), 'convert', '-U', '-O', 'raw', os.path.join(d, 'stick.qcow2'), raw],
                   check=True, capture_output=True)
    want = sha256(os.path.join(d, 'medium', 'RDDATA', 'RAND.BIN'))
    print('RAND.BIN on the medium: %s' % want)
    try:
        for n in a.names:
            b = fat_read(raw, n)
            if b is None:
                print('%s: not on the stick' % n)
            else:
                h = hashlib.sha256(b).hexdigest()
                print('%s: %d bytes, %s, %s' % (n, len(b), h, 'matches' if h == want else 'DIFFERS'))
    finally:
        os.remove(raw)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--port', type=int, help='QMP port; VNC on the next one')
    ap.add_argument('--qemu', default=os.environ.get('RDCU_QEMU') or shutil.which('qemu-system-x86_64')
                    or 'qemu-system-x86_64')
    sub = ap.add_subparsers(dest='cmd', required=True)
    s = sub.add_parser('new')
    s.add_argument('--base', required=True)
    s.add_argument('--dir', required=True)
    s.add_argument('--driver', required=True, help="the build's folder: every .sys and .inf in it")
    s = sub.add_parser('start')
    s.add_argument('--dir', required=True)
    s.add_argument('--tag', required=True)
    s.add_argument('--cdrom', help="the system's install CD image, attached read-only on IDE 1")
    s.add_argument('--controller', choices=sorted(CONTROLLERS), default='xhci',
                   help='the USB controller: qemu-xhci (default), the ICH9 EHCI with its UHCI companions, or usb-ehci alone')
    s.add_argument('--controller-props', help="k=v,... appended to the controller's -device")
    s.add_argument('--qemu-arg', action='append', default=[],
                   help='one more argument for QEMU, at the end of its command line; repeat for each (as -L, then its folder)')
    s.add_argument('--sleep', action='store_true',
                   help='offer S3 and S4 to the guest (PIIX4_PM disable_s3=0, disable_s4=0)')
    s = sub.add_parser('shot')
    s.add_argument('file')
    for n in ('keys', 'ukeys'):
        s = sub.add_parser(n)
        s.add_argument('chords', nargs='+')
    for n in ('type', 'utype', 'run'):
        s = sub.add_parser(n)
        s.add_argument('text')
    s = sub.add_parser('plug')
    s.add_argument('what')
    s.add_argument('--dir')
    s.add_argument('--at', help='the root port, 1 based (default: 1 kbd, 2 mouse, 3 stick, 4 hub); '
                   'behind a hub, <hub port>.<its port>')
    s.add_argument('--props', help='k=v,... added to the device_add arguments (as usb_version=1)')
    s = sub.add_parser('unplug')
    s.add_argument('what')
    s = sub.add_parser('move')
    s.add_argument('dx', type=int)
    s.add_argument('dy', type=int)
    sub.add_parser('click')
    s = sub.add_parser('hmp')
    s.add_argument('line')
    sub.add_parser('quit')
    s = sub.add_parser('serial')
    s.add_argument('--dir', required=True)
    s.add_argument('--tag', required=True)
    s.add_argument('--logs')
    s = sub.add_parser('readback')
    s.add_argument('--dir', required=True)
    s.add_argument('names', nargs='+')
    a = ap.parse_args()
    if a.cmd == 'new':
        new(a)
    elif a.cmd == 'start':
        start(a)
    elif a.cmd == 'shot':
        print(shot(a.port, a.file))
    elif a.cmd == 'keys':
        for c in a.chords:
            send_codes(a.port, chord_codes(c))
            time.sleep(0.3)
    elif a.cmd == 'type':
        for c in a.text:
            send_codes(a.port, char_codes(c))
            time.sleep(0.12)
    elif a.cmd == 'run':
        # Start, Run (Windows+R), the line typed over what the box offers,
        # Enter.
        send_codes(a.port, chord_codes('meta_l-r'))
        time.sleep(6)
        send_codes(a.port, chord_codes('ctrl-a'))
        for c in a.text:
            send_codes(a.port, char_codes(c))
            time.sleep(0.12)
        time.sleep(1)
        send_codes(a.port, chord_codes('ret'))
    elif a.cmd == 'ukeys':
        for c in a.chords:
            console_codes(a.port, chord_codes(c))
            time.sleep(0.3)
    elif a.cmd == 'utype':
        for c in a.text:
            console_codes(a.port, char_codes(c))
    elif a.cmd == 'plug':
        plug(a)
    elif a.cmd == 'unplug':
        unplug(a)
    elif a.cmd == 'move':
        for _ in range(10):
            qmp(a.port, 'input-send-event', {'events': [
                {'type': 'rel', 'data': {'axis': 'x', 'value': a.dx}},
                {'type': 'rel', 'data': {'axis': 'y', 'value': a.dy}}]})
            time.sleep(0.15)
    elif a.cmd == 'click':
        for down in (True, False):
            qmp(a.port, 'input-send-event', {'events': [
                {'type': 'btn', 'data': {'down': down, 'button': 'left'}}]})
            time.sleep(0.1)
    elif a.cmd == 'hmp':
        print(hmp(a.port, a.line))
    elif a.cmd == 'quit':
        print(qmp(a.port, 'quit', allow_error=True))
    elif a.cmd == 'serial':
        serial(a)
    elif a.cmd == 'readback':
        readback(a)


if __name__ == '__main__':
    sys.exit(main())
