"""Host self-test of the command-line leg (README.md): cl_check.py's
readers fed text in the forms the USB Tree and the script installer print
(src/tree/rdcu_tr_core.c tr_devices_entry and tr_devices_end, tr_wrap;
src/installer/rdcu_inst_core.c inst_settings_list), its verdicts on a
whole made-up run, on one with the earlier refusal and on one with files
missing; run_cmdline.py's check on a made-up work folder; and
guest\\CLEG.CMD's labels, the files it writes and the medium files it
names. No QEMU, no guest. Python 3, standard library only.

  python selftest.py

Exit 0 when every check passes, 1 otherwise; each check is printed.
"""

import argparse
import json
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cl_check as c       # noqa: E402

RESULTS = []


def check(name, got, want):
    ok = got == want
    RESULTS.append(ok)
    print('%s %s%s' % ('PASS' if ok else 'FAIL', name, '' if ok else ': got %r, want %r' % (got, want)))


STICK_ID = r'USB\VID_46F4&PID_0001\E0STICK0001'
KBD_ID = r'USB\VID_0627&PID_0001\42'
LONG_ID = 'USB\\VID_1234&PID_5678\\' + 'A' * 90


def crlf(t):
    return t.replace('\n', '\r\n').encode('latin-1')


# As tr_devices_entry writes the entries and tr_devices_fit wraps them: a
# reason longer than 79 columns broken at a space, its rest from the left
# margin; an id line whole however long.
DEV1 = crlf('\n'.join([
    'USB devices',
    '  QEMU USB HARDDRIVE (E:)',
    '    id=' + STICK_ID,
    '    can be stopped now',
    '  USB Human Interface Device',
    '    id=' + KBD_ID,
    '    not now: Windows does not offer to stop a keyboard or mouse, which would',
    'leave you without it',
    '',
    'Thunderbolt and USB4 devices',
    '  Dock',
    '    id=' + LONG_ID,
    '    can be stopped now',
    '',
    c.END_STOP,
    '']))

DEV_EMPTY = crlf(c.INCOMPLETE + ', so the list may be incomplete.\n\nNo device to stop.\n')

SHOW_ALL = '\n'.join([
    'RdcUsbLogVerbosity: how much the driver logs.',
    '  Allowed: 0 off; 1 counters only; 2 normal; 3 with port status; 4 with',
    '    memory addresses.',
    '  Machine-wide: not set.',
    'RdcUsbLogDebugView: also send the driver\'s log to a debugger or DebugView.',
    '  Allowed: 0 no; 1 yes.',
    '  Machine-wide: 0.',
    'RdcUsbPollActiveMs: shortest polling ms interval with pending transfers. No',
    '  more than RdcUsbPollIdleMs.',
    '  Allowed: 1 to 5000.',
    '  Machine-wide: not set.',
    ''])
SHOW_FIND = '\n'.join(SHOW_ALL.split('\n')[4:7]) + '\n'
SHOW_ONE = SHOW_FIND.replace('Machine-wide: 0.', 'Machine-wide: 1.')


