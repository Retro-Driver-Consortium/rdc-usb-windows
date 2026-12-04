"""The judge of the Own boot VxD load reading (design record 0223): pure.

The VxD is put in SYSTEM.INI's [386Enh] by an INF, the guest restarted, and
the VxD's own lines on port 0E9h read. A load shows device-init, the BIOS scan,
the INT 13h hook and VMM's Init_Complete; the lines are compared with another
image's by their words, the time stamps and addresses taken out.
"""
import re

REQUIRED = ('sys-critical-init', 'device-init', 'scan-begin', 'hooked',
            'init-complete', 'vxdinit-completed')
INI_LINE = re.compile(r'(?i)^device=C:\\WINDOWS\\SYSTEM\\RDCUMSBV\.VXD$')
CAPTURE = re.compile(r'CHK-BEGIN[ \t]*\n(.*?)\n[ \t]*CHK-END', re.S)


def lines(text):
    return [l.strip() for l in (text or '').splitlines() if l.startswith('rdcumsbv: ')]


def words(line):
    """The line with its time stamps, handles and addresses removed."""
    body = line[len('rdcumsbv: '):]
    return re.sub(r'\b(t|vm|sysvm|thr|systhr|crit|semaphore|poll|csip|at|crc|state|n)=\S+', r'\1=*', body)


def stages(text):
    out = []
    for l in lines(text):
        m = re.match(r'rdcumsbv: ([a-z0-9\-]+)', l)
        if m:
            out.append(m.group(1))
    return out


def capture(serial):
    """The text between CHK-BEGIN and CHK-END, or None when either is missing."""
    m = CAPTURE.search((serial or '').replace('\r\n', '\n'))
    return m.group(1) if m else None


def device_line_in_386enh(text):
    """True when the device= line stands in SYSTEM.INI's [386Enh] section."""
    section = None
    for raw in (text or '').replace('\r\n', '\n').split('\n'):
        l = raw.strip()
        if l.startswith('['):
            section = l.lower()
        elif section == '[386enh]' and INI_LINE.match(l):
            return True
    return False


def judge(debugcon, serial, size=None):
    """PASS only when the VxD ran: every REQUIRED stage in the E9 text, a whole
    CHK capture whose SYSTEM.INI carries the device= line in [386Enh] and whose
    listing shows the image's size (when given), no INT 13h hook failure."""
    got = set(stages(debugcon))
    rows = {}
    for s in REQUIRED:
        rows['stage ' + s] = s in got
    cap = capture(serial)
    rows['whole capture'] = cap is not None
    rows['device line in SYSTEM.INI [386Enh]'] = device_line_in_386enh(cap)
    if size is not None:
        rows['image size in listing'] = '{:,}'.format(size) in (cap or '')
    rows['no hook failure'] = 'INT 13h not hooked' not in (debugcon or '')
    return all(rows.values()), rows


def same_words(a, b):
    """The two E9 texts' Init-time lines (everything before the first INT 13h
    call) match word for word."""
    def head(t):
        out = []
        for l in lines(t):
            if l.startswith('rdcumsbv: i13 '):
                break
            out.append(words(l))
        return out
    return head(a) == head(b)
