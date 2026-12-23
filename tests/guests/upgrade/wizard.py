"""Recognize the active XP Found New Hardware wizard on the Luna desktop."""
import time

import qemuguest as q
from run_e0 import screens


XP_FNH_PANEL_ROWS = tuple(
    a * 82 + b'\xff' * 12
    for a in (b'\x00\x00\x00\x00\x00\x80', b'\x00\x00\x80\x00\x00\x00')
)


def xp_fnh_panel(s):
    """Find the top left of the XP Luna wizard's picture panel."""
    stride = s.w * 3
    for y in range(20, s.h - 359):
        row = s.rgb[y * stride:(y + 1) * stride]
        for pattern in XP_FNH_PANEL_ROWS:
            i = row.find(pattern)
            while i >= 0 and i // 3 + 496 <= s.w:
                x = i // 3
                if i % 3 == 0 and s.px(x + 5, y - 1) not in ((0, 0, 0), (0, 0, 128)):
                    return x, y
                i = row.find(pattern, i + 1)
    return None


def xp_fnh_next_drawn(s, x, y):
    """The Next (or Finish) button is on screen: its box is not bare dialog face.
    A wizard that XP is still painting shows Back without it and loses keys."""
    return any(s.px(x + dx, y + dy) != (236, 233, 216)
               for dy in range(331, 347) for dx in range(330, 398))


def xp_fnh_strip(s, x, y):
    """The left edge of the picture panel, which the command window leaves visible."""
    return b''.join(s.rgb[(row * s.w + x) * 3:(row * s.w + x + 18) * 3] for row in range(y, y + 300))


def xp_taskbar_waits(s):
    """A taskbar button is highlighted orange: a window wants an answer from behind another one."""
    n = 0
    for x in range(100, s.w - 130):
        r, g, b = s.px(x, s.h - 18)
        n += r > 190 and 90 < g < 190 and b < 100
    return n >= 60


def xp_fnh_update_page(s, x, y):
    """Recognize the Windows Update page by its three radio button rims."""
    rims = [s.px(x + 188, y + dy) for dy in (197, 217, 236)]
    return sum(r < 70 and b > g > r for r, g, b in rims) >= 2


def xp_fnh_no_update_selected(s, x, y):
    """The 'No, not this time' radio button has a green center when checked."""
    r, g, b = s.px(x + 194, y + 236)
    return g > r + 30 and g > b + 30


# The guests have no pointing device, so XP's pointer rests at the screen's
# centre; while Windows is busy it animates there (the hourglass), over the
# wizard's content. That box is left out when the content is compared.
XP_POINTER_BOX = (-16, 40)


def xp_fnh_content(s, x, y):
    """The wizard content and buttons, excluding the desktop, the taskbar and the pointer."""
    left, right = x + 165, x + 496
    px0, px1 = (max(left, s.w // 2 + XP_POINTER_BOX[0]), min(right, s.w // 2 + XP_POINTER_BOX[1]))
    py0, py1 = s.h // 2 + XP_POINTER_BOX[0], s.h // 2 + XP_POINTER_BOX[1]
    rows = []
    for row in range(y, y + 359):
        line = s.rgb[(row * s.w + left) * 3:(row * s.w + right) * 3]
        if py0 <= row < py1 and px0 < px1:
            a, b = (px0 - left) * 3, (px1 - left) * 3
            line = line[:a] + bytes(b - a) + line[b:]
        rows.append(line)
    return b''.join(rows)


class XPWatcher(screens.Watcher):
    seen = None  # (x, y, strip) of the wizard last seen whole
    raised = 0
    called = 0
    hidden_since = None
    cycled = 0

    def lookxp(self, screen):
        if screens.xp_logo_triangle(screen):
            name = self.keep(screen, "logo")
            if not screens.xp_logo_triangle(q.grab(self.port, self.scratch)):
                return
            q.send_chord(self.port, "alt-c", self.layout)
            self.log(f"XP signing prompt: Continue Anyway ({name})")
            time.sleep(3)
            return
        if screens.xp_fnh_no_driver(screen):
            self.cancel_xp_fnh_no_driver(screen)
            return
        panel = xp_fnh_panel(screen)
        if panel is None:
            self.last = None
            self.same = 0
            # Still open behind another window (the recipe's command window): bring it forward.
            if self.seen and self.raised < 10 and xp_fnh_strip(screen, *self.seen[:2]) == self.seen[2]:
                name = self.keep(screen, "fnh-covered")
                self.raised += 1
                q.send_chord(self.port, "alt-tab", self.layout)
                self.log(f"XP Found New Hardware wizard: alt-tab ({name})")
                time.sleep(3)
            elif self.called < 10 and xp_taskbar_waits(screen):
                # A signing prompt left under the command window after a wizard closed.
                name = self.keep(screen, "waiting")
                self.called += 1
                q.send_chord(self.port, "alt-tab", self.layout)
                self.log(f"XP window waits in the taskbar: alt-tab ({name})")
                time.sleep(3)
            elif self.seen and self.cycled < 12:
                # Seen before and out of sight for 10 s: whatever is in front, go round the windows.
                self.hidden_since = self.hidden_since or time.monotonic()
                if time.monotonic() - self.hidden_since >= 10:
                    self.hidden_since = None
                    self.cycled += 1
                    q.send_chord(self.port, "alt-esc", self.layout)
                    self.log(f"XP next window: alt-esc ({self.cycled})")
            return

        self.hidden_since = None
        x, y = panel
        self.seen = (x, y, xp_fnh_strip(screen, x, y))
        if not xp_fnh_next_drawn(screen, x, y):
            self.last, self.same = None, 0
            return
        self.raised = 0
        active = screen.px(x + 240, y - 20) == (0, 84, 227)
        content = (active, xp_fnh_content(screen, x, y))
        if content == self.last:
            self.same += 1
        else:
            self.last, self.same = content, 0
        if self.same >= 3:
            name = self.keep(screen, "fnh-stuck")
            raise RuntimeError(f"XP Found New Hardware wizard did not advance ({name})")

        layout = self.layout
        if not active:
            chord, delay = "alt-tab", 3
        elif xp_fnh_update_page(screen, x, y) and not xp_fnh_no_update_selected(screen, x, y):
            chord, delay = "alt-t", 2
            if self.same == 1:
                layout = "qwerty" if self.layout == "dvorak" else "dvorak"
        else:
            chord, delay = "ret", 8
        name = self.keep(screen, "fnh")
        live = q.grab(self.port, self.scratch)
        if (xp_fnh_panel(live) != panel
                or (live.px(x + 240, y - 20) == (0, 84, 227)) != active
                or xp_fnh_content(live, x, y) != content[1]):
            self.last, self.same = None, 0
            return
        q.send_chord(self.port, chord, layout)
        self.log(f"XP Found New Hardware wizard: {chord} ({name})")
        time.sleep(delay)
