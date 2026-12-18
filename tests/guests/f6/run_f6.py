"""The F6 floppy in text-mode Setup and in the Recovery Console, read in QEMU.

  run_f6.py --guest 2000|xp|xp64 --mode rc|setup --cd CD.iso --floppy F6.img
            (--base IMAGE | --blank MB | --fat-blank) --work DIR
            [--choice RDCUXW2K|RDCUXHCI] [--f6-key usb|ps2] [--qemu EXE]
            [--port N] [--timeout S]

Starts the guest from the Windows CD with the F6 floppy in drive A:, a
qemu-xhci with a USB keyboard on root port 1 and a USB stick on root port 4,
and the disk on IDE (an overlay of --base, which is only read; an empty
disk of --blank megabytes; or, with --fat-blank, a FAT16 disk holding no
system). It reads the screen from VGA text memory and answers each screen
of text-mode Setup: F6 at "Press F6", S at the mass storage screen, the
floppy, the choice --choice names (else the one Setup highlights), then:

  --mode rc     R at the welcome screen (Windows 2000: then C), the
                installation number and an empty Administrator password
                when the Recovery Console asks, then at its prompt MAP and,
                for each drive MAP lists that is neither the CD nor a
                floppy, TYPE <drive>:\\RDCUF6.TXT, and EXIT;
  --mode setup  Enter at the welcome screen, F8 at the licence, Esc at the
                repair offer, and stops at the list of partitions.

Every key after F6 goes to the USB keyboard alone (QMP input-send-event to
the display it is bound to); QEMU's send-key, which reaches the PS/2
keyboard alone, is used only for the key the CD's boot sector asks for
before Setup starts, and for F6 itself with --f6-key ps2. The stick holds
one file, RDCUF6.TXT, with a token made for the run; the Recovery Console
reading passes when that token is read on the screen after TYPE, which
needs the USB keyboard (every key of the command) and the stick (the
file), both behind rdcuxhci.sys from the floppy. The Setup reading passes
when the list of partitions names a disk other than the IDE one.

Writes DIR/<guest>-<mode>/: host.log, txt-NNN.txt and txt-NNN.png for each
new screen, e9.log (port 0xE9: the qemu flavour's trace), cmdline-run.txt,
result.json. Nothing is tracked. A guest restart ends QEMU (-no-reboot).
Python 3, standard library only; QEMU's qemu-system-x86_64 and qemu-img.
"""
import argparse
import json
import os
import re
import secrets
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'nt'))
from usb_qtree import usb_scsi_disk_on_port  # noqa: E402
import qemuguest as q  # noqa: E402
import ntvm            # noqa: E402

# The machines of the earlier F6 readings (docs/testing/
# phase8-f6-and-test-signing.md) for 2000 and XP, and of the XP x64 base
# (tests/guests/installer/inst_run.py, profile xp64).
PROFILES = {
    '2000': dict(name='Windows 2000', vga='cirrus-vga',
                 hw=['-machine', 'pc,acpi=off', '-cpu', 'pentium3,-apic', '-m', '512']),
    'xp': dict(name='Windows XP', vga='VGA',
               hw=['-machine', 'pc', '-cpu', 'pentium3', '-smp', '2', '-accel', 'tcg,thread=multi',
                   '-m', '1024']),
    'xp64': dict(name='Windows XP x64', vga='VGA',
                 hw=['-machine', 'pc', '-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi',
                     '-m', '2048']),
}

DISPLAY = 'vga1'
TOKEN_FILE = 'RDCUF6.TXT'


# ---------------------------------------------------------------- screens

def text_cells(raw, cols=80, rows=50):
    """Characters and attributes of VGA text memory: a list of rows, each a
    (text, attrs) pair, text with every byte outside 32..126 as a blank."""
    out = []
    for r in range(rows):
        line = raw[r * cols * 2:(r + 1) * cols * 2]
        chars = ''.join(chr(c) if 32 <= c < 127 else ' ' for c in line[0::2])
        out.append((chars, bytes(line[1::2])))
    return out


def rows_text(cells):
    return [t.rstrip() for t, _ in cells]


def has(rows, words):
    t = ' '.join(r.strip() for r in rows)
    return all(w in t for w in words)


def highlighted(cells):
    """The rows whose attribute differs from the commonest one of the
    screen's text over at least ten cells of text: Setup's highlight bar.
    Only cells that hold a character are counted, so the blank cells and
    the rows past the screen's last (whose attribute is not the text's)
    do not choose the commonest attribute."""
    count = {}
    for t, a in cells:
        for j, b in enumerate(a):
            if t[j] != ' ':
                count[b] = count.get(b, 0) + 1
    if not count:
        return []
    common = max(count, key=count.get)
    rows = []
    for i, (t, a) in enumerate(cells):
        n = sum(1 for j, b in enumerate(a) if b != common and t[j] != ' ')
        if n >= 10:
            rows.append(i)
    return rows


