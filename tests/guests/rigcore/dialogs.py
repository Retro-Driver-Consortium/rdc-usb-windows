"""Foreground window observations and guarded keyboard input."""
from dataclasses import dataclass
from hashlib import sha1, sha256
from pathlib import Path
from tempfile import mkdtemp
from subprocess import SubprocessError
import time

import qemuguest
from stress.keyguard import _band_xp, _xp_run_dialog
from .templates import run_desktop, screens


@dataclass(frozen=True)
class Window:
    screen: object
    title: str
    body: object
    text: str
    position: tuple | None = None
    trusted: bool = True

    @property
    def identity(self):
        return self.title, self.position, self.body.digest() if self.body is not None else None


# relgates upgrade/x98/keyguard.py:97,265; pullcopy
# cand/fix7/stage/pullscreen.py:38,103. Each detector must prove foreground
# and return the title and its cropped body from the same screenshot.
def observe(grab, foreground, ocr):
    """Foreground returns (title, body) or (title, body, frame position).

    A detector can return ("Desktop", None) after matching a bare desktop.
    foreground9x identifies windows only.
    """
    try:
        screen = grab()
    except (OSError, ValueError, IndexError, qemuguest.QmpError):
        screen = None
    unknown = Window(screen, "", None, "", trusted=False)
    if screen is None:
        return unknown
    try:
        active = foreground(screen)
        if not isinstance(active, (tuple, list)) or len(active) not in (2, 3):
            return unknown
        title, body, *positions = active
        if not isinstance(title, str):
            return unknown
    except (OSError, ValueError, RuntimeError, SubprocessError):
        return unknown
    try:
        text = ocr(body) if body is not None else ""
    except (OSError, ValueError, RuntimeError, SubprocessError):
        text = None
    has_text = isinstance(text, str)
    return Window(screen, title, body, text if has_text else "",
                  positions[0] if positions else None, trusted=bool(title.strip()) and has_text)


def observe_run(guest, grab):
    """Read the active Run caption and Open field from a single frame."""
    def foreground(screen):
        origin = screens.window_match(screen, "run")
        if origin is None:
            return None
        if guest == "xp":
            band = _band_xp(screen)
            if band is None:
                return None
            y, body_top, left, right = band
            # Match the active Luna caption, Open label and record 0150 field.
            if origin != (left + 1, y + 5) or not _xp_run_dialog(screen, band):
                return None
            return "Run", crop(screen, left, body_top, right + 1, y + 107), origin
        if guest in ("98se", "98se-sl", "me"):
            active = foreground9x(screen, None)
            if active is None:
                return None
            _, body, (left, top) = active
            # Both classic templates include the active caption and Open label.
            # The top edge and inset leave room for the AutoComplete list below.
            if (body is not None and origin == (left + 3, top)
                    and body.w > 303 and body.h > 81
                    and all(body.px(x, 62) == (0, 0, 0)
                            and body.px(x, 63) == (255, 255, 255)
                            for x in (63, 183, 303))):
                return "Run", body, origin
        return None

    return observe(grab, foreground, lambda body: "")


def open_run(guest, grab, press, *, console=False, start_menu=None, timeout=5,
             desktop=None, monotonic=time.monotonic, sleep=time.sleep):
    """Return a verified Run window or None. Press only shell navigation keys.

    start_menu(frame) must confirm the active Start menu and its Run
    accelerator R. A desktop predicate can supply a stricter or
    guest-specific shell check. Reobserve Run before each later input.
    """
    def refresh():
        return observe_run(guest, grab)

    def on_desktop(window):
        if window.screen is None:
            return False
        if desktop is not None:
            return desktop(window.screen)
        return run_desktop(window.screen, guest, console=console)

    def is_run(observed):
        return observed.title == "Run"

    def wait_for(matches):
        deadline = monotonic() + timeout
        while True:
            window = refresh()
            if matches(window):
                return window
            remaining = deadline - monotonic()
            if remaining <= 0:
                return None
            sleep(min(0.25, remaining))

    window = wait_for(lambda observed: observed.screen is not None)
    if window is None:
        return None
    if is_run(window):
        return window
    if not on_desktop(window):
        return None

    press("meta_l-r")
    window = wait_for(is_run)
    if window is not None:
        return window
    window = refresh()
    if is_run(window):
        return window
    if start_menu is None or not on_desktop(window):
        return None

    def menu_open(observed):
        return (observed.title == "" and observed.screen is not None
                and start_menu(observed.screen))

    # xHCI98 scripts/vm-matrix/lib/legwin.ps1, Open-LegRunBox (98 SE/ME).
    press("ctrl-esc")
    if wait_for(menu_open) is None:
        return None
    press("r")
    return wait_for(is_run)


def run_input(guest, grab, send, value):
    """Send one Run key or character after a fresh foreground check."""
    if observe_run(guest, grab).title != "Run":
        return False
    send(value)
    return True


