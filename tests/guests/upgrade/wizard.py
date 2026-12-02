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


def xp_fnh_update_page(s, x, y):
    """Recognize the Windows Update page by its three radio button rims."""
    rims = [s.px(x + 188, y + dy) for dy in (197, 217, 236)]
    return sum(r < 70 and b > g > r for r, g, b in rims) >= 2


def xp_fnh_no_update_selected(s, x, y):
    """The 'No, not this time' radio button has a green center when checked."""
    r, g, b = s.px(x + 194, y + 236)
    return g > r + 30 and g > b + 30


def xp_fnh_content(s, x, y):
    """The wizard content and buttons, excluding the desktop and taskbar."""
    return b''.join(s.rgb[(row * s.w + x + 165) * 3:(row * s.w + x + 496) * 3]
                    for row in range(y, y + 359))


class XPWatcher(screens.Watcher):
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
            return

        x, y = panel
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
