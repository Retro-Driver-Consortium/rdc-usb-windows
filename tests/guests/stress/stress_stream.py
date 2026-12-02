"""Incremental helper records."""
from collections import deque
import math
import re
from threading import Event, Lock, Thread
import time

HEARTBEAT = re.compile(r'(?:E0 HB|W32HB) (\d+) (\d{2}):(\d{2}):(\d{2})$')
WARNING_S = 5
STALL_S = 30
WIRE = re.compile(rb'[\x80-\xff]+')


class Records:
    """Read appended bytes once. Driver ASCII may interrupt an E9 frame."""
    def __init__(self, path, *, debug=False):
        self.path = path
        self.debug = debug
        self.offset = 0
        self.partial = bytearray()
        self.frame = None
        self.high = None

    def plain(self, data):
        rows = data.split(b'\n')
        self.partial.extend(rows[0])
        if len(rows) > 1:
            yield False, bytes(self.partial).rstrip(b'\r')
            yield from ((False, line.rstrip(b'\r')) for line in rows[1:-1])
            self.partial = bytearray(rows[-1])

    def frames(self, data):
        for byte in data:
            if byte == 0xfe:
                self.frame = bytearray()
                self.high = None
            elif byte == 0xff:
                if (self.frame is not None and self.high is None
                        and self.frame.endswith(b'\n') and self.frame.count(b'\n') == 1):
                    yield True, bytes(self.frame[:-1])
                self.frame = None
            elif byte > 0x8f:
                self.frame = None
            elif self.frame is not None:
                if self.high is None:
                    self.high = (byte & 15) << 4
                else:
                    self.frame.append(self.high | (byte & 15))
                    self.high = None

    def read(self, max_bytes=-1):
        try:
            with self.path.open('rb') as source:
                source.seek(self.offset)
                data = source.read(max_bytes)
        except FileNotFoundError:
            return
        self.offset += len(data)
        if not self.debug:
            yield from self.plain(data)
            return
        start = 0
        for match in WIRE.finditer(data):
            yield from self.plain(data[start:match.start()])
            yield from self.frames(match[0])
            start = match.end()
        yield from self.plain(data[start:])


class Transport:
    """Select one helper transport for the boot, excluding E9 driver diagnostics."""
    def __init__(self, require_9x_boot):
        self.require_9x_boot = require_9x_boot
        self.transport = None

    def select(self, framed, plain):
        if self.transport is None:
            first_serial = next((line for line in plain if line.startswith(b'E0 ')), None)
            if self.require_9x_boot and first_serial not in (None, b'E0 BOOT 9x'):
                raise ValueError('COM1 emitted an E0 record before the 9x stress helper BOOT')
            if framed:
                if self.require_9x_boot and framed[0] != b'E0 BOOT 9x':
                    raise ValueError('E9 emitted a helper record before the 9x stress helper BOOT')
                self.transport = 'e9'
            elif first_serial:
                self.transport = 'com1'
        return self.transport


class GuestStream(Transport):
    """Read the raw logs for offline replay."""
    def __init__(self, serial, debug, *, require_9x_boot=False):
        super().__init__(require_9x_boot)
        self.serial = Records(serial)
        self.debug = Records(debug, debug=True)
        self.count = 0
        self.heartbeats = []
        self.last_at = None

    def poll(self, now, debug_records=None):
        if debug_records is None:
            debug_records = self.debug.read()
        framed = [line for framed, line in debug_records if framed]
        plain = [line for _, line in self.serial.read()]
        transport = self.select(framed, plain)
        rows = framed if transport == 'e9' else plain if transport == 'com1' else ()
        lines = [line.decode('latin-1').rstrip() for line in rows if line.strip()]
        self.observe(now, len(lines))
        for line in lines:
            match = HEARTBEAT.fullmatch(line)
            if match:
                self.heartbeats.append((now, int(match[1])))
        return lines

    def observe(self, now, count=1):
        if count:
            self.last_at = now
            self.count += count

    def overdue(self, now, limit):
        return self.last_at is not None and now - self.last_at >= limit