def last_line(rows):
    """The last line on the screen that is not blank, stripped."""
    lines = [r.strip() for r in rows if r.strip()]
    return lines[-1] if lines else ''


def prompt_line(rows):
    """The Recovery Console's prompt (as C:\\WINDOWS>) when it is the last
    line written, else None."""
    lines = [r for r in rows if r.strip()]
    if not lines:
        return None
    m = re.match(r'^\s*([A-Z]:\\[^>]*)>\s*$', lines[-1])
    return m.group(1) if m else None


def map_drives(rows):
    """The drives MAP lists: (letter, the line), the CD and floppies left
    out. A line of MAP's list starts with the letter and a colon and names
    a \\Device path."""
    out = []
    for r in rows:
        m = re.match(r'^\s*([A-Z]):\s.*(\\Device\\\S+)', r)
        if not m:
            continue
        dev = m.group(2).lower()
        if 'cdrom' in dev or 'floppy' in dev:
            continue
        out.append((m.group(1), r.strip()))
    return out


def partition_entry(row):
    """Whether a row of Setup's list of partitions is one the highlight can
    stand on: "Unpartitioned space", "Partition<n>" with an optional drive
    letter, or the Windows 2000 form "C:  FAT (QEMU VVFAT)  504 MB", each
    with its size in MB."""
    if not re.search(r'\b\d+ MB\b', row) or re.search(r'\bMB Disk\b', row):
        return False
    return bool(re.match(
        r'^\s*(Unpartitioned space\b|([A-Z]:\s+)?Partition\d+\b|[A-Z]:\s+FAT\s+\([^)]*\)\s+\d+ MB\b)',
        row))


def partition_disks(rows):
    """The disk lines of Setup's list of partitions (as "8189 MB Disk 0 at
    Id 0 on bus 0 on atapi [MBR]")."""
    return [r.strip() for r in rows if re.search(r'\bMB Disk\b', r)]


def choice_rows(rows, names):
    """For each description in names, the row it is on, or None."""
    found = {}
    for n in names:
        found[n] = None
        for i, r in enumerate(rows):
            if n in r:
                found[n] = i
                break
    return found


E9_WORDS = re.compile(r'error|fail|refus|time-?out|stall', re.I)
# The one form left out: a counter of the driver's counter trace at zero,
# "rdcuxhci: <label>=00000000", for these labels alone: the counters whose
# label names one of E9_WORDS, from rdc-usb-core's src/xhci/xhci_cntrace.c
# (hcdCountersTrace) and this repository's src/wdm/rdcu_hcd_log.c (the two
# "iso pages refused"), each printed by XHCI_DBG_VALUE_CHANGED. Any other
# line naming one of the words is kept, at zero or not (a diagnostic such
# as "rdcuxhci: PORTSC: refused read of port=00000000" among them).
E9_ZERO_COUNTERS = frozenset([
    'rdcuxhci: select endpoints refused=00000000',
    'rdcuxhci: endpoint refusals - type=00000000',
    'rdcuxhci: endpoint refusals - params=00000000',
    'rdcuxhci: endpoint refusals - ring pool=00000000',
    'rdcuxhci: endpoint configure failures=00000000',
    'rdcuxhci: endpoints refused - no bandwidth=00000000',
    'rdcuxhci: endpoints refused - no resources=00000000',
    'rdcuxhci: URBs refused - malformed=00000000',
    'rdcuxhci: selects failed=00000000',
    'rdcuxhci: interrupt mask failures=00000000',
    'rdcuxhci: iso missed service errors=00000000',
    'rdcuxhci: iso packet errors=00000000',
    'rdcuxhci: topology: behind-hub refused - too deep=00000000',
    'rdcuxhci: superspeed: BOS reads failed=00000000',
    'rdcuxhci: superspeed: endpoints refused - ESIT=00000000',
    'rdcuxhci: hold: requests refused=00000000',
    'rdcuxhci: superspeed hubs: refused - hub depth=00000000',
    'rdcuxhci: superspeed hubs: port config errors=00000000',
    'rdcuxhci: iso pages refused - budget=00000000',
    'rdcuxhci: iso pages refused - memory=00000000',
])


def resolve_choice(choices, choice):
    """The description of the option --choice names, from the txtsetup.oem
    choices (oem_choices); None when no --choice is given. Stops the run
    when one is given and is not among them, or no txtsetup.oem was read:
    an explicit choice is never left to Setup's default."""
    if not choice:
        return None
    if not choices:
        raise SystemExit('--choice %s: no txtsetup.oem read (give --oem-from the package folder)' % choice)
    d = dict(choices).get(choice)
    if d is None:
        raise SystemExit('--choice %s: not an option of txtsetup.oem (%s)' % (choice, ', '.join(k for k, _ in choices)))
    return d


