"""The legs of the exit matrix (README.md, "The legs"): the table of legs,
which apply to which system, what the host puts on the medium for them
(E0DATA\\LEGS.TXT, the .REG files, the tone), and how their records are
read (the start record on port 0xE9, the captured audio, the serial
device's output, the cancel program's lines). Pure functions of their
arguments, so that test_legs.py can check them on the host with no guest;
run_matrix.py does the rest.
"""

import math
import re
import struct
import wave

# The machine-wide key every Windows reads the driver's values from, before
# the controller's own (docs/using/settings.md, "One value for every
# controller").
KEY = r'HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\RdcUsb'
# Where DbgPrint's filter lives on Vista and later: a level of 0xF lets
# every component's output reach DebugView there.
DPF_KEY = r'HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\Session Manager\Debug Print Filter'

NT5 = ('2000', 'xp', 'xp64')
NT6 = ('vista', '7', '10', 'vista64', '764', '1064pc', '8164')
NT = NT5 + NT6
AMD64 = ('xp64', 'vista64', '764', '1064pc', '8164')

# The fault codes of rdc-usb-core's src/xhci/xhci_inj.h used here.
INJ_LOST_IRQ = 0x01
INJ_HCH = 0x05
INJ_DEAD = 0x06
INJ_TRANSACTION = 0x08
INJ_DEVICE_HANG = 0x26


def inj_value(seq, fault, port, arg):
    """XHCI_INJ_VALUE of xhci_inj.h: bits 31:24 the sequence number, 23:16
    the fault, 15:8 the root port (0 the first that fits), 7:0 the
    argument."""
    return ((seq & 0xFF) << 24) | ((fault & 0xFF) << 16) | ((port & 0xFF) << 8) | (arg & 0xFF)


# name: kind (the guest's helper, MLEG.CMD's :lk-<kind>), arg (its
# argument), values (set in KEY before the start that runs it), systems
# (None: every 2000-to-10 profile), task (docs/roadmap.md), needs (inputs
# the host must be given), fault (inject legs: (fault, port, arg)).
LEGS = {
    'audio': dict(kind='audio', task='2.5'),
    'ftdi': dict(kind='ftdi', task='2.5', needs=('ftdi', 'rdcudev')),
    'dbgview': dict(kind='dbgview', task='2.7', needs=('dbgview',),
                    values={'RdcUsbLogDebugView': 1, 'RdcUsbLogVerbosity': 4}),
    'im0': dict(kind='dev', task='6.1', values={'RdcUsbInterruptMode': 0}),
    'im1': dict(kind='dev', task='6.1', values={'RdcUsbInterruptMode': 1}),
    'im2': dict(kind='dev', task='6.1', values={'RdcUsbInterruptMode': 2}),
    'im2p': dict(kind='dev', task='6.1', values={'RdcUsbInterruptMode': 2, 'RdcUsbPollIdleMs': 200,
                                                 'RdcUsbPollActiveMs': 4}),
    'im2f': dict(kind='dev', task='6.1', values={'RdcUsbInterruptMode': 2, 'RdcUsbPollFineTimer': 1},
                 systems=('2000', 'xp', 'vista', '7', 'xp64', 'vista64', '764')),
    'im3': dict(kind='dev', task='6.1', values={'RdcUsbInterruptMode': 3}, systems=NT6),
    'im4': dict(kind='dev', task='6.1', values={'RdcUsbInterruptMode': 4}, systems=NT5),
    'stage1': dict(kind='dev', arg='big', task='6.6', values={'RdcUsbDmaStaging': 1, 'RdcUsbStagePoolKiB': 256}),
    'stage16': dict(kind='dev', arg='big', task='6.6',
                    values={'RdcUsbDmaStaging': 1, 'RdcUsbStagePoolKiB': 16384}),
    'wide': dict(kind='dev', arg='big', task='6.6', values={'RdcUsbDmaStaging': 0, 'RdcUsbWideMap': 1},
                 systems=('2000', 'xp', 'vista', '7', 'xp64', 'vista64', '764')),
    'ering': dict(kind='dev', arg='big', task='6.6', values={'RdcUsbXhciEventRingTrbs': 1024}),
    'cancel': dict(kind='cancel', task='2.6', needs=('ctllen', 'rdcudev'),
                   systems=('2000', 'xp', 'vista', '7')),
    'inj01': dict(kind='inject', task='6.7', fault=(INJ_LOST_IRQ, 0, 0), qemu=True),
    'inj08': dict(kind='inject', task='6.7', fault=(INJ_TRANSACTION, 0, 0), qemu=True),
    'inj26': dict(kind='inject', task='6.7', fault=(INJ_DEVICE_HANG, 0, 0), qemu=True),
    'inj05': dict(kind='inject', task='6.7', fault=(INJ_HCH, 0, 0), qemu=True),
    'inj06': dict(kind='inject', task='6.7', fault=(INJ_DEAD, 0, 0), qemu=True),
}

