"""The guest's screen read over QEMU's VNC server into memory, with no file
written: stage 3 of run_f6install.py judges graphical Setup's screens this
way from the moment the product key is typed, so that no image of the key
page is ever written (tests/guests/bases/README.md, "The product key").

One connection per screen: RFB 3.8, security type None, a shared session,
32-bit true colour (red at bit 16, green 8, blue 0, little-endian), the raw
encoding only, one full (not incremental) update request. A new connection
each time takes the screen's size as it is now, so a mode change between
two screens needs nothing more. Python 3 standard library only.
"""

import socket
import struct


class RfbError(Exception):
    pass


def _exact(s, n):
    b = bytearray()
    while len(b) < n:
        chunk = s.recv(n - len(b))
        if not chunk:
            raise RfbError('the VNC server closed the connection')
        b.extend(chunk)
    return bytes(b)


PIXEL_FORMAT = struct.pack('>BBBBHHHBBB3x', 32, 24, 0, 1, 255, 255, 255, 16, 8, 0)


def grab(port, timeout=20.0):
    """The screen now: (width, height, rgb), rgb three bytes a pixel, rows
    top to bottom."""
    s = socket.create_connection(('127.0.0.1', port), timeout)
    try:
        s.settimeout(timeout)
        ver = _exact(s, 12)
        if not ver.startswith(b'RFB 003.'):
            raise RfbError('not an RFB server')
        s.sendall(b'RFB 003.008\n')
        n = _exact(s, 1)[0]
        if n == 0:
            ln = struct.unpack('>I', _exact(s, 4))[0]
            raise RfbError('refused: %s' % _exact(s, ln).decode('ascii', 'replace'))
        types = _exact(s, n)
        if 1 not in types:
            raise RfbError('no security type None offered')
        s.sendall(b'\x01')
        if struct.unpack('>I', _exact(s, 4))[0] != 0:
            raise RfbError('security handshake failed')
        s.sendall(b'\x01')
        w, h = struct.unpack('>HH', _exact(s, 4))
        _exact(s, 16)
        ln = struct.unpack('>I', _exact(s, 4))[0]
        _exact(s, ln)
        s.sendall(b'\x00\x00\x00\x00' + PIXEL_FORMAT)
        s.sendall(struct.pack('>BBHi', 2, 0, 1, 0))
        s.sendall(struct.pack('>BBHHHH', 3, 0, 0, 0, w, h))
        fb = bytearray(w * h * 4)
        covered = 0
        while covered < w * h:
            kind = _exact(s, 1)[0]
            if kind == 0:
                rects = struct.unpack('>xH', _exact(s, 3))[0]
                for _ in range(rects):
                    x, y, rw, rh, enc = struct.unpack('>HHHHi', _exact(s, 12))
                    if enc != 0:
                        raise RfbError('encoding %d not asked for' % enc)
                    if x + rw > w or y + rh > h:
                        raise RfbError('a rectangle outside the screen')
                    data = _exact(s, rw * rh * 4)
                    for r in range(rh):
                        o = ((y + r) * w + x) * 4
                        fb[o:o + rw * 4] = data[r * rw * 4:(r + 1) * rw * 4]
                    covered += rw * rh
            elif kind == 2:
                pass
            elif kind == 3:
                ln = struct.unpack('>3xI', _exact(s, 7))[0]
                _exact(s, ln)
            else:
                raise RfbError('message type %d not expected' % kind)
    finally:
        s.close()
    rgb = bytearray(w * h * 3)
    rgb[0::3] = fb[2::4]
    rgb[1::3] = fb[1::4]
    rgb[2::3] = fb[0::4]
    return w, h, bytes(rgb)