def capture_unknown(window, directory, *, ocr=None):
    """Save the full frame, observed title and available OCR, even on OCR failure."""
    if window.screen is None:
        return []
    root = Path(directory)
    root.mkdir(parents=True, exist_ok=True)
    dest = Path(mkdtemp(prefix="dialog-", dir=root))
    shot, caption, transcript = (dest / name for name in ("screen.png", "title.txt", "ocr.txt"))
    qemuguest.write_png(shot, window.screen)
    caption.write_text(window.title or "foreground title unavailable", encoding="utf-8")
    text = window.text
    if not text and ocr is not None:
        try:
            text = ocr(window.body if window.body is not None else window.screen)
        except (OSError, ValueError, RuntimeError, SubprocessError):
            text = "ocr unavailable"
    transcript.write_text(text or ("ocr found no text" if ocr else "ocr unavailable"), encoding="utf-8")
    return [path.relative_to(root).as_posix() for path in (shot, caption, transcript)]


def guarded_key(window, refresh, press, key):
    """Check the active title and body again immediately before one key."""
    if not window.trusted or not window.title or window.body is None:
        return False
    current = refresh()
    if not current.trusted or current.identity != window.identity:
        return False
    press(key)
    return True


# Grid patches above the tray, excluding clock changes. The averaged
# cells establish recurrence and supply no click target.
VISTA_TRAY_PATCHES = {
    # Vista x86 relrig last-0592-800x600.png.
    (800, 600): ((23, 30, 39, 34),
                 "6de16f1cc7c8d6e888da72e8516d4c679ce1dfdbf27b297bcdc4f591f76c3aea"),
    # Vista x64 minute-03 and minute-22 onward.
    (1024, 768): ((24, 30, 41, 34),
                  "8470dbdc7ca175586e5b1aa09912015cf56ea6af875d3690627e5c7fbb5caf3d",
                  "8b7ea9626a72ca1b6acf7571dabfa8c375a07c6acc61bef269064bc5ace50097"),
}


