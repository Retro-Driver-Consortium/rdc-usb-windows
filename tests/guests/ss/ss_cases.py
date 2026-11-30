"""Evidence for the UAS topology, handle recovery and TD Size legs."""

import re

UAS_SERIAL = 'RDCUUAS0001'
UAS_PORT = '3'
SS_PORTS = 4
UAS_COMPANION = int(UAS_PORT) + SS_PORTS
HUB_PORT = '4'
HUB_CHILD = '1'
HUB_PATH = HUB_PORT + '.' + HUB_CHILD
TD_VERSIONS = {'b2': '0x0096', 'b3': '0x0100'}
TD_LENGTHS = tuple(k * 1024 for k in (8, 12, 20, 24, 28))
UAS_ID = r'USB\VID_46F4&PID_0003'
REFUSED_ID = r'USB\RDCUXHCI_NOXPORT&VID_46F4&PID_0003'

TRB = re.compile(r'usb_xhci_fetch_trb addr 0x([0-9a-f]+), (\w+), '
                 r'p 0x([0-9a-f]+), s 0x([0-9a-f]+), c 0x([0-9a-f]+)')
START = re.compile(r'usb_xhci_xfer_start (\S+): slotid (\d+), epid (\d+), streamid (\d+)')
SUCCESS = re.compile(r'usb_xhci_xfer_success (\S+): len (\d+)')
ADDRESS = re.compile(r'usb_xhci_slot_address slotid (\d+), port ([\d.]+)')
DISABLE = re.compile(r'usb_xhci_slot_disable slotid (\d+)')
CAP = re.compile(r'usb_xhci_cap_read off 0x0+, ret 0x([0-9a-f]+)')


def hci_versions(trace):
    return sorted({'0x%04x' % (int(m[1], 16) >> 16) for m in CAP.finditer(trace)})


def td_sizes(trace):
    """Decode completed multi-TRB reads on the High-Speed BOT stick.

    QEMU can log a fetch even when it does not consume it. Require an
    uninterrupted ring sequence, a transfer start and success for the full
    byte count. A Link TRB changes the next address and possibly cycle bit.
    """
    slots, inflight, rows = {}, {}, []
    chain = []
    next_addr = cycle = None
    for line in trace.splitlines():
        m = TRB.search(line)
        if m:
            addr, kind, param, status, control = m.groups()
            addr, param, status, control = (int(v, 16) for v in (addr, param, status, control))
            if addr != next_addr or control & 1 != cycle:
                chain = []
            if kind == 'TR_LINK' and chain and chain[-1][2] & 0x10:
                next_addr, cycle = param & ~15, (control & 1) ^ ((control >> 1) & 1)
            elif kind == 'TR_NORMAL':
                chain.append((addr, status, control))
                next_addr, cycle = (addr + 16 if control & 0x10 else None), control & 1
            else:
                chain = []
                next_addr = cycle = None
            continue
        m = START.search(line)
        if m:
            ptr, slot, ep, stream = m.groups()
            inflight.pop(ptr, None)
            if slots.get(slot) == '4' and ep == '3' and stream == '0' and len(chain) > 1 and next_addr is None:
                inflight[ptr] = chain
            chain = []
            next_addr = cycle = None
            continue
        m = SUCCESS.search(line)
        if m:
            trbs = inflight.pop(m[1], [])
            lengths = [status & 0x1ffff for _, status, _ in trbs]
            total = sum(lengths)
            if total not in TD_LENGTHS or total != int(m[2]):
                continue
            done = 0
            for (addr, status, _), length in zip(trbs[:-1], lengths[:-1]):
                remaining_kib = (total - done) // 1024
                done += length
                # Core design record 0025, section 8.2. High-Speed BOT IN
                # uses 512-byte packets. The two forms count from different
                # positions within the TD.
                remaining_packets = (total + 511) // 512 - done // 512
                rows.append(dict(address='0x%x' % addr, total=total, length=length,
                                 after=total - done, got=(status >> 17) & 31,
                                 kib=min(31, remaining_kib), packets=min(31, remaining_packets)))
            continue
        m = ADDRESS.search(line)
        if m:
            slots[m[1]] = m[2]
        m = DISABLE.search(line)
        if m:
            slots.pop(m[1], None)
    return rows


def td_verdict(rows, version):
    field = 'kib' if version == '0x0096' else 'packets'
    witnesses = [r for r in rows if r['kib'] != r['packets'] and max(r['kib'], r['packets']) < 31]
    wrong = [r for r in rows if r['got'] != r[field]]
    return {'pass': bool(witnesses) and not wrong, 'checked': len(rows),
            'witnesses': len(witnesses), 'first_witness': next(iter(witnesses), None),
            'mismatches': len(wrong), 'first_mismatch': next(iter(wrong), None)}


def devices(text):
    """RDCUDEV show rows for present devices, with their properties."""
    rows = []
    for line in text.splitlines():
        if line.startswith('device '):
            rows.append({'id': line[7:]})
        elif rows:
            m = re.match(r'^  (service|driver|status|location) = (.*)', line)
            if m:
                rows[-1][m[1]] = m[2].strip()
    return rows


