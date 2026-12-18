"""Host checks of run_f6.py's screen readers, on reconstructed screens; no guest.

  python selftest.py

Exits 0 when every check passes. Each check is one line: PASS or FAIL and
what it holds.
"""
import os
import sys
from types import SimpleNamespace

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_f6 as r  # noqa: E402

RESULTS = []


def check(name, ok):
    RESULTS.append(ok)
    print('%s %s' % ('PASS' if ok else 'FAIL', name))


def screen(lines, attr=0x1F, hl=None, hl_attr=0x71):
    """VGA text memory for these lines: attribute attr, the rows in hl with
    hl_attr over their text."""
    raw = bytearray()
    hl = hl or []
    for i in range(50):
        t = lines[i] if i < len(lines) else ''
        t = t.ljust(80)[:80]
        for c in t:
            raw.append(ord(c))
            raw.append(hl_attr if i in hl and c != ' ' else attr)
    return bytes(raw)


def main():
    # text_cells and rows_text
    cells = r.text_cells(screen(['Windows Setup', '', '  Welcome to Setup.']))
    rows = r.rows_text(cells)
    check('text_cells: 50 rows', len(rows) == 50)
    check('rows_text: row 0 read', rows[0] == 'Windows Setup')
    check('rows_text: trailing blanks dropped', rows[2] == '  Welcome to Setup.')
    raw = bytearray(screen(['A\x01B']))
    check('text_cells: a byte below 32 read as a blank', r.rows_text(r.text_cells(bytes(raw)))[0] == 'A B')
    raw[2] = 0xC4
    check('text_cells: a byte above 126 read as a blank', r.rows_text(r.text_cells(bytes(raw)))[0] == 'A B')

    # has
    check('has: words over two lines', r.has(['Press F6 if you need', 'to install'], ['need to install']))
    check('has: a missing word', not r.has(['Welcome to Setup'], ['Welcome', 'press R']))

    # highlighted
    lines = ['Select the SCSI Adapter you want from the following list',
             '', '    RDC USB 3 Controller (2000/XP, USB keyboard/mouse, files from CD)',
             '    RDC USB 3 Controller (32-bit Windows 2000/XP)']
    hl = r.highlighted(r.text_cells(screen(lines, hl=[2])))
    check('highlighted: the bar on row 2 alone', hl == [2])
    hl = r.highlighted(r.text_cells(screen(lines, hl=[3])))
    check('highlighted: the bar on row 3 alone', hl == [3])
    check('highlighted: none on a plain screen', r.highlighted(r.text_cells(screen(lines))) == [])
    # A screen of 25 rows: the 25 rows past it zero bytes, as in a guest.
    raw = bytearray(screen(lines, hl=[2]))
    raw[25 * 160:] = bytes(25 * 160)
    hl = r.highlighted(r.text_cells(bytes(raw)))
    check('highlighted: rows past the 25th of zero bytes do not choose the attribute', hl == [2])
    # e9_flagged
    check('e9_flagged: a counter at zero in eight digits is not flagged',
          r.e9_flagged(['rdcuxhci: selects failed=00000000']) == [])
    check('e9_flagged: a counter above zero is flagged',
          r.e9_flagged(['rdcuxhci: selects failed=00000002']) == ['rdcuxhci: selects failed=00000002'])
    check('e9_flagged: a refusal with a code is flagged',
          len(r.e9_flagged(['strict: refused, completion code=0000000B'])) == 1)
    check('e9_flagged: a line naming none of the words is not flagged',
          r.e9_flagged(['rdcuxhci: port 4 enabled']) == [])
    check('e9_flagged: counts outside the counter trace are flagged, even at zero',
          len(r.e9_flagged(['check: 0 errors, 0 failures'])) == 1)
    check('e9_flagged: a count above zero beside a count at zero is flagged',
          len(r.e9_flagged(['check: 0 errors, 2 failures'])) == 1)
    check('e9_flagged: two counters on a line, one above zero, is flagged',
          len(r.e9_flagged(['rdcuxhci: failures=00000002 errors=00000000'])) == 1)
    check('e9_flagged: a refusal whose value is zero is flagged',
          len(r.e9_flagged(['strict: refused, completion code=00000000'])) == 1)
    check('e9_flagged: a refusal with no comma whose value is zero is flagged',
          len(r.e9_flagged(['strict: refused completion code=00000000'])) == 1)
    check('e9_flagged: a zero count beside another number is flagged',
          len(r.e9_flagged(['check: 0 errors, 2 dropped'])) == 1)
    check('e9_flagged: a zero count beside a status is flagged',
          len(r.e9_flagged(['check: 0 errors, status=0xC0000001'])) == 1)
    check('e9_flagged: the PORTSC diagnostic at zero, with the image prefix, is flagged',
          len(r.e9_flagged(['rdcuxhci: PORTSC: refused read of port=00000000'])) == 1)
    check('e9_flagged: a prefixed refusal at zero that is no counter is flagged',
          len(r.e9_flagged(['rdcuxhci: strict: refused completion code=00000000'])) == 1)
    check('e9_flagged: every counter of the list at zero is left out',
          r.e9_flagged(sorted(r.E9_ZERO_COUNTERS)) == [] and len(r.E9_ZERO_COUNTERS) == 20)
    check('e9_flagged: a counter at zero in fewer than eight digits is flagged',
          len(r.e9_flagged(['rdcuxhci: selects failed=0'])) == 1)

    # selected_rows and highlight_moved
    plist = ['Windows XP Professional Setup', '',
             'The following list shows the existing partitions and', '',
             '   8190 MB Disk 0 at Id 0 on bus 0 on atapi [MBR]', '',
             '           Unpartitioned space                 8189 MB', '',
             '   504 MB Disk on disk [MBR]', '',
             '       C:  Partition1 (QEMU VVFAT) [FAT]        504 MB (   503 MB free)', '',
             '  ENTER=Install  C=Create Partition  F3=Quit']
    pw = ['The following list shows the existing partitions']
    def pscreen(hl_rows):
        return r.text_cells(screen(plist, hl=hl_rows + [12]))
    check('selected_rows: the key line left out', r.selected_rows(pscreen([6])) == [6])
    ok, b, a, why = r.highlight_moved(pscreen([6]), pscreen([10]), pw, r.partition_entry)
    check('highlight_moved: row 6 to row 10 moved down', ok and b == [6] and a == [10])

    # Windows 2000 Setup, screens 014 and 015 of the F6 setup reading.
    w2k_before = [''] * 50
    for row, line in (
        (1, ' Windows 2000 Professional Setup'),
        (4, '   The following list shows the existing partitions and'),
        (5, '   unpartitioned space on this computer.'),
        (7, '   Use the UP and DOWN ARROW keys to select an item in the list.'),
        (9, '         To set up Windows 2000 on the selected item, press ENTER.'),
        (11, '         To create a partition in the unpartitioned space, press C.'),
        (13, '         To delete the selected partition, press D.'),
        (16, '   4095 MB Disk 0 at Id 0 on bus 0 on atapi'),
        (18, '           Unpartitioned space                 4095 MB'),
        (20, '   504 MB Disk on unknown adapter'),
        (22, '       C:  FAT (QEMU VVFAT)                     504 MB (   503 MB free)'),
        (32, '  ENTER=Install  C=Create Partition  F3=Quit'),
    ):
        w2k_before[row] = line
    w2k_after = list(w2k_before)
    w2k_after[32] = '  ENTER=Install  D=Delete Partition  F3=Quit'
    before_cells = r.text_cells(screen(w2k_before, hl=[18, 32]))
    after_cells = r.text_cells(screen(w2k_after, hl=[22, 32]))
    ok, b, a, why = r.highlight_moved(before_cells, after_cells, pw, r.partition_entry)
    check('highlight_moved: Windows 2000 changed the key line and moved down',
          ok and b == [18] and a == [22])
    w2k_after[20] = '   512 MB Disk on unknown adapter'
    after_cells = r.text_cells(screen(w2k_after, hl=[22, 32]))
    ok, b, a, why = r.highlight_moved(before_cells, after_cells, pw, r.partition_entry)
    check('highlight_moved: Windows 2000 also changed a disk line',
          not ok and why == 'the text of the screen changed after the key')

    ok, b, a, why = r.highlight_moved(pscreen([6]), pscreen([6]), pw, r.partition_entry)
    check('highlight_moved: the same row is not a move', not ok)
    ok, b, a, why = r.highlight_moved(pscreen([10]), pscreen([6]), pw, r.partition_entry)
    check('highlight_moved: a move up is not a move down', not ok)
    ok, b, a, why = r.highlight_moved(pscreen([6]), r.text_cells(screen([''])), pw, r.partition_entry)
    check('highlight_moved: a blank screen after the key is not a move', not ok)
    stop = r.text_cells(screen(['*** STOP: 0x0000007B (0xF789EA94,0xC0000034,0x00000000,0x00000000)',
                                 'The following list shows the existing partitions'], hl=[0]))
    ok, b, a, why = r.highlight_moved(pscreen([6]), stop, pw, r.partition_entry)
    check('highlight_moved: a STOP screen after the key is not a move', not ok and 'STOP' in why)
    ok, b, a, why = r.highlight_moved(pscreen([6]), pscreen([]), pw, r.partition_entry)
    check('highlight_moved: no selected row after the key is not a move', not ok)
    other = list(plist)
    other[8] = '   2048 MB Disk on disk [MBR]'
    ok, b, a, why = r.highlight_moved(pscreen([6]), r.text_cells(screen(other, hl=[10, 12])), pw,
                                      r.partition_entry)
    check('highlight_moved: the heading kept but the list changed is not a move', not ok)
    ok, b, a, why = r.highlight_moved(pscreen([4]), pscreen([6]), pw, r.partition_entry)
    check('highlight_moved: a disk line selected before is not a move', not ok)
    cap = list(plist)
    cap[6] = '   Available capacity is 8189 MB'
    cap[10] = '   Required capacity is 504 MB'
    ok, b, a, why = r.highlight_moved(r.text_cells(screen(cap, hl=[6, 12])),
                                      r.text_cells(screen(cap, hl=[10, 12])), pw, r.partition_entry)
    check('highlight_moved: other lines holding a size are not list entries', not ok)
    check('partition_entry: a line with a size that is no partition is not one',
          not r.partition_entry('Available capacity is 8189 MB'))

    # Run.partitions: the verdict set only once the move is read
    class Fake(object):
        SETTLE = 0
        def __init__(self, fail):
            self.result = dict(verdict='NOT READ', steps=[])
            self.fail = fail
        def step(self, what, **kw):
            self.result['steps'].append(what)
        def usb(self, keys):
            pass
        def keep(self, rows):
            pass
        def read(self):
            if self.fail:
                raise OSError('QEMU gone')
            return pscreen([10])
    f = Fake(True)
    try:
        r.Run.partitions(f, pscreen([6]), r.rows_text(pscreen([6])))
        raised = False
    except OSError:
        raised = True
    check('partitions: a read failing after Down leaves NOT READ', raised and f.result['verdict'] == 'NOT READ')
    f = Fake(False)
    code = r.Run.partitions(f, pscreen([6]), r.rows_text(pscreen([6])))
    check('partitions: the stick listed and the highlight moved is PASS', code == 0 and f.result['verdict'] == 'PASS')
    check('partition_entry: a partition and unpartitioned space, not a disk line',
          r.partition_entry(plist[6]) and r.partition_entry(plist[10]) and not r.partition_entry(plist[4]))
    short = ['x' * 70, 'ab']
    check('highlighted: fewer than ten cells is not a bar',
          r.highlighted(r.text_cells(screen(short, hl=[1]))) == [])

    # choice_rows and oem_choices
    oem = ('; comment\r\n[Disks]\r\nd1 = "RDC disk", \\rdcuxhci.sys, \\\r\n'
           '[Defaults]\r\nscsi = RDCUXW2K\r\n\r\n[scsi]\r\n'
           'RDCUXW2K = "RDC USB 3 Controller (2000/XP, USB keyboard/mouse, files from CD)"\r\n'
           'RDCUXHCI = "RDC USB 3 Controller (32-bit Windows 2000/XP)" ; the plain one\r\n'
           '[Files.scsi.RDCUXHCI]\r\ndriver = d1, rdcuxhci.sys, RDCUXHCI\r\n')
    ch = r.oem_choices(oem)
    check('oem_choices: two options in order', [i for i, _ in ch] == ['RDCUXW2K', 'RDCUXHCI'])
    check('oem_choices: a description read without its comment',
          dict(ch)['RDCUXHCI'] == 'RDC USB 3 Controller (32-bit Windows 2000/XP)')
    check('oem_choices: no other section read', len(ch) == 2)
    where = r.choice_rows(lines, [d for _, d in ch])
    check('choice_rows: each description found on its row',
          where[dict(ch)['RDCUXW2K']] == 2 and where[dict(ch)['RDCUXHCI']] == 3)
    check('choice_rows: a description not listed', r.choice_rows(lines, ['nothing'])['nothing'] is None)

    # resolve_choice
    check('resolve_choice: none given is None', r.resolve_choice(ch, None) is None)
    check('resolve_choice: an option of the file gives its description',
          r.resolve_choice(ch, 'RDCUXHCI') == 'RDC USB 3 Controller (32-bit Windows 2000/XP)')
    for name, chs, c in (('an option not in the file', ch, 'RDCUXNONE'), ('no file read', [], 'RDCUXHCI')):
        try:
            r.resolve_choice(chs, c)
            stopped = False
        except SystemExit:
            stopped = True
        check('resolve_choice: %s stops the run' % name, stopped)

    # prompt_line
    check('prompt_line: the prompt as the last line',
          r.prompt_line(['Microsoft Windows XP(TM) Recovery Console.', '', 'C:\\WINDOWS>']) == 'C:\\WINDOWS')
    check('prompt_line: a root prompt', r.prompt_line(['C:\\>']) == 'C:\\')
    check('prompt_line: not when output follows it',
          r.prompt_line(['C:\\WINDOWS>map', 'C: NTFS  8189MB  \\Device\\Harddisk0\\Partition1']) is None)
    check('prompt_line: not on a typed command', r.prompt_line(['C:\\WINDOWS>map']) is None)
    check('prompt_line: none on an empty screen', r.prompt_line(['', '']) is None)

    # last_line
    which = ['Microsoft Windows XP(TM) Recovery Console.', '', '1: C:\\WINDOWS', '',
             'Which Windows installation would you like to log onto',
             '(To cancel, press ENTER)? 1', 'Type the Administrator password: ', '', '']
    check('last_line: the last line written, blank lines after it left out',
          r.last_line(which) == 'Type the Administrator password:')
    check('last_line: the question is no longer last once answered',
          not r.last_line(which).endswith('(To cancel, press ENTER)?'))
    check('last_line: an empty screen', r.last_line(['', ' ']) == '')

    # map_drives
    m = ['C:\\WINDOWS>map',
         'C: NTFS      8189MB   \\Device\\Harddisk0\\Partition1',
         'D: FAT16      503MB   \\Device\\Harddisk1\\Partition1',
         'A:                    \\Device\\Floppy0',
         'E:                    \\Device\\CdRom0',
         '?:                    \\Device\\Harddisk0\\Partition0',
         'C:\\WINDOWS>']
    d = r.map_drives(m)
    check('map_drives: the two disks, not the floppy or the CD', [x for x, _ in d] == ['C', 'D'])
    check('map_drives: the command line is not a drive', all(not l.startswith('C:\\WINDOWS') for _, l in d))
    check('map_drives: none in other text', r.map_drives(['Type the Administrator password:']) == [])

    # partition_disks
    p = ['The following list shows the existing partitions and',
         '   8189 MB Disk 0 at Id 0 on bus 0 on atapi [MBR]',
         '      Unpartitioned space          8189 MB',
         '   503 MB Disk 0 at Id 0 on bus 0 on rdcuxhci [MBR]',
         '   256 MB Disk on unknown adapter']
    pd = r.partition_disks(p)
    check('partition_disks: three disk lines', len(pd) == 3)
    check('partition_disks: the space line is not a disk', all('Unpartitioned' not in x for x in pd))
    other = [x for x in pd if 'atapi' not in x.lower()]
    check('partition_disks: two disks not on atapi', len(other) == 2)

    # profiles: every one has a display device and a machine
    check('PROFILES: 2000, xp and xp64', sorted(r.PROFILES) == ['2000', 'xp', 'xp64'])
    check('PROFILES: each names a display and a machine',
          all(v['vga'] and '-machine' in v['hw'] for v in r.PROFILES.values()))

    good = dict(steps=[dict(what='partitions'), dict(what='highlight-moved', ok=True)],
                usb_disks=['disk on rdcuxhci'], pr_counters={'pr-held': 2, 'pr-handoff': 2})
    held = 'usb_x98_pr xhci port 4 handoff\n'
    completed = 'usb_x98_pr xhci port 4 complete\n'
    reset = 'usb_xhci_port_write port 4, off 0x0000, val 0x00000010\n'
    prwait = 'hcd: running reset waited out, prwait note=04000046\n'
    empty = dict(good, usb_disks=[])
    def control_tree(driver, port=4, bus='xhci.0', backing='stick'):
        return ('    bus: %s\n      type usb-bus\n      dev: %s, id "ustick"\n'
                '        addr 0.0, port %s, speed 480, name storage, attached\n'
                '        bus: ustick.0\n          type SCSI\n          dev: scsi-hd, id ""\n'
                '            lun = 0\n            drive = "%s"\n' % (bus, driver, port, backing))

    pr_ctl = dict(empty, control_qtree=control_tree('usb-storage'))
    uas_ctl = dict(empty, control_qtree=control_tree('usb-uas'))
    cases = [
        ('pr', empty, prwait, held + completed + reset, 'FAIL'),
        ('pr', dict(good, steps=good['steps'][:1]), prwait, held + completed + reset, 'FAIL'),
        ('pr-control', empty, prwait.replace('04000046', '048003E8'), held + completed, 'RIG'),
        ('pr-control', dict(pr_ctl, control_qtree=control_tree('usb-storage', port=3)),
         prwait.replace('04000046', '048003E8'), held + completed, 'RIG'),
        ('uas-control', empty, '', '', 'RIG'),
        ('uas-control', dict(uas_ctl, control_qtree=control_tree('usb-uas', bus='ehci.0')), '', '', 'RIG'),
        ('uas-control', dict(uas_ctl, control_qtree=control_tree('usb-uas', backing='other')), '', '', 'RIG'),
        ('uas-control', dict(uas_ctl, control_qtree=uas_ctl['control_qtree'].replace(', attached', '')), '', '', 'RIG'),
        ('pr', good, prwait, held + completed + reset, 'PASS'),
        ('pr', good, prwait, held + reset + completed, 'FAIL'),
        ('pr', good, prwait.replace('04000046', '03000046'), held + completed + reset, 'FAIL'),
        ('pr', good, prwait, held + completed + reset + held, 'FAIL'),
        ('pr-control', pr_ctl, prwait.replace('04000046', '048003E8'), held + completed, 'EXPECTED-FAIL'),
        ('pr-control', pr_ctl, prwait.replace('04000046', '048003E8'), held + reset + completed, 'FAIL'),
        ('bot', good, 'hcd: storage transport, port/transport/why/alternate=00041400', '', 'PASS'),
        ('bot', good, r'USB\Class_08&SubClass_06&Prot_62', '', 'FAIL'),
        ('uas-control', uas_ctl, '', '', 'EXPECTED-FAIL'),
        ('uas-control', dict(empty, steps=[dict(what='stop-screen')]), '', '', 'FAIL'),
    ]
    for i, (case, record, log, trace, want) in enumerate(cases):
        got, reasons = r.g3_judge(case, record, log, trace)
        check('G3 fixture %d %s %s' % (i, got, reasons), got == want)

    rig = r.Run(SimpleNamespace(work='work', guest='xp64', mode='setup', qemu='qemu',
                                port=49000, cd='xp64.iso', g3='pr',
                                xhci_opts='x-pr-hold-ms=70,x-pr-at-handoff=0x08'))
    rig.disk, rig.floppy, rig.stick = 'disk', 'floppy', 'stick'
    args = rig.args()
    check('G3 PR machine gives USB 2 connector 4 root port 4',
          'qemu-xhci,id=xhci,p2=4,p3=0,x-pr-hold-ms=70,x-pr-at-handoff=0x08' in args)
    rig.a.g3, rig.a.xhci_opts, rig.a.stick_dev = 'uas-control', '', 'usb-uas'
    args = rig.args()
    check('G3 UAS-only control has a backing SCSI disk',
          'usb-uas,bus=xhci.0,port=4,id=ustick' in args
          and 'scsi-hd,bus=ustick.0,scsi-id=0,lun=0,drive=stick' in args)

    failed = RESULTS.count(False)
    print('%d checks, %d failed' % (len(RESULTS), failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
