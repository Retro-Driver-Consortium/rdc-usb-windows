"""Drive the 9x CrystalDiskMark UI using screenshots and QEMU HMP input."""
import json

import keyguard
from pathlib import Path
import re
import subprocess
import time


def run_ocr(*arguments):
    args = ['powershell.exe', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass',
            '-File', str(Path(__file__).with_name('screen_ocr.ps1')), *arguments]
    reply = subprocess.run(args, encoding='utf-8', capture_output=True, timeout=15,
                           creationflags=subprocess.CREATE_NO_WINDOW)
    if reply.returncode:
        raise RuntimeError('Windows screenshot OCR failed: ' + reply.stderr.strip())
    return reply.stdout


def ocr(q, screen, scratch):
    picture = Path(scratch).with_suffix('.ocr.png')
    q.write_png(picture, screen)
    return ocr_png(picture)


def ocr_png(picture):
    return json.loads(run_ocr('-Image', str(picture)))


def content(rows):
    return '\n'.join(row['text'] for row in rows)


def words(rows):
    return [word for row in rows for word in row['words']]


def center(word):
    x, y, w, h = word['rect']
    return round(x + w / 2), round(y + h / 2)


def benchmark_caption(screen, rows, screens):
    band = screens.titlebar(screen)
    if band is not None:
        y, left, right = band
        caption = ' '.join(row['text'].lower() for row in rows if row['words']
                           and all(left <= center(word)[0] <= right and y <= center(word)[1] < y + 20
                                   for word in row['words']))
    else:
        caption = ''
    return bool(re.search(r'crystal\s*disk\s*mark|diskmark9x', caption))


def find(rows, pattern):
    return [word for word in words(rows) if re.fullmatch(pattern, word['text'], re.I)]


def beside(word, y, tolerance=9):
    return abs(center(word)[1] - y) <= tolerance


def cursor_position(reference, frame):
    """Find the small foreground change from a cursor parked at (0,0)."""
    if (reference.w, reference.h) != (frame.w, frame.h):
        return None
    points = []
    for y in range(frame.h - 30):
        lo, hi = y * frame.w * 3, (y + 1) * frame.w * 3
        a, b = reference.rgb[lo:hi], frame.rgb[lo:hi]
        if a == b:
            continue
        for x in range(24 if y < 28 else 0, frame.w):
            if a[x * 3:x * 3 + 3] != b[x * 3:x * 3 + 3]:
                points.append((x, y))
    if not points:
        return None
    left, top = map(min, zip(*points))
    right, bottom = map(max, zip(*points))
    if right - left > 36 or bottom - top > 36:
        return None
    return left, top


