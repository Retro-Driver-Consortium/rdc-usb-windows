"""The pure functions Windows 98 SE and ME install-and-use readings are judged
by (run_rig98.py, README.md): the guest's lines on COM1, the registry exports
RDSNAP.BAT sends, the driver's log on port 0xE9, and the checks made of them.
Nothing here starts a guest; test_rig98_eval.py reads every function with
sample text and an altered copy per check.
"""

import re

# What a controller type is on QEMU's machine and what the package puts on it.
# ids: the PCI vendor and device the guest's HKLM\\Enum\\PCI names; inf: the
# package's INF for it (None where the system's own driver serves it);
# desc: a part of the INF's device description the class key's DriverDesc holds
# once the driver is installed.
CONTROLLERS = {
    'ich9': dict(ids=('8086', '293A'), inf='rdcuehci.inf', sys='RDCUEHCI.SYS', desc='USB 2.0 Enhanced Host Controller (RDC)',
                 service='rdcuehci', companions=('2934', '2935', '2936'), speed='high', log=True),
    'xhci': dict(ids=('1B36', '000D'), inf='rdcuxhci.inf', sys='RDCUXHCI.SYS', desc='USB 3 Controller (Red Hat QEMU xHCI) (RDC)',
                 service='rdcuxhci', companions=(), speed='high', log=True),
    'uhci': dict(ids=('8086', '7020'), inf=None, sys=None, desc=None,
                 companions=(), speed='full', log=False),
    'ohci': dict(ids=('106B', '003F'), inf=None, sys=None, desc=None,
                 companions=(), speed='full', log=False),
}

# The control reading (README.md, "The control reading"): xHCI98's own driver
# on the xHCI controller in place of the package's. Its log is not read (no
# port 0xE9 log), the rest of the rows are the same.
XHCI98 = dict(ids=('1B36', '000D'), inf='xhci98.inf', sys='XHCI98.SYS',
              desc='xHCI98 USB 3 Controller (Red Hat QEMU xHCI)', companions=(), speed='high', log=False)


_RDCU_XHCI = dict(CONTROLLERS['xhci'])

# The WINUSB control reading (README.md, "The WINUSB control"): WINUSB's own
# 9x driver (its bin/WIN9X: WINUSB.INF, the VxD, the IOS port driver and the
# WDM bridge WINUSBW.SYS) on the controller in place of the package's. The
# INF is one for every controller by class code, so the class key's
# DriverDesc holds its provider and version ('WINDRV WINUSB ...': desc_part).
# Its log (port 0xE9) is written only with the /D option, so it is not read.
WINUSB = dict(inf='WINUSB.INF', sys='WINUSBW.SYS', desc='WINUSB', desc_part=True, log=False)

_RDCU = {k: dict(v) for k, v in CONTROLLERS.items()}


def use_driver(driver, controller='xhci'):
    """'rdcu' (the default), 'xhci98' or 'winusb': which driver the controller
    type expects. Called once, before the reading. xhci98 is for the xhci
    type only; winusb for ich9 and xhci."""
    if driver == 'winusb':
        CONTROLLERS[controller] = dict(_RDCU[controller], **WINUSB)
    else:
        CONTROLLERS['xhci'] = dict(XHCI98 if driver == 'xhci98' else _RDCU_XHCI)
    return CONTROLLERS[controller if driver == 'winusb' else 'xhci']


PASS, FAIL, NOTREAD, SKIP = 'PASS', 'FAIL', 'not read', 'not applicable'


# ------------------------------------------------------------ the guest's lines

def split_serial(text):
    """The guest's COM1 text as (lines, logs): the RD lines outside a log
    block, and each RD LOG-BEGIN name ... RD LOG-END name block's text by
    name (a name sent twice keeps the later). Zero bytes are dropped."""
    lines, logs = [], {}
    cur, buf = None, []
    for raw in text.replace('\x00', '').split('\n'):
        line = raw.rstrip('\r')
        if line.startswith('RD LOG-BEGIN '):
            cur, buf = line[len('RD LOG-BEGIN '):].strip(), []
        elif line.startswith('RD LOG-END ') and cur is not None:
            logs[cur] = '\n'.join(buf)
            cur = None
        elif cur is not None:
            buf.append(line)
        elif line.startswith('RD '):
            lines.append(line)
    return lines, logs


