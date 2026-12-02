"""Receipt-driven stall accounting and the XP desktop guard."""
from collections import deque
import math
from pathlib import Path
import re
import time

from helper_stream import HEARTBEAT, Records, Reader, STALL_S

from .pins import HELPER_RECEIPT_PREFIX, OLD_HELPER_RECEIPT, current_helper_pin

WARNING_S = 5
RECOVERY_S = 300
POLICY = 1


# stall120 D/src/helper_stream.py:98,174 and relgates stress/stress_stream.py:71.
# The boot configuration selects one transport. Raw diagnostics stay on disk.
class HelperRecords(Records):
    def __init__(self, path, *, debug, selected):
        super().__init__(path, debug=debug)
        self.selected = selected

    def read(self, max_bytes=-1):
        for framed, data in super().read(max_bytes):
            if self.debug:
                yield framed and self.selected and bool(data.strip()), data
            elif self.selected and data.strip():
                yield False, data


def helper_reader(serial, debug, archive, *, transport, origin=None,
                  debug_log=lambda rows, at: None, clock=time.monotonic):
    """Start per boot and close after the guest and both log writers exit."""
    if transport not in ("com1", "e9"):
        raise ValueError("unknown helper transport")
    reader = Reader(Path(serial), Path(debug), Path(archive),
                    clock() if origin is None else origin, debug_log, clock=clock)
    # Reader constructs inert cursors. Install the filters before start().
    reader.serial = HelperRecords(Path(serial), debug=False, selected=transport == "com1")
    reader.debug = HelperRecords(Path(debug), debug=True, selected=transport == "e9")
    return reader


def helper_receipt_status(lines):
    """Classify a setup log's E0HELP receipt for a new or archived run."""
    receipts = {line for line in lines if line.startswith(HELPER_RECEIPT_PREFIX)}
    if receipts == {HELPER_RECEIPT_PREFIX + current_helper_pin()}:
        return "CURRENT"
    if receipts == {OLD_HELPER_RECEIPT}:
        return "OLD"
    return None


def band(seconds):
    if seconds >= STALL_S:
        return "STALL"
    return "WARNING" if seconds >= WARNING_S else "FINE"


# relgates stress/stress_stream.py:229-268. These stamps are host elapsed seconds.
def timed_receipts(path):
    data = Path(path).read_text(encoding="latin-1")
    if data and not data.endswith("\n"):
        raise ValueError("partial helper receipt")
    last = 0.0
    for row in data.split("\n")[:-1]:
        try:
            stamp, line = row.split("\t", 1)
            at = float(stamp)
        except ValueError as exc:
            raise ValueError("invalid helper receipt timestamp or separator") from exc
        if not math.isfinite(at) or at < last or not line:
            raise ValueError("invalid helper receipt")
        yield at, line
        last = at


# stall120 D/src/run_stress.py:1351; lane-common FREEZE register requirement.
def classify_stall(samples, modal_frames, *, running, os_name="98se"):
    """Receive eight parsed HMP samples with numeric EIP, CPL and HLT."""
    if tuple(modal_frames) == (True, True):
        return "MODAL-ERROR"
    kernel_min = 0x80000000 if os_name == "xp" else 0xC0000000
    ips = [s["eip"] for s in samples
           if s["hlt"] == 0 and s["cpl"] == 0 and s["eip"] >= kernel_min]
    if running and len(samples) == len(ips) == 8 and max(ips) - min(ips) < 0x40000:
        return "FREEZE"
    return "UNKNOWN"


