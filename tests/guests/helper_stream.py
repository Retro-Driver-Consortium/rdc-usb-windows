"""Incremental helper records."""
from collections import deque
import re
from threading import Event, Lock, Thread
import time

HEARTBEAT = re.compile(r'(?:E0 HB|W32HB) (\d+) (\d{2}):(\d{2}):(\d{2})$')
STALL_S = 30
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


class Reader:
    """Tail both transports on one worker. Each boot selects one helper transport."""
    def __init__(self, serial, debug, archive, origin, debug_log, *, clock=None):
        self.serial = Records(serial)
        self.debug = Records(debug, debug=True)
        self.archive = archive
        self.origin = origin
        self.debug_log = debug_log
        self.clock = clock if clock is not None else time.monotonic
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

    def receive(self, raw):
        line = raw.decode('latin-1')
        with self.lock:
            receipt = (self.clock(), line)
            self.queue.append(receipt)
        return receipt

    def run(self):
        chunk_size = 256 * 1024
        try:
            with self.archive.open('a', encoding='latin-1') as out:
                while True:
                    # Also take a final sample after the VM has closed its log files.
                    stopping = self.stop.is_set()
                    scan_started = self.clock()
                    debug = []
                    receipts = []
                    debug_offset, serial_offset = self.debug.offset, self.serial.offset
                    for framed, raw in self.debug.read(chunk_size):
                        if framed:
                            receipts.append(self.receive(raw))
                        debug.append((framed, raw))
                    for _, raw in self.serial.read(chunk_size):
                        if raw.strip():
                            receipts.append(self.receive(raw))
                    caught_up = (self.debug.offset - debug_offset < chunk_size and
                                 self.serial.offset - serial_offset < chunk_size)
                    if caught_up:
                        with self.lock:
                            self.checked_at = scan_started
                    if receipts:
                        out.writelines(f'{at - self.origin:.3f}\t{line}\n' for at, line in receipts)
                        out.flush()
                    self.debug_log(debug, self.clock())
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
            # A pass reads both files through at least its start time. When
            # the reader is delayed, the main loop cannot advance this cutoff.
            receipts, self.queue = self.queue, deque()
            return receipts, self.checked_at


class Dispatch:
    """Check each gap before dispatching the marker on its far side."""
    def __init__(self, reader):
        self.reader = reader
        self.pending = deque()
        self.last_at = None
        self.last_heartbeat_at = None
        self.heartbeats = []
        self.count = 0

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
                self.count += 1
                if match := HEARTBEAT.fullmatch(line):
                    self.last_heartbeat_at = at
                    self.heartbeats.append(int(match[1]))
                handle(at, line)
        if active() and self.last_at is not None and cutoff is not None and cutoff - self.last_at >= STALL_S:
            return self.last_at, None
        return None
