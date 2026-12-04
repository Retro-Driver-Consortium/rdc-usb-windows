"""Stuck-leg detection (roadmap task 11.51): stop a leg whose screen has not changed and whose progress markers
have not moved for N minutes, with a screenshot and the processor registers, instead of running the whole budget.

`StuckJudge` is the pure part: feed it looks (the screen's digest, a progress value, a clock) and ask whether to
stop. `rigcore/stuckwatch.py` is the command-line watcher a leg's wrapper starts beside QEMU.

What counts as progress is the caller's: the size and modification time of the leg's logs and serial files, or
a counter. A screen that keeps changing (a clock excluded by the caller) counts too. N must be longer than the
longest legitimate quiet phase of the leg (a 98 SE Setup copy step can sit still for minutes while it writes
its own log, so the log is listed as a progress path).
"""
from dataclasses import dataclass

STUCK_VERDICT = "stuck"
STUCK_EXIT = 88


@dataclass(frozen=True)
class Decision:
    stop: bool
    quiet_seconds: float
    reason: str = ""


class StuckJudge:
    def __init__(self, minutes, clock):
        if not minutes > 0:
            raise ValueError("minutes must be positive")
        self.limit = float(minutes) * 60.0
        self.clock = clock
        self.screen = None
        self.progress = None
        self.since = None

    def look(self, screen_digest, progress=None):
        """One look. Returns a Decision; stop is True once nothing has changed for the limit."""
        now = self.clock()
        if self.since is None or screen_digest != self.screen or progress != self.progress:
            self.screen, self.progress, self.since = screen_digest, progress, now
            return Decision(False, 0.0)
        quiet = now - self.since
        if quiet >= self.limit:
            return Decision(True, quiet, "screen and progress markers unchanged for %d s" % quiet)
        return Decision(False, quiet)