def checks(lines):
    """RD CHECK <name> PASS|FAIL lines as {name: 'PASS'|'FAIL'}; the later
    line of a name wins. A name is what stands before the first space."""
    r = {}
    for l in lines:
        m = re.match(r'RD CHECK (\S+) (PASS|FAIL)\b', l)
        if m:
            r[m.group(1)] = m.group(2)
    return r


def token_arrived(lines, token):
    return any(l.strip() == 'RD KBD ' + token for l in lines)


# ------------------------------------------------------------ registry exports

def reg_blocks(text):
    """A regedit /e export as {key path (upper case): {value name: text}}.
    A value's text is what stands after the equals sign, quotes removed from
    a string; hex and dword values are kept as written."""
    out = {}
    cur = None
    # a long hex value continues on the next line after a trailing comma and
    # backslash
    text = re.sub(r',\\\r?\n\s*', ',', text.replace('\x00', ''))
    for raw in text.split('\n'):
        line = raw.rstrip('\r')
        if line.startswith('[') and line.endswith(']'):
            cur = line[1:-1].upper()
            out.setdefault(cur, {})
            continue
        m = re.match(r'"((?:[^"\\]|\\.)*)"=(.*)$', line)
        if m and cur is not None:
            v = m.group(2).strip()
            if v.startswith('"') and v.endswith('"'):
                v = v[1:-1].replace('\\\\', '\\')
            out[cur][m.group(1)] = v
    return out


def pci_key(blocks, ids):
    """The Enum\\PCI instance key of VEN_<vendor>&DEV_<device>: (path,
    values) or None. Of several instances the first by path."""
    pat = 'VEN_%s&DEV_%s' % (ids[0].upper(), ids[1].upper())
    for k in sorted(blocks):
        if pat in k and k.count('\\') >= 4:
            return k, blocks[k]
    return None


def class_key(blocks, driver_value):
    """The USB class key a devnode's Driver value ('USB\\0003') names: its
    values, or None."""
    if not driver_value:
        return None
    tail = driver_value.replace('\\\\', '\\').upper()
    for k in blocks:
        if k.endswith('\\CLASS\\' + tail):
            return blocks[k]
    return None


def devnode_of(dyn_text, hwkey_part):
    """The configuration manager's (Problem, Status) of the devnode whose
    HardWareKey holds hwkey_part, from the HKEY_DYN_DATA export: two ints
    (Status None when the node has none), or None when no devnode names it.
    A value is hex:aa,bb,cc,dd (little endian) or dword:."""
    def num(m):
        if m.group(1).lower() == 'dword:':
            return int(m.group(2).strip(), 16)
        bs = [int(x, 16) for x in m.group(2).replace(' ', '').split(',') if x]
        return sum(b << (8 * i) for i, b in enumerate(bs[:4]))
    text = re.sub(r',\\\r?\n\s*', ',', dyn_text.replace('\x00', ''))
    cur = {}
    found = None
    for raw in text.split('\n') + ['[end]']:
        line = raw.strip()
        if line.startswith('['):
            if cur and hwkey_part.upper() in cur.get('hw', '').upper() and 'problem' in cur:
                found = (cur['problem'], cur.get('status'))
            cur = {}
            continue
        m = re.match(r'"HardWareKey"="(.*)"$', line, re.I)
        if m:
            cur['hw'] = m.group(1).replace('\\\\', '\\')
        m = re.match(r'"Problem"=(hex:|dword:)([0-9a-fA-F, ]+)$', line, re.I)
        if m:
            cur['problem'] = num(m)
        m = re.match(r'"Status"=(hex:|dword:)([0-9a-fA-F, ]+)$', line, re.I)
        if m:
            cur['status'] = num(m)
    return found


def problem_of(dyn_text, hwkey_part):
    """The Problem alone (see devnode_of), or None."""
    r = devnode_of(dyn_text, hwkey_part)
    return None if r is None else r[0]


DN_STARTED = 0x8


# ------------------------------------------------------------ the checks