def whole_run(refusal=c.REFUSAL_0036):
    files = {
        'STK0.TXT': crlf(STICK_ID + '\n'),
        'DEV1.TXT': DEV1,
        'DEVX.TXT': crlf('/devices, /eject, /restart, /setlevel, /set, /report, /acpi and /selftest are each\n'
                         'used alone.\n'),
        'EJX.TXT': crlf('No USB device, and no device behind a Thunderbolt port, has the instance ID\n'
                        'USB\\VID_FFFF&PID_FFFF\\E0NONE.\n'),
        'DID.TXT': crlf(STICK_ID + '\n'),
        'DEV2.TXT': crlf('USB devices\n  USB Human Interface Device\n    id=%s\n    not now: a keyboard\n\n%s\n'
                         % (KBD_ID, c.END_STOP)),
        'SHOW1.TXT': crlf(SHOW_ALL),
        'SHOW2.TXT': crlf(SHOW_FIND),
        'SHOW3.TXT': crlf('No setting matches "%s".\n' % c.NO_MATCH),
        'LIST1.TXT': crlf('RdcUsbLogDebugView: set to 1 by /set.\n\n/list: nothing was changed.\n'),
        'BAD.TXT': crlf('rdcuscr: /set: not an allowed value: RdcUsbLogDebugView=5\n\nUsage: RDCUSCR.EXE\n'),
        'UNK.TXT': crlf('rdcuscr: /set: not a value this tool sets: RdcUsbNoSuchValue=1\n'),
        'SET1.TXT': crlf('Keep (same version)\nRdcUsbLogDebugView set to 1 for all controllers.\n'
                         '  It takes effect when the driver next starts (restart Windows, or disable\n'
                         '  and enable the device).\nDone. Please restart Windows now.\n'),
        'SHOW4.TXT': crlf(SHOW_ONE),
        'SET0.TXT': crlf('RdcUsbLogDebugView changed from 1 to 0 for all controllers.\n'),
        # printf wraps nothing: the refusal is one line.
        'SDEV.TXT': crlf(refusal + '\n'),
        'SEJ.TXT': crlf(refusal + '\n'),
    }
    lines = ['E0 EXIT %s %s' % (k, v) for k, v in (
        ('s-show', 0), ('s-find', 0), ('s-none', 0), ('s-list', 0), ('s-bad', 1), ('s-unk', 1), ('s-set', 3),
        ('s-show1', 0), ('s-back', 3), ('s-dev', 1), ('s-ej', 1), ('t-dev1', 0), ('t-devx', 1), ('t-ejx', 1),
        ('t-devbox', 0), ('t-eject', 0), ('t-dev2', 0))]
    lines += ['E0 VALUE s0 RdcUsbLogDebugView absent', 'E0 VALUE s1 RdcUsbLogDebugView absent',
              'E0 VALUE s2 RdcUsbLogDebugView 1', 'E0 VALUE s3 RdcUsbLogDebugView 0',
              'E0 CHECK eject-gone PASS no drive with TESTDATA.BIN after 5 s',
              'E0 CHECK stick-back-write PASS E:\\RAND3.BIN', 'E0 CHECK stick-back-read PASS', 'E0 END']
    return files, lines


def readers():
    d = c.devices_list(DEV1)
    check('devices headings', d['headings'], [c.HEAD_USB, c.HEAD_TB])
    check('devices entries', [(e['group'], e['id'], e['stop']) for e in d['entries']],
          [('usb', STICK_ID, True), ('usb', KBD_ID, False), ('tb', LONG_ID, True)])
    check('devices reason joined', d['entries'][1]['why'],
          'Windows does not offer to stop a keyboard or mouse, which would leave you without it')
    check('devices end', d['end'], 'stop')
    check('devices id line kept whole, no other wide line', d['wide'], [])
    check('devices CR LF', d['crlf'], True)
    check('devices nothing stray', d['stray'], [])
    check('devices stick found', c.find_entry(d, c.STICK_HW)['label'], 'QEMU USB HARDDRIVE (E:)')
    e = c.devices_list(DEV_EMPTY)
    check('devices empty', (e['entries'], e['end'], e['incomplete']), ([], 'none', True))
    check('devices LF only', c.devices_list(b'USB devices\n')['crlf'], False)
    w = c.devices_list(crlf('USB devices\n  ' + 'x' * 80 + '\n'))
    check('devices wide line', len(w['wide']), 1)
    check('devices end line fits 79', len(c.END_STOP) <= c.WIDTH, True)
    s = c.settings_show(SHOW_ALL)
    check('show count', len(s['entries']), 3)
    check('show wrapped allowed', s['entries'][0]['allowed'],
          '0 off; 1 counters only; 2 normal; 3 with port status; 4 with memory addresses')
    check('show wrapped meaning', s['entries'][2]['meaning'],
          'shortest polling ms interval with pending transfers. No more than RdcUsbPollIdleMs')
    check('show value', c.show_value(SHOW_ALL, c.VALUE),
          {'name': c.VALUE, 'meaning': c.VALUE_MEANING, 'allowed': '0 no; 1 yes', 'mw': '0'})
    check('show no match', c.settings_show('No setting matches "x".\n'), {'entries': [], 'nomatch':
                                                                            'No setting matches "x".'})
    check('exits last wins', c.exits(['E0 EXIT a 1', 'E0 EXIT a 2']), {'a': '2'})
    check('values', c.values(['E0 VALUE s0 RdcUsbLogDebugView absent']), {'s0': 'absent'})
    check('has across a wrap', c.has('a b\r\n  c', 'a b c'), True)