def vista_tray_balloon(screen):
    patch = VISTA_TRAY_PATCHES.get((screen.w, screen.h))
    if patch is None:
        return False
    (x0, y0, x1, y1), *digests = patch
    pixels = bytearray()
    for y in range(y0, y1):
        top, bottom = y * screen.h // 36, (y + 1) * screen.h // 36
        for x in range(x0, x1):
            left, right = x * screen.w // 48, (x + 1) * screen.w // 48
            rgb = crop(screen, left, top, right, bottom).rgb
            pixels.extend(sum(rgb[c::3]) // (len(rgb) // 3) for c in range(3))
    return sha256(pixels).hexdigest() in digests


def wait_vista_tray_balloon(screen, refresh, clean_desktop, wait):
    """Wait without input for the archived tray patch to clear."""
    if not vista_tray_balloon(screen):
        return None
    wait()
    observed = refresh()
    if not vista_tray_balloon(observed) and clean_desktop(observed):
        return observed
    return None


def xp_fnh_key(window, refresh, press, key):
    """Send one caller-selected wizard key after a fresh foreground check."""
    def connection_wizard(observed):
        return (observed.title.casefold().split() == ["new", "connection", "wizard"]
                or screens.window_match(observed.screen, "xp-new-connection") is not None)

    if connection_wizard(window):
        return "DEFERRED"
    if (not window.trusted or window.body is None
            or window.title.casefold().split() != ["found", "new", "hardware", "wizard"]):
        return "UNCONFIRMED"
    current = refresh()
    if connection_wizard(current):
        return "DEFERRED"
    if not current.trusted or current.identity != window.identity:
        return "UNCONFIRMED"
    press(key)
    return "SENT"


# RIG-NOTICE-R10B1 open XP items; relgates stress/setup_guest.py:16
# supplies active-caption checks. Callers choose the dialog they expect.
CLOSE = {
    "xp-drive-unavailable": ("Run", ("refers to a location that is unavailable", "ok"), "ret"),
    # The archived relgates stress/keyguard.py:213 fixture shows E as its caption.
    "xp-run-cannot-find": ("E", ("windows cannot find", "ok"), "ret"),
    "xp-hardware-install": ("Hardware Installation", ("continue anyway",), "alt-c"),
    "xp-software-install": ("Software Installation", ("continue anyway",), "alt-c"),
    "xp-signing-ignore": ("Driver Signing Options", ("ignore", "install the software anyway"), "alt-i"),
    "xp-fnh-cancel": ("Found New Hardware Wizard", ("cancel",), "esc"),
    "9x-defer-restart": ("System Settings Change", ("restart your computer", "yes", "no"), "alt-n"),
}


def keyed_close(kind, window, refresh, press, *, missing_name=None, ignore_selected=None, dialog_gone=None):
    """Confirm closure on a fresh, trusted observation and verify the Ignore radio."""
    rule = CLOSE.get(kind)
    if rule is None or dialog_gone is None:
        return False
    title, terms, key = rule
    if kind == "xp-run-cannot-find" and missing_name:
        title = missing_name
        terms = (*terms, " ".join(missing_name.casefold().split()))
    caption = title.casefold().split()

    def matches(observed):
        body = " ".join((observed.text or "").casefold().split())
        return (observed.trusted and observed.title.casefold().split() == caption
                and all(term in body for term in terms))

    if not matches(window):
        return False
    if kind == "xp-signing-ignore":
        if ignore_selected is None:
            return False
        if not ignore_selected(window):
            if not guarded_key(window, refresh, press, key):
                return False
            selected = refresh()
            if not matches(selected) or selected.position != window.position or not ignore_selected(selected):
                return False
            window = selected
        key = "ret"
    if kind == "xp-fnh-cancel":
        if xp_fnh_key(window, refresh, press, key) != "SENT":
            return False
    elif not guarded_key(window, refresh, press, key):
        return False
    observed = refresh()
    observed_caption = observed.title.casefold().split()
    if (not observed.trusted or observed.screen is None
            or not observed_caption or observed_caption == caption):
        return False
    return bool(dialog_gone(observed))


# relgates upgrade/x98/keyguard.py:17-74 and stor1w D3/src/rig/titlerefs.py:9.
CAPTIONS_9X = {
    "47b43c56701ef0f649378bce5fd21ab90da855e0": "Add New Hardware Wizard",
    "4094ffa964c8eaf7a4693b18bf5fe650a1e79481": "Insert Disk",
    "de26c1c6bbf797eef0e2c99fdbdabca948fd0b05": "Copying Files...",
    "c3c22d4eeb0c04c089bfbdcec2b1682b0d57f332": "System Settings Change",
    "fafdb56aa4c903c738d325cb38a12e282ea6171e": "New Hardware Found",
}


def caption9x(screen, band):
    y, left, right = band
    if not (0 <= y <= screen.h - 18 and 0 <= left <= right < screen.w):
        return ""
    groups = []
    for x in range(left, right - 70):
        if any(min(screen.px(x, row)) >= 230 for row in range(y, y + 18)):
            if not groups or x - groups[-1][-1] > 10:
                groups.append([])
            groups[-1].append(x)
    if groups:
        def count(group):
            return sum(min(screen.px(x, row)) >= 230
                       for x in group for row in range(y, y + 18))

        group = max(groups, key=count)
        mask = ["".join("1" if min(screen.px(x, row)) >= 230 else "0"
                        for x in range(group[0], group[-1] + 1))
                for row in range(y, y + 18)]
        while "1" not in mask[0]:
            mask.pop(0)
        while "1" not in mask[-1]:
            mask.pop()
        title = CAPTIONS_9X.get(sha1("/".join(mask).encode("ascii")).hexdigest())
        if title:
            return title
    # Windows screens.py:787 pins both versions of this caption. Anchor the
    # pin to the detected foreground frame, even with a second wizard behind it.
    # The fingerprint origin is two pixels inside the blue band and three
    # below its top. These are relative to titlebar(), not the template needle.
    wizard_origin = (left + 2, y + 3)
    if screens.window_match(screen, "9x-wizard") == wizard_origin:
        return "Add New Hardware Wizard"
    return ""


# relgates upgrade/x98/keyguard.py:97-120. Crop the active frame for body OCR.
def foreground9x(screen, caption_ocr):
    band = screens.titlebar(screen)
    if band is None:
        return None
    y, left, right = band
    top = y + 18
    if not (0 <= y and top <= screen.h and 2 <= left <= right < screen.w - 2):
        return None
    title = caption9x(screen, band)
    if not title and caption_ocr is not None:
        seen = caption_ocr(crop(screen, left, y, right + 1, top))
        if isinstance(seen, str):
            title = " ".join(seen.split())
    bottom = y
    while (bottom < screen.h and min(screen.px(left - 2, bottom)) >= 230
           and screens.dim(screen.px(right + 2, bottom))):
        bottom += 1
    if (bottom <= top or bottom + 1 >= screen.h
            or not all(screens.dim(screen.px(x, bottom)) for x in (left, right))
            or max(screen.px(right + 2, bottom + 1)) != 0):
        return title, None, (left, y)
    return title, crop(screen, left, top, right + 1, bottom), (left, y)


def crop(screen, left, top, right, bottom):
    if not (0 <= left < right <= screen.w and 0 <= top < bottom <= screen.h):
        raise ValueError("crop is outside the captured screen")
    width = right - left
    pixels = b"".join(screen.rgb[(row * screen.w + left) * 3:(row * screen.w + right) * 3]
                      for row in range(top, bottom))
    return qemuguest.Screen(width, bottom - top, pixels)


# relgates upgrade/x98/keyguard.py:295 checks the active copy dialog while
# typing. The caller must additionally confirm its field focus and content.
def write_focused_path(identify, expected_title, field, path, press, type_text, *, confirm_accepted):
    """Verify focus and field value, then confirm the expected state after Enter.

    identify() returns (active title, focused field, its current value).
    confirm_accepted() observes the guest after Enter and verifies the next state.
    """
    def confirmed():
        title, active_field, value = identify()
        return title == expected_title and active_field == field, value

    for key in ("home", "shift-end"):
        if not confirmed()[0]:
            return False
        press(key)
    for char in path:
        if not confirmed()[0]:
            return False
        type_text(char)
    matches, entered = confirmed()
    if not matches or entered != path:
        return False
    press("ret")
    return confirm_accepted() is True
