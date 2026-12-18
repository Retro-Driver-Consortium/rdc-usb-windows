"""Require a confirmed active window before sending input.

Every key the host sends to a guest (qemuguest.send_chord / send_text /
console_keys) must follow a confirmation that the window which will receive it
is the expected one: the ACTIVE window's title bar text (98 SE: the navy/blue
active caption; XP: the Luna active caption) is read from the screen and
matched exactly against reference masks taken from earlier screendumps of the
same guests (see REFS). A confirmation is single-use and expires after
CONFIRM_TTL seconds. A key sent without one is not sent: the guard raises
Unconfirmed, whose message starts with 'RIG:' so the leg ends as a rig problem,
never as a driver verdict.

The shell's meta_l-r (Win+R) hotkey is allowed only when no classifier dialog
is on the screen and the screen is not a full-screen text mode (where the
key would go to a DOS VM). What it opens must then be confirmed as 'Run'
before any text or Enter is sent (run_box). XP also requires the Run
dialog's Open field because a setup error can have the same caption.

At the send boundary the guard reads the screen again: a stop page withholds
the key (StopSeen, with that screen), and an armed target that no longer
holds the focus refuses it. Text goes one character at a time, each checked
the same way.
"""
import hashlib
import threading
import time

CONFIRM_TTL = 3.0

# Canonical title-mask SHA-1 to caption.
REFS = {}
XP_SETUP_TITLE_REFS = {
    '74c77f54760d748e354ca653f858e29f745b1750': 'E',  # xp-run-cannot-find-e.png
}

_lock = threading.Lock()
_armed = {}      # port -> (deadline, title, what, check, scratch)
_log = []        # every key decision: (time, port, key, verdict)
_screens = None
_q = None
_stop_page = None   # screen -> true for a stop page (watch_stops)


class Unconfirmed(RuntimeError):
    pass


class StopSeen(Unconfirmed):
    """A stop page was on the screen at the send boundary. No key was sent."""
    def __init__(self, message, screen=None):
        super().__init__(message)
        self.screen = screen


def watch_stops(predicate):
    """Withhold every key while predicate(screen) finds a stop page (None: off)."""
    global _stop_page
    _stop_page = predicate


def white(c):
    return c[0] >= 230 and c[1] >= 230 and c[2] >= 230


def xp_caption(c):
    """XP Luna active caption blue (inactive captions and the Bliss sky are lighter)."""
    return c[0] <= 8 and 70 <= c[1] <= 118 and c[2] >= 220


def xp_screen(s):
    """An XP (Luna) screen: its taskbar, the bottom rows, is blue; 98 SE's is grey."""
    y = s.h - 12
    blue = sum(1 for x in range(0, s.w, 8) if s.px(x, y)[2] >= 180 and s.px(x, y)[0] <= 90)
    return blue * 8 * 2 >= s.w


def _band_98(s):
    tb = _screens.titlebar(s)
    if not tb:
        return None
    y, a, b = tb
    return y, min(s.h, y + 18), a, b


def _xp_desktop_taskbar(s):
    """Match the Start button and adjacent Luna taskbar without reading text."""
    return s.w >= 200 and s.h >= 200 and all(
        s.px(x, s.h - dy) == color for x, dy, color in (
            (80, 24, (68, 155, 68)), (80, 10, (71, 171, 71)),
            (100, 29, (56, 136, 233)), (100, 4, (37, 97, 222))))


