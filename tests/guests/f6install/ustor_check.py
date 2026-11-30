"""The trace judges of design record 0058's readings (section 8): what the
qemu flavour's port 0xE9 trace of rdcuxhci.sys must hold for each one.

  python ustor_check.py rel <trace>...         a stick behind the driver on
                                               a system whose disk is IDE
  python ustor_check.py setup <trace>          graphical Setup's session
  python ustor_check.py next <trace>           a start after a shutdown write
  python ustor_check.py persist <trace>        a session whose value was set
                                               to 3 by hand
  python ustor_check.py replug <trace>         the same, a stick unplugged
                                               and plugged again in it

Each prints its verdict (PASS, FAIL or NOT READ) and its reasons as JSON,
and exits 0 only for PASS.

Every name below is a string of the driver's own trace calls, and nothing
else: src/wdm/rdcu_hcd_ustor.c (hcdUstorTrace, through XHCI_DBG_VALUE) and
src/wdm/rdcu_hcd_pdo.c (XHCI_DBG_VALUE in hcdUstorListKeep and
HcdUstorListDrop). rdc-usb-core's XhciDbgValue writes each as one line,
"rdcuxhci: " then the string, "=" and eight upper-case hex digits
(src/xhci/xhci_dbg.c). The verdict numbers are src/wdm/rdcu_ustor.h's.
"""

import json
import re
import sys

LINE = re.compile(r'rdcuxhci: ustor: ([^=\r\n]*)=([0-9A-F]{8})\s*$')

# The trace strings, without their "ustor: " (rdcu_hcd_ustor.c,
# rdcu_hcd_pdo.c).
LOOK_START = 'look at start'
LOOK_SHUTDOWN = 'look at shutdown'
RUN_ENDS = 'thread run ends, tries'
ROUTINES = 'routines found'
REGISTERED = 'shutdown registered, status'
REL_STATUS = 'BusRelations at a device PDO, status'
REL_COUNT = 'its count (kept when the list is)'
REL_KEPT = 'list kept'
DROPPED = 'list dropped, count'
MATCHES = 'matches'
USBSTOR = "the PDO is usbstor's"
BUS = 'bus type'
START = 'Start'
ADMITTED = 'admitted'
VERDICT = 'verdict'
SET = 'Start set to 0, status'
FLUSHED = 'key flushed, status'

# rdcu_ustor.h's verdicts and values.
WRITE = 0x0
NOT_USB = 0x7
VALUE_ZERO = 0xD
BUS_USB = 7


def events(text):
    """Every ustor line of a trace, in order: (name, value)."""
    out = []
    for line in text.splitlines():
        m = LINE.search(line)
        if m:
            out.append((m.group(1), int(m.group(2), 16)))
    return out


def looks(ev):
    """Each look of section 3, in order: {'when': 'start' or 'shutdown',
    name: value for every line that follows it up to the next look or the
    thread's 'run ends' line, which closes a look at start only: the
    thread says its run ends after it has let the look gate go, so a look
    at shutdown may already have begun}. The look gate lets one look run
    at a time, and the write and flush lines follow the verdict line."""
    out = []
    cur = None
    for name, value in ev:
        if name in (LOOK_START, LOOK_SHUTDOWN):
            cur = {'when': 'start' if name == LOOK_START else 'shutdown'}
            out.append(cur)
        elif name == RUN_ENDS:
            if cur is not None and cur['when'] == 'start':
                cur = None
        elif cur is not None and name not in (REL_STATUS, REL_COUNT, REL_KEPT, DROPPED):
            cur[name] = value
    return out


def relations(ev):
    """Each BusRelations seen at a device PDO: {'status', 'count', 'kept'}
    from its three lines, in order."""
    out = []
    cur = None
    for name, value in ev:
        if name == REL_STATUS:
            cur = {'status': value}
            out.append(cur)
        elif cur is not None and name == REL_COUNT:
            cur['count'] = value
        elif cur is not None and name == REL_KEPT:
            cur['kept'] = value
            cur = None
    return out


def kept_ok(r):
    return r.get('status') == 0 and r.get('count', 0) >= 1 and r.get('kept') == 1


def value_of(ev, name):
    return [v for n, v in ev if n == name]


def wrote(look):
    """The look's write: the verdict WRITE with the write and the flush
    both a success (status 0)."""
    return look.get(VERDICT) == WRITE and look.get(SET) == 0 and look.get(FLUSHED) == 0


def result(reasons, unread=None):
    if reasons:
        return 'FAIL', reasons
    if unread:
        return 'NOT READ', unread
    return 'PASS', []


def judge_rel(text):
    """A system whose disk is not USB, a stick behind the driver: a list
    kept at a device PDO, every look ends at the bus (not USB), no write."""
    ev = events(text)
    bad = []
    if not any(kept_ok(r) for r in relations(ev)):
        bad.append('no BusRelations list kept at a device PDO (status 0, count 1 or more, kept 1)')
    if value_of(ev, SET):
        bad.append('a write of Start on a system whose disk is not USB')
    lk = [x for x in looks(ev) if VERDICT in x]
    if not lk:
        return result(bad, ['no look reached its verdict (the routines found: %s)' %
                            (1 in value_of(ev, ROUTINES))])
    if any(x[VERDICT] == WRITE for x in lk):
        bad.append('a look admitted a write')
    if not any(x[VERDICT] == NOT_USB and x.get(BUS, BUS_USB) != BUS_USB for x in lk):
        bad.append('no look ended at the bus with a bus other than USB (verdict 7)')
    return result(bad)