def e9_flagged(lines):
    """The lines of the 0xE9 trace that name an error, failure, refusal,
    time-out or stall, but one of the counters at zero E9_ZERO_COUNTERS
    names. Every other line naming one of the words is
    kept."""
    return [l for l in lines if E9_WORDS.search(l) and l.rstrip() not in E9_ZERO_COUNTERS]


def last_text_row(rows):
    """The index of the last non-blank row, or None on a blank screen."""
    return next((i for i in range(len(rows) - 1, -1, -1) if rows[i].strip()), None)


def selected_rows(cells):
    """The highlighted rows but the last line of text on the screen (Setup's
    key line, as "ENTER=Install  C=Create Partition  F3=Quit", is in
    another attribute than the text above it)."""
    key_row = last_text_row(rows_text(cells))
    return [i for i in highlighted(cells) if i != key_row]


def highlight_moved(before_cells, after_cells, screen_words, is_entry):
    """Whether one key moved Setup's highlight down a list: the screen
    after the key holds screen_words, no STOP screen and the same text as
    the one before except for the key line. Each has exactly one selected
    row (selected_rows), each an entry of the list (is_entry of its text),
    and the second's is below the first's. Returns (ok, before rows, after
    rows, why)."""
    b = selected_rows(before_cells)
    a = selected_rows(after_cells)
    after_rows = rows_text(after_cells)
    if has(after_rows, ['STOP:']) or has(after_rows, ['*** STOP']):
        return False, b, a, 'a STOP screen after the key'
    if not has(after_rows, screen_words):
        return False, b, a, 'another screen after the key'
    before_rows = rows_text(before_cells)
    key_row = last_text_row(after_rows)
    # Setup offers different keys for an existing partition and free space.
    if key_row is not None and key_row == last_text_row(before_rows):
        before_rows[key_row] = after_rows[key_row]
    if after_rows != before_rows:
        return False, b, a, 'the text of the screen changed after the key'
    if len(b) != 1 or len(a) != 1:
        return False, b, a, 'not one selected row on each screen'
    if not (is_entry(after_rows[b[0]]) and is_entry(after_rows[a[0]])):
        return False, b, a, 'a selected row is not an entry of the list'
    if a[0] <= b[0]:
        return False, b, a, 'the selected row did not move down'
    return True, b, a, 'moved down'


def oem_choices(oem_text):
    """The [SCSI] section of a txtsetup.oem: {id: description}, in order."""
    out = []
    sect = None
    for line in oem_text.splitlines():
        s = line.split(';', 1)[0].strip()
        if not s:
            continue
        m = re.match(r'^\[(.*)\]$', s)
        if m:
            sect = m.group(1).strip().lower()
            continue
        if sect == 'scsi':
            m = re.match(r'^([^=\s]+)\s*=\s*"([^"]*)"', s)
            if m:
                out.append((m.group(1), m.group(2)))
    return out


# ---------------------------------------------------------------- the run

PR_COUNTERS = ('pr-held', 'pr-handoff')
G3_STICKS = {
    'pr': 'usb-storage',
    'pr-control': 'usb-storage',
    'bot': 'usb-uas-storejet',
    'uas-control': 'usb-uas',
}


def g3_judge(case, record, output, trace):
    """Judge the recorded Setup screen, driver output and model evidence."""
    steps = {s['what']: s for s in record['steps']}
    if 'stop-screen' in steps:
        return 'FAIL', ['Setup displayed STOP']
    if 'partitions' not in steps:
        return 'FAIL', ['Setup did not reach the partition list']
    disks = record.get('usb_disks')
    has_disk = bool(disks)
    if case in ('pr-control', 'uas-control') and disks == []:
        if not usb_scsi_disk_on_port(record.get('control_qtree', ''), G3_STICKS[case],
                                     'ustick', 'xhci.0', 4, 'stick'):
            return 'RIG', ['control disk not verified on xHCI port 4']
    if case.startswith('pr'):
        counters = record.get('pr_counters', {})
        if any(not counters.get(k) for k in PR_COUNTERS):
            return 'RIG', ['no held handoff reset in the final QMP counters']
        trace = trace.splitlines()
        # Use the last handoff, after SeaBIOS. Port writes must set PR (bit 4).
        handoffs = [i for i, line in enumerate(trace)
                    if re.search(r'\busb_x98_pr \S+ port 4 handoff\b', line)]
        if not handoffs:
            return 'RIG', ['no port 4 handoff in the model trace']
        tail = trace[handoffs[-1] + 1:]
        completes = [i for i, line in enumerate(tail)
                     if re.search(r'\busb_x98_pr \S+ port 4 complete\b', line)]
        port_write = re.compile(r'\busb_xhci_port_write port 4, off 0x0+, val 0x([0-9a-fA-F]+)\b')
        writes = [i for i, m in enumerate(map(port_write.search, tail)) if m and int(m[1], 16) & 0x10]
        waits = [int(v, 16) for v in re.findall(
            r'running reset waited out, prwait note=(04[0-9A-Fa-f]{6})\b', output)]
        if case == 'pr-control':
            if disks == [] and 0x048003E8 in waits and not writes:
                return 'EXPECTED-FAIL', ['port 4 exhausted its wait budget without a reset write or USB disk']
            return 'FAIL', ['expected no USB disk and an elapsed port 4 wait budget without a reset write']
        if not any(v & 0xFFFF and not v & 0x00800000 for v in waits):
            return 'FAIL', ['missing successful nonzero port 4 prwait']
        if not (completes and writes and completes[0] < writes[0]):
            return 'FAIL', ['port 4 completion did not precede the next reset write']
    if case == 'uas-control':
        if disks == []:
            return 'EXPECTED-FAIL', ['the partition list contains no USB disk']
        return 'FAIL', ['the UAS-only disk appeared in Setup']
    if not (has_disk and steps.get('highlight-moved', {}).get('ok')):
        return 'FAIL', ['the partition list lacks a USB disk or USB keyboard movement']
    if case == 'bot':
        # Port 4, BOT=1, forced by policy=4, alternate 0 (rdcu_hcd_pdo.c).
        # UAS-only can legally report UAS transport with a different reason.
        transports = re.findall(r'storage transport, port/transport/why/alternate=(0004[0-9A-Fa-f]{4})\b', output)
        if ('00041400' not in transports or any(v[4] == '2' for v in transports)
                or re.search(r'\bProt_62\b', output, re.I)):
            return 'FAIL', ['missing forced BOT selection or UAS transport observed']
    return 'PASS', ['Setup listed the USB disk with the required driver and model evidence']


