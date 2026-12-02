"""Shutdown of an existing guest with a dedicated QMP event socket."""
from dataclasses import dataclass
import json
import socket
from threading import Event, Lock, Thread
import time


# stor1w rig12-check/shipped/run_hubleg.py:92. The 9x shell needs flags 5.
COMMANDS = {"98se": "rundll32.exe shell32.dll,SHExitWindowsEx 5",
            "me": "rundll32.exe shell32.dll,SHExitWindowsEx 5",
            "xp": "shutdown -s -f -t 0"}


# stall120 D/src/rig/qemuguest.py:67; relgates stress/run_stress.py:338.
class ShutdownEvents:
    """Start before the guest requests power-off. Use a separate QMP endpoint."""

    def __init__(self, port, *, timeout=5):
        self.events = []
        self.error = None
        self._error_lock = Lock()
        self.socket = socket.create_connection(("127.0.0.1", port), timeout=timeout)
        self.stop = Event()
        self.buffer = bytearray()
        try:
            if "QMP" not in self.message():
                raise ValueError("missing QMP greeting")
            self.socket.sendall(b'{"execute":"qmp_capabilities"}\n')
            while True:
                message = self.message()
                self.record(message)
                if "return" in message:
                    break
                if "error" in message:
                    raise ValueError(str(message["error"]))
            self.socket.settimeout(0.2)
            self.thread = Thread(target=self.read, name="shutdown-events", daemon=True)
            self.thread.start()
        except BaseException:
            self.socket.close()
            raise
    def message(self):
        while (end := self.buffer.find(b"\n")) < 0:
            data = self.socket.recv(65536)
            if not data:
                if self.buffer:
                    raise ValueError("partial QMP event")
                raise EOFError("QMP event socket closed")
            self.buffer.extend(data)
        line = self.buffer[:end]
        del self.buffer[:end + 1]
        return json.loads(line)

    def record(self, message):
        if message.get("event") == "SHUTDOWN":
            self.events.append(message)

    def read(self):
        while not self.stop.is_set():
            try:
                self.record(self.message())
            except TimeoutError:
                continue
            except EOFError:
                return
            except Exception as exc:
                if not self.stop.is_set():
                    self._record_error(exc)
                return

    def _record_error(self, error):
        with self._error_lock:
            if self.error is None:
                self.error = error

    def final_event(self, timeout):
        self.thread.join(timeout)
        with self._error_lock:
            error = self.error
        return EventObservation(
            "PENDING" if self.thread.is_alive() else "EVENT" if self.events else "ABSENT",
            self.events[-1] if self.events else None,
            str(error) if error is not None else None,
        )

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        try:
            self.stop.set()
            if self.thread.is_alive():
                try:
                    self.socket.shutdown(socket.SHUT_RDWR)
                except OSError as error:
                    self._record_error(error)
                self.thread.join(2)
                if self.thread.is_alive():
                    self._record_error(TimeoutError("shutdown event reader did not stop"))
        finally:
            self.socket.close()


@dataclass(frozen=True)
class EventObservation:
    state: str
    event: dict | None = None
    error: str | None = None


@dataclass(frozen=True)
class Shutdown:
    status: str
    exit_code: int | None
    event: dict | None
    event_state: str | None = None
    monitor_error: str | None = None


def shutdown(os_name, proc, monitor, *, run_command=None, force=None, timeout=420,
             force_timeout=10, event_timeout=2, clock=time.monotonic, sleep=time.sleep,
             restart=False):
    """Pass run_command=None when the helper initiates shutdown itself.

    Use restart=True to require a guest reset from a reboot=shutdown boot.
    The force callback requests a bounded host stop. Return False if it
    observes the process has already exited without sending a stop request.
    This function waits separately for the process to report exit.
    """
    if os_name not in COMMANDS or min(timeout, force_timeout, event_timeout) < 0:
        raise ValueError("invalid shutdown parameters")

    def wait(deadline):
        while (code := proc.poll()) is None:
            remaining = deadline - clock()
            if remaining <= 0:
                break
            sleep(min(0.5, remaining))
        return code

    deadline = clock() + timeout
    if run_command is not None and proc.poll() is None:
        run_command(COMMANDS[os_name])
    code = wait(deadline)
    status = None
    if code is None:
        if force is None:
            status = "TIMEOUT"
        elif (code := proc.poll()) is None:
            try:
                requested = force() is not False
            except ProcessLookupError:
                code = proc.poll()
                if code is None:
                    raise
            else:
                code = wait(clock() + force_timeout)
                if code is None:
                    status = "FORCE-FAILED"
                elif requested:
                    status = "FORCED"
    observation = monitor.final_event(event_timeout if code is not None else 0)
    if status is None:
        status = "UNCONFIRMED"
        if restart:
            if clean_restart(code, observation.event):
                status = "GUEST-RESET"
        elif confirmed_guest(code, observation.event):
            status = "GUEST-SHUTDOWN"
    return Shutdown(status, code, observation.event, observation.state, observation.error)


def confirmed_guest(code, event):
    if type(code) is not int or not isinstance(event, dict):
        return False
    data = event.get("data")
    return event.get("event") == "SHUTDOWN" and isinstance(data, dict) and data.get("reason") == "guest-shutdown"


def clean_guest(code, event):
    return code == 0 and confirmed_guest(code, event)


def clean_restart(code, event):
    if type(code) is not int or code != 0 or not isinstance(event, dict):
        return False
    data = event.get("data")
    return (event.get("event") == "SHUTDOWN" and isinstance(data, dict)
            and data.get("guest") is True and data.get("reason") == "guest-reset")