def judge_setup(text):
    """Graphical Setup's session on the USB disk: the routines found, the
    shutdown device registered, and the shutdown's look matching the disk
    once, on usbstor's logical unit, admitted, writing 0 and flushing it
    over the 3 that Installing Devices set."""
    ev = events(text)
    bad = []
    if 1 not in value_of(ev, ROUTINES):
        bad.append('the routines were not found (the helper not loaded?)')
    if 0 not in value_of(ev, REGISTERED):
        bad.append('the shutdown notification was not registered')
    down = [x for x in looks(ev) if x['when'] == 'shutdown']
    if not down:
        bad.append('no look at shutdown')
        return result(bad)
    last = down[-1]
    if last.get(MATCHES) != 1:
        bad.append('the shutdown look matched %s PDOs, not 1' % last.get(MATCHES))
    elif last.get(USBSTOR) != 1:
        bad.append("the disk's PDO was not usbstor's")
    if bad:
        return result(bad)
    if last.get(START) == 0 and last.get(VERDICT) == VALUE_ZERO:
        return result(bad, ['Start was already 0 at the shutdown look: the write was not exercised'])
    if last.get(START) != 3:
        bad.append('the shutdown look read Start %s, not 3' % last.get(START))
    if last.get(ADMITTED) != 1:
        bad.append('the write was not admitted')
    if not wrote(last):
        bad.append('Start was not set to 0 and flushed (verdict %s, set %s, flushed %s)' %
                   (last.get(VERDICT), last.get(SET), last.get(FLUSHED)))
    return result(bad)


def judge_next(text):
    """The start after the write: its first look at start that reads the
    value (the tries before it ended at a step the thread tries again,
    section 4) reads the value the shutdown left on the disk, 0, and
    writes nothing."""
    ev = events(text)
    up = [x for x in looks(ev) if x['when'] == 'start' and VERDICT in x and START in x]
    if not up:
        return result([], ['no look at start read the value'])
    bad = []
    first = up[0]
    if first.get(START) != 0:
        bad.append('the look at start read Start %s, not 0' % first.get(START))
    if first.get(VERDICT) != VALUE_ZERO:
        bad.append('the look at start ended with verdict %s, not 13 (already 0)' % first.get(VERDICT))
    return result(bad)


def judge_persist(text):
    """A session whose value was set to 3 by hand before an orderly
    restart: its shutdown look writes 0 and flushes it."""
    ev = events(text)
    down = [x for x in looks(ev) if x['when'] == 'shutdown']
    if not down:
        return result(['no look at shutdown'])
    last = down[-1]
    bad = []
    if last.get(MATCHES) != 1:
        bad.append('the shutdown look matched %s PDOs, not 1' % last.get(MATCHES))
    if last.get(START) != 3:
        bad.append('the shutdown look read Start %s, not the 3 set by hand' % last.get(START))
    if last.get(ADMITTED) != 1:
        bad.append('the write was not admitted')
    if not wrote(last):
        bad.append('Start was not set to 0 and flushed (verdict %s)' % last.get(VERDICT))
    return result(bad)


def judge_replug(text):
    """judge_persist, and a stick's list dropped and a list kept again
    after it before the shutdown look: no stale list counted."""
    verdict, reasons = judge_persist(text)
    ev = events(text)
    bad = list(reasons) if verdict == 'FAIL' else []
    names = [n for n, _ in ev]
    down = [i for i, n in enumerate(names) if n == LOOK_SHUTDOWN]
    end = down[-1] if down else len(ev)
    drops = [i for i, (n, v) in enumerate(ev) if n == DROPPED and v >= 1 and i < end]
    if not drops:
        bad.append('no list dropped (the stick unplugged) before the shutdown look')
    else:
        between = relations(ev[drops[-1]:end])
        if not any(kept_ok(r) for r in between):
            bad.append('no list kept between the last drop and the shutdown look (the stick plugged again)')
    if bad:
        return 'FAIL', bad
    return verdict, reasons


JUDGES = {'rel': judge_rel, 'setup': judge_setup, 'next': judge_next,
          'persist': judge_persist, 'replug': judge_replug}


def read(paths):
    text = ''
    for p in paths:
        with open(p, 'rb') as f:
            text += f.read().decode('ascii', 'replace') + '\n'
    return text


def main(argv):
    if len(argv) < 3 or argv[1] not in JUDGES:
        print(__doc__)
        return 2
    try:
        text = read(argv[2:])
    except OSError as e:
        print(json.dumps({'verdict': 'NOT READ', 'reasons': ['trace not read: %s' % e]}))
        return 1
    verdict, reasons = JUDGES[argv[1]](text)
    print(json.dumps({'judge': argv[1], 'verdict': verdict, 'reasons': reasons,
                      'ustor_lines': len(events(text))}))
    return 0 if verdict == 'PASS' else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
