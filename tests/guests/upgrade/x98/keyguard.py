"""Classic Windows title confirmation from the auditfix keyguard."""

from hashlib import sha1
import json
from pathlib import Path
import re
import subprocess
import time

SETUP_FILE = re.compile(r"\b(usbd[. -]sys|usbui[. -]dll)\b", re.I)
WIN98_CD = re.compile(r"windows (?:98|sb) second edition cd.rom", re.I)

import qemuguest as q
import screens


TITLES = {
    "47b43c56701ef0f649378bce5fd21ab90da855e0": "Add New Hardware Wizard",
    "4094ffa964c8eaf7a4693b18bf5fe650a1e79481": "Insert Disk",
    "de26c1c6bbf797eef0e2c99fdbdabca948fd0b05": "Copying Files...",
    "c3c22d4eeb0c04c089bfbdcec2b1682b0d57f332": "System Settings Change",
    "190a8abaa8229844cdcab240d4de90439567095f": "Found New Hardware Wizard",
    "29f96f9854d80c63bdc1cf63d89923ba961b55b9": "System Properties",
    "8d7caedb1cdd0ab1bc90b3696487ed1e653d5174": "Driver Signing Options",
    "f60b0a6b633bc61fba890da7d69c5fb49f7897a0": "Driver Signing Options",
}


def white(c):
    return min(c) >= 230


def title_mask(s, nt=False, narrow=False):
    """The canonical mask of the active title's text, or None when no active
    caption is found. The largest cluster of white pixels in the caption band
    (clusters split by 10 or more empty columns; the right 70 pixels, where the
    caption buttons are, left out), cropped to its bounding box, rows joined
    by '/'."""
    band = screens.titlebar(s, min_width=96) if narrow else screens.titlebar(s)
    if band is None and nt and not narrow:
        # The signing modal's foreground gradient starts with 97 dark pixels.
        band = screens.titlebar(s, min_width=96)
    if band is None:
        return None
    y0, a, b = band
    y1 = min(s.h, y0 + 18)
    # The Windows 2000 caption goes from dark blue to light blue
    # before the end of its lettering.
    if nt:
        b = min(s.w - 1, a + 300)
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



def active_title(screen, nt=False):
    mask = title_mask(screen, nt)
    title = TITLES.get(sha1(mask.encode("ascii")).hexdigest()) if mask else None
    if title is None and nt:
        # A window at the screen corner over Explorer: a false wide run lower
        # down is found first and the real 97-pixel caption above it is missed.
        # Only a known caption from the narrow band is taken.
        mask = title_mask(screen, nt, narrow=True)
        title = TITLES.get(sha1(mask.encode("ascii")).hexdigest()) if mask else None
    return title


FIXTURE = re.compile(
    r"\b(?:usb attached (?:scsi )?(?:storage|hba)|storejet(?: transcend)?|"
    r"qemu (?:usb |har[dcl] )?(?:disk|storage|msd)|usb (?:disk|mass storage device|"
    r"storage device)|x98(?:uas|bot)01)\b", re.I)


def ocr(screen, scratch, *, timeout=8):
    path = Path(scratch).with_suffix(".ocr.png")
    q.write_png(str(path), without_xp_clock(screen))
    try:
        result = subprocess.run(
            ["powershell", "-NoProfile", "-NonInteractive", "-File",
             str(Path(__file__).with_name("screen_ocr.ps1")), str(path)],
            capture_output=True, text=True, encoding="utf-8", timeout=timeout, check=True)
        rows = json.loads(result.stdout)
        return "\n".join(row["text"] for row in rows)
    except (OSError, subprocess.SubprocessError, ValueError):
        return ""


def without_xp_clock(screen):
    # The Luna Start button and taskbar identify the slot even when OCR
    # deskews the frame or reads punctuation as part of the clock.
    if (screen.w, screen.h) not in ((800, 600), (1024, 768)):
        return screen
    samples = ((80, 24, (68, 155, 68)), (80, 10, (71, 171, 71)),
               (100, 29, (56, 136, 233)), (100, 4, (37, 97, 222)))
    if any(screen.px(x, screen.h - dy) != color for x, dy, color in samples):
        return screen
    rgb = bytearray(screen.rgb)
    left = screen.w - 64
    for y in range(screen.h - 30, screen.h):
        start = (y * screen.w + left) * 3
        rgb[start:start + 64 * 3] = bytes(screen.px(left - 1, y)) * 64
    return q.Screen(screen.w, screen.h, bytes(rgb))