def verdicts():
    files, lines = whole_run()
    v = c.verdicts(files, lines)
    check('whole run: items', len(v), 18)
    check('whole run: every item PASS', [x[0] for x in v if x[2] != 'PASS'], [])
    files, lines = whole_run(c.REFUSAL_OLD)
    v = dict((x[0], x) for x in c.verdicts(files, lines))
    check('earlier refusal: FAIL', (v['s-dev'][2], v['s-ej'][2]), ('FAIL', 'FAIL'))
    check('earlier refusal: said', 'before design record 0036' in v['s-dev'][3], True)
    files, lines = whole_run()
    del files['DEV1.TXT']
    lines = [l for l in lines if not l.startswith('E0 EXIT s-set')]
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('missing: not read', (v['t-dev1'], v['s-set']), ('NOT READ', 'NOT READ'))
    files, lines = whole_run()
    lines = [l.replace('E0 VALUE s1 RdcUsbLogDebugView absent', 'E0 VALUE s1 RdcUsbLogDebugView 1')
             for l in lines]
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('list that wrote: FAIL', v['s-list'], 'FAIL')
    files, lines = whole_run()
    files['DEV2.TXT'] = DEV1
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('stick still offered after the eject: FAIL', v['t-dev2'], 'FAIL')
    files, lines = whole_run()
    files['STK0.TXT'] = crlf('USB\\VID_46F4&PID_0001\\OTHER\n')
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('id not as E0CM: FAIL', v['t-dev1'], 'FAIL')
    files, lines = whole_run()
    files['DEV2.TXT'] = b''
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('empty list after the eject: FAIL', v['t-dev2'], 'FAIL')
    files['DEV2.TXT'] = crlf('USB devices\n  QEMU USB HARDDRIVE\n    id=%s\n\n%s\n' % (STICK_ID, c.END_STOP))
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('stick entry without its status after the eject: FAIL', v['t-dev2'], 'FAIL')
    files['DEV2.TXT'] = crlf('No device to stop.\n')
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('no device left after the eject: PASS', v['t-dev2'], 'PASS')
    files['DEV2.TXT'] = DEV_EMPTY
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('incomplete empty list after the eject: NOT READ', v['t-dev2'], 'NOT READ')
    files['DEV2.TXT'] = crlf('USB devices\n  USB Human Interface Device\n    id=%s\n    not now: a keyboard\n\n'
                             '%s, so the list may be incomplete.\n\n%s\n' % (KBD_ID, c.INCOMPLETE, c.END_STOP))
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('incomplete list without the stick after the eject: NOT READ', v['t-dev2'], 'NOT READ')
    files, lines = whole_run()
    files['DEV2.TXT'] += crlf('USB devices\n')
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('a heading after the end: FAIL', v['t-dev2'], 'FAIL')
    files, lines = whole_run()
    files['DEV2.TXT'] = files['DEV2.TXT'].replace(b'    not now: a keyboard', b'    can be stopped now CORRUPT')
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('a status line not exactly the Tree\'s: FAIL', v['t-dev2'], 'FAIL')
    files, lines = whole_run()
    files['DEV2.TXT'] = files['DEV2.TXT'][:-2]
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('no CR LF after the last line: FAIL', v['t-dev2'], 'FAIL')
    check('a lone CR: not CR LF', c.devices_list(b'USB devices\r\r\n')['crlf'], False)
    for gone in ('s0', 's1'):
        files, lines = whole_run()
        lines = [l for l in lines if not l.startswith('E0 VALUE %s ' % gone)]
        v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
        check('list with the value %s not read: NOT READ' % gone, v['s-list'], 'NOT READ')
    files, lines = whole_run()
    del files['STK0.TXT']
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('E0CM id missing: NOT READ', v['t-dev1'], 'NOT READ')
    files['STK0.TXT'] = b'\r\n'
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('E0CM id empty: NOT READ', v['t-dev1'], 'NOT READ')
    files, lines = whole_run()
    lines = [l for l in lines if not l.startswith('E0 CHECK eject-gone')]
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('eject with the drive not read: FAIL', v['t-eject'], 'FAIL')
    files, lines = whole_run()
    files['DEV1.TXT'] = DEV1.replace(b'\r\n', b'\n')
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines))
    check('LF list: FAIL', v['t-dev1'], 'FAIL')
    v = dict((x[0], x[2]) for x in c.verdicts(files, lines, ['DEV1.TXT']))
    check('LF list from COM1: line ends not read', v['t-dev1'], 'PASS')


