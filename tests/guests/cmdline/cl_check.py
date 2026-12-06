"""The reading of the command-line leg's files (README.md): the USB Tree's
device list (RDCUTR32 /devices), the script installer's settings listing
(RDCUSCR /set /show) and the other runs' texts, each held against what
design record 0036 and the installer's source say it prints.

Pure functions of text, so that selftest.py feeds them known input; no
QEMU, no guest. Python 3, standard library only. Imported by
run_cmdline.py.
"""

import re

# QEMU's usb-storage and usb-kbd (hw/usb/dev-storage.c, dev-hid.c): the
# vendor 46F4 with product 0001, and 0627 with 0001.
STICK_HW = 'VID_46F4&PID_0001'
KBD_HW = 'VID_0627&PID_0001'

# src/tree/rdcu_tr_core.c, tr_devices_entry and tr_devices_end (design
# record 0036, section 2).
HEAD_USB = 'USB devices'
HEAD_TB = 'Thunderbolt and USB4 devices'
CAN_STOP = 'can be stopped now'
NOT_NOW = 'not now: '
END_STOP = 'To stop one: RDCUTR32 /eject "id=<instance id>", with the id as listed.'
END_NONE = 'No device to stop.'
INCOMPLETE = 'Some device entries could not be read whole'
WIDTH = 79

# The value the leg sets and puts back (src/installer/rdcu_inst_core.c,
# instValues: RdcUsbLogDebugView, settable 0 and 1; its meaning).
VALUE = 'RdcUsbLogDebugView'
VALUE_MEANING = "also send the driver's log to a debugger or DebugView"
SEARCH = 'DebugView'
NO_MATCH = 'zzqxnomatch'

# The script installer's refusal (src/installer/rdcu_inst_una.c,
# inst_una_script_refusal): design record 0036's text, and the one before.
REFUSAL_0036 = ('rdcuscr: /devices and /eject are not the script installer\'s: use the USB Tree '
                '(RDCUTR32 /devices, then RDCUTR32 /eject "id=<instance id>"), or the console '
                'installer (INSTALL /console).')
REFUSAL_OLD = ('rdcuscr: /devices and /eject are not the script installer\'s: use the console '
               'installer (INSTALL /console).')


def flat(text):
    """Text with every run of white space made one space: the console's
    wrap (inst_wrap_feed) breaks a line at a space and indents the rest."""
    return ' '.join((text or '').split())


def has(text, phrase):
    return flat(phrase) in flat(text)


def exits(lines):
    """The exit code the guest gave for each step, "E0 EXIT <step> <code>"
    (the last one when a step was run twice)."""
    out = {}
    for l in lines:
        m = re.match(r'E0 EXIT (\S+) (\S+)', l)
        if m:
            out[m.group(1)] = m.group(2)
    return out


def checks(lines):
    """The guest's own checks, "E0 CHECK <name> PASS|FAIL <detail>"."""
    out = {}
    for l in lines:
        m = re.match(r'E0 CHECK (\S+) (PASS|FAIL)\s*(.*)', l)
        if m:
            out[m.group(1)] = (m.group(2), m.group(3).strip())
    return out


def values(lines):
    """The machine-wide value as CVAL.VBS read it at each point,
    "E0 VALUE <point> <name> <value or absent>"."""
    out = {}
    for l in lines:
        m = re.match(r'E0 VALUE (\S+) (\S+) (.*)', l)
        if m:
            out[m.group(1)] = m.group(3).strip()
    return out


# ------------------------------------------------------- RDCUTR32 /devices

