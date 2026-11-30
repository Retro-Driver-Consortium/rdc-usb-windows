"""Relative USB pointer navigation; pure image work above the QMP adapter."""
import os
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tray'))
import tray_check as tc  # noqa: E402


BUILD_SHADES = ((0, 255, 0), (255, 0, 0))
# Occupied columns per row of the 16-pixel mark, relative to its top left.
MARK_ROWS = ((2, 3), (1, 2, 3, 4), (0, 1, 2, 3, 4, 5),
             (), (), (), (0, 1, 2, 3, 4, 5))
MARK_PIXELS = sum(map(len, MARK_ROWS))
MAX_MOVES = 25
TOLERANCE = 3


def changed(a, b):
    if (a.w, a.h) != (b.w, b.h):
        raise ValueError('screen size changed')
    return {(x, y) for y in range(a.h) for x in range(a.w)
            if a.px(x, y) != b.px(x, y)}


def pointer_shape(before, after, origin):
    """Learn the old arrow at the pinned hotspot from a separated move.

    Keep offsets from the known hotspot, not the bounding-box centre.
    The calibration move must clear this 24 by 32 pixel rectangle.
    """
    x0, y0 = origin
    shape = [(x - x0, y - y0, before.px(x, y))
             for y in range(y0, min(y0 + 32, before.h))
             for x in range(x0, min(x0 + 24, before.w))
             if before.px(x, y) != after.px(x, y)]
    if len(shape) < 8:
        raise RuntimeError('pointer shape not found at pinned corner')
    return shape