def row(name, status, detail=''):
    return {'name': name, 'status': status, 'detail': detail}


def check_install(kind, snap):
    """The controller's devnode names a driver: the Enum\\PCI key's Driver
    value (USB\\nnnn) leads to a USB class key. For a controller the package
    serves the DriverDesc is the INF's description exactly; for one Windows'
    own driver serves it is some description that is not the package's.
    snap: the RDSNAP logs by name."""
    c = CONTROLLERS[kind]
    pci = snap.get('enum-pci')
    cls = snap.get('class-usb')
    if pci is None or cls is None:
        return row('install', NOTREAD, 'no enum-pci or class-usb log')
    k = pci_key(reg_blocks(pci), c['ids'])
    if k is None:
        return row('install', FAIL, 'no Enum\\PCI key for VEN_%s&DEV_%s' % c['ids'])
    drv = k[1].get('Driver', '')
    if not re.match(r'^USB\\\d+$', drv.replace('\\\\', '\\'), re.I):
        return row('install', FAIL, 'devnode has no USB class driver key (Driver=%s)' % drv)
    ck = class_key(reg_blocks(cls), drv)
    desc = (ck or {}).get('DriverDesc', '')
    if not desc:
        return row('install', FAIL, 'class key %s has no DriverDesc' % drv)
    if c['desc'] is None:
        if 'RDC' in desc:
            return row('system-driver', FAIL, 'the package\'s driver is on a %s controller: %s' % (kind, desc))
        return row('system-driver', PASS, desc)
    if desc == c['desc'] or (c.get('desc_part') and c['desc'] in desc):
        return row('install', PASS, desc)
    return row('install', FAIL, 'devnode driver is "%s", not "%s"' % (desc, c['desc']))


def check_driver_file(kind, snap):
    c = CONTROLLERS[kind]
    if c['sys'] is None:
        return row('driver-file', SKIP, 'no package driver for a %s controller' % kind)
    d = snap.get('drivers')
    if d is None:
        return row('driver-file', NOTREAD, 'no drivers log')
    if re.search(re.escape(c['sys'].split('.')[0]) + r'[ .]SYS', d.upper()):
        return row('driver-file', PASS, c['sys'])
    return row('driver-file', FAIL, c['sys'] + ' is not in SYSTEM32\\DRIVERS')


def check_started(kind, snap):
    """The controller's devnode is problem 0 and has DN_STARTED set after the
    use start."""
    c = CONTROLLERS[kind]
    dyn = snap.get('dyn')
    if dyn is None:
        return row('started', NOTREAD, 'no dyn log')
    r = devnode_of(dyn, 'VEN_%s&DEV_%s' % c['ids'])
    if r is None:
        return row('started', FAIL, 'no devnode names the controller')
    p, st = r
    if st is None:
        return row('started', FAIL, 'problem %d, no Status value' % p)
    if p == 0 and st & DN_STARTED:
        return row('started', PASS, 'problem 0, status %08x' % st)
    return row('started', FAIL, 'problem %d, status %08x' % (p, st))


def check_log(kind, debugcon, flavour):
    """The driver's log on port 0xE9 (the qemu flavour only): it found the
    controller and started it."""
    c = CONTROLLERS[kind]
    if not c['log'] or flavour != 'qemu':
        return row('driver-log', SKIP, 'the %s flavour or controller writes no log' % flavour)
    if debugcon is None:
        return row('driver-log', NOTREAD, 'no debugcon log')
    if re.search(r'started,? \d+ ports?', debugcon):
        return row('driver-log', PASS, re.search(r'started,? \d+ ports?', debugcon).group(0))
    # rdcuxhci.sys's present log: its root ports powered once the controller runs
    m = re.search(r'port power: managed ports powered=([0-9A-Fa-f]+)', debugcon)
    if m and int(m.group(1), 16) > 0:
        return row('driver-log', PASS, m.group(0))
    return row('driver-log', FAIL, 'no "started, N ports" or "managed ports powered" line')