class Reader:
    """Tail both transports off the watcher thread and publish ordered receipts."""
    def __init__(self, serial, debug, archive, origin, debug_log, *, require_9x_boot=False, clock=None):
        self.serial = Records(serial)
        self.debug = Records(debug, debug=True)
        self.transport = Transport(require_9x_boot)
        self.archive = archive
        self.origin = origin
        self.debug_log = debug_log
        self.clock = time.monotonic if clock is None else clock
        self.queue = deque()
        self.lock = Lock()
        self.stop = Event()
        self.error = None
        self.checked_at = None
        self.thread = Thread(target=self.run, name='helper-reader')

    def start(self):
        self.thread.start()

    def close(self):
        self.stop.set()
        self.thread.join()

    def run(self):
        chunk_size = 256 * 1024
        try:
            with self.archive.open('a', encoding='latin-1') as out:
                while True:
                    # Take a final pass after the VM closes the logs.
                    stopping = self.stop.is_set()
                    scan_started = self.clock()
                    debug_rows, framed, plain = [], [], []
                    debug_offset, serial_offset = self.debug.offset, self.serial.offset
                    for is_frame, raw in self.debug.read(chunk_size):
                        if is_frame and raw.strip():
                            framed.append((self.clock(), raw))
                        debug_rows.append((is_frame, raw))
                    for _, raw in self.serial.read(chunk_size):
                        if raw.strip():
                            plain.append((self.clock(), raw))
                    transport = self.transport.select([raw for _, raw in framed], [raw for _, raw in plain])
                    selected = framed if transport == 'e9' else plain if transport == 'com1' else ()
                    receipts = [(at, raw.decode('latin-1').rstrip()) for at, raw in selected]
                    caught_up = (self.debug.offset - debug_offset < chunk_size and
                                 self.serial.offset - serial_offset < chunk_size)
                    with self.lock:
                        self.queue.extend(receipts)
                        if caught_up:
                            # Both reads cover at least the start of this pass.
                            self.checked_at = scan_started
                    if receipts:
                        out.writelines(f'{at - self.origin:.9f}\t{line}\n' for at, line in receipts)
                        out.flush()
                    self.debug_log(debug_rows, self.clock())
                    if not caught_up:
                        continue
                    if stopping:
                        return
                    self.stop.wait(0.05)
        except Exception as exc:
            with self.lock:
                self.error = exc

    def drain(self):
        with self.lock:
            if self.error is not None:
                raise RuntimeError(f'helper reader failed: {self.error}') from self.error
            receipts, self.queue = self.queue, deque()
            return receipts, self.checked_at


class Dispatch:
    """Check each gap before dispatching the marker on its far side."""
    def __init__(self, reader):
        self.reader = reader
        self.pending = deque()
        self.last_at = None

    def refresh(self):
        receipts, cutoff = self.reader.drain()
        self.pending.extend(receipts)
        return cutoff

    def resume_at(self):
        self.refresh()
        return self.pending[0][0] if self.pending else None

    def advance(self, handle, *, active=lambda: True):
        while True:
            cutoff = self.refresh()
            if not self.pending:
                break
            while self.pending:
                at, line = self.pending[0]
                if active() and self.last_at is not None and at - self.last_at >= STALL_S:
                    return self.last_at, at
                self.pending.popleft()
                self.last_at = at
                handle(at, line)
        if active() and self.last_at is not None and cutoff is not None and cutoff - self.last_at >= STALL_S:
            return self.last_at, None
        return None


def timed_receipts(path):
    """Read complete monotonic receipt rows from the measured boot."""
    rows = path.read_text(encoding='latin-1').split('\n')
    if rows[-1]:
        raise ValueError('partial helper receipt')
    receipts = []
    last = 0
    for row in rows[:-1]:
        when, line = row.split('\t', 1)
        at = float(when)
        if not math.isfinite(at) or at < last:
            raise ValueError('invalid helper receipt time')
        last = at
        receipts.append((at, line))
    return receipts


def liveness(receipts):
    """Band guest ticks and complete host receipts, including tick wrap."""
    last_at = last_tick = None
    max_host = max_guest = warnings = 0
    max_warning = None
    for at, line in receipts:
        if not line:
            continue
        if last_at is not None:
            max_host = max(max_host, at - last_at)
        last_at = at
        beat = HEARTBEAT.fullmatch(line)
        if beat:
            tick = int(beat[1])
            if last_tick is not None:
                gap = ((tick - last_tick) & 0xffffffff) / 1000
                max_guest = max(max_guest, gap)
                if WARNING_S <= gap < STALL_S:
                    warnings += 1
                    max_warning = max(max_warning or 0, gap)
            last_tick = tick
    return dict(warnings=warnings, max_warning_s=max_warning, max_guest_s=max_guest,
                max_host_s=round(max_host, 3),
                stalled=max_host >= STALL_S or max_guest >= STALL_S)


class DebugTimeline:
    """Keep complete driver diagnostics and framed records with host times."""
    def __init__(self, directory, tag, origin):
        self.raw = directory / f'debugcon-{tag}.log'
        self.timed = directory / f'debugcon-{tag}.timed.tsv'
        self.origin = origin
        self.records = Records(self.raw, debug=True)

    def sample(self):
        rows = list(self.records.read())
        self.write(rows, time.monotonic())
        return rows

    def write(self, rows, at):
        if rows:
            elapsed = at - self.origin
            with self.timed.open('a', encoding='latin-1') as out:
                for framed, line in rows:
                    source = 'helper' if framed else 'driver'
                    out.write(f'{elapsed:.3f}\t{source}\t{line.decode("latin-1")}\n')


def boot_records(root, tag):
    """Read the measured boot from the raw logs, including archived COM1 runs."""
    return GuestStream(root / f'serial-{tag}.log', root / f'debugcon-{tag}.log').poll(0)