def _xp_has_active_caption(s):
    colors = ((1, (61, 149, 255)), (12, (0, 85, 229)), (23, (3, 110, 255)))
    strip = bytes(colors[1][1]) * 32
    offset = s.rgb.find(strip)
    while offset >= 0:
        y, x = divmod(offset // 3, s.w)
        top = y - 12
        if offset % 3 == 0 and x + 32 <= s.w and 0 <= top < s.h - 40 and all(
                s.px(col, top + dy) == color for dy, color in colors for col in range(x, x + 32)):
            return True
        offset = s.rgb.find(strip, offset + 1)
    return False


def _inactive_xp_caption(c):
    return 120 <= c[0] <= 130 and 147 <= c[1] <= 169 and 221 <= c[2] <= 233


_SCANS = {}


def _scanned(s, name, scan, *args):
    """scan(s, *args), remembered by the screen's pixels: the guards read one
    screen several times (confirm, recheck, wait) and the scan is pure Python
    over every pixel. Keyed by content, so a changed screen is scanned again."""
    key = (name, s.w, s.h, s.digest()) + args
    if key not in _SCANS:
        if len(_SCANS) >= 64:
            _SCANS.clear()
        _SCANS[key] = scan(s, *args)
    return _SCANS[key]


def _band_xp(s, color=xp_caption, min_width=150):
    return _scanned(s, 'band_xp', _scan_band_xp, color, min_width)


def _scan_band_xp(s, color, min_width):
    # The taskbar (the bottom 40 rows) is of the caption blue too: never a caption.
    for y in range(0, s.h - 40):
        x = 0
        while x < s.w:
            if not color(s.px(x, y)):
                x += 1
                continue
            a = x
            while x < s.w and color(s.px(x, y)):
                x += 1
            if x - a >= min_width:
                y1 = y
                while y1 < s.h and y1 - y < 30:
                    n = sum(1 for xx in range(a, x, 3) if color(s.px(xx, y1)))
                    if n * 3 * 10 < (x - a) * 3:      # under 30 % caption colour: the band ended
                        break
                    y1 += 1
                if y1 - y >= 10:
                    return y, y1, a, x - 1
    return None


def title_mask(s):
    return _scanned(s, 'title_mask', _scan_title_mask)


def _scan_title_mask(s):
    """The canonical mask of the active title's text, or None when no active
    caption is found. The largest cluster of white pixels in the caption band
    (clusters split by 10 or more empty columns; the right 70 pixels, where the
    caption buttons are, left out), cropped to its bounding box, rows joined
    by '/'."""
    band = _band_xp(s)
    if band is None and not xp_screen(s):
        band = _band_98(s)
    if band is None:
        return None
    y0, y1, a, b = band
    right = max(a, b - 70)
    cols = [x for x in range(a, right) if any(white(s.px(x, y)) for y in range(y0, y1))]
    if not cols:
        return ''
    clusters, cur = [], [cols[0]]
    for x in cols[1:]:
        if x - cur[-1] > 10:
            clusters.append(cur)
            cur = [x]
        else:
            cur.append(x)
    clusters.append(cur)
    best = max(clusters, key=lambda c: sum(1 for x in c for y in range(y0, y1) if white(s.px(x, y))))
    lo, hi = best[0], best[-1]
    rows = [''.join('1' if white(s.px(x, y)) else '0' for x in range(lo, hi + 1)) for y in range(y0, y1)]
    top = next(i for i, r in enumerate(rows) if '1' in r)
    bottom = max(i for i, r in enumerate(rows) if '1' in r)
    return '/'.join(rows[top:bottom + 1])


def text_mode(s):
    return (s.w, s.h) in ((720, 400), (640, 400), (720, 350))


def active_title(s):
    """The active window's title from REFS, '?<sha1 prefix>' for an unknown one,
    or None when no active caption is on the screen."""
    m = title_mask(s)
    if m is None:
        return None
    h = hashlib.sha1(m.encode('ascii')).hexdigest()
    return REFS.get(h, '?' + h[:10])


def _xp_patch(s, x, y, w, h, text=False):
    """Fingerprint fixed dialog features, relative to the active caption."""
    pixels = (s.px(xx, yy) for yy in range(y, y + h) for xx in range(x, x + w))
    data = bytes(p == (0, 0, 0) for p in pixels) if text else bytes(v for p in pixels for v in p)
    return hashlib.sha1(data).hexdigest()


def _xp_run_dialog(s, band):
    y, _, x, right = band
    # xp-run.png: 340-pixel caption band, "Open:" label and combo-box
    # border. The editable text, selection and button focus can all change.
    if right - x + 1 != 340 or y + 106 >= s.h:
        return False
    border = (127, 157, 185)
    if any(s.px(x + dx, y + 86) != border for dx in (54, 180, 310)):
        return False
    if any(s.px(x + dx, y + 106) != border for dx in (54, 310)):
        return False
    middle = s.px(x + 180, y + 106)
    if middle != border:
        # xp-run-autocomplete.png: the white list covers the middle of
        # the lower border, with a black frame between the outer probes.
        if middle != (255, 255, 255) or any(s.px(x + dx, y + 106) != (0, 0, 0) for dx in (56, 307)):
            return False
    return _xp_patch(s, x + 9, y + 89, 31, 15, text=True) == '068bbb5b31dbeb53a33dd327cce33c21f3ab2ef8'


def _xp_setup_error(s, band, title):
    y, _, x, right = band
    width = right - x + 1
    if title == 'Run':
        # xp-run-unavailable.png. Skip the drive letter in the message.
        height, ok_row, msg_x, msg_width = 129, 100, 79, 152
        message = 'b2fed6f62150f9097bd83613faed9a183766262c'
        ok_label = 'e73cf031447a4978bab202ad137f0e77bfcdac55'
    elif title == 'E':
        # xp-run-cannot-find-e.png. The observed missing name is also in the caption.
        height, ok_row, msg_x, msg_width = 122, 93, 60, 118
        message = '906c007a5e0485b4a18c6f7c83882e12246922e6'
        ok_label = '383fc354a22bc11c570955ad989d87dc87cb3184'
    else:
        return False
    return (width >= 600 and y + height < s.h
            and s.px(x + 100, y + height) == (0, 19, 140)
            and _xp_patch(s, x + 9, y + 37, 34, 33) == '118a1196bd012e1fcabc139a8dd7d181d7c8a1a9'
            and _xp_patch(s, x + msg_x, y + 38, msg_width, 13, text=True) == message
            and _xp_patch(s, x + width // 2 - 10, y + ok_row, 20, 14, text=True) == ok_label)


def xp_setup_window(s):
    """Identify the active XP Run dialog, known setup errors, or a clear desktop."""
    title = active_title(s)
    if title is None and _shell_ready(s, title, xp=True):
        return 'XP desktop'
    if title in ('Run', 'E'):
        band = _band_xp(s)
        if band is not None:
            if title == 'Run' and _xp_run_dialog(s, band):
                return 'Run'
            if _xp_setup_error(s, band, title):
                return 'XP unavailable location' if title == 'Run' else 'XP cannot find E'
        return 'unrecognized XP window titled ' + title
    return title


def me_setup_window(s):
    """Recognize active Me Run when AutoComplete splits its caption."""
    title = active_title(s)
    # me-run-autocomplete.png: the left caption and Open label still match
    # the shared Run template. Check the right active caption and the list's
    # bottom edge at the edit field as well. List contents and typed text vary.
    boxes = ((321, 286, 34, 23), (68, 369, 253, 1), (321, 369, 18, 18))
    digest = 'be8953e7a26d285d0e1edf7e28580dc83ae4cc5cd0b614511d1287dcb876e17f'
    if (title is None and (s.w, s.h) == (640, 480)
            and _screens.patch_matches(s, 0, 0, boxes, digest)
            and _screens.input_match(s, 'run')):
        return 'Run'
    return title


def _wait_window(port, scratch, titles, what, wait, log, identify):
    deadline = time.monotonic() + wait
    moved = False
    while True:
        try:
            s = _q.grab(port, scratch)
            seen = identify(s)
        except Exception as exc:
            seen = 'unreadable (%s)' % exc
            s = None
        if seen in titles:
            return seen
        if s is not None and seen is not None and not moved:
            moved = True
            try:
                _q.hmp(port, 'mouse_move 400 400', timeout=5)
            except Exception:
                pass
            time.sleep(0.5)
            continue
        if time.monotonic() >= deadline:
            if log:
                log('keyguard: %s not confirmed: active window %r, wanted %s' % (what, seen, '/'.join(titles)))
            return None
        time.sleep(1.0)


def _arm(port, target, what, check=None, scratch=None):
    """Arm one key for target. check(screen) must still hold when it is sent."""
    with _lock:
        _armed[port] = (time.monotonic() + CONFIRM_TTL, target, what, check, scratch)


def confirm(port, scratch, titles, what, wait=0.0, log=None, identify=active_title):
    """Poll for an expected active window and arm one key if confirmed."""
    if isinstance(titles, str):
        titles = (titles,)
    with _lock:
        _armed.pop(port, None)
    seen = _wait_window(port, scratch, titles, what, wait, log, identify)
    if seen is not None:
        _arm(port, seen, what, lambda s: identify(s) == seen, scratch)
    return seen


def require(port, scratch, titles, what, wait=0.0, log=None, identify=active_title):
    """confirm(), or end the leg as RIG."""
    t = confirm(port, scratch, titles, what, wait, log, identify)
    if t is None:
        raise Unconfirmed('RIG: %s: the expected window (%s) was not confirmed; no key sent'
                          % (what, '/'.join((titles,) if isinstance(titles, str) else titles)))
    return t


def _shell_ready(s, title, xp=False):
    if text_mode(s) or title not in (None, 'Run'):
        return False
    if xp:
        if not xp_screen(s):
            return False
        if title == 'Run':
            band = _band_xp(s)
            if band is None or not _xp_run_dialog(s, band):
                return False
        elif (not _xp_desktop_taskbar(s) or _xp_has_active_caption(s)
              or _band_xp(s, min_width=90) or _band_xp(s, _inactive_xp_caption, min_width=90)):
            return False
        return not (_screens.xp_logo(s, True) or _screens.fnh_navy(s) >= 20)
    return (_screens.dialog98(s, recognize_restart=True, recognize_insert_disk=True) == 'other'
            and not _screens.blue_message(s)
            and (s.w < 800 or not (_screens.xp_logo(s, True) or _screens.fnh_navy(s) >= 20)))


def _run_retry_desktop_98(s):
    # RC8 98se-load-clean ended its first Run wait at the desktop with
    # Recycle Bin selected. Reuse the stock desktop's clock exclusion.
    size, boxes, digest = _screens.FIXED_TEMPLATES['desktop-98se']
    selected = '77b73b99c06aac0bfd7b60291c61ad1bc87d3ad693902af1e48f0bc491a75186'
    return (s.w, s.h) == size and (
        _screens.patch_matches(s, 0, 0, boxes, digest)
        or _screens.patch_matches(s, 0, 0, boxes, selected))


def shell_ready(port, scratch, xp=None, *, retry_98=False, check_fault=None):
    """Check for a clear shell or genuine Run dialog and arm only Win+R."""
    try:
        s = _q.grab(port, scratch)
    except Exception:
        return False
    if check_fault is not None:
        check_fault(s)
    if xp is None:
        xp = xp_screen(s)

    def ready(now):
        return ((not retry_98 or _run_retry_desktop_98(now))
                and _shell_ready(now, active_title(now), xp))

    if not ready(s):
        return False
    _arm(port, '<shell>', 'Win+R', ready, scratch)
    return True


def recover_xp_setup(port, scratch, log):
    """Dismiss at most one known setup error and the Run dialog it leaves."""
    def need(expected, what):
        seen = _wait_window(port, scratch, expected, what, 5, log, xp_setup_window)
        if seen is None:
            raise Unconfirmed('RIG: %s: active window not recognized as %s; no key sent'
                              % (what, '/'.join(expected)))
        return seen

    def send(seen, key, what):
        _arm(port, seen, what, lambda s: xp_setup_window(s) == seen, scratch)
        _q.send_chord(port, key)
        log('keyguard: %s confirmed; sent %s' % (seen, key))

    errors = ('XP unavailable location', 'XP cannot find E')
    run_or_desktop = ('Run', 'XP desktop')
    seen = need(errors + run_or_desktop, 'after failed XP setup attempt')
    if seen in errors:
        send(seen, 'ret', 'dismiss XP setup error')
        seen = need(run_or_desktop, 'after dismissing XP setup error')
    if seen == 'Run':
        send(seen, 'esc', 'close XP Run dialog')
        need(('XP desktop',), 'after closing XP Run dialog')


def switch_window(port, scratch, titles, what, log):
    """Switch from a known active XP window and confirm the intended destination."""
    if isinstance(titles, str):
        titles = (titles,)
    source = confirm(port, scratch, tuple(REFS.values()), 'before window switch: ' + what,
                     log=log)
    if source is None or source in titles:
        return source
    _q.send_chord(port, 'alt-tab')
    time.sleep(2)
    return confirm(port, scratch, titles, 'after window switch: ' + what, wait=3, log=log)


def _guard(port, key):
    with _lock:
        armed = _armed.pop(port, None)
    if armed is None or armed[0] < time.monotonic():
        _log.append((time.time(), port, key, 'REFUSED'))
        raise Unconfirmed('RIG: key %r refused by the keyguard: no confirmed target window' % (key,))
    if (armed[1] == '<shell>') != (key == 'meta_l-r'):
        _log.append((time.time(), port, key, 'REFUSED'))
        reason = ('Win+R requires a shell check' if key == 'meta_l-r'
                  else 'a shell check only authorizes Win+R')
        raise Unconfirmed('RIG: key %r refused: %s' % (key, reason))
    _recheck(port, armed, key)
    _log.append((time.time(), port, key, 'to %s (%s)' % (armed[1], armed[2])))
    return armed


def _recheck(port, armed, key):
    """Read the screen at the send boundary: no stop page, the same target active."""
    _, target, _, check, scratch = armed
    if scratch is None or check is None:
        _log.append((time.time(), port, key, 'REFUSED'))
        raise Unconfirmed('RIG: key %r refused: no live target check' % (key,))
    try:
        s = _q.grab(port, scratch)
        if s is None:
            raise ValueError('no screen returned')
    except Exception as exc:
        _log.append((time.time(), port, key, 'REFUSED'))
        raise Unconfirmed('RIG: key %r refused: the screen could not be read again (%s)' % (key, exc))
    if _stop_page is not None and _stop_page(s):
        _log.append((time.time(), port, key, 'WITHHELD (stop page)'))
        raise StopSeen('RIG: key %r withheld: a stop page is on the screen' % (key,), s)
    if not check(s):
        _log.append((time.time(), port, key, 'REFUSED'))
        raise Unconfirmed('RIG: key %r refused: %s no longer holds the focus' % (key, target))


def install(q, screens, refs):
    """Wire the guard into qemuguest (idempotent)."""
    global _q, _screens
    _q, _screens = q, screens
    _SCANS.clear()
    REFS.clear()
    REFS.update(refs)
    REFS.update(XP_SETUP_TITLE_REFS)
    for name in ('send_chord', 'send_text', 'console_keys'):
        send = getattr(q, name)
        if not getattr(send, '_stress_guarded', False):
            setattr(q, name, _guarded(send, name))


def _guarded(send, name):
    def checked(port, *args, **kwargs):
        if name == 'send_text':
            # One confirmation, then the same checks again before every character.
            armed = _guard(port, name)
            text, rest = args[0], args[1:]
            for index, char in enumerate(text):
                if index:
                    _recheck(port, armed, name)
                send(port, char, *rest, **kwargs)
            return None
        key = args[0] if name == 'send_chord' else name
        _guard(port, key)
        return send(port, *args, **kwargs)
    checked._stress_guarded = True
    return checked


def decisions():
    return list(_log)

def arm_verified(port, title, action, scratch=None, check=None):
    """Arm one action after the caller matched the active dialog on screen.

    The screen is read again at the send boundary: a stop page
    withholds the key, and check(screen) must still find the dialog.
    """
    _arm(port, title, action, check, scratch)


def xp_caption_band(screen):
    return _band_xp(screen)