def devices_list(raw):
    """RDCUTR32 /devices' text read back: its headings in order, its
    entries ({'group', 'label', 'id', 'why'}: why None when it can be
    stopped now), how it ends ('stop', 'none' or None), whether it says the
    list may be incomplete, the lines wider than 79 columns other than an
    id line, whether every line, the last included, ends in CR LF, and the
    lines not of the list (a line after its end among them). A label or a
    reason the wrap broke is joined with single spaces."""
    b = raw if isinstance(raw, bytes) else (raw or '').encode('latin-1')
    # Every line, the last included, ends in CR LF, and no CR or LF stands
    # alone.
    rest = b.replace(b'\r\n', b'')
    crlf = b.endswith(b'\r\n') and b'\r' not in rest and b'\n' not in rest
    text = b.decode('latin-1').replace('\r\n', '\n')
    res = {'headings': [], 'entries': [], 'end': None, 'incomplete': False, 'wide': [], 'crlf': crlf,
           'stray': []}
    if b'\0' in b:
        res['stray'].append('a NUL byte in the list')
    group = None
    cur = None
    part = None
    for line in text.split('\n'):
        if len(line) > WIDTH and not line.startswith('    id='):
            res['wide'].append(line)
        if line == '':
            cur = part = None
            continue
        if res['end'] is not None:
            # Nothing but blank lines after the end.
            res['stray'].append(line)
            continue
        if line in (HEAD_USB, HEAD_TB):
            res['headings'].append(line)
            group = 'usb' if line == HEAD_USB else 'tb'
            cur = part = None
            continue
        if line.startswith(END_STOP[:12]):
            res['end'] = 'stop' if flat(line) == flat(END_STOP) else 'stop?'
            cur = part = None
            continue
        if line == END_NONE:
            res['end'] = 'none'
            continue
        if line.startswith(INCOMPLETE):
            res['incomplete'] = True
            continue
        if line.startswith('    id=') and cur is not None and cur['id'] is None:
            cur['id'] = line[len('    id='):]
            part = 'id'
            continue
        if line == '    ' + CAN_STOP and cur is not None and cur['id'] is not None and cur['stop'] is None:
            cur['why'] = None
            cur['stop'] = True
            part = 'can'
            continue
        if line.startswith('    ' + NOT_NOW) and cur is not None and cur['id'] is not None and cur['stop'] is None:
            cur['why'] = line[len('    ' + NOT_NOW):].strip()
            cur['stop'] = False
            part = 'why'
            continue
        if line.startswith('  ') and not line.startswith('    ') and group is not None:
            cur = {'group': group, 'label': line.strip(), 'id': None, 'why': None, 'stop': None}
            res['entries'].append(cur)
            part = 'label'
            continue
        if not line.startswith(' ') and cur is not None and part in ('label', 'why'):
            # A line the wrap broke: the rest of the label or the reason,
            # from the left margin (tr_wrap indents no continuation).
            if part == 'label':
                cur['label'] += ' ' + line.strip()
            else:
                cur['why'] += ' ' + line.strip()
            continue
        res['stray'].append(line)
    return res


def list_faults(lst, ends, crlf_read=True):
    """What makes a read-back list not the Tree's: an end not among ends,
    a line wider than 79 columns but an id line, a line not of the list,
    an entry without its id or its can-be-stopped line, a reason left
    empty, and (crlf_read) a line not ending in CR LF."""
    why = []
    if lst['end'] not in ends:
        why.append('end %r' % lst['end'])
    if lst['wide']:
        why.append('%d lines wider than %d' % (len(lst['wide']), WIDTH))
    if crlf_read and not lst['crlf']:
        why.append('not CR LF')
    if lst['stray']:
        why.append('lines not of the list: %r' % lst['stray'][:3])
    bad = [x['label'] for x in lst['entries'] if not (x['id'] or '').strip() or x['stop'] is None or
           (x['stop'] is False and not x['why'])]
    if bad:
        why.append('entries not whole: %r' % bad[:3])
    return why


def find_entry(lst, hw):
    for e in lst['entries']:
        if e.get('id') and hw.upper() in e['id'].upper():
            return e
    return None


# ------------------------------------------------------- RDCUSCR /set /show

ENTRY_RE = re.compile(r'^([A-Za-z][A-Za-z0-9]*): ')


def settings_show(text):
    """RDCUSCR /set /show's listing read back (inst_settings_list): one
    entry per setting, {'name', 'meaning', 'allowed', 'mw'}, each entry
    starting at the left margin (the wrap indents what it breaks), and the
    "No setting matches" line when there is one."""
    lines = (text or '').replace('\r\n', '\n').split('\n')
    chunks = []
    nomatch = None
    for line in lines:
        if line.startswith('No setting matches "'):
            nomatch = line.strip()
            continue
        if ENTRY_RE.match(line):
            chunks.append([line])
        elif chunks and line.strip():
            chunks[-1].append(line)
    out = []
    for c in chunks:
        t = flat(' '.join(c))
        m = re.match(r'([A-Za-z][A-Za-z0-9]*): (.*?)\. Allowed: (.*?)\. Machine-wide: (.*)\.$', t)
        if m:
            out.append({'name': m.group(1), 'meaning': m.group(2), 'allowed': m.group(3), 'mw': m.group(4)})
        else:
            out.append({'name': ENTRY_RE.match(c[0]).group(1), 'meaning': None, 'allowed': None, 'mw': None,
                        'text': t})
    return {'entries': out, 'nomatch': nomatch}