def read_output(folder, name):
    try:
        with open(os.path.join(folder, name), encoding='ascii', errors='replace') as f:
            return f.read()
    except FileNotFoundError:
        return ''


class Run(object):
    def __init__(self, a):
        self.a = a
        self.p = PROFILES[a.guest]
        self.dir = os.path.join(os.path.abspath(a.work), '%s-%s' % (a.guest, a.mode))
        self.qemu = a.qemu
        self.qimg = os.path.join(os.path.dirname(a.qemu), 'qemu-img' + ('.exe' if os.name == 'nt' else ''))
        if not os.path.exists(self.qimg):
            self.qimg = 'qemu-img'
        self.port = a.port
        self.n = 0
        self.result = dict(guest=a.guest, mode=a.mode, steps=[], verdict='NOT READ')
        self.log = None

    def note(self, s):
        line = time.strftime('%H:%M:%S ') + s
        print(line)
        sys.stdout.flush()
        self.log.write(line + '\n')
        self.log.flush()

    def step(self, what, **kw):
        kw['what'] = what
        self.result['steps'].append(kw)
        self.note('STEP %s %s' % (what, json.dumps({k: v for k, v in kw.items() if k != 'what'})))

    # -- set-up of the run folder
    def prepare(self):
        a = self.a
        self.choices = []
        oem = os.path.join(a.oem_from, 'txtsetup.oem') if a.oem_from else None
        if oem and os.path.exists(oem):
            with open(oem, 'r', errors='replace') as f:
                self.choices = oem_choices(f.read())
        self.want = resolve_choice(self.choices, a.choice)
        if os.path.exists(self.dir):
            raise SystemExit('%s exists: give a new --work' % self.dir)
        os.makedirs(self.dir)
        self.log = open(os.path.join(self.dir, 'host.log'), 'a')
        self.disk = os.path.join(self.dir, 'disk.qcow2')
        if a.base:
            fmt = q.image_format(self.qimg, a.base)
            q.new_overlay(self.qimg, a.base, fmt, self.disk)
            self.note('disk: overlay over %s (%s)' % (os.path.basename(a.base), fmt))
        elif a.fat_blank:
            empty = os.path.join(self.dir, 'empty')
            os.makedirs(empty)
            q.make_fat_image(self.qimg, empty, self.disk)
            shutil.rmtree(empty)
            self.note('disk: FAT16, no system (vvfat, converted)')
        else:
            subprocess.run([self.qimg, 'create', '-f', 'qcow2', self.disk, '%dM' % a.blank],
                           check=True, capture_output=True)
            self.note('disk: empty, %d MB' % a.blank)
        self.token = 'RDCUF6-' + secrets.token_hex(8).upper()
        sdir = os.path.join(self.dir, 'stickfiles')
        os.makedirs(sdir)
        with open(os.path.join(sdir, TOKEN_FILE), 'w', newline='\r\n') as f:
            f.write(self.token + '\n')
        self.stick = os.path.join(self.dir, 'stick.qcow2')
        q.make_fat_image(self.qimg, sdir, self.stick)
        self.floppy = os.path.join(self.dir, 'f6.img')
        shutil.copyfile(a.floppy, self.floppy)
        self.result.update(floppy_sha256=q.sha256_file(self.floppy), cd=os.path.basename(a.cd),
                           cd_sha256=q.sha256_file(a.cd) if a.hash_cd else 'not computed',
                           qemu=q.qemu_version(self.qemu), base=os.path.basename(a.base) if a.base else None)
        self.note('stick: %s holding %s' % (os.path.basename(self.stick), TOKEN_FILE))

    def args(self):
        p = self.p
        a = self.a
        case = getattr(a, 'g3', None)
        xhci = 'qemu-xhci,id=xhci,p2=4,p3=%d' % (0 if case in ('pr', 'pr-control') else 4)
        if getattr(a, 'xhci_opts', ''):
            xhci += ',' + a.xhci_opts
        stick = getattr(a, 'stick_dev', 'usb-storage,drive=stick')
        driver, _, props = stick.partition(',')
        if driver == 'usb-uas':
            if props not in ('', 'drive=stick'):
                raise ValueError('use usb-uas or usb-uas,drive=stick')
            devices = ['-device', 'usb-uas,bus=xhci.0,port=4,id=ustick',
                       '-device', 'scsi-hd,bus=ustick.0,scsi-id=0,lun=0,drive=stick']
        else:
            devices = ['-device', driver + ',bus=xhci.0,port=4,id=ustick,' + (props or 'drive=stick')]
        evidence = []
        if case:
            evidence = ['-serial', 'file:' + os.path.join(self.dir, 'serial.log')]
        if case in ('pr', 'pr-control'):
            evidence += ['-trace', 'usb_x98_pr', '-trace', 'usb_xhci_port_write',
                         '-D', os.path.join(self.dir, 'trace.log')]
        return p['hw'] + [
            '-display', 'none', '-vga', 'none', '-device', '%s,id=%s' % (p['vga'], DISPLAY),
            '-rtc', 'base=localtime', '-net', 'none', '-no-reboot',
            '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.port,
            '-drive', 'file=%s,format=qcow2,if=ide,index=0' % self.disk,
            '-drive', 'file=%s,media=cdrom,if=ide,index=2,readonly=on' % os.path.abspath(self.a.cd),
            '-drive', 'file=%s,format=raw,if=floppy,index=0' % self.floppy,
            '-device', xhci,
            '-device', 'usb-kbd,bus=xhci.0,port=1,display=%s,id=ukbd' % DISPLAY,
            '-drive', 'file=%s,format=qcow2,if=none,id=stick' % self.stick,
            '-chardev', 'file,id=dbg,path=%s' % os.path.join(self.dir, 'e9.log'),
            '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
            '-boot', 'order=dc',
        ] + devices + evidence

    # -- keys
    def usb(self, keys, gap=0.25):
        """Keys, each a QEMU qcode chord as 'shift-a', to the USB keyboard."""
        for k in keys:
            codes = k.split('-') if len(k) > 1 and '-' in k else [k]
            self.g.cmd('input-send-event', device=DISPLAY, events=q._events(codes, True))
            time.sleep(0.08)
            self.g.cmd('input-send-event', device=DISPLAY, events=q._events(list(reversed(codes)), False))
            time.sleep(gap)

    def usb_text(self, text):
        keys = []
        for c in text:
            if c == '\n':
                keys.append('ret')
            elif c == ' ':
                keys.append('spc')
            else:
                keys.append('-'.join(q.char_qcodes(c, 'qwerty')))
        self.usb(keys, gap=0.2)

    def rc_exit(self):
        """EXIT at the Recovery Console's prompt. The guest restarts at
        EXIT, which ends QEMU (-no-reboot), possibly before the last key's
        release is sent: False when QEMU went, else True."""
        try:
            self.usb_text('exit\n')
        except (OSError, RuntimeError) as e:
            self.note('QEMU ended while EXIT was typed: %s' % e)
            return False
        return True

    def ps2(self, key):
        self.g.hmp('sendkey %s' % key)
        time.sleep(0.3)

    # -- screen
    def read(self):
        f = os.path.join(self.dir, 'vram.bin')
        self.g.cmd('pmemsave', val=0xB8000, size=80 * 50 * 2, filename=os.path.abspath(f))
        time.sleep(0.2)
        with open(f, 'rb') as fh:
            return text_cells(fh.read())

    def keep(self, rows):
        self.n += 1
        name = os.path.join(self.dir, 'txt-%03d' % self.n)
        with open(name + '.txt', 'w') as f:
            f.write('\n'.join(rows) + '\n')
        try:
            self.g.shot(name + '.png')
        except RuntimeError:
            pass
        head = [r.strip() for r in rows if r.strip()][:3]
        self.note('screen %03d: %s' % (self.n, ' | '.join(head)))

    # -- the run
    def go(self):
        self.prepare()
        self.proc = q.start_qemu(self.qemu, self.args(), self.dir, 'run', self.port)
        self.note('QEMU started, pid %d' % self.proc.pid)
        try:
            self.g = ntvm.Qmp(self.port, timeout=60)
            code = self.loop()
        finally:
            case = getattr(self.a, 'g3', None)
            if case in ('pr-control', 'uas-control'):
                try:
                    self.result['control_qtree'] = self.g.hmp('info qtree')
                except (AttributeError, OSError, RuntimeError) as exc:
                    self.note('control attachment unavailable: %s' % exc)
            if getattr(self.a, 'xhci_opts', '') or case:
                counters = self.result['pr_counters'] = {}
                for prop in PR_COUNTERS:
                    try:
                        counters[prop] = self.g.cmd('qom-get', path='/machine/peripheral/xhci',
                                                    property=prop)
                    except (AttributeError, OSError, RuntimeError) as exc:
                        self.note('%s unavailable: %s' % (prop, exc))
            try:
                self.g.close()
            except Exception:
                pass
            q.stop_qemu(self.proc, self.port)
            e9 = os.path.join(self.dir, 'e9.log')
            if os.path.exists(e9):
                with open(e9, 'rb') as f:
                    lines = f.read().decode('ascii', 'replace').splitlines()
                bad = e9_flagged(lines)
                self.result['e9_lines'] = len(lines)
                self.result['e9_flagged_count'] = len(bad)
                self.result['e9_flagged'] = bad[:50]
            if case:
                output = '\n'.join(read_output(self.dir, n) for n in ('e9.log', 'serial.log'))
                v, why = g3_judge(case, self.result, output, read_output(self.dir, 'trace.log'))
                self.result.update(setup_verdict=self.result['verdict'], verdict=v,
                                   g3=case, g3_detail=why)
                code = 0 if v in ('PASS', 'EXPECTED-FAIL') else 1
            with open(os.path.join(self.dir, 'result.json'), 'w') as f:
                json.dump(self.result, f, indent=1)
            self.note('VERDICT %s' % self.result['verdict'])
        return code

    # -- the list of partitions (--mode setup)
    SETTLE = 3

    def partitions(self, cells, rows):
        """The list of partitions: its disk lines, then Down through the USB
        keyboard and the highlight read to have moved down the same list
        (highlight_moved). The verdict is set only when both are known: PASS
        when a disk not on atapi is listed and the highlight moved, else
        FAIL; a failure on the way (QEMU gone, the screen not read) leaves
        it as it was, NOT READ."""
        disks = partition_disks(rows)
        self.step('partitions', disks=disks,
                  lines=[r.strip() for r in rows if r.strip()][:30])
        other = [d for d in disks if 'atapi' not in d.lower()]
        self.result['usb_disks'] = other
        self.usb(['down'])
        time.sleep(self.SETTLE)
        after_cells = self.read()
        self.keep(rows_text(after_cells))
        ok, b, af, why = highlight_moved(
            cells, after_cells, ['The following list shows the existing partitions'], partition_entry)
        self.step('highlight-moved', before=b, after=af, ok=ok, why=why, key='usb down',
                  before_row=rows[b[0]].strip() if len(b) == 1 else None,
                  after_row=rows_text(after_cells)[af[0]].strip() if len(af) == 1 else None)
        self.result['verdict'] = 'PASS' if other and ok else 'FAIL'
        return 0 if self.result['verdict'] == 'PASS' else 1

    def loop(self):
        a = self.a
        t0 = time.time()
        last = None
        same_since = time.time()
        f6_sent = False
        boot_key = 0
        moves = 0
        welcome = False
        rc_cmds = None
        seen = set()
        while time.time() - t0 < a.timeout:
            try:
                st = self.g.cmd('query-status')
            except (RuntimeError, OSError) as e:
                self.note('QEMU gone: %s' % e)
                break
            if st.get('status') not in ('running', 'paused'):
                self.note('guest status: %s' % st.get('status'))
                break
            try:
                cells = self.read()
            except (RuntimeError, OSError) as e:
                self.note('screen not read: %s' % e)
                break
            rows = rows_text(cells)
            text = '\n'.join(rows)
            if text != last:
                last = text
                same_since = time.time()
                self.keep(rows)
            stale = time.time() - same_since

            def once(tag):
                if tag in seen:
                    return False
                seen.add(tag)
                return True

            if has(rows, ['STOP:']) or has(rows, ['*** STOP']):
                self.step('stop-screen', rows=[r for r in rows if r.strip()][:12])
                self.result['verdict'] = 'FAIL'
                return 1
            # The CD's boot sector, where the disk holds a system.
            if has(rows, ['Press any key to boot from CD']) and boot_key < 3 and not f6_sent:
                boot_key += 1
                self.ps2('ret')
                self.step('boot-from-cd', key='ps2 ret')
                time.sleep(2)
                continue
            if not f6_sent and has(rows, ['Press F6 if you need to install a third party SCSI']):
                if a.f6_key == 'usb':
                    self.usb(['f6'])
                else:
                    self.ps2('f6')
                f6_sent = True
                self.step('f6', key=a.f6_key)
                continue
            if has(rows, ['Setup could not determine the type of one or more mass storage']) or \
                    (has(rows, ['To specify additional SCSI adapters', 'press S']) and
                     not has(rows, ['RDC USB'])):
                if once('S1') or stale > 20:
                    self.usb(['s'])
                    self.step('specify', key='usb s')
                    same_since = time.time()
                time.sleep(2)
                continue
            if has(rows, ['Manufacturer-supplied hardware support disk']) or \
                    (has(rows, ['Please insert the disk labeled']) and has(rows, ['into Drive A'])):
                if once('disk:' + text) or stale > 20:
                    self.usb(['ret'])
                    self.step('floppy', key='usb ret',
                              asked=[r.strip() for r in rows if 'labeled' in r or 'disk' in r.lower()][:4])
                    same_since = time.time()
                time.sleep(2)
                continue
            if has(rows, ['You have chosen to configure a SCSI Adapter']) or \
                    has(rows, ['Select the SCSI Adapter you want from the following list']):
                hl = selected_rows(cells)
                names = [d for _, d in self.choices] or ['RDC USB']
                where = choice_rows(rows, names)
                want = self.want
                listed = [rows[i].strip() for i in sorted(set(v for v in where.values() if v is not None))]
                if want is not None and where.get(want) is None:
                    self.step('choice-missing', listed=listed, wanted=want)
                    self.result['verdict'] = 'FAIL'
                    return 1
                if want is None or where[want] in hl:
                    if once('choose') or stale > 20:
                        self.usb(['ret'])
                        self.step('choice', listed=listed, highlighted=[rows[i].strip() for i in hl],
                                  wanted=want, key='usb ret')
                        same_since = time.time()
                else:
                    moves += 1
                    if moves > 2 * len(names) + 2:
                        self.step('choice-not-highlighted', listed=listed, wanted=want,
                                  highlighted=[rows[i].strip() for i in hl])
                        self.result['verdict'] = 'FAIL'
                        return 1
                    if not hl or where[want] > min(hl):
                        self.usb(['down'])
                    else:
                        self.usb(['up'])
                time.sleep(1.5)
                continue
            if has(rows, ['Setup will load support for the following mass storage device']):
                listed = [r.strip() for r in rows if 'RDC' in r]
                if listed and self.want is not None and not any(self.want in r for r in listed):
                    self.step('load-support-other', listed=listed, wanted=self.want)
                    self.result['verdict'] = 'FAIL'
                    return 1
                if listed and (once('load:' + text) or stale > 20):
                    self.usb(['ret'])
                    self.step('load-support', listed=listed, key='usb ret')
                    self.result['loaded'] = listed
                    same_since = time.time()
                time.sleep(2)
                continue
            # The welcome screen.
            if has(rows, ['Welcome to Setup']) and has(rows, ['press R']):
                if once('welcome') or stale > 30:
                    welcome = True
                    k = 'r' if a.mode == 'rc' else 'ret'
                    self.usb([k])
                    self.step('welcome', key='usb ' + k,
                              lines=[r.strip() for r in rows if 'press' in r.lower()][:6])
                    same_since = time.time()
                time.sleep(2)
                continue
            # Windows 2000's: "... by using the recovery console, press C."
            # and the key line "C=Console  R=Repair  F3=Quit".
            if has(rows, ['Repair Options']) and has(rows, ['C=Console']):
                if once('repair-options') or stale > 30:
                    self.usb(['c'])
                    self.step('repair-options', key='usb c')
                    same_since = time.time()
                time.sleep(2)
                continue
            if a.mode == 'setup':
                if has(rows, ['F8=I agree']):
                    if once('eula') or stale > 30:
                        self.usb(['f8'])
                        self.step('licence', key='usb f8')
                        same_since = time.time()
                    else:
                        self.usb(['pgdn'])
                    time.sleep(2)
                    continue
                if has(rows, ['ESC=Don\'t Repair']) or has(rows, ['To continue installing a fresh copy']):
                    if once('norepair') or stale > 30:
                        self.usb(['esc'])
                        self.step('no-repair', key='usb esc')
                        same_since = time.time()
                    time.sleep(2)
                    continue
                if has(rows, ['The following list shows the existing partitions']):
                    return self.partitions(cells, rows)
            else:
                tail = last_line(rows)
                if tail.endswith('(To cancel, press ENTER)?'):
                    if once('which:' + text) or stale > 30:
                        nums = re.findall(r'^\s*(\d+):\s*\S', text, re.M)
                        ans = (nums[0] if nums else '') + '\n'
                        self.usb_text(ans)
                        self.step('installation', listed=[r.strip() for r in rows if re.match(r'^\s*\d+:', r)],
                                  key='usb %r' % ans)
                        same_since = time.time()
                    time.sleep(2)
                    continue
                if tail.startswith('Type the Administrator password'):
                    tries = sum(1 for s in self.result['steps'] if s['what'] == 'password')
                    if tries >= 1 and has(rows, ['password is not valid']):
                        self.step('password-refused')
                        self.result['verdict'] = 'NOT READ'
                        return 1
                    if once('pw:' + text) or stale > 30:
                        self.usb(['ret'])
                        self.step('password', key='usb ret (empty)')
                        same_since = time.time()
                    time.sleep(2)
                    continue
                pr = prompt_line(rows)
                if pr is not None:
                    if rc_cmds is None:
                        self.step('prompt', prompt=pr)
                        rc_cmds = 'map'
                        self.usb_text('map\n')
                        same_since = time.time()
                        time.sleep(4)
                        continue
                    if rc_cmds == 'map':
                        drives = map_drives(rows)
                        self.step('map', drives=drives,
                                  lines=[r.strip() for r in rows if '\\Device' in r])
                        self.drives = [d for d, _ in drives]
                        self.typed = []
                        rc_cmds = 'type'
                    if rc_cmds == 'type':
                        if self.token in text:
                            letter = self.typed[-1] if self.typed else '?'
                            self.step('token-read', drive=letter)
                            self.result['verdict'] = 'PASS'
                            self.result['stick_drive'] = letter
                            rc_cmds = 'exit'
                            ok = self.rc_exit()
                            self.step('exit', key='usb exit')
                            if not ok:
                                break
                            time.sleep(10)
                            continue
                        rest = [d for d in self.drives if d not in self.typed]
                        if not rest:
                            self.step('token-not-read', tried=self.typed)
                            self.result['verdict'] = 'FAIL'
                            rc_cmds = 'exit'
                            if not self.rc_exit():
                                break
                            time.sleep(10)
                            continue
                        d = rest[0]
                        self.typed.append(d)
                        self.usb_text('type %s:\\%s\n' % (d, TOKEN_FILE))
                        self.step('type', drive=d, key='usb type')
                        same_since = time.time()
                        time.sleep(4)
                        continue
            if stale > a.stale:
                self.step('no-answer', rows=[r for r in rows if r.strip()][:25])
                if self.result['verdict'] == 'NOT READ':
                    self.result['verdict'] = 'FAIL'
                return 2
            time.sleep(1.5)
        if self.result['verdict'] == 'NOT READ' and not welcome:
            self.result['verdict'] = 'FAIL'
        return 0 if self.result['verdict'] == 'PASS' else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--guest', required=True, choices=sorted(PROFILES))
    ap.add_argument('--mode', required=True, choices=['rc', 'setup'])
    ap.add_argument('--cd', required=True, help='the install CD, only read')
    ap.add_argument('--floppy', required=True, help='the F6 floppy image (copied into the run folder)')
    ap.add_argument('--oem-from', help='the package folder whose txtsetup.oem names the choices')
    ap.add_argument('--choice', help='the txtsetup.oem option to take, as RDCUXW2K')
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument('--base', help='an installed system image, only read (an overlay is made)')
    g.add_argument('--blank', type=int, help='an empty disk of this many MB')
    g.add_argument('--fat-blank', action='store_true', help='a FAT16 disk with no system')
    ap.add_argument('--work', required=True)
    ap.add_argument('--f6-key', default='usb', choices=['usb', 'ps2'])
    ap.add_argument('--qemu', default=os.environ.get('RDCU_QEMU64', 'qemu-system-x86_64'))
    ap.add_argument('--port', type=int, default=48760)
    ap.add_argument('--timeout', type=int, default=5400)
    ap.add_argument('--stale', type=int, default=900, help='seconds of one unanswered screen before giving up')
    ap.add_argument('--hash-cd', action='store_true', help='record the CD image SHA-256')
    ap.add_argument('--xhci-opts', default='', help='extra comma-separated qemu-xhci properties')
    ap.add_argument('--stick-dev', default='usb-storage,drive=stick',
                    help='USB stick model and properties, or usb-uas with a SCSI disk')
    ap.add_argument('--g3', choices=sorted(G3_STICKS), help='judge a G3 Setup reading')
    a = ap.parse_args()
    if a.g3:
        if (a.guest, a.mode) != ('xp64', 'setup'):
            ap.error('--g3 needs --guest xp64 --mode setup')
        if a.stick_dev.partition(',')[0] != G3_STICKS[a.g3]:
            ap.error('--g3 %s needs --stick-dev %s' % (a.g3, G3_STICKS[a.g3]))
        if a.g3 in ('pr', 'pr-control'):
            ms = 70 if a.g3 == 'pr' else 1500
            if set(a.xhci_opts.split(',')) != {'x-pr-hold-ms=%d' % ms, 'x-pr-at-handoff=0x08'}:
                ap.error('--g3 %s needs --xhci-opts x-pr-hold-ms=%d,x-pr-at-handoff=0x08' % (a.g3, ms))
    if shutil.which(a.qemu):
        a.qemu = shutil.which(a.qemu)
    return Run(a).go()


if __name__ == '__main__':
    sys.exit(main())
