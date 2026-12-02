"""Supplementary live evidence. The original verdict samples remain separate."""
from datetime import datetime
import json
import re

SAMPLES = 24
SPAN = 61.0
LIMIT = 80.0
COMMAND_TIMEOUT = 0.75


def registers(text):
    fields = {}
    for key, pattern in (
        ('cpl', r'CPL=(\d)'), ('hlt', r'HLT=(\d)'),
        ('eip', r'EIP=([a-fA-F0-9]+)'), ('esp', r'ESP=([a-fA-F0-9]+)'),
        ('ebp', r'EBP=([a-fA-F0-9]+)'), ('cr3', r'CR3=([a-fA-F0-9]+)'),
        ('eflags', r'(?:EFL|EFLAGS)=([a-fA-F0-9]+)'),
        ('cs_base', r'(?m)^CS\s*=[a-fA-F0-9]+\s+([a-fA-F0-9]+)'),
        ('ss_base', r'(?m)^SS\s*=[a-fA-F0-9]+\s+([a-fA-F0-9]+)'),
    ):
        match = re.search(pattern, text)
        if match:
            fields[key] = int(match[1]) if key in ('cpl', 'hlt') else match[1].lower()
    return fields


def irq_counts(text):
    controllers = {}
    for line in text.splitlines():
        header = re.fullmatch(r'IRQ statistics for (.+):', line.strip())
        if header:
            counters = controllers.setdefault(header[1], {})
        elif controllers and (entry := re.fullmatch(r'\s*(\d+):\s+(\d+)\s*', line)):
            counters[int(entry[1])] = int(entry[2])
    return controllers


def irq_rates(before, after, elapsed):
    first, second = irq_counts(before), irq_counts(after)
    rates = {}
    for controller in sorted(first.keys() & second.keys()):
        old, new = first[controller], second[controller]
        rates[controller] = {irq: round((new[irq] - old.get(irq, 0)) / elapsed, 3)
                             for irq in sorted(new) if new[irq] >= old.get(irq, 0)}
    return rates


def rtc_time(text):
    match = re.search(r'\d{4}-\d\d-\d\d[T ]\d\d:\d\d:\d\d', text)
    if match:
        try:
            return datetime.fromisoformat(match[0])
        except ValueError:
            pass
    return None


def save(episode, folder, root, suffix, text):
    path = folder / f'stall-{episode["number"]:02d}-{suffix}.txt'
    path.write_bytes(text.encode('utf-8', errors='replace'))
    episode['forensics'].append(path.relative_to(root).as_posix())