def check_companions(kind, snap):
    """Each companion controller has a driver that is not the package's."""
    c = CONTROLLERS[kind]
    if not c['companions']:
        return row('companions', SKIP, 'no companion controllers')
    pci, cls = snap.get('enum-pci'), snap.get('class-usb')
    if pci is None or cls is None:
        return row('companions', NOTREAD, 'no enum-pci or class-usb log')
    pb, cb = reg_blocks(pci), reg_blocks(cls)
    bad = []
    for dev in c['companions']:
        k = pci_key(pb, (c['ids'][0], dev))
        ck = class_key(cb, k[1].get('Driver')) if k else None
        d = (ck or {}).get('DriverDesc', '')
        if not d or 'RDC' in d:
            bad.append(dev)
    return row('companions', FAIL if bad else PASS,
               ('without a system driver: ' + ','.join(bad)) if bad else 'all with the system\'s driver')


def check_kbd(lines, token):
    if token_arrived(lines, token):
        return row('kbd', PASS, token)
    return row('kbd', FAIL, 'RD KBD %s did not arrive' % token)


def check_bme_cleared(debugcon):
    """The hook's Command read-back, the core's grant note and its ports."""
    if debugcon is None:
        return row('bme-cleared', NOTREAD, 'no debugcon log')
    cleared = re.search(r'^qemu\.bme\.cleared=([0-9A-F]{4})([0-9A-F]{4})\r?$', debugcon, re.M)
    grant = re.search(r'^bme\.clear\.granted=([0-9A-F]{8})\r?$', debugcon, re.M)
    ports = re.search(r'^rdcuxhci: qemu\.bme\.started\.ports=([0-9A-F]{8})\r?$', debugcon, re.M)
    if cleared and grant and ports:
        before, after = (int(value, 16) for value in cleared.groups())
        if after == (before & ~4) == int(grant[1], 16) and int(ports[1], 16) > 0:
            return row('bme-cleared', PASS, 'Command %04X -> %04X, core grant, %d ports' %
                       (before, after, int(ports[1], 16)))
    return row('bme-cleared', FAIL, 'missing or inconsistent Command, core grant or port evidence')


def xhci_stick_high_speed(debugcon):
    """Read the qemu build's counters for the stick on the USB 2 port."""
    counts = dict.fromkeys(('rdcuxhci: devices addressed',
                            'rdcuxhci: port speed decoded - high speed',
                            'rdcuxhci: slot context speed - high speed'), None)
    is_stick = False
    advanced = set()
    for line in debugcon.splitlines():
        label, _, value = line.partition('=')
        if label in ('rdcuxhci: hcd: address device, ok',
                     'rdcuxhci: hcd: device descriptor, idVendor/idProduct'):
            # The keyboard also raises the high-speed counters.
            is_stick = (label.endswith('idVendor/idProduct') and
                        value.upper() == '46F40001' and None not in counts.values())
            advanced.clear()
        elif label in counts and re.fullmatch(r'[0-9A-Fa-f]{8}', value):
            count = int(value, 16)
            if is_stick and count > counts[label]:
                advanced.add(label)
                if len(advanced) == len(counts):
                    return True
            counts[label] = count
    return False


def check_stick_enum(kind, snap, debugcon, flavour):
    """The qemu flavour reads the stick's speed. The xHCI also needs an
    Enum\\USB instance. The registry-only checks read presence."""
    c = CONTROLLERS[kind]
    if kind != 'xhci' and debugcon is not None and flavour == 'qemu' and c['log']:
        recs = [l for l in debugcon.split('\n')
                if re.search(r'device \d+: 46f4:0001', l, re.I) and re.search(r'(high|full|low|super)[ -]?speed', l, re.I)]
        if recs:
            if any(c['speed'] + ' speed' in l.lower() for l in recs):
                return row('stick-enum', PASS, recs[0].strip())
            return row('stick-enum', FAIL, 'at the wrong speed: ' + recs[0].strip())
        return row('stick-enum', FAIL, 'the log has no device record for 46f4:0001 with a speed')
    usb = snap.get('enum-usb')
    if usb is None:
        return row('stick-enum', NOTREAD, 'no enum-usb log')
    if any(k.startswith('HKEY_LOCAL_MACHINE\\ENUM\\USB\\VID_46F4&PID_0001\\') for k in reg_blocks(usb)):
        if kind == 'xhci' and flavour == 'qemu' and c['log']:
            if debugcon is None:
                return row('stick-enum', NOTREAD, 'no debugcon log')
            if not xhci_stick_high_speed(debugcon):
                return row('stick-enum', FAIL, 'no high-speed enumeration in the xHCI log for 46f4:0001')
            return row('stick-enum', PASS, '46f4:0001 enumerated at high speed and present in Enum\\USB')
        return row('stick-enum', PASS, 'Enum\\USB holds an instance of VID_46F4&PID_0001 (speed not read)')
    if c.get('inf') == 'WINUSB.INF':
        # WINUSB's 9x driver may enumerate its devices under Enum\\WINUSB, which the guest's snapshot does not export
        return row('stick-enum', NOTREAD, 'no Enum\\USB instance of VID_46F4&PID_0001 (WINUSB: its own enumerator is not read); judge by the stick-rw row')
    return row('stick-enum', FAIL, 'no Enum\\USB instance of VID_46F4&PID_0001')