class CDM:
    def __init__(self, q, port, watcher, t0):
        self.q, self.port, self.watcher, self.t0 = q, port, watcher, t0
        self.events = []
        self.letter = None
        self.launch = None
        self.started = None
        self.saw_running = False
        self.finished = False
        self.failed = False
        self.unsupported = False
        self.result = None
        self.dropdown = None
        self.actions = 0
        self.last_dialog = None
        self.last_screen = None
        self.setup_deadline = None

    def capture(self, screen, kind, text=''):
        tag = f'cdm-{len(self.events) + 1:02d}-{kind}'
        name = self.watcher.keep(screen, tag)
        self.events.append(dict(kind=kind, screenshot=name, OCR=text,
                                host_s=round(time.monotonic() - self.t0, 3)))
        return name

    def key(self, screen, kind, text, key, rows, screens):
        self.capture(screen, kind, text)
        latest = self.q.grab(self.port, self.watcher.scratch)
        if latest.digest() != screen.digest() or not benchmark_caption(latest, rows, screens):
            return False
        keyguard.arm_verified(self.port, kind, key, self.watcher.scratch,
                              lambda now: now.digest() == screen.digest())
        self.q.send_chord(self.port, key)
        return True

    def click(self, screen, kind, text, target):
        """Click a text label only after its live screenshot shows the cursor on it."""
        self.capture(screen, kind, text)
        x, y = center(target)
        rect_x, rect_y, w, h = target['rect']
        for _ in range(5):
            self.q.hmp(self.port, 'mouse_move -250 -250')
            time.sleep(0.08)
        parked = self.q.grab(self.port, self.watcher.scratch)
        # Moving the pointer can affect hover styling, so verify the label again.
        parked_rows = ocr(self.q, parked, self.watcher.scratch)
        if not any(abs(center(word)[0] - x) <= 5 and beside(word, y, 5)
                   for word in find(parked_rows, re.escape(target['text']))):
            return False
        pos = (0, 0)
        for _ in range(20):
            dx, dy = x - pos[0], y - pos[1]
            mx = max(-95, min(95, dx))
            my = max(-95, min(95, dy))
            self.q.hmp(self.port, f'mouse_move {mx} {my}')
            time.sleep(0.12)
            frame = self.q.grab(self.port, self.watcher.scratch)
            pos = cursor_position(parked, frame)
            if pos is None:
                return False
            if rect_x - 2 <= pos[0] <= rect_x + w + 2 and rect_y - 2 <= pos[1] <= rect_y + h + 2:
                self.capture(frame, kind + '-click', text)
                self.q.hmp(self.port, 'mouse_button 1')
                self.q.hmp(self.port, 'mouse_button 0')
                return True
        return False

    def begin(self, letter, now):
        self.letter = letter.upper()
        self.launch = now
        self.setup_deadline = now + 90

    def poll(self, screen, now, screens):
        rows = ocr(self.q, screen, self.watcher.scratch)
        text = content(rows)
        flat = ' '.join(text.lower().split())
        if screens.blue_message(screen):
            if self.last_dialog != 'unread-blue':
                self.capture(screen, 'unread-blue', text)
                self.last_dialog = 'unread-blue'
            return

        seq = find(rows, 'Seq')
        read = find(rows, 'Read')
        write = find(rows, 'Write')
        active = benchmark_caption(screen, rows, screens)
        main = active and seq and read and write
        # Treat a recognized modal error as evidence even if the title of the
        # application remains visible behind it.
        error = bool(re.search(r'error|unable to|cannot|could not|failed|mshtml|missing', flat))
        if active and error and (find(rows, r'OK|Close') or screens.dialog98(screen) == 'box'):
            if self.last_dialog != 'error':
                self.unsupported |= self.started is None
                self.failed |= self.started is not None
                if self.key(screen, 'cdm-error', text, 'ret', rows, screens):
                    self.last_dialog = 'error'
            return
        self.last_dialog = None
        if self.finished:
            return
        if self.started is not None:
            stop = find(rows, 'Stop')
            self.saw_running |= bool(stop or re.search(r'preparing|running|creating|test\s*[1-9]\s*/', flat))
            values = []
            if main:
                for label in ('Seq', r'512\s?KB', r'4\s?KB'):
                    labels = find(rows, label)
                    if labels:
                        y = center(labels[0])[1]
                        values.extend(float(w['text']) for w in sorted(words(rows), key=lambda w: center(w)[0])
                                      if beside(w, y, 7) and re.fullmatch(r'\d+\.\d+', w['text']))
            if main and find(rows, 'All') and not stop and (
                    self.failed or self.saw_running or len(values) == 6 and all(values)):
                snapshot = tuple(values)
                if self.last_screen == snapshot:
                    self.result = dict(values=values if len(values) == 6 else None, text=text,
                                       screenshot=self.capture(screen, 'results', text))
                    self.finished = self.key(screen, 'close-results', text, 'alt-f4', rows, screens)
                self.last_screen = snapshot
            else:
                self.last_screen = None
            return

        if not main or now > self.setup_deadline or self.actions >= 10:
            if active and (now > self.setup_deadline or self.actions >= 10):
                self.unsupported = True
                self.finished = self.key(screen, 'cannot-configure', text, 'alt-f4', rows, screens)
            elif not self.last_screen:
                self.capture(screen, 'starting', text)
                self.last_screen = True
            return

        sizes = find(rows, r'(?:50|100|500|1000)\s?MB')
        drives = find(rows, r'[A-Z]:[\\/].*|[A-Z]:')
        all_buttons = find(rows, 'All')
        if not (sizes and drives and all_buttons):
            return
        button = all_buttons[0]
        row_y = min(center(candidate)[1] for candidate in sizes)
        size = next(word for word in sizes if beside(word, row_y, 5))
        drive = min(drives, key=lambda word: abs(center(word)[1] - row_y))
        size_ok = bool(re.fullmatch(r'100\s?MB', size['text'], re.I))
        drive_ok = drive['text'].upper().startswith(self.letter + ':') and beside(drive, row_y)
        if self.dropdown == 'size':
            choices = [word for word in sizes if word is not size and re.fullmatch(r'100\s?MB', word['text'], re.I)]
            target = choices[-1] if choices else None
        elif self.dropdown == 'drive':
            choices = [word for word in drives if word is not drive and word['text'].upper().startswith(self.letter + ':')]
            target = choices[-1] if choices else None
        else:
            target = size if not size_ok else drive if not drive_ok else button
        if not active or target is None:
            return
        self.actions += 1
        if self.click(screen, self.dropdown or ('size-menu' if not size_ok else 'drive-menu' if not drive_ok else 'all'),
                      text, target):
            if self.dropdown:
                self.dropdown = None
            elif not size_ok:
                self.dropdown = 'size'
            elif not drive_ok:
                self.dropdown = 'drive'
            else:
                self.started = now
                self.last_screen = None

    def report(self):
        return dict(drive=self.letter, started=self.started is not None, finished=self.finished,
                    unavailable=self.unsupported, fallback=self.started is None and not self.failed,
                    failed=self.failed, result=self.result, events=self.events)
