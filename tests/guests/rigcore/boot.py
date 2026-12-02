"""Readiness of a caller-owned boot."""
from dataclasses import dataclass
from json import JSONDecodeError
import time

import qemuguest


@dataclass(frozen=True)
class Readiness:
    status: str
    elapsed_s: float


# run_e0.py:299 and rig98/run_rig98.py:151 (Windows); relgates
# stress/setup_guest.py:70. A quiet screen alone can be a boot stall.
def wait_ready(proc, query_status, *, serial_ready=None, screen_ready=None,
               timeout=300, interval=1, clock=time.monotonic, sleep=time.sleep):
    """Probes accept a remaining timeout. Serial must belong to this boot.

    Zero timeout requests one observation with no polling sleep. The QMP
    status probe gives that one transaction a 200 ms limit.
    """
    if serial_ready is None and screen_ready is None:
        raise ValueError("a readiness probe is required")
    if timeout < 0 or interval <= 0:
        raise ValueError("invalid polling limits")
    start = clock()
    deadline = start + timeout
    first = True
    while first or clock() < deadline:
        first = False
        if proc.poll() is not None:
            return Readiness("EXITED", clock() - start)
        remaining = deadline - clock()
        if remaining <= 0 and timeout != 0:
            break
        try:
            status = query_status(max(0, remaining))
        except (OSError, EOFError, JSONDecodeError, qemuguest.QmpError):
            status = None
        if status and status.get("running") is True:
            for name, probe in (("SERIAL", serial_ready), ("SCREEN", screen_ready)):
                remaining = deadline - clock()
                if probe is None or (remaining <= 0 and timeout != 0):
                    continue
                try:
                    ready = probe(max(0, remaining))
                except (OSError, EOFError, JSONDecodeError, qemuguest.QmpError):
                    continue
                if ready:
                    if proc.poll() is None and (timeout == 0 or clock() <= deadline):
                        return Readiness(name, clock() - start)
                    break
        remaining = deadline - clock()
        if remaining > 0:
            sleep(min(interval, remaining))
    return Readiness("EXITED" if proc.poll() is not None else "TIMEOUT", clock() - start)


def qmp_status(port):
    # A one-shot probe still needs a bounded blocking socket transaction.
    return lambda remaining: qemuguest.qmp(
        port, "query-status", transaction_timeout=0.2 if remaining == 0 else min(2, remaining))


# Windows run_e0.py:309 uses serial baselines around setup commands.
def ready_record(read_new, expected):
    """Match a completed record from read_new(remaining) for this boot.

    The reader must return and yield within the budget. With a zero budget
    it may inspect only records already available.
    """
    def ready(remaining):
        for line in read_new(remaining):
            if isinstance(line, bytes):
                line = line.decode("latin-1")
            if line.rstrip("\r\n") == expected:
                return True
        return False

    return ready