# stall120 D/src/run_stress.py:959,1444; stor1w D3/src/run_stress.py:1072,1119.
class StallJudge:
    """Use one judge per measured boot and advance only on the host loop."""

    def __init__(self, os_name, boot, *, archive):
        if os_name not in ("98se", "me", "xp"):
            raise ValueError("unsupported stall policy")
        self.os = os_name
        self.boot = boot
        self.archive = str(archive)
        self.last = self.last_heartbeat = None
        self.last_receipt_episode = None
        self.heartbeats = self.warnings = 0
        self.max_warning_s = self.max_guest_s = self.max_host_s = 0.0
        self.episodes = []
        self.open_episode = None
        self.terminal = False
        self.closed = False
        self.pending = deque()

    def episode(self, source, start, end, step, cycle, *, duration=None):
        length = duration if duration is not None else ((end - start) if end is not None else STALL_S)
        recovered = end is not None and self.os != "xp" and length < STALL_S + RECOVERY_S
        row = dict(boot=self.boot, source=source, start_s=start, end_s=end, step=step, cycle=cycle,
                   duration_s=length, recovered=recovered, classification="UNKNOWN",
                   evidence=[self.archive])
        self.episodes.append(row)
        if source == "receipt":
            self.last_receipt_episode = row
        if not recovered and (self.os == "xp" or length >= STALL_S + RECOVERY_S):
            self.terminal = True
        return row

    def diagnose(self, classification, evidence):
        """Attach forensic evidence to the currently open gap."""
        if self.open_episode is None:
            raise ValueError("no open stall")
        row = self.open_episode
        row["classification"] = classification
        row["evidence"].extend(evidence)
        if classification == "MODAL-ERROR":
            self.terminal = True

    def advance(self, receipts, cutoff, context, handle, *, active=lambda: True):
        """Inspect queued gaps before dispatching the first resumed marker.

        context() returns the measured (step, cycle) before that dispatch.
        cutoff is the reader's last completed two-file scan start time.
        active() can end the measured interval as soon as handle sees its end.
        """
        if self.terminal:
            return "TERMINAL"
        if self.closed or not active():
            self.pending.clear()
            return "RECOVERY-WATCH" if self.open_episode is not None else "LIVE"
        self.pending.extend(receipts)
        while self.pending and not self.terminal and active():
            at, line = self.pending[0]
            step, cycle = context()
            if self.last is not None:
                gap = at - self.last
                self.max_host_s = max(gap, self.max_host_s)
                if gap >= STALL_S:
                    if self.open_episode is None and gap >= STALL_S + RECOVERY_S and self.os != "xp":
                        self.open_episode = self.episode("receipt", self.last, None, step, cycle, duration=gap)
                    elif self.open_episode is None:
                        self.episode("receipt", self.last, at, step, cycle)
                    else:
                        row = self.open_episode
                        row["duration_s"] = gap
                        if gap < STALL_S + RECOVERY_S:
                            row.update(end_s=at, recovered=True)
                            self.open_episode = None
                        else:
                            self.terminal = True
            if self.terminal:
                break
            beat = HEARTBEAT.fullmatch(line)
            if beat:
                self.heartbeat(at, int(beat[1]), step, cycle)
            if not self.terminal:
                self.pending.popleft()
                self.last = at
                handle(at, line)
                if not active():
                    self.closed = True
                    self.pending.clear()
        if not self.terminal and active() and self.last is not None and cutoff is not None:
            gap = cutoff - self.last
            if gap >= STALL_S:
                self.max_host_s = max(gap, self.max_host_s)
                if self.open_episode is None:
                    self.open_episode = self.episode("receipt", self.last, None, *context(), duration=gap)
                else:
                    self.open_episode["duration_s"] = max(gap, self.open_episode["duration_s"])
                    self.terminal = gap >= STALL_S + RECOVERY_S
        if self.terminal:
            self.pending.clear()
            return "TERMINAL"
        return "RECOVERY-WATCH" if self.open_episode is not None else "LIVE"

    def heartbeat(self, at, tick, step, cycle):
        self.heartbeats += 1
        if self.last_heartbeat is not None:
            previous_at, previous_tick, old_step, old_cycle = self.last_heartbeat
            gap = ((tick - previous_tick) & 0xffffffff) / 1000
            self.max_guest_s = max(gap, self.max_guest_s)
            if band(gap) == "WARNING":
                self.warnings += 1
                self.max_warning_s = max(gap, self.max_warning_s)
            elif band(gap) == "STALL":
                row = self.last_receipt_episode
                if (row and row["end_s"] is not None
                        and previous_at <= row["start_s"] <= row["end_s"] <= at):
                    row["heartbeat_gap_s"] = gap
                    row["receipt_gap_s"] = row["duration_s"]
                    row["duration_s"] = max(gap, row["receipt_gap_s"])
                    if row["duration_s"] >= STALL_S + RECOVERY_S:
                        row["recovered"] = False
                        self.terminal = True
                else:
                    self.episode("heartbeat", previous_at, at, old_step, old_cycle, duration=gap)
        self.last_heartbeat = at, tick, step, cycle

    def poll(self, reader, context, handle, *, active=lambda: True):
        receipts, cutoff = reader.drain()
        return self.advance(receipts, cutoff, context, handle, active=active)

    def step_status(self, step, measured):
        episodes = [e for e in self.episodes if e["step"] == step]
        if episodes:
            return "STALL-RECOVERED" if all(e["recovered"] for e in episodes) else "STALL"
        return measured

    def measurement(self, measured):
        return dict(policy=POLICY, os=self.os, archive=self.archive,
                    heartbeats=self.heartbeats, terminal=self.terminal, closed=self.closed,
                    verdict=self.verdict(measured))

    def verdict(self, measured):
        if measured == "RIG":
            return measured
        if self.episodes:
            return "FAIL"
        if measured == "PASS" and (self.heartbeats < 2 or not self.closed or self.terminal):
            return "INCOMPLETE"
        return measured


