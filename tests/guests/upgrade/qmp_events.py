"""Persistent QMP lifecycle receipts for the upgrade rigs."""
from concurrent.futures import Future
from contextlib import suppress
import json
import socket
import threading


def shutdown_event(stream, resets=None):
    try:
        for line in stream:
            event = json.loads(line)
            if event.get("event") == "SHUTDOWN":
                return event
            if event.get("event") == "RESET" and resets is not None:
                resets.append(event)
    except ConnectionResetError:
        # Windows QEMU can reset this stream as it exits. An absent event
        # leaves the receipt unread even if the probe requested shutdown.
        pass
    return None


def watch_shutdown(sock, stream, stage, resets=None):
    # Drain events while QEMU is alive so the shutdown receipt does not
    # depend on reading the socket after Windows tears down the chardev.
    sock.settimeout(None)

    def disconnect():
        with suppress(OSError):
            sock.shutdown(socket.SHUT_RD)

    stage.callback(disconnect)
    event = Future()

    def read():
        try:
            event.set_result(shutdown_event(stream, resets))
        except Exception as exc:
            event.set_exception(exc)

    threading.Thread(target=read, daemon=True).start()
    return event