def dialog_body(screen):
    """Crop inside the raised 9x frame belonging to the active caption."""
    band = screens.titlebar(screen)
    if band is None:
        return None
    y, left, right = band
    if left < 2 or right + 2 >= screen.w:
        return None

    def has_edges(row):
        return white(screen.px(left - 2, row)) and screens.dim(screen.px(right + 2, row))

    bottom = y
    while bottom < screen.h and has_edges(bottom):
        bottom += 1
    top = y + 18
    if (bottom <= top or bottom + 1 >= screen.h
            or not all(screens.dim(screen.px(x, bottom)) for x in (left, right))
            or max(screen.px(right + 2, bottom + 1)) != 0):
        return None
    width = right - left + 1
    rgb = b"".join(screen.rgb[(row * screen.w + left) * 3:
                              (row * screen.w + right + 1) * 3] for row in range(top, bottom))
    return q.Screen(width, bottom - top, rgb)


def fixture_page(text, in_wizard):
    flat = " ".join(text.lower().split())
    if "searches for new drivers for" in flat:
        subject = flat.split("new drivers for", 1)[-1].split("a device driver", 1)[0]
        return ("ret", "welcome") if FIXTURE.search(subject) else (None, "foreign")
    if not in_wizard:
        return None, None
    if "search for the best driver" in flat and "list" in flat:
        return "alt-s", "search"
    if "search for" in flat and ("specify a location" in flat or "cd-rom drive" in flat):
        return "ret", "locations"
    if ("windows driver file search" in flat or "found an updated driver" in flat or
            "ready to install" in flat or "ready to install the best driver" in flat):
        return "ret", "driver"
    if "finish" in flat and any(words in flat for words in (
            "finished installing", "installation", "has not installed a driver",
            "unable to locate a driver", "unable to find a driver", "did not find a driver")):
        return "ret", "finish"
    return None, None