def show_value(text, name):
    for e in settings_show(text)['entries']:
        if e['name'] == name:
            return e
    return None


# ------------------------------------------------------------- the verdicts

def verdicts(files, lines, from_log=()):
    """Each item of the leg, (key, title, verdict, detail): verdict PASS,
    FAIL or NOT READ (a file or an exit code missing). files: the leg's
    files by name (bytes); lines: the guest's COM1 lines; from_log: the
    files taken from COM1, whose line ends are not read."""
    ex = exits(lines)
    ck = checks(lines)
    val = values(lines)
    out = []

    def add(key, title, ok, detail):
        out.append((key, title, 'NOT READ' if ok is None else ('PASS' if ok else 'FAIL'), detail))

    def txt(n):
        b = files.get(n)
        return None if b is None else b.decode('latin-1')

    def code(k):
        return ex.get(k)

    # The Tree's list with the stick plugged.
    d1 = files.get('DEV1.TXT')
    stk0 = (txt('STK0.TXT') or '').strip().splitlines()
    if d1 is None or code('t-dev1') is None:
        add('t-dev1', 'RDCUTR32 /devices (stick plugged)', None, 'DEV1.TXT or its exit code missing')
    else:
        lst = devices_list(d1)
        e = find_entry(lst, STICK_HW)
        why = []
        if code('t-dev1') != '0':
            why.append('exit %s' % code('t-dev1'))
        if lst['headings'][:1] != [HEAD_USB]:
            why.append('first heading %r' % (lst['headings'][:1],))
        if e is None:
            why.append('no entry with %s' % STICK_HW)
        elif not e['stop']:
            why.append('stick not offered: %r' % e['why'])
        if e is not None and stk0 and (e['id'] or '').upper() != stk0[0].strip().upper():
            why.append('id %s is not E0CM\'s %s' % (e['id'], stk0[0].strip()))
        why += list_faults(lst, ('stop',), 'DEV1.TXT' not in from_log)
        if why:
            add('t-dev1', 'RDCUTR32 /devices (stick plugged)', False, '; '.join(why))
        elif not stk0:
            # All else as it should be, but E0CM's id, to hold the list's
            # against, was not read.
            add('t-dev1', 'RDCUTR32 /devices (stick plugged)', None,
                'the list as it should be, the stick %s; E0CM\'s id (STK0.TXT) missing or empty' % e['id'])
        else:
            add('t-dev1', 'RDCUTR32 /devices (stick plugged)', True,
                'exit 0; %d entries (%s); stick %s can be stopped now; id as E0CM\'s' % (
                    len(lst['entries']), ', '.join('%s %s' % (x['group'], x['id']) for x in lst['entries']),
                    e['id']))
    # The list in a box (no redirected output).
    c = code('t-devbox')
    add('t-devbox', 'RDCUTR32 /devices in a box', None if c is None else c == '0',
        'exit %s (the box is screens/tree-t-devbox-*.png)' % c)
    # /devices with another one-shot switch.
    t = txt('DEVX.TXT')
    c = code('t-devx')
    if t is None or c is None:
        add('t-devx', 'RDCUTR32 /devices /report refused', None, 'DEVX.TXT or its exit code missing')
    else:
        ok = c == '1' and has(t, '/devices, /eject, /restart, /setlevel, /set, /report, /acpi and /selftest '
                                 'are each used alone.')
        add('t-devx', 'RDCUTR32 /devices /report refused', ok, 'exit %s: %s' % (c, flat(t)[:160]))
    # An id no device has.
    t = txt('EJX.TXT')
    c = code('t-ejx')
    if t is None or c is None:
        add('t-ejx', 'RDCUTR32 /eject with an id no device has', None, 'EJX.TXT or its exit code missing')
    else:
        ok = c == '1' and has(t, 'No USB device, and no device behind a Thunderbolt port, has the instance ID')
        add('t-ejx', 'RDCUTR32 /eject with an id no device has', ok, 'exit %s: %s' % (c, flat(t)[:160]))
    # The eject by the list's id.
    did = (txt('DID.TXT') or '').strip()
    c = code('t-eject')
    g = ck.get('eject-gone')
    if c is None or not did:
        add('t-eject', 'RDCUTR32 /eject "id=<the list\'s id>"', None,
            'exit %s; id from the list %s' % (c, did or 'none'))
    else:
        ok = c == '0' and g is not None and g[0] == 'PASS'
        add('t-eject', 'RDCUTR32 /eject "id=<the list\'s id>"', ok,
            'exit %s, id %s; the stick\'s drive after it: %s' % (c, did, '%s %s' % g if g else 'not read'))
    # The list after the eject.
    d2 = files.get('DEV2.TXT')
    if d2 is None or code('t-dev2') is None:
        add('t-dev2', 'RDCUTR32 /devices after the eject', None, 'DEV2.TXT or its exit code missing')
    else:
        lst = devices_list(d2)
        e = find_entry(lst, STICK_HW)
        why = list_faults(lst, ('stop', 'none'), 'DEV2.TXT' not in from_log)
        if lst['end'] == 'none' and lst['entries']:
            why.append('"%s" after %d entries' % (END_NONE, len(lst['entries'])))
        if lst['end'] == 'stop' and not lst['entries']:
            why.append('how to stop one, with no entry')
        ok = code('t-dev2') == '0' and not why and (e is None or e['stop'] is False)
        if ok and e is None and lst['incomplete']:
            # The stick may be among the entries the walk could not read.
            ok = None
            why.append('the list says it may be incomplete, and the stick is not in it')
        add('t-dev2', 'RDCUTR32 /devices after the eject', ok, 'exit %s; stick %s; end %s%s' % (
            code('t-dev2'), 'gone from the list' if e is None else
            ('can be stopped now' if e['stop'] else 'not now: %s' % e['why']), lst['end'],
            '; ' + '; '.join(why) if why else ''))
    # The stick plugged again after the eject.
    w, r = ck.get('stick-back-write'), ck.get('stick-back-read')
    add('stick-back', 'The stick unplugged and plugged again: write, read',
        None if w is None or r is None else (w[0] == 'PASS' and r[0] == 'PASS'),
        '%s/%s' % (w[0] if w else '-', r[0] if r else '-'))

    # The script installer.
    t = txt('SHOW1.TXT')
    c = code('s-show')
    if t is None or c is None:
        add('s-show', 'RDCUSCR /set /show', None, 'SHOW1.TXT or its exit code missing')
    else:
        s = settings_show(t)
        e = show_value(t, VALUE)
        bad = [x['name'] for x in s['entries'] if x['mw'] is None]
        ok = c == '0' and e is not None and e['meaning'] == VALUE_MEANING and e['allowed'] == '0 no; 1 yes' \
            and not bad
        add('s-show', 'RDCUSCR /set /show', ok, 'exit %s; %d settings; %s: %s; not read whole: %s' % (
            c, len(s['entries']), VALUE, 'machine-wide %s' % e['mw'] if e else 'absent', bad[:4] or 'none'))
    t = txt('SHOW2.TXT')
    c = code('s-find')
    if t is None or c is None:
        add('s-find', 'RDCUSCR /set /show %s' % SEARCH, None, 'SHOW2.TXT or its exit code missing')
    else:
        s = settings_show(t)
        names = [x['name'] for x in s['entries']]
        unrelated = [x['name'] for x in s['entries']
                     if SEARCH.lower() not in ((x['name'] or '') + ' ' + (x['meaning'] or '') + ' ' +
                                               (x['allowed'] or '')).lower()]
        ok = c == '0' and VALUE in names and not unrelated
        add('s-find', 'RDCUSCR /set /show %s' % SEARCH, ok, 'exit %s; %d settings %s; not matching: %s' % (
            c, len(names), names[:6], unrelated[:4] or 'none'))
    t = txt('SHOW3.TXT')
    c = code('s-none')
    if t is None or c is None:
        add('s-none', 'RDCUSCR /set /show with no match', None, 'SHOW3.TXT or its exit code missing')
    else:
        s = settings_show(t)
        ok = c == '0' and not s['entries'] and s['nomatch'] == 'No setting matches "%s".' % NO_MATCH
        add('s-none', 'RDCUSCR /set /show with no match', ok, 'exit %s: %s' % (c, flat(t)[:120]))
    t = txt('LIST1.TXT')
    c = code('s-list')
    if t is None or c is None:
        add('s-list', 'RDCUSCR /list /set %s=1 (what it would do)' % VALUE, None, 'LIST1.TXT or its exit code missing')
    else:
        ok = c == '0' and has(t, '%s: set to 1 by /set' % VALUE) and has(t, '/list: nothing was changed.')
        if ok and (val.get('s0') is None or val.get('s1') is None):
            ok = None   # the value before or after it not read
        elif ok:
            ok = val.get('s0') == val.get('s1')
        add('s-list', 'RDCUSCR /list /set %s=1 (what it would do)' % VALUE, ok,
            'exit %s; value before %s, after %s' % (c, val.get('s0', '-'), val.get('s1', '-')))
    for key, name, arg, ph in (('s-bad', 'BAD.TXT', '%s=5' % VALUE, '/set: not an allowed value: %s=5' % VALUE),
                               ('s-unk', 'UNK.TXT', 'RdcUsbNoSuchValue=1',
                                '/set: not a value this tool sets: RdcUsbNoSuchValue=1')):
        t = txt(name)
        c = code(key)
        title = 'RDCUSCR /set %s refused' % arg
        if t is None or c is None:
            add(key, title, None, '%s or its exit code missing' % name)
        else:
            add(key, title, c == '1' and has(t, ph), 'exit %s: %s' % (c, flat(t)[:120]))
    t = txt('SET1.TXT')
    c = code('s-set')
    if t is None or c is None:
        add('s-set', 'RDCUSCR /set %s=1' % VALUE, None, 'SET1.TXT or its exit code missing')
    else:
        said = has(t, '%s set to 1 for all controllers.' % VALUE) or \
            has(t, '%s changed from 0 to 1 for all controllers.' % VALUE)
        ok = c == '3' and said and val.get('s2') == '1'
        add('s-set', 'RDCUSCR /set %s=1' % VALUE, ok, 'exit %s; %s; machine-wide value after it %s' % (
            c, 'its line printed' if said else 'no "set to 1" line', val.get('s2', '-')))
    t = txt('SHOW4.TXT')
    c = code('s-show1')
    if t is None or c is None:
        add('s-show1', 'RDCUSCR /set /show %s after it' % VALUE, None, 'SHOW4.TXT or its exit code missing')
    else:
        e = show_value(t, VALUE)
        add('s-show1', 'RDCUSCR /set /show %s after it' % VALUE, c == '0' and e is not None and e['mw'] == '1',
            'exit %s; machine-wide %s' % (c, e['mw'] if e else 'not listed'))
    t = txt('SET0.TXT')
    c = code('s-back')
    if t is None or c is None:
        add('s-back', 'RDCUSCR /set %s=0 (put back)' % VALUE, None, 'SET0.TXT or its exit code missing')
    else:
        said = has(t, '%s changed from 1 to 0 for all controllers.' % VALUE)
        add('s-back', 'RDCUSCR /set %s=0 (put back)' % VALUE, c == '3' and said and val.get('s3') == '0',
            'exit %s; %s; machine-wide value after it %s' % (
                c, 'its line printed' if said else 'no "changed from 1 to 0" line', val.get('s3', '-')))
    for key, name, title in (('s-dev', 'SDEV.TXT', 'RDCUSCR /devices refused'),
                             ('s-ej', 'SEJ.TXT', 'RDCUSCR /eject refused')):
        t = txt(name)
        c = code(key)
        if t is None or c is None:
            add(key, title, None, '%s or its exit code missing' % name)
            continue
        if has(t, REFUSAL_0036):
            add(key, title, c == '1', 'exit %s; design record 0036\'s text, naming the USB Tree' % c)
        elif has(t, REFUSAL_OLD):
            add(key, title, False, 'exit %s; the text before design record 0036 (the package has not its change)' % c)
        else:
            add(key, title, False, 'exit %s: %s' % (c, flat(t)[:160]))
    return out


def report(items):
    lines = []
    for key, title, v, detail in items:
        lines.append('%-9s %-48s %-8s %s' % (key, title, v, detail))
    n = dict((k, sum(1 for x in items if x[2] == k)) for k in ('PASS', 'FAIL', 'NOT READ'))
    lines.append('%d items: %d PASS, %d FAIL, %d NOT READ' % (len(items), n['PASS'], n['FAIL'], n['NOT READ']))
    return '\n'.join(lines) + '\n'
