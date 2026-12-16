"""The start-failure record, RdcUsbStartFailure (src/include/rdcu_sfr.h;
design record 0261), read from a guest's output for the failed-start
readings: from rdcudev's driver-key dump on 2000 and later (a REG_BINARY as
little-endian dwords on the value's own line) and from a regedit export on
98 SE and ME (hex bytes, continued over lines). Pure functions; host tests
in test_sfr.py."""
import re

MAGIC = 0x52465352
VERSION = 1
BYTES = 96
NAME = 'RdcUsbStartFailure'
STEP_NONE = 0
STEP_OTHER = 14
AT_TEST = 3
STATUS_UNSUCCESSFUL = 0xC0000001
DRV_XHCI = 1
F_MEMORY = 0x1
F_INTERRUPT = 0x2
F_MESSAGE = 0x4
F_TEST = 0x80000000


def parse(b):
    """A record's fields from its bytes, or None when they are not a
    version 1 record of RdcUsbStartFailure's layout."""
    if b is None or len(b) < BYTES:
        return None
    w = [int.from_bytes(b[i:i + 4], 'little') for i in range(0, 64, 4)]
    if w[0] != MAGIC or w[1] != VERSION or w[2] < BYTES or w[2] > len(b):
        return None
    text = b[64:96].split(b'\0', 1)[0].decode('ascii', 'replace')
    return dict(length=len(b), driver=w[3], version=w[4], step=w[5], status=w[6], detail=w[7],
                detail2=w[8], bar_low=w[9], bar_high=w[10], bar_length=w[11], int_level=w[12],
                int_vector=w[13], flags=w[14], attempt=w[15], text=text)


def from_rdcudev(text):
    """The record's bytes from rdcudev show's line
    '    RdcUsbStartFailure = binary, 96 bytes: XXXXXXXX ...', or None."""
    m = re.search(r'^\s*' + NAME + r' = binary, (\d+) bytes:((?: [0-9A-Fa-f]{8})*)((?: [0-9A-Fa-f]{2})*)\s*$',
                  text or '', re.M)
    if not m:
        return None
    b = b''.join(int(x, 16).to_bytes(4, 'little') for x in m.group(2).split())
    b += bytes(int(x, 16) for x in m.group(3).split())
    return b if len(b) == int(m.group(1)) else None


def from_regexport(text):
    """The record's bytes from a regedit /e export's
    '"RdcUsbStartFailure"=hex:52,53,...' (continued with ',\\' line ends),
    or None. Several keys holding it: the first."""
    t = re.sub(r',\\\n\s*', ',', (text or '').replace('\x00', '').replace('\r', ''))
    m = re.search(r'^"' + NAME + r'"=hex:([0-9A-Fa-f, ]*)$', t, re.M | re.I)
    if not m:
        return None
    return bytes(int(x, 16) for x in m.group(1).replace(' ', '').split(',') if x)


def version_word(major, minor, patch, build):
    return ((major & 0xFF) << 24) | ((minor & 0xFF) << 16) | ((patch & 0xFF) << 8) | (build & 0xFF)


def check_failed_test(rec, version):
    """The record the qemu flavour's RdcUsbQemuStartFailLate leaves:
    a list of what differs (empty when it is that record)."""
    if rec is None:
        return ['no record of the layout']
    want = dict(driver=DRV_XHCI, version=version, step=STEP_OTHER, status=STATUS_UNSUCCESSFUL,
                detail=AT_TEST, detail2=0, text='other')
    bad = ['%s %r, not %r' % (k, rec[k], v) for k, v in want.items() if rec[k] != v]
    if not rec['flags'] & F_TEST:
        bad.append('not flagged as a test build')
    # The late fault comes after the resources were read: the window and
    # the interrupt the start was given are recorded.
    if not rec['flags'] & F_MEMORY or (rec['bar_low'] == 0 and rec['bar_high'] == 0) or rec['bar_length'] == 0:
        bad.append('no register window recorded')
    # a line's level or a message grant's count, and the translated vector
    if not rec['flags'] & F_INTERRUPT or rec['int_vector'] == 0 or rec['int_level'] == 0:
        bad.append('no interrupt recorded')
    if rec['flags'] & ~(F_TEST | F_MEMORY | F_INTERRUPT | F_MESSAGE):
        bad.append('flags %08x' % rec['flags'])
    if rec['attempt'] < 1:
        bad.append('attempt %d' % rec['attempt'])
    return bad


def check_cleared(rec, version):
    """The cleared record a start that succeeded writes over a failure
    record: a list of what differs."""
    if rec is None:
        return ['no record of the layout']
    want = dict(driver=DRV_XHCI, version=version, step=STEP_NONE, status=0, detail=0, detail2=0, attempt=0,
                text='cleared', bar_low=0, bar_high=0, bar_length=0, int_level=0, int_vector=0, flags=F_TEST)
    return ['%s %r, not %r' % (k, rec[k], v) for k, v in want.items() if rec[k] != v]


def repo_version(root):
    """The packed version of src/include/rdcu_version.h under root."""
    import os
    with open(os.path.join(root, 'src', 'include', 'rdcu_version.h')) as f:
        t = f.read()
    v = [int(re.search(r'#define RDCU_VERSION_%s (\d+)' % k, t).group(1))
         for k in ('MAJOR', 'MINOR', 'PATCH', 'BUILD')]
    return version_word(*v)