def collect(episode, folder, root, hmp, *, clock, wait, deadline, origin, registers_only=False):
    """Sample within the existing recovery watch and stop on helper receipt."""
    deadline = min(deadline, clock() + LIMIT)
    skipped = {}
    evidence = episode['extra_capture'] = {
        'skipped': skipped, 'sample_attempts': 0, 'register_samples': 0,
        'register_span_s': None, 'rtc_advanced': None,
    }
    errors = episode.setdefault('forensics_errors', [])
    help_text = ''
    monitor, irq, rtc = [], [], []
    reg_text, mem_text = [], []
    first_sample = last_sample = None

    def alive(delay=0):
        return clock() + delay < deadline and wait(delay)

    def query(command, limit=4096):
        if not alive():
            return ''
        try:
            response = hmp(command, min(deadline, clock() + COMMAND_TIMEOUT))
            encoded = response.encode('utf-8')
            if len(encoded) > limit:
                marker = b'\n[truncated]\n'
                encoded = encoded[:limit - len(marker)] + marker
            return encoded.decode('utf-8', errors='ignore')
        except Exception as exc:  # optional monitor evidence, never a verdict input
            errors.append(f'{command}: {type(exc).__name__}')
            return ''

    def info(name):
        command = f'info {name}'
        if name not in commands:
            skipped[command] = 'absent from help info' if commands else 'help info unavailable'
            return ''
        value = query(command)
        if 'unknown command' in value.lower() or 'not available' in value.lower():
            skipped[command] = value.strip()[:160]
        return value

    def snapshot(name, readings):
        at = clock()
        value = info(name)
        if value:
            readings.append((at, value))

    try:
        help_text = query('help info', limit=16384)
        commands = set(re.findall(r'(?m)^info\s+([\w-]+)', help_text))
        for name in ('pic', 'lapic', 'ioapic', 'pit'):
            value = info(name)
            if value:
                monitor.append(f'--- info {name}\n{value}')
        if 'info ioapic' in skipped and any(re.search(r'(?im)^ioapic\d*:', row) for row in monitor):
            skipped['info ioapic'] += '; IOAPIC state included in info pic'
        snapshot('rtc', rtc)
        snapshot('irq', irq)
        irq_due = irq[0][0] + 5 if irq else None
        start = clock()
        for index in range(SAMPLES):
            target = start + index * SPAN / (SAMPLES - 1)
            if irq_due is not None and irq_due <= target:
                if alive(max(0, irq_due - clock())):
                    snapshot('irq', irq)
                irq_due = None
            if not alive(max(0, target - clock())):
                break
            at = clock()
            evidence['sample_attempts'] += 1
            raw = query('info registers', limit=4096 if registers_only else 8192)
            fields = registers(raw)
            if all(name in fields for name in ('cpl', 'eip', 'esp', 'ebp', 'cr3', 'eflags')):
                evidence['register_samples'] += 1
                first_sample = at if first_sample is None else first_sample
                last_sample = at
            heading = f'--- sample {index + 1:02d} host_s={at - origin:.6f}'
            summary = ' '.join(f'{name.upper()}={fields.get(name, "unread")}'
                               for name in ('cpl', 'eip', 'esp', 'ebp', 'cr3', 'eflags'))
            reg_text.append(f'{heading}\n{summary}\n{raw or "registers unavailable"}')
            if registers_only:
                continue
            mem_text.append(heading)
            for name, base in (('eip', 'cs_base'), ('esp', 'ss_base')):
                if name not in fields or base not in fields:
                    mem_text.append(f'{name.upper()}: register or segment base unavailable')
                    continue
                linear = (int(fields[name], 16) + int(fields[base], 16)) & 0xffffffff
                address = max(0, min(linear - 128, 0xffffff00))
                command = f'x/256bx 0x{address:08x}'
                value = query(command)
                mem_text.append(f'{name.upper()} linear=0x{linear:08x} {command}\n'
                                f'{value or "dump unavailable"}')
        if rtc:
            snapshot('rtc', rtc)
    finally:
        if first_sample is not None:
            evidence['register_span_s'] = round(last_sample - first_sample, 6)
        irq_text = [f'--- info irq host_s={at - origin:.6f}\n{value}' for at, value in irq]
        if len(irq) == 2:
            elapsed = irq[1][0] - irq[0][0]
            evidence['irq_interval_s'] = round(elapsed, 6)
            rates = irq_rates(irq[0][1], irq[1][1], elapsed)
            irq_text.append('IRQ/s by controller: ' + json.dumps(rates))
        rtc_text = [f'--- info rtc host_s={at - origin:.6f}\n{value}' for at, value in rtc]
        if len(rtc) == 2:
            first, last = (rtc_time(value) for _, value in rtc)
            if first is not None and last is not None:
                evidence['rtc_advanced'] = last > first
                evidence['rtc_delta_s'] = (last - first).total_seconds()
        for suffix, lines in (
            ('watch-registers', reg_text), ('watch-memory', mem_text),
            ('watch-interrupts', monitor + irq_text),
            ('watch-monitor', [help_text, *rtc_text, json.dumps(skipped, indent=2)]),
        ):
            if registers_only and suffix == 'watch-memory':
                continue
            try:
                save(episode, folder, root, suffix, '\n'.join(lines) + '\n')
            except OSError as exc:
                errors.append(f'{suffix}: {type(exc).__name__}')
        if not errors:
            episode.pop('forensics_errors', None)


def helper_clock(episode, timeline, folder, root, *, gap_start_s, resumed):
    """Compare actual helper clock readings on the two sides of the receipt gap."""
    before = after = None
    try:
        with timeline.open('rb') as stream:
            end = stream.seek(0, 2)
            stream.seek(max(0, end - 65536))
            if end > 65536:
                stream.readline()
            rows = stream.read(65536).decode('latin-1')
        for match in re.finditer(
            r'(?m)^(\d+(?:\.\d+)?(?:e[+-]?\d+)?)\t(?:E0 HB|W32HB) (\d+) (\d\d:\d\d:\d\d)\r?$',
            rows,
        ):
            at, tick, wall = float(match[1]), int(match[2]), match[3]
            row = dict(host_s=at, tick_ms=tick, wall=wall)
            if at <= gap_start_s + 0.0005:  # leg C rounds timeline entries to milliseconds
                before = row
            elif resumed:
                after = row
                break
        evidence = episode.setdefault('extra_capture', {})
        evidence['helper_clock'] = clock_delta(before, after)
        save(episode, folder, root, 'watch-clock',
             json.dumps({'helper': evidence['helper_clock'],
                         'rtc_advanced': evidence.get('rtc_advanced'),
                         'rtc_delta_s': evidence.get('rtc_delta_s')}, indent=2) + '\n')
    except (OSError, ValueError) as exc:
        episode.setdefault('forensics_errors', []).append(f'helper clock: {type(exc).__name__}')


def clock_delta(before, after):
    evidence = dict(before=before, after=after, advanced=None)
    if before and after:
        def seconds(row):
            hours, minutes, seconds = map(int, row['wall'].split(':'))
            return hours * 3600 + minutes * 60 + seconds

        delta = seconds(after) - seconds(before)
        if delta < -43200:  # midnight during this sub-24h watch
            delta += 86400
        evidence.update(advanced=delta > 0, wall_delta_s=delta,
                        tick_delta_ms=(after['tick_ms'] - before['tick_ms']) & 0xffffffff)
    return evidence