# The order "all" runs them in: those that change nothing first, the
# faults last, the controller's death the very last (PLAN: destructive
# legs last).
ORDER = ['audio', 'ftdi', 'dbgview', 'im0', 'im1', 'im2', 'im2p', 'im2f', 'im3', 'im4',
         'stage1', 'stage16', 'wide', 'ering', 'cancel', 'inj01', 'inj08', 'inj26', 'inj05', 'inj06']

NAME = re.compile(r'^[a-z0-9]{1,8}$')


def select(spec, profile, have):
    """The legs to run on the profile, in order, and those left out with
    why: spec "all" or names separated by commas; have the inputs given
    (a set of 'ftdi', 'dbgview', 'ctllen', 'rdcudev', 'qemu')."""
    names = ORDER if spec == 'all' else [n.strip() for n in spec.split(',') if n.strip()]
    out, skipped = [], []
    for n in names:
        if n not in LEGS:
            raise ValueError('no leg named %r' % n)
        leg = LEGS[n]
        if profile not in NT:
            skipped.append((n, 'no legs on %s (MLEG.BAT has none)' % profile))
            continue
        if leg.get('systems') and profile not in leg['systems']:
            skipped.append((n, 'not for %s' % profile))
            continue
        missing = [x for x in leg.get('needs', ()) if x not in have]
        if missing:
            skipped.append((n, 'needs --%s' % ', --'.join(missing)))
            continue
        if leg.get('qemu') and 'qemu' not in have:
            skipped.append((n, 'needs the qemu flavour (--flavour qemu)'))
            continue
        if n in [x['name'] for x in out]:
            continue
        out.append(dict(name=n, kind=leg['kind'], nn='%02d' % (len(out) + 1), arg=leg.get('arg', '-')))
    return out, skipped


def legs_txt(plan):
    return ''.join('%s %s %s %s\r\n' % (l['name'], l['kind'], l['nn'], l['arg']) for l in plan)


def _reg(sections):
    t = ['REGEDIT4', '']
    for key, values in sections:
        t.append('[%s]' % key)
        for k in sorted(values):
            v = values[k]
            t.append('"%s"=%s' % (k, '-' if v is None else 'dword:%08x' % v))
        t.append('')
    return '\r\n'.join(t) + '\r\n'


def reset_reg():
    """Every value any leg sets, deleted (with the fault trigger)."""
    names = set(['RdcUsbQemuInject'])
    for leg in LEGS.values():
        names.update(leg.get('values', {}))
    return _reg([(KEY, dict((n, None) for n in names)), (DPF_KEY, {'DEFAULT': None})])


def leg_reg(name, profile):
    """The leg's values, or None when it sets none."""
    leg = LEGS[name]
    secs = []
    if leg.get('values'):
        secs.append((KEY, dict(leg['values'])))
    if leg['kind'] == 'dbgview' and profile in NT6:
        secs.append((DPF_KEY, {'DEFAULT': 0xF}))
    return _reg(secs) if secs else None


def fire_reg(name, seq=1):
    """An inject leg's fault, written at run time."""
    f, port, arg = LEGS[name]['fault']
    return _reg([(KEY, {'RdcUsbQemuInject': inj_value(seq, f, port, arg)})])