def folder():
    import run_cmdline as r
    files, lines = whole_run()
    t = tempfile.mkdtemp(prefix='clself')
    try:
        os.makedirs(os.path.join(t, 'files'))
        os.makedirs(os.path.join(t, 'logs'))
        for n, b in files.items():
            if n != 'SET0.TXT':
                with open(os.path.join(t, 'files', n), 'wb') as f:
                    f.write(b)
        # SET0.TXT as the guest's LOG-BEGIN block left it (run_e0.Reading.logs).
        with open(os.path.join(t, 'logs', 'set0.txt'), 'wb') as f:
            f.write(files['SET0.TXT'].replace(b'\r\n', b'\n'))
        with open(os.path.join(t, 'result.json'), 'w') as f:
            json.dump({'lines': lines}, f)
        a = argparse.Namespace(dir=t, qemu='')
        rc = r.check(a)
        check('check exit', rc, 0)
        j = json.load(open(os.path.join(t, 'check.json')))
        check('check.json items', len(j['items']), 18)
        check('check.json from COM1', j['from_log'], ['SET0.TXT'])
        check('check.txt written', open(os.path.join(t, 'check.txt')).read().count('PASS') >= 18, True)
        check('FILES are the verdicts\' files',
              sorted(set(r.FILES)), sorted(set(n for n in files if n != 'DID.TXT')))
        check('profiles served', r.GUESTS, ['2000', 'xp', 'vista', '7'])
    finally:
        shutil.rmtree(t, ignore_errors=True)


def guest():
    import run_cmdline as r
    check('eject confirmation uses Enter', object.__new__(r.Cmdline).restart_keys(), ['ret'])
    p = os.path.join(HERE, 'guest', 'CLEG.CMD')
    t = open(p, encoding='latin-1').read()
    defined = set(m.lower() for m in re.findall(r'^:(\w+)', t, re.M))
    used = set(m.lower() for m in re.findall(r'\b(?:goto|call)\s+:?(\w+)', t, re.I)) - {'eof'}
    check('CLEG.CMD labels used are defined', sorted(used - defined), [])
    written = sorted(set(re.findall(r'>%XL%\\W\\(\w+\.TXT)', t)))
    check('CLEG.CMD writes the runner\'s files', written, sorted(r.FILES))
    sent = sorted(set(re.findall(r'call :send (\w+) %XL%\\W\\(\w+)\.TXT', t)))
    check('CLEG.CMD sends each under its own name', [x for x in sent if x[0] != x[1].lower()], [])
    check('CLEG.CMD sends every file', sorted(x[1] + '.TXT' for x in sent), sorted(r.FILES))
    exits = set(re.findall(r'E0 EXIT (\S+) %ERRORLEVEL%', t)) | set(re.findall(r'call :tree (\S+) ', t))
    want = set(k for k in c.exits(whole_run()[1]))
    check('CLEG.CMD gives every exit code the verdicts read', sorted(want - exits), [])
    named = set(re.findall(r'%XC%:\\(\w+\.(?:VBS|EXE))', t))
    have = set(os.listdir(os.path.join(HERE, 'guest'))) | set(os.listdir(os.path.join(HERE, '..', 'tree', 'guest'))) \
        | set(os.listdir(os.path.join(HERE, '..', 'guest'))) | {'E0CM.EXE'}
    check('CLEG.CMD names medium files that exist', sorted(named - have), [])
    check('CLEG.CMD sets the value cl_check reads', 'set "XV=%s"' % c.VALUE in t, True)
    check('CLEG.CMD searches as cl_check reads', ('/set /show %s ' % c.SEARCH in t,
                                                   '/set /show %s ' % c.NO_MATCH in t), (True, True))
    for n in os.listdir(os.path.join(HERE, 'guest')):
        b = open(os.path.join(HERE, 'guest', n), 'rb').read()
        check('%s 8.3 name' % n, bool(re.match(r'^[A-Z0-9]{1,8}\.[A-Z]{3}$', n)), True)
        check('%s ASCII' % n, all(x < 0x80 for x in b), True)


def main():
    argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter).parse_args()
    readers()
    verdicts()
    folder()
    guest()
    n = len(RESULTS)
    bad = RESULTS.count(False)
    print('%d checks, %d failed' % (n, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
