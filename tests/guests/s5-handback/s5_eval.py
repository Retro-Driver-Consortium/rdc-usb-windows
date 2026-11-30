"""Verdicts for the Windows 9x S5 hand-back fixture."""

import re

PASS, FAIL, NOT_READ = 'PASS', 'FAIL', 'NOT READ'
NOT_ACQUIRED, NO_CAPABILITY, NOTIFIED, SILENT = 7, 8, 1, 2

NOTE = re.compile(r'(?m)^S5LIVE (shut\.handback(?:\.late)?|bios\.return)=([a-fA-F0-9]{8})\r?$')
EHCI = re.compile(r'\bhand-back to the firmware at S5 answered (-?\d+) \(outcome (\d+)\)')
PORT_WRITE = re.compile(r"\bmemory_region_ops_write\b.*? value 0x([0-9a-f]+) size 1 name 'isa-debugcon'")
OWNER = re.compile(r'\busb_legsup\s+\S+: (.*?) USBLEGSUP=0x([0-9a-fA-F]+)')
PCI_WRITE = re.compile(r'\bpci_cfg_write\s+\S+ ([0-9a-f:.]+) @0x([0-9a-f]+) <- 0x([0-9a-f]+)')


def notes(debug):
    return [(kind, int(value, 16)) for kind, value in NOTE.findall(debug)]


def pmcsr(config):
    """PCI Local Bus 3.0 sec. 6.4 and PCI PM 1.2 sec. 3.1."""
    if len(config) != 256 or config[:2] == b'\xff\xff' or not config[6] & 0x10:
        return None
    seen = set()
    at = config[0x34] & 0xfc
    while 0x40 <= at <= 0xf8 and at not in seen:
        if config[at] == 1:
            return at + 4, config[at + 4] & 3
        seen.add(at)
        at = config[at + 1] & 0xfc
    return None


def trace_events(lines, bdf, offset):
    """Recover the log and PCI write order from one trace stream."""
    line = bytearray()
    events = []
    for raw in lines:
        hit = PORT_WRITE.search(raw)
        if hit:
            byte = int(hit[1], 16)
            if byte == 10:
                log = line.decode('ascii', errors='replace')
                if any(k == 'bios.return' for k, _ in notes(log)) or EHCI.search(log):
                    events.append('hand-back note')
                line.clear()
            elif len(line) < 4096:
                line.append(byte)
            continue
        hit = OWNER.search(raw)
        if hit:
            bits = int(hit[2], 16)
            if hit[1] == 'smm released' and bits & 0x01010000 == 0x01000000:
                events.append('OS owned')
            if hit[1] == 'os lets go, smm took back' and bits & 0x01010000 == 0x00010000:
                events.append('BIOS owned')
        hit = PCI_WRITE.search(raw)
        if hit and hit[1] == bdf and int(hit[2], 16) == offset:
            events.append('D%d' % (int(hit[3], 16) & 3))
    return events