# ---------------------------------------------------------------- the tone

TONE_HZ = 1000
RATE = 48000


def tone_wav(path, seconds=5, hz=TONE_HZ, rate=RATE, amp=0.5):
    """A sine of hz, 16-bit stereo PCM at rate, as usb-audio takes it."""
    n = int(seconds * rate)
    a = int(amp * 32767)
    frames = bytearray()
    for i in range(n):
        v = int(a * math.sin(2 * math.pi * hz * i / rate))
        frames += struct.pack('<hh', v, v)
    w = wave.open(path, 'wb')
    try:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(bytes(frames))
    finally:
        w.close()


def _goertzel(x, hz, rate):
    k = 2 * math.cos(2 * math.pi * hz / rate)
    s1 = s2 = 0.0
    for v in x:
        s0 = v + k * s1 - s2
        s2, s1 = s1, s0
    return s1 * s1 + s2 * s2 - k * s1 * s2


def read_wav(path, start_byte=0, end_byte=None):
    """(channels, sample width, rate, PCM bytes) of a capture. A file whose
    RIFF and data sizes are still 0 (QEMU's wav backend writes them only
    when it closes the file, and a QEMU ended from outside leaves them so)
    is read by its fmt chunk, with the data running to the file's end."""
    with open(path, 'rb') as f:
        b = f.read()
    if b[:4] != b'RIFF' or b[8:12] != b'WAVE':
        raise ValueError('not a RIFF WAVE file')
    i = 12
    fmt = None
    while i + 8 <= len(b):
        cid, size = b[i:i + 4], struct.unpack_from('<I', b, i + 4)[0]
        if cid == b'fmt ':
            if size < 16 or i + 24 > len(b):
                raise ValueError('short WAV format chunk')
            fmt = struct.unpack_from('<HHIIHH', b, i + 8)
        elif cid == b'data':
            if fmt is None:
                raise ValueError('data before fmt')
            pcm = i + 8
            end = len(b) if size == 0 else min(len(b), pcm + size)
            frame = fmt[1] * (fmt[5] // 8)
            if frame <= 0:
                raise ValueError('invalid PCM frame size')
            start = max(0, start_byte - pcm)
            start = pcm + (start + frame - 1) // frame * frame
            return fmt[1], fmt[5] // 8, fmt[2], b[start:min(end, end_byte) if end_byte is not None else end]
        i += 8 + size + (size & 1)
    raise ValueError('no data chunk')


def analyse_wav(path, hz=TONE_HZ, start_byte=0, end_byte=None):
    """What a capture holds, a 50 ms window at a time on its first
    channel: the seconds in all, the seconds with sound (RMS above 1% of
    full scale), and the seconds where the tone carries at least 80% of
    the window's power. tone_s of 2 or more is called the tone heard."""
    ch, width, rate, data = read_wav(path, start_byte, end_byte)
    if width != 2 or rate <= 0:
        return dict(rate=rate, channels=ch, width=width, seconds=0, sound_s=0, tone_s=0, heard=False)
    count = len(data) // (2 * ch)
    samples = struct.unpack('<%dh' % (count * ch), data[:count * 2 * ch])[::ch]
    win = max(1, rate // 20)
    sound = tone = 0
    for i in range(0, len(samples) - win + 1, win):
        x = samples[i:i + win]
        p = sum(v * v for v in x)
        if p <= 0:
            continue
        rms = math.sqrt(p / win)
        if rms < 327.67:
            continue
        sound += 1
        # Goertzel's power over the window against its own energy: a
        # pure tone at hz gives (win / 2) * p.
        frac = _goertzel(x, hz, rate) / (p * win / 2.0)
        if frac >= 0.8:
            tone += 1
    secs = len(samples) / float(rate)
    return dict(rate=rate, channels=ch, width=width, seconds=round(secs, 2),
                sound_s=round(sound * win / float(rate), 2), tone_s=round(tone * win / float(rate), 2),
                heard=tone * win / float(rate) >= 2.0)


# ---------------------------------------------------------------- records

DELIVERY = {0: 'none', 1: 'line', 2: 'poll', 3: 'MSI', 4: 'MSI-X', 5: 'message'}
M86S = re.compile(r'M86 S ([0-9A-F]{4}) ([0-9A-F]{4}) ([0-9A-F]{4})((?: [0-9A-F]{8}){8}) c([0-9A-F]{2})')


def start_records(text):
    """The driver's start records (rdcu_hcd_msi86.c, HcdMsiTraceStart; the
    test build writes them to port 0xE9): for each, the mode, the grant,
    the helper's state, the delivery, the reason and the start's status,
    and whether its check byte (the sum of the line's bytes before it,
    xhci_msi.c, XhciMsiTraceFormat) agrees."""
    out = []
    for m in M86S.finditer(text):
        f = [int(v, 16) for v in m.group(4).split()]
        body = m.group(0)[:m.group(0).rindex(' c')]
        ok = (sum(body.encode('ascii')) & 0xFF) == int(m.group(5), 16)
        out.append(dict(mode=f[0], grant=f[1], helper=f[2], delivery=f[5], reason=f[6],
                        status='%08X' % f[7], check=ok))
    return out


def say_start(recs):
    if not recs:
        return 'no start record'
    return '; '.join('mode %d %s (delivery %d) reason %d status %s%s' % (
        r['mode'], DELIVERY.get(r['delivery'], '?'), r['delivery'], r['reason'], r['status'],
        '' if r['check'] else ' BADCHECK') for r in recs)


CT = re.compile(r'CT CANCEL (\S+)(.*)')


def cancel_blocks(text):
    """The cancel program's runs in the order they ran (one a plug: the
    first on the root port, the second on the UHCI controller), each a
    list of (case, {field: value}) from its CT CANCEL lines."""
    blocks = []
    cur = None
    for line in text.splitlines():
        i = line.find('CT ')
        if i < 0:
            continue
        line = line[i:].strip()
        if line.startswith('CT BEGIN'):
            cur = []
            blocks.append(cur)
            continue
        m = CT.match(line)
        if m and cur is not None:
            fields = {}
            flags = []
            for tok in m.group(2).split():
                if '=' in tok:
                    k, v = tok.split('=', 1)
                    fields[k] = v
                else:
                    flags.append(tok)
            if flags:
                fields['flags'] = ' '.join(flags)
            cur.append((m.group(1), fields))
        elif line in ('CT END', 'CT STUCK') and cur is not None:
            cur.append((line[3:], {}))
    return blocks


CT_LABELS = (('ccid', 'root port'), ('uccid', 'UHCI'))


def cancel_runs(text, segments):
    """The cancel program's run on each controller, from the stretch of the
    start's trace between that device's plug and its unplug (segments:
    {device: [start, end, how]}, byte offsets the host noted, how what the
    host saw before it unplugged it). A device with no stretch, or a
    stretch with no run, is said as such: no run is given to a controller
    by its place in the trace."""
    runs = []
    for dev, label in CT_LABELS:
        seg = (segments or {}).get(dev)
        if not seg:
            runs.append((label, None, 'not plugged'))
            continue
        b = cancel_blocks(text[seg[0]:seg[1]])
        runs.append((label, b[0] if b else None, seg[2] if len(seg) > 2 else ''))
    return runs


def say_cancel(runs):
    parts = []
    for label, b, how in runs:
        if b is None:
            parts.append('%s: no run (%s)' % (label, how or 'no CT BEGIN'))
            continue
        cases = []
        for case, f in b:
            if case in ('SELECTCONFIG', 'READY-FOR-UNPLUG'):
                continue
            if case in ('END', 'STUCK'):
                cases.append(case)
                continue
            s = '%s irp=%s usbd=%s' % (case, f.get('irp', '-'), f.get('usbd', '-'))
            for k in ('ended-ms', 'ended-after', 'abort-irp', 'abort-usbd', 'flags'):
                if k in f:
                    s += ' %s=%s' % (k, f[k])
            cases.append(s)
        parts.append('%s: %s%s' % (label, ', '.join(cases) or '-', (' (unplugged %s)' % how) if how else ''))
    return '; '.join(parts) or 'no CT lines'