def check_stick_rw(chk, host, expect):
    """The guest's write and read of the stick (RDSTICK.BAT) and the host's
    read-back. expect 'drive': both must pass; 'none': the package has no
    storage class driver for this system, so the row is not required."""
    w, r = chk.get('stick-write'), chk.get('stick-read')
    h = host if host in (PASS, FAIL) else None
    ok = w == 'PASS' and r == 'PASS' and h == PASS
    if expect == 'none':
        return row('stick-rw', SKIP if not ok else PASS,
                   'not required here (write %s, read %s, host %s)' % (w, r, host))
    if ok:
        return row('stick-rw', PASS, 'write, read and host read-back equal')
    if w is None and r is None:
        return row('stick-rw', FAIL, 'RDSTICK.BAT gave no check lines (no drive?)')
    return row('stick-rw', FAIL, 'write %s, read %s, host %s' % (w, r, host))


# --real (run_rig98.py): a real device passed by QEMU's usb-host in place of
# the stick, at the controller kind's speed. Design record 0017 (rdc-usb-class-
# drivers), section 5.1: only this exact libusb line is counted apart; any
# other libusb line in QEMU's output stops the reading.
REAL_DEVICES = {'rtl8157': dict(vid=0x0BDA, pid=0x8157, name='Realtek RTL8157', mbps='5000')}
IGNORED_LIBUSB = 'libusb_kernel_driver_active: -12 [NOT_SUPPORTED]'


def libusb_lines(text):
    """(ignored count, [other libusb lines]) of QEMU's output text."""
    ignored, other = 0, []
    for line in (text or '').splitlines():
        if 'libusb' not in line:
            continue
        if IGNORED_LIBUSB in line:
            ignored += 1
        else:
            other.append(line.strip())
    return ignored, other


