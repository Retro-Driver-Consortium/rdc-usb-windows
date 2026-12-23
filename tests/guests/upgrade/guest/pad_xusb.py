# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
# Adapted from the package-set guest fixture f1/stage/pad_xusb.py.
"""One wired XUSB pad for the guest USB-redirection fixture.

USB redirection framing follows the installed usbredirproto.h. The guest
matches Microsoft's wired pad ID but there is no physical USB passthrough.
"""
import socket
import struct
import threading
import time

VID, PID = 0x045e, 0x028e
DEVICE = struct.pack('<BBHBBBBHHHBBBB', 18, 1, 0x0200, 255, 255, 255, 64,
                     VID, PID, 0x0114, 1, 2, 3, 1)
CONFIG = bytes([9, 2, 40, 0, 1, 1, 0, 0x80, 50,
                9, 4, 0, 0, 2, 255, 0x5d, 1, 0,
                8, 0x21, 0, 1, 1, 0x25, 0x81, 0x14,
                7, 5, 0x81, 3, 32, 0, 4,
                7, 5, 0x02, 3, 32, 0, 8])
STRINGS = ['', 'RDC QEMU fixture', 'Wired XUSB Gamepad', 'RDC-UPGRADE-01']
REPORT = bytes([0, 20]) + bytes(18)


def get_descriptor(value):
    kind, index = divmod(value, 256)
    if kind == 1:
        return DEVICE
    if kind == 2:
        return CONFIG
    if kind == 3 and index < len(STRINGS):
        body = STRINGS[index].encode('utf-16-le') if index else b'\x09\x04'
        return bytes([len(body) + 2, 3]) + body
    return None


class Pad:
    def __init__(self, port, trace):
        self.listener = socket.create_server(('127.0.0.1', port))
        self.listener.settimeout(35)
        self.trace = trace
        self.stop = threading.Event()
        self.attach = threading.Event()
        self.attached = threading.Event()
        self.error = None
        self.error_at = None
        self.orderly_end = None
        self.thread = threading.Thread(target=self.serve, daemon=True)
        self.thread.start()

    def close(self):
        self.stop.set()
        self.listener.close()
        self.thread.join(timeout=2)

    def serve(self):
        try:
            with self.listener.accept()[0] as conn, self.trace.open('w', encoding='ascii') as log:
                conn.settimeout(0.02)
                self.session(conn, log)
        except ConnectionResetError as exc:
            self.error = exc
            self.error_at = time.time()
        except OSError as exc:
            if not self.stop.is_set():
                self.error = exc
        except Exception as exc:
            self.error = exc

    def session(self, conn, log):
        wide = False
        caps = (1 << 1) | (1 << 4) | (1 << 5) | (1 << 6)

        def send(kind, body=b'', ident=0):
            conn.sendall(struct.pack('<IIQ' if wide else '<III', kind, len(body), ident) + body)

        send(0, b'rdc-upgrade-pad'.ljust(64, b'\0') + struct.pack('<I', caps))
        conf = streaming = 0
        next_report = 0
        buf = b''
        while not self.stop.is_set():
            try:
                chunk = conn.recv(65536)
                if not chunk:
                    return
                buf += chunk
            except ConnectionResetError:
                if not buf and self.attached.is_set() and (
                        self.stop.is_set() or (self.orderly_end and self.orderly_end())):
                    return
                raise
            except socket.timeout:
                pass
            while len(buf) >= (16 if wide else 12):
                header = 16 if wide else 12
                kind, size, ident = struct.unpack_from('<IIQ' if wide else '<III', buf)
                if size > 65536:
                    raise ValueError('usbredir oversized message')
                if len(buf) < header + size:
                    break
                body, buf = buf[header:header + size], buf[header + size:]
                if kind != 103:
                    print(kind, ident, body[:40].hex(), file=log, flush=True)
                if kind == 0:
                    caps &= struct.unpack_from('<I', body, 64)[0]
                    wide = bool(caps & (1 << 5))
                    while not self.attach.wait(0.1):
                        if self.stop.is_set():
                            return
                    itf = b''.join(bytes([v]) + bytes(31) for v in (0, 255, 0x5d, 1))
                    send(4, struct.pack('<I', 1) + itf)
                    ep_type = bytearray([255] * 32)
                    ep_interval = bytearray(32)
                    ep_max = [0] * 32
                    for slot, typ, interval, maximum in ((0, 0, 0, 64), (16, 0, 0, 64),
                                                          (2, 3, 8, 32), (17, 3, 4, 32)):
                        ep_type[slot], ep_interval[slot], ep_max[slot] = typ, interval, maximum
                    ep = ep_type + ep_interval + bytes(32)
                    if caps & (1 << 4):
                        ep += struct.pack('<32H', *ep_max)
                    send(5, ep)
                    device = struct.pack('<BBBBHHH', 1, 255, 255, 255, VID, PID, 0x0114)
                    send(1, device if caps & (1 << 1) else device[:-2])
                    self.attached.set()
                elif kind == 3:
                    conf = streaming = 0
                elif kind in (6, 7):
                    if kind == 6:
                        conf, streaming = body[0], 0
                    send(8, bytes([0, conf]), ident)
                elif kind in (9, 10):
                    send(11, bytes([0, body[0], 0]), ident)
                elif kind in (15, 16):
                    streaming = body[0] if kind == 15 else 0
                    send(17, bytes([0, body[0]]), ident)
                elif kind == 100:
                    ep, req, typ, _, value, index, length = struct.unpack_from('<BBBBHHH', body)
                    reply = b''
                    status = 0
                    if typ & 128:
                        reply = get_descriptor(value) if req == 6 and typ == 0x80 else bytes(length)
                        if reply is None:
                            reply, status = b'', 4
                        reply = reply[:length]
                    send(100, struct.pack('<BBBBHHH', ep, req, typ, status, value, index,
                                          len(reply) if typ & 128 else length) + reply, ident)
                elif kind == 103:
                    ep, _, length = struct.unpack_from('<BBH', body)
                    data = REPORT[:length] if ep & 128 else b''
                    send(103, struct.pack('<BBH', ep, 0, len(data) if ep & 128 else length) + data, ident)
            now = time.monotonic()
            if streaming and now >= next_report:
                send(103, struct.pack('<BBH', streaming, 0, len(REPORT)) + REPORT)
                next_report = now + 0.05