# stall120 D/src/run_stress.py:155-228 and D/src/screen_ocr.ps1.
def xp_active_caption(screen, x, top):
    colors = ((1, (61, 149, 255)), (12, (0, 85, 229)), (23, (3, 110, 255)))
    return 0 <= x <= screen.w - 32 and 0 <= top < screen.h - 28 and all(
        screen.px(col, top + dy) == rgb
        for dy, rgb in colors for col in range(x, x + 32))


def xp_has_active_caption(screen):
    strip = bytes((0, 85, 229)) * 32
    offset = screen.rgb.find(strip)
    while offset >= 0:
        if offset % 3 == 0:
            y, x = divmod(offset // 3, screen.w)
            if xp_active_caption(screen, x, y - 12):
                return True
        offset = screen.rgb.find(strip, offset + 1)
    return False


def xp_clock_row(screen, row):
    if (screen.w, screen.h) not in ((800, 600), (1024, 768)) or not row.get("words"):
        return False
    text = " ".join(row.get("text", "").casefold().split())
    if not re.fullmatch(r"(?:(?:0?[1-9]|1[0-2]):[0-5][0-9] ?[ap]m|(?:[01]?[0-9]|2[0-3]):[0-5][0-9])", text):
        return False
    angle = math.radians(row.get("angle") or 0)
    cos, sin = math.cos(angle), math.sin(angle)
    cx, cy = screen.w / 2, screen.h / 2
    for word in row["words"]:
        x, y, w, h = word["rect"]
        for px, py in ((x, y), (x + w, y), (x, y + h), (x + w, y + h)):
            sx = cx + (px - cx) * cos - (py - cy) * sin
            sy = cy + (px - cx) * sin + (py - cy) * cos
            if not (screen.w - 64 <= sx <= screen.w and screen.h - 30 <= sy <= screen.h):
                return False
    return True


def xp_desktop(screen, rows):
    if rows is None or (screen.w, screen.h) not in ((800, 600), (1024, 768)):
        return False
    colors = ((80, 24, (68, 155, 68)), (80, 10, (71, 171, 71)),
              (100, 29, (56, 136, 233)), (100, 4, (37, 97, 222)))
    if not all(screen.px(x, screen.h - dy) == color for x, dy, color in colors):
        return False
    if xp_has_active_caption(screen):
        return False
    seen = False
    for row in rows:
        seen = True
        if xp_clock_row(screen, row):
            continue
        if not row.get("words"):
            return False
        text = row["text"].strip().casefold()
        x, y = row["words"][0]["rect"][:2]
        if x < 85 and y < 95 and re.fullmatch(r"(?:my )?co(?:m|rn)put\S*", text):
            continue
        if x > screen.w // 2 and text == "recycle bin":
            continue
        if x < 100 and y > screen.h - 30 and text == "start":
            continue
        return False
    return seen