def evaluate(guest, controller, scenario, model, serial, debug, ended, before, after, trace, elapsed, limit,
             fault_build=False):
    rows = []

    def row(name, ok, detail):
        rows.append(dict(check=name, status=NOT_READ if ok is None else PASS if ok else FAIL, detail=detail))

    lines = serial.splitlines()
    row('mounted scratch stick', any(l.startswith('RD CHECK s5-write PASS ') for l in lines)
        and 'RD CHECK s5-read PASS' in lines and not any(
            l.startswith(('RD CHECK s5 FAIL ', 'RD CHECK s5-write FAIL ', 'RD CHECK s5-read FAIL')) for l in lines),
        'Windows copy and compare')
    n = notes(debug)
    why = [v & 0xff for name, v in n if name == 'shut.handback']
    returns = [v for name, v in n if name == 'bios.return']
    late = any(name == 'shut.handback.late' for name, _ in n)
    if scenario in ('busy', 'stuck'):
        marker = 'S5FIX busy queued at bar' if scenario == 'busy' else 'S5FIX stop entered and held'
        ready = 'S5FIX %s armed' % scenario in lines
        fired = marker in debug.splitlines()
        if fault_build:
            arm = 'S5LIVE s5.fixture.armed=0000000' + ('1' if scenario == 'busy' else '2')
            marker = 'S5LIVE s5.fixture.' + ('busy' if scenario == 'busy' else 'join') + '=00000001'
            ready, fired = arm in debug, marker in debug and debug.find(arm) < debug.find(marker)
            if scenario == 'stuck':
                held = debug.find('S5LIVE s5.fixture.held=00000001')
                decision = debug.find('S5LIVE shut.handback=00000000')
                fired = fired and 0 <= held < decision < debug.find(marker)
        row('fault stimulus', True if ready and fired else None, marker)
        if not (ready and fired):
            return rows
        if scenario == 'busy':
            row('busy refusal', why == [8] and not returns and not late
                and debug.find(marker) < debug.find('S5LIVE shut.handback='), str(n))
            row('shutdown completion', ended == 'guest shutdown', ended)
        else:
            row('stop did not return', why == [0] and not returns and not late
                and debug.find('S5LIVE shut.handback=') < debug.find(marker)
                and 'S5FIX stop released' not in debug.splitlines()
                and 's5.fixture.joined=00000001' not in debug, str(n))
            if guest == '95osr2':
                timeout = re.search(r'PCI\\VEN_1B36&DEV_000D[^:\r\n]*: system power shutdown not answered in 10 s, passed over', debug)
                fence = re.search(r'PCI\\VEN_1B36&DEV_000D[^:\r\n]*: contained: bus mastering off, command ([0-9a-fA-F]{4})', debug)
                bound = re.search(r'shutdown begun: (\d+) started stack\(s\), waited for up to (\d+) s', debug)
                whole = re.search(r'shutdown: (?:a shutdown IRP still out|the pass not ended) at the whole bound', debug)
                minimum = (int(bound[1]) + 2) * 10 + 5 if bound else 0
                row('Windows 95 host bound', bool(bound and timeout and whole and fence
                    and int(bound[2]) >= minimum and (int(bound[2]) - minimum) % 10 == 0
                    and bound.start() < timeout.start() < whole.start() < fence.start()
                    and int(fence[1], 16) & 0x404 == 0x400 and ended == 'guest shutdown'),
                    'stack timeout, whole bound, PCI command read-back, then guest shutdown')
            else:
                row('still waiting at observation limit', ended == 'running' and elapsed >= limit
                    and (not fault_build or debug.count('s5.fixture.wait=00000001') >= 2),
                    '%s after %.1f s' % (ended, elapsed))
        return rows

    row('shutdown completion' if scenario == 's5' else 'native DOS prompt',
        None if ended == 'native DOS exit fixture missing' else
        ended == ('guest shutdown' if scenario == 's5' else 'dos'), ended)
    if ended == 'native DOS exit fixture missing':
        return rows
    if controller == 'xhci':
        allowed = {NOTIFIED} if model else {NOT_ACQUIRED, NO_CAPABILITY}
        ordered = (len(n) == 2 and n[0] == ('shut.handback', 0)
                   and n[1][0] == 'bios.return' and n[1][1] in allowed)
    else:
        allowed = {NOTIFIED} if model else {SILENT}
        ehci = EHCI.findall(debug)
        ordered = len(ehci) == 1 and int(ehci[0][0]) == 0 and int(ehci[0][1]) in allowed
        n = ehci
    row('ordered hand-back' if controller == 'xhci' else 'EHCI hand-back', ordered, str(n))
    if model:
        row('modeled ownership bits', trace.count('BIOS owned') == 1 and 'OS owned' in trace
            and trace.index('OS owned') < trace.index('BIOS owned'), str(trace))
    if scenario == 'dos' and guest != '95osr2':
        d3 = 'hand-back note' in trace and 'D3' in trace[trace.index('hand-back note') + 1:]
        readable = ended == 'dos' and before is not None and after is not None
        row('PCI PMCSR after hand-back', (ordered and before[1] == 0 and after == (before[0], 3)
            and d3) if readable else None, 'before=%s after=%s trace=%s' % (before, after, trace))
    return rows


def exit_code(rows):
    states = {row['status'] for row in rows}
    return 1 if FAIL in states else 2 if NOT_READ in states or not rows else 0