def check_real_enum(real, snap, debugcon, flavour, usbinfo, kind='xhci'):
    """The real device enumerated at the controller kind's speed: SuperSpeed
    on xhci, high speed (480 Mb/s) on ich9 EHCI as the device falls back.
    QEMU's info usb gives the port speed; on xhci the driver's device or
    slot record (the qemu flavour) must also say super speed. Enum\\USB
    holds an instance key for either kind.
    usbinfo: QEMU's info usb text taken after the plug."""
    d = REAL_DEVICES[real]
    vp = '%04x:%04x' % (d['vid'], d['pid'])
    qemu = None
    for l in (usbinfo or '').splitlines():
        m = re.search(r'Speed (\S+) Mb/s, Product (.*?), ID: rdreal', l)
        if m:
            qemu = m.group(1)
    parts = ['QEMU %s Mb/s' % (qemu or '-')]
    # an EHCI (ich9) gives the SuperSpeed device its high speed fallback: 480 Mb/s, and no xHCI slot record
    mbps = d['mbps'] if kind == 'xhci' else '480'
    ok = qemu == mbps
    if debugcon is not None and flavour == 'qemu' and kind == 'xhci':
        lines = debugcon.split('\n')
        recs = [l.strip() for l in lines if re.search(r'device \d+: ' + vp, l, re.I)]
        if recs:
            parts.append(recs[0])
            ok = ok and 'super speed' in recs[0].lower()
        else:
            # rdcuxhci.sys's own records: the device descriptor's ids, then
            # the slot context's speed counter that the address raised
            ids = 'idvendor/idproduct=%04x%04x' % (d['vid'], d['pid'])
            at = [i for i, l in enumerate(lines) if ids in l.lower()]
            speed = None
            for l in (lines[at[0]:at[0] + 20] if at else []):
                m = re.search(r'slot context speed - (\w+)=([0-9A-Fa-f]+)', l)
                if m and int(m.group(2), 16) > 0:
                    speed = m.group(1)
                    break
            parts.append('driver record %s, slot speed %s' % ('found' if at else 'none for ' + vp, speed or '-'))
            ok = ok and bool(at) and speed == 'superspeed'
    usb = snap.get('enum-usb')
    key = 'HKEY_LOCAL_MACHINE\\ENUM\\USB\\VID_%04X&PID_%04X\\' % (d['vid'], d['pid'])
    listed = usb is not None and any(k.startswith(key) for k in reg_blocks(usb))
    parts.append('Enum\\USB %s' % ('holds an instance' if listed else ('no instance' if usb is not None
                                                                       else 'not read')))
    ok = ok and listed
    return row('real-enum', PASS if ok else FAIL, '; '.join(parts))


def check_libusb(text, stopped):
    ignored, other = libusb_lines(text)
    bad = bool(other) or stopped
    return row('host-libusb', FAIL if bad else PASS,
               '%d of the ignored line, %d other%s%s' % (ignored, len(other), (': ' + other[0]) if other else '',
                                                         ' (reading stopped)' if stopped else ''))


def verdict(rows, ended):
    """0 every required row passed; 2 the reading ended and a row failed or
    was not read; 1 it did not end."""
    if not ended:
        return 1
    for r in rows:
        if r['status'] in (FAIL, NOTREAD):
            return 2
    return 0


def evaluate(kind, flavour, install_snap, use_snap, debugcon, lines, token, host_stick,
             expect_stick, ended):
    """All rows and the exit code. install_snap and use_snap: RDSNAP's logs
    by short name (enum-pci, class-usb, dyn, drivers, enum-usb) of the end of
    the install start and of the use start."""
    rows = [check_install(kind, install_snap),
            check_driver_file(kind, use_snap),
            check_log(kind, debugcon, flavour),
            check_started(kind, use_snap),
            check_companions(kind, use_snap),
            check_kbd(lines, token),
            check_stick_enum(kind, use_snap, debugcon, flavour),
            check_stick_rw(checks(lines), host_stick, expect_stick),
            row('ended', PASS if ended else FAIL, 'the use start said RD END' if ended else 'RD END not seen')]
    return rows, verdict(rows, ended)


def evaluate_real(kind, flavour, real, install_snap, use_snap, debugcon, lines, token, usbinfo, qemu_text,
                  stopped, ended):
    """--real: the rows of evaluate with the stick's two rows replaced by the
    real device's enumeration and the host's libusb lines."""
    rows = [check_install(kind, install_snap),
            check_driver_file(kind, use_snap),
            check_log(kind, debugcon, flavour),
            check_started(kind, use_snap),
            check_companions(kind, use_snap),
            check_kbd(lines, token),
            check_real_enum(real, use_snap, debugcon, flavour, usbinfo, kind),
            check_libusb(qemu_text, stopped),
            row('ended', PASS if ended else FAIL, 'the use start said RD END' if ended else 'RD END not seen')]
    return rows, verdict(rows, ended)


def snap_logs(logs, name):
    """RDSNAP.BAT <drive> <name>'s logs by short name: it sends each as
    <name>-<short>."""
    pre = name + '-'
    return {k[len(pre):]: v for k, v in logs.items() if k.startswith(pre)}


def summary(kind, guest, rows, code):
    out = ['rig98 %s on %s' % (kind, guest)]
    for r in rows:
        out.append('%-12s %-15s %s' % (r['name'], r['status'], r['detail']))
    out.append('exit %d' % code)
    return '\n'.join(out)