def find_pointer(before, after, shape, expected):
    """Match the learned arrow in the destination's changed region.

    A global difference box includes BOTH cursor positions and clock noise.
    Matching the old shape isolates the new cursor, including small moves
    where its two drawings overlap. No match or tied matches fail closed.
    """
    pixels = changed(before, after)
    candidates = set()
    # Several anchors allow the first pixels to overlap the old cursor.
    for ox, oy, colour in shape[::max(1, len(shape) // 4)]:
        for x, y in pixels:
            if after.px(x, y) == colour:
                candidates.add((x - ox, y - oy))
    found = []
    for x, y in candidates:
        if x < 0 or y < 0 or x >= after.w or y >= after.h:
            continue
        visible = [(x + ox, y + oy, c) for ox, oy, c in shape
                   if x + ox < after.w and y + oy < after.h]
        if len(visible) < 8:
            continue
        score = sum(after.px(xx, yy) == c for xx, yy, c in visible) / len(visible)
        evidence = sum((xx, yy) in pixels for xx, yy, c in visible)
        if score >= .95 and evidence >= 2:
            distance = abs(x - expected[0]) + abs(y - expected[1])
            found.append((score, -distance, (x, y)))
    found.sort(reverse=True)
    if not found or (len(found) > 1 and found[0][:2] == found[1][:2]):
        raise RuntimeError('pointer not isolated in screen difference')
    return found[0][2]


def correction(position, target, gain):
    """Counts per pixel, damped and bounded to reduce acceleration overshoot."""
    if max(abs(t - p) for p, t in zip(position, target)) <= TOLERANCE:
        return (0, 0)
    out = []
    for p, t, g in zip(position, target, gain):
        if g <= 0:
            raise ValueError('invalid pointer calibration')
        delta = t - p
        n = round(delta * g * .65)
        if delta and not n:
            n = 1 if delta > 0 else -1
        out.append(max(-80, min(80, n)))
    return tuple(out)


def mark(screen, overflow=False):
    """Find the centre of the generated 16-pixel tray icon, green then red."""
    x0 = max(0, screen.w - tc.TRAY_W)
    y0 = max(0, screen.h - (240 if overflow else tc.TRAY_H))
    for test in (tc.is_green, tc.is_red):
        pixels = {(x, y) for y in range(y0, screen.h) for x in range(x0, screen.w)
                  if test(screen.px(x, y))}
        boxes = []
        while pixels:
            group = {pixels.pop()}
            todo = list(group)
            while todo:
                x, y = todo.pop()
                # The bottom of the arrow and the bar are four rows apart.
                for dx in (-1, 0, 1):
                    for dy in range(-4, 5):
                        p = (x + dx, y + dy)
                        if p in pixels:
                            pixels.remove(p)
                            group.add(p)
                            todo.append(p)
            xs, ys = zip(*group)
            left, top = min(xs), min(ys)
            if (max(xs) - left, max(ys) - top) != (5, 6):
                continue
            expected = {(left + x, top + y) for y, row in enumerate(MARK_ROWS) for x in row}
            if group != expected:
                continue
            exact = sum(screen.px(x, y) in BUILD_SHADES for x, y in group)
            # The mark starts at (0, 7) inside the icon. Aim at its centre
            # so pointer tolerance still leaves the click within the icon.
            boxes.append(((left + 8, top + 1), exact))
        if len(boxes) == 1:
            return boxes[0][0]
        if boxes:
            own = [target for target, exact in boxes if exact * 2 >= MARK_PIXELS]
            if len(own) != 1:
                raise RuntimeError('ambiguous notification mark')
            return own[0]
    return None


def overflow_arrow(screen):
    """First small neutral triangle column at the tray's left edge.

    Match up-pointing filled triangles in either light or dark shell ink;
    larger icon components and the clock's thin strokes do not qualify.
    """
    candidates = []
    for light in (False, True):
        ink = set()
        for y in range(max(0, screen.h - 30), screen.h - 5):
            for x in range(max(0, screen.w - 240), screen.w - 45):
                c = screen.px(x, y)
                if max(c) - min(c) <= 25 and (min(c) >= 210 if light else max(c) <= 90):
                    ink.add((x, y))
        while ink:
            group = {ink.pop()}
            todo = list(group)
            while todo:
                x, y = todo.pop()
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        p = (x + dx, y + dy)
                        if p in ink:
                            ink.remove(p)
                            group.add(p)
                            todo.append(p)
            xs, ys = zip(*group)
            w, h = max(xs) - min(xs) + 1, max(ys) - min(ys) + 1
            rows = [sum(yy == y for xx, yy in group) for y in range(min(ys), max(ys) + 1)]
            if 5 <= w <= 11 and 3 <= h <= 6 and rows[0] <= 3 and rows[-1] >= w - 2 and rows == sorted(rows):
                candidates.append(((min(xs) + max(xs)) // 2, (min(ys) + max(ys)) // 2))
    if not candidates:
        raise RuntimeError('notification overflow arrow not found')
    return min(candidates)


class Pointer:
    """Thin adapter: QMP relative motion and a caller's retained q.grab shots."""
    def __init__(self, q, port, capture, note):
        self.q, self.port, self.capture, self.note = q, port, capture, note

    def move(self, dx, dy):
        self.q.qmp(self.port, 'input-send-event', {'events': [
            {'type': 'rel', 'data': {'axis': 'x', 'value': dx}},
            {'type': 'rel', 'data': {'axis': 'y', 'value': dy}}]})
        time.sleep(.2)

    def to(self, target):
        self.move(-32767, -32767)
        # Allow the large relative displacement to drain through USB reports.
        time.sleep(3)
        before = self.capture('pin')
        self.move(80, 80)
        after = self.capture('move-01')
        shape = pointer_shape(before, after, (0, 0))
        position = find_pointer(before, after, shape, (80, 80))
        if min(position) < 32:
            raise RuntimeError('calibration did not clear the pinned cursor')
        gain = (80 / position[0], 80 / position[1])
        for i in range(2, MAX_MOVES + 1):
            delta = correction(position, target, gain)
            self.note('pointer %s target %s counts %s gain %s' % (position, target, delta, gain))
            if delta == (0, 0):
                return
            self.move(*delta)
            before, after = after, self.capture('move-%02d' % i)
            expected = tuple(p + d / g for p, d, g in zip(position, delta, gain))
            new = find_pointer(before, after, shape, expected)
            gain = tuple(abs(d / (n - p)) if d and n != p else g
                         for d, n, p, g in zip(delta, new, position, gain))
            position = new
        if correction(position, target, gain) != (0, 0):
            raise RuntimeError('pointer did not converge in 25 moves')

    def click(self, button):
        if button not in ('left', 'right', 'double'):
            raise ValueError('unknown pointer button: ' + button)
        for _ in range(2 if button == 'double' else 1):
            try:
                self.q.qmp(self.port, 'input-send-event', {'events': [
                    {'type': 'btn', 'data': {'button': 'left' if button == 'double' else button, 'down': True}}]})
                time.sleep(.08)
            finally:
                self.q.qmp(self.port, 'input-send-event', {'events': [
                    {'type': 'btn', 'data': {'button': 'left' if button == 'double' else button, 'down': False}}]})
            time.sleep(.08)