def uas_devices(text, refused=False):
    instance = (REFUSED_ID if refused else UAS_ID) + '\\' + UAS_SERIAL
    return [d for d in devices(text) if d['id'].upper() == instance]


def no_uas_devices(text, refused=False):
    prefix = REFUSED_ID if refused else UAS_ID
    return any(line.upper() == 'RDCUDEV: NO PRESENT DEVICE STARTS WITH ' + prefix
               for line in text.splitlines())


def topology_trace(trace, debug, case):
    root = int(HUB_PORT if case == 'hub' else UAS_PORT)
    where = {'paired': 0, 'unpaired': 1, 'hub': 2, 'timeout': 0}[case]
    reason = (root << 16) | where
    refused = re.search(r'hcd: UAS-only at SuperSpeed without streams, port/where=%08x\b' % reason,
                        debug, re.I) is not None

    def speed(port, route, context_speed):
        return (r'usb_xhci_slot_speed slotid \d+, root port %d, route 0x0*%x, slot context speed %d\b'
                % (port, route, context_speed))

    def ordered(*events):
        pos = 0
        for event in events:
            match = re.compile(event).search(trace, pos)
            if not match:
                return False
            pos = match.end()
        return True

    disabled = r'usb_xhci_link_disable port %d\b' % root
    fallback = r'usb_xhci_link_fallback port %d device now on usb2 port ' % root
    super_speed = speed(root, 0, 4)
    timeout = re.search(r'hcd: send-back never reached USB 2\.0, released, port/companion=%08x\b'
                        % ((root << 8) | UAS_COMPANION), debug, re.I) is not None
    if case == 'paired':
        route = ordered(super_speed, disabled, fallback + r'%d\b' % UAS_COMPANION,
                        speed(UAS_COMPANION, 0, 3))
    elif case == 'timeout':
        route = (timeout and not re.search(fallback, trace)
                 and not re.search(speed(UAS_COMPANION, 0, 3), trace)
                 and ordered(super_speed, disabled,
                             r'usb_xhci_sendback_hold port %d\b' % root,
                             r'usb_xhci_link_rearm port %d\b' % root, super_speed))
    elif case == 'hub':
        route = not re.search(disabled, trace) and ordered(speed(root, int(HUB_CHILD), 4))
    else:
        route = ordered(super_speed)
    return {'refusal_reason': refused, 'route': route}


def recovery_window(trace, hub_addr, start):
    """Find the downstream fault and its return to U0."""
    dev = r'dev %d, port %s, ' % (hub_addr, HUB_CHILD)
    fault = re.compile(r'usb_hub3_link_fault ' + dev + r'link 0x[68]\b').search(trace, start)
    if fault:
        up = re.compile(r'usb_hub3_link ' + dev + r'link 0x[\da-f]+ -> 0x0\b').search(trace, fault.end())
        if up:
            return fault, up
    return None


def recovery_trace(trace, hub_addr, start=0):
    """Read the fault, deferred bulk I/O and return to U0, in order."""
    window = recovery_window(trace, hub_addr, start)
    if not window:
        return {'pass': False, 'reset': False}
    fault, link = window
    slot = None
    for line in trace[:fault.start()].splitlines():
        address = ADDRESS.search(line)
        disable = DISABLE.search(line)
        if address and address[2] == HUB_PATH:
            slot = address[1]
        elif disable and disable[1] == slot:
            slot = None
    if slot is None:
        return {'pass': False, 'reset': False}
    dev = r'dev %d, port %s, ' % (hub_addr, HUB_CHILD)
    down, up = trace[fault.end():link.start()], trace[link.end():]
    after = trace[fault.end():]
    deferred = {(int(m[1]), int(m[2])) for m in re.finditer(
        r'usb_xhci_link_defer slot ' + slot + r' endpoint (\d+) stream (\d+)', down) if int(m[1]) > 1}
    reset = re.search(r'usb_hub3_reset_done ' + dev + r'warm 1, device 1\b', after)
    def matches(m):
        return m[2] == slot and (int(m[3]), int(m[4])) in deferred

    completed = set()
    pending = set()
    for line in up.splitlines():
        m = START.search(line)
        if m:
            pending.discard(m[1])
            if matches(m):
                pending.add(m[1])
        m = SUCCESS.search(line)
        if m and m[1] in pending:
            pending.remove(m[1])
            if int(m[2]) > 0:
                completed.add(m[1])
    transferred_while_down = any(m[2] == slot and int(m[3]) > 1 for m in START.finditer(down))
    removed = re.search(r'usb_hub3_(?:attach|detach) ' + dev.rstrip(', ') + r'\b|'
                        r'usb_xhci_slot_disable slotid ' + slot + r'\b', after)
    return {'pass': bool(completed) and not transferred_while_down and not removed, 'reset': bool(reset),
            'slot': int(slot), 'deferred_endpoints_streams': sorted(deferred)}


def handle_identity(lines):
    ready = [l.split()[3:] for l in lines if l.startswith('R WANT recover ')]
    after = [l.split()[3:] for l in lines if l.startswith('R NOTE recovered ')]
    return (len(ready) == len(after) == 1 and ready == after
            and re.fullmatch(r'[A-Z]: [0-9A-F]{8}', ' '.join(ready[0])) is not None)
