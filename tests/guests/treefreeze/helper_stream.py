"""Incremental helper records."""
import re
import time
from collections import deque
from threading import Event, Lock, Thread
from typing import NamedTuple

HEARTBEAT = re.compile(r'(?:E0 HB|W32HB) (\d+) (\d{2}):(\d{2}):(\d{2})$')
STALL_S = 30
STALL_MS = STALL_S * 1000
WIRE = re.compile(rb'[\x80-\x8f\xfe\xff]+')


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
                if self.frame is not None and self.high is None and self.frame.endswith(b'\n'):
                    yield True, bytes(self.frame[:-1])
                self.frame = None
            elif self.frame is not None:
                if self.high is None:
                    self.high = (byte & 15) << 4
                else:
                    self.frame.append(self.high | (byte & 15))
                    self.high = None

    def read(self, size=-1):
        try:
            with self.path.open('rb') as source:
                source.seek(self.offset)
                data = source.read(size)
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


class GuestStream:
    """One ordered helper stream for both liveness and marker dispatch."""
    def __init__(self, serial, debug, *, replay=False):
        self.serial = Records(serial)
        self.debug = Records(debug, debug=True)
        self.replay = replay
        self.count = 0
        self.heartbeats = []
        self.last_at = None

    def poll(self, now, debug_records=None):
        if debug_records is None:
            debug_records = self.debug.read()
        rows = [line for framed, line in debug_records
                if framed or self.replay and line.startswith((b'W32HB ', b'E0 '))]
        rows.extend(line for _, line in self.serial.read() if line.strip())
        lines = [line.decode('latin-1') for line in rows]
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


class Receipt(NamedTuple):
    at: float
    line: str
    driver: bool = False


class Reader:
    """Tail both logs on one worker. A boot selects one helper transport."""
    CHUNK = 256 * 1024

    def __init__(self, serial, debug, archive, origin, *, clock=None, interval=0.05):
        self.serial = Records(serial)
        self.debug = Records(debug, debug=True)
        self.archive = archive
        self.origin = origin
        self.clock = clock if clock is not None else time.monotonic
        self.interval = interval
        self.queue = deque()
        self.lock = Lock()
        self.stop = Event()
        self.error = None
        self.checked_at = None
        self.thread = Thread(target=self.run, name='treefreeze-helper-reader', daemon=True)

    def start(self):
        self.thread.start()

    def close(self, timeout=5):
        """Call after VM exit. Wake the worker for one final drain through EOF."""
        self.stop.set()
        self.thread.join(timeout)
        if self.thread.is_alive():
            error = RuntimeError(f'helper reader join timed out after {timeout} s')
            with self.lock:
                self.error = error
            raise error

    def scan(self, out):
        started = self.clock()
        debug_offset, serial_offset = self.debug.offset, self.serial.offset
        helpers, driver = [], []
        for framed, raw in self.debug.read(self.CHUNK):
            if framed:
                helpers.append(Receipt(self.clock(), raw.decode('latin-1')))
            elif raw.strip():
                driver.append(raw)
        for _, raw in self.serial.read(self.CHUNK):
            if raw.startswith(b'E0 '):
                helpers.append(Receipt(self.clock(), raw.decode('latin-1')))
        # Driver text can be interleaved with a frame. Order diagnostics after
        # all helper records read in this scan (especially the held ANSWER).
        diagnostics = [Receipt(self.clock(), raw.decode('latin-1'), True) for raw in driver]
        if helpers:
            out.writelines(f'{row.at - self.origin}\t{row.line}\n' for row in helpers)
            out.flush()
        caught_up = (self.debug.offset - debug_offset < self.CHUNK
                     and self.serial.offset - serial_offset < self.CHUNK)
        with self.lock:
            self.queue.extend(helpers)
            self.queue.extend(diagnostics)
            if caught_up:
                # Publish only after both reads. The scan start is the latest
                # time that both files are guaranteed to have been read through.
                self.checked_at = started
        return caught_up

    def run(self):
        try:
            with self.archive.open('w', encoding='latin-1') as out:
                while True:
                    stopping = self.stop.is_set()
                    if self.scan(out):
                        if stopping:
                            return
                        self.stop.wait(self.interval)
        except Exception as exc:
            with self.lock:
                self.error = exc

    def drain(self):
        with self.lock:
            if self.error is not None:
                raise RuntimeError(f'helper reader failed: {self.error}') from self.error
            receipts, self.queue = self.queue, deque()
            return receipts, self.checked_at


class Gap(NamedTuple):
    start: float
    resumed: float | None
    guest_ms: int = 0
    host: bool = True


class Dispatch:
    """Check gaps before delivering the first resumed helper record."""
    def __init__(self, reader):
        self.reader = reader
        self.pending = deque()
        self.last_at = None
        self.max_gap = 0.0
        self.heartbeats = []
        self.last_heartbeat_at = None
        self.host_recovery_at = None

    def refresh(self):
        receipts, cutoff = self.reader.drain()
        self.pending.extend(receipts)
        return cutoff

    def recovery(self):
        cutoff = self.refresh()
        resumed = next((row.at for row in self.pending if not row.driver), None)
        return resumed, cutoff

    def advance(self, handle, on_gap, *, active, allow_open=True):
        while True:
            cutoff = self.refresh()
            if not self.pending:
                if (allow_open and active() and self.last_at is not None and cutoff is not None
                        and cutoff - self.last_at >= STALL_S):
                    self.host_recovery_at = on_gap(Gap(self.last_at, None), cutoff)
                    if self.host_recovery_at is not None:
                        continue
                    return False
                return True
            while self.pending:
                row = self.pending[0]
                if not row.driver and active():
                    if not self.measure(row, on_gap):
                        return False
                self.pending.popleft()
                handle(row)

    def measure(self, row, on_gap):
        at, line, _ = row
        gap = 0 if self.last_at is None else at - self.last_at
        self.max_gap = max(self.max_gap, gap)
        match = HEARTBEAT.fullmatch(line)
        tick = int(match[1]) if match else None
        guest_ms = (tick - self.heartbeats[-1]) & 0xffffffff if match and self.heartbeats else 0
        if gap >= STALL_S and self.host_recovery_at != at:
            self.host_recovery_at = on_gap(Gap(self.last_at, at, guest_ms), at)
            if self.host_recovery_at is None:
                return False
        elif guest_ms >= STALL_MS:
            # A heartbeat spanning an already logged host stall describes the
            # same outage when it arrives promptly after helper traffic resumes.
            recovery = self.host_recovery_at
            if (recovery is None or self.last_heartbeat_at >= recovery or at - recovery >= STALL_S):
                if on_gap(Gap(self.last_heartbeat_at, at, guest_ms, host=False), at) is None:
                    return False
        if match:
            self.heartbeats.append(tick)
            self.last_heartbeat_at = at
        self.last_at = at
        return True