class Keyguard:
    def __init__(self, port, scratch, nt=False, copy_dirs=(), steps=(), wizard_key="esc",
                 layout="qwerty", late=False):
        self.port = port
        self.scratch = str(scratch)
        self.nt = nt
        self.copy_dirs = iter(copy_dirs)
        self.setup_medium = None
        self.setup_cd = None
        self.setup_file = None
        self.setup_attempts = iter(())
        self.steps = steps
        self.wizard_key = wizard_key
        self.layout = layout
        self.late = late
        self.in_wizard = False
        self.search_selected = False
        self.ocr_digest = None
        self.ocr_text = ""
        self.next_poll = 0
        self.last = None
        self.answers = 0
        self.previous_answer = None
        self.same_answers = 0

    def setup_copy_path(self, filename):
        if filename != self.setup_file:
            self.setup_file = filename
            loose = (self.setup_medium,) if filename == "usbd.sys" else ()
            self.setup_attempts = iter(dict.fromkeys(filter(None, (*loose, self.setup_cd))))
        return next(self.setup_attempts, None)

    def answer(self, keep, note, disk_only=False, check_fault=None):
        if time.monotonic() < self.next_poll:
            return
        self.next_poll = time.monotonic() + 4
        screen = q.grab(self.port, self.scratch)
        if check_fault is not None:
            check_fault(screen)
        title = active_title(screen, self.nt)
        if disk_only and title not in ("Insert Disk", "Copying Files..."):
            self.last = None
            return
        copy = False
        if self.steps:
            if self.answers >= len(self.steps):
                return
            expected, chord = self.steps[self.answers]
            key = chord if title == expected else None
        elif self.nt:
            key = self.wizard_key if title == "Found New Hardware Wizard" else None
        else:
            kind = screens.dialog98(screen, recognize_restart=True, recognize_insert_disk=True)
            copy = (title, kind) in (("Insert Disk", "insert-disk-copy"),
                                     ("Copying Files...", "copy-files"))
            key = {
                ("Add New Hardware Wizard", "wizard"): "ret",
                ("Insert Disk", "insert-disk"): "ret",
                ("System Settings Change", "restart"): "alt-n",
            }.get((title, kind))
        page = filename = None
        digest = screen.digest() if screen is not None else None
        if self.late or disk_only:
            if title in ("Add New Hardware Wizard", "Insert Disk", "Copying Files..."):
                body = dialog_body(screen)
                if body is None:
                    self.last = None
                    return
                digest = body.digest()
                if digest != self.ocr_digest:
                    self.ocr_text = ocr(body, self.scratch)
                    self.ocr_digest = digest
            else:
                self.ocr_digest = None
                self.ocr_text = ""
            if disk_only:
                text = " ".join(self.ocr_text.split())
                file = SETUP_FILE.search(text)
                if file:
                    filename = re.sub(r"[ -]", ".", file[1].lower())
                    key = None
                elif key is None or not self.setup_cd or not WIN98_CD.search(text):
                    copy, key = False, None
                else:
                    copy = False
            elif title == "Add New Hardware Wizard":
                key, page = fixture_page(self.ocr_text, self.in_wizard)
                if page == "foreign":
                    self.in_wizard = self.search_selected = False
                elif page == "search" and self.search_selected:
                    key = "ret"
            elif title in ("Insert Disk", "Copying Files..."):
                if not self.in_wizard or not re.search(r"CD.ROM|copy files", self.ocr_text, re.I):
                    key, copy = None, False
            else:
                key = None
        if key is None and not copy:
            self.last = None
            return
        if digest != self.last:
            self.last = digest
            return
        self.last = None
        if self.answers >= 48:
            raise RuntimeError(f"wizard answer limit reached at {title!r}")
        if not self.steps and digest == self.previous_answer and self.same_answers >= 3:
            raise RuntimeError(f"wizard remains on the same page at {title!r}")
        path = None
        if copy and disk_only and filename == self.setup_file and digest == self.previous_answer:
            # Retrying the same rejected source only repeats the same dialog.
            if self.same_answers >= 2:
                return
        # Confirm the live title after saving the previous frame. Send
        # just one key, then require two new frames for another answer.
        evidence = keep(screen, self.answers + 1)
        if self.late or disk_only:
            live = q.grab(self.port, self.scratch)
            if active_title(live, self.nt) != title:
                return
            body = dialog_body(live)
            if body is None or body.digest() != digest:
                return
        elif not self.confirm(title):
            return
        if copy:
            path = self.setup_copy_path(filename) if disk_only else next(self.copy_dirs, None)
            if path is None:
                return
            self.copy_files(title, path)
            action = f"copy {filename} from {path}" if filename else f"copy from {path}"
        else:
            q.send_chord(self.port, key, self.layout)
            action = key
        if page == "welcome":
            self.in_wizard = True
        if page == "search":
            self.search_selected = True
        if page == "finish":
            self.in_wizard = self.search_selected = False
        if page:
            action = f"{action} ({page})"
        if digest == self.previous_answer:
            self.same_answers += 1
        else:
            self.previous_answer = digest
            self.same_answers = 1
        self.answers += 1
        self.next_poll = time.monotonic() + 10
        note(f"keyguard: {title}; {action}; {evidence}")

    def wizard_screen(self):
        """Read the Windows 2000 wizard on the live display without answering it."""
        screen = q.grab(self.port, self.scratch)
        return screen if active_title(screen, self.nt) == "Found New Hardware Wizard" else None

    def confirm(self, title):
        return active_title(q.grab(self.port, self.scratch), self.nt) == title

    def copy_files(self, title, path):
        for chord in ("home", "shift-end"):
            if not self.confirm(title):
                raise RuntimeError("the file copy window changed before the path could be entered")
            q.send_chord(self.port, chord)
        for char in path:
            if not self.confirm(title):
                raise RuntimeError("the file copy window changed while entering its path")
            q.send_text(self.port, char, self.layout)
        if not self.confirm(title):
            raise RuntimeError("the file copy window changed before Enter")
        q.send_chord(self.port, "ret")
