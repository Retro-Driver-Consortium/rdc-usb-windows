"""Screen and key receipts for the full-screen Windows 98 DOS stall batch."""
import re
import time

import keyguard
import qemuguest as q


TITLE = r'C:\command.com'
READY = 'STALL CONSOLE READY'
WAITING = 'STALL WAITING FOR THROTTLE'
RELEASE = 'STALL WAITING FOR RELEASE'
GRAPHICS = '[graphics]'
WINDOWS_ERRORS = ('disk-write-error', 'fatal-exception', 'storage-error')
WINDOWS_MESSAGES = (*WINDOWS_ERRORS, 'windows-blue')
WINDOWS_PROMPT = 'press any key'
MAX_RETRIES = 5
# The 98 SE desktop uses 640x480. Accept the 9-dot VGA text timings.
TEXT_SIZES = {(720, 350), (720, 400)}
QUESTION = r'Abort, Retry, (?:Ignore, )?Fail\?'
READ_ERRORS = (OSError, ValueError, q.QmpError)
KEY_ERRORS = (*READ_ERRORS, keyguard.Unconfirmed)


def xp_bytes(output, address, size, word_size):
    """Validate the HMP xp addresses and unpack little-endian words."""
    data = bytearray()
    for line in output.splitlines():
        offset, colon, words = line.partition(':')
        if not colon or int(offset, 16) != address + len(data) or not words.split():
            raise ValueError('unexpected VGA memory dump address')
        for word in words.split():
            if not re.fullmatch(r'0x[0-9a-f]+', word, re.I) or len(word) > 2 + word_size * 2:
                raise ValueError('invalid VGA memory dump word')
            data.extend(int(word, 16).to_bytes(word_size, 'little'))
    if len(data) != size:
        raise ValueError('incomplete VGA memory dump')
    return bytes(data)


def decode_page(data):
    """Decode 80-column VGA character/attribute pairs."""
    if len(data) not in (80 * 25 * 2, 80 * 50 * 2):
        raise ValueError('unexpected VGA text page length')
    chars = data[::2].decode('cp437')
    chars = ''.join(ch if ch.isprintable() else ' ' for ch in chars)
    lines = [chars[i:i + 80].rstrip() for i in range(0, len(chars), 80)]
    return '\n'.join(lines).rstrip(), data[1::2]


def read_page(port, screen):
    if (screen.w, screen.h) not in TEXT_SIZES:
        return None
    # Both 80x25 and 80x50 can have 400 scan lines. Read the BIOS row count.
    rows = xp_bytes(q.hmp(port, 'xp /1bx 0x484', timeout=4), 0x484, 1, 1)[0] + 1
    if rows not in (25, 50):
        raise ValueError(f'unexpected VGA row count {rows}')
    size = rows * 80 * 2
    dump = q.hmp(port, f'xp /{size // 8}gx 0xb8000', timeout=4)
    return decode_page(xp_bytes(dump, 0xb8000, size, 8))


def classify(page):
    if page is None:
        return 'graphics'
    text, attrs = page
    if not text:
        return 'blank'
    if re.search(QUESTION + '$', text.splitlines()[-1], re.I):
        return 'dos-question'
    lines = text.splitlines()
    heading = any(line.strip().lower() == 'windows' for line in lines)
    for row, line in enumerate(lines):
        if WINDOWS_PROMPT in line.lower() and (attrs[row * 80 + len(line) - 1] & 0x70) == 0x10:
            return windows_error(text) or ('windows-blue' if heading else 'text')
    return 'text'


def windows_error(text):
    for kind, pattern in (
            ('disk-write-error', r'\bdisk write error\b'),
            ('fatal-exception', r'\bfatal exception\b'),
            ('storage-error', r'\b(?:disk|drive|storage|volume|file system|filesystem|read|write) '
                              r'(?:read |write )?(?:error|failure)\b|'
                              r'\b(?:error|failure|unable to|cannot)\b[^\n]*\b(?:read|writ|disk|drive|volume)')):
        if re.search(pattern, text, re.I):
            return kind
    return None


def delivered(before, after, key):
    if not isinstance(before, str) or not before or not isinstance(after, str):
        return False
    if key in ('r', 'f'):
        echo = QUESTION + r'[ \t]*' + key + r'[ \t]*$'
        return (bool(re.search(QUESTION + '$', before.splitlines()[-1], re.I))
                and len(re.findall(echo, after, re.I | re.M)) > len(re.findall(echo, before, re.I | re.M)))
    error = windows_error(before)
    return (key == 'ret' and WINDOWS_PROMPT in before.lower() and WINDOWS_PROMPT not in after.lower()
            and (error is None or windows_error(after) != error))


class Console:
    def __init__(self, port, scratch, screens, evidence):
        self.port, self.scratch, self.screens, self.evidence = port, scratch, screens, evidence
        self.looks = 0
        self.retries = 0
        self.failed_copy = False

    def sample(self, name):
        path = self.screens / name
        for attempt in range(3):
            try:
                screen = q.grab(self.port, self.scratch, timeout=4)
                q.write_png(path.with_suffix('.png'), screen)
                page = read_page(self.port, screen)
                break
            except READ_ERRORS as exc:
                if attempt == 2:
                    path.with_suffix('.txt').write_text(f'Unreadable VGA text: {exc}\n', encoding='utf-8')
                    raise
                time.sleep(.25)
        path.with_suffix('.txt').write_text((page[0] if page is not None else GRAPHICS) + '\n',
                                           encoding='utf-8')
        return page

    def key(self, target, key, check, action):
        keyguard.arm_verified(self.port, target, action, self.scratch, check)
        q.send_chord(self.port, key)

    def prove(self, serial_index):
        sent, error = False, None
        try:
            def active(screen):
                return keyguard.active_title(screen) == TITLE

            for _ in range(12):
                if active(q.grab(self.port, self.scratch, timeout=4)):
                    break
                time.sleep(.25)
            else:
                raise ValueError(f'active {TITLE} window not found')
            self.key(TITLE, 'alt-ret', active, 'make the stall console full screen')

            def ready(page):
                return page is not None and any(line.strip() == READY for line in page[0].splitlines())

            for i in range(12):
                if ready(self.sample(f'stall-console-{i + 1}')):
                    break
                time.sleep(.25)
            else:
                raise ValueError('full-screen VGA text with the ready line not found')
            self.key(READY, 'x', lambda screen: ready(read_page(self.port, screen)), 'prove console input')
            sent = True
        except KEY_ERRORS as exc:
            error = str(exc)
        self.evidence('stall-console', sent=sent, error=error, serial_index=serial_index, unix_s=time.time())
        return sent

    def batch_key(self, serial_index, *, release=False):
        title, key, action, event = (
            (RELEASE, 'u', 'acknowledge backend release', 'stall-release-key') if release else
            (WAITING, 'g', 'start the throttled copy', 'stall-start'))

        def waiting(screen):
            page = read_page(self.port, screen)
            return page is not None and page[0].splitlines()[-1:] == [title]

        try:
            self.key(title, key, waiting, action)
        except KEY_ERRORS as exc:
            self.evidence(event, sent=False, error=str(exc), serial_index=serial_index)
        else:
            self.evidence(event, sent=True, serial_index=serial_index)

    def look(self, serial_index, *, released):
        self.looks += 1
        name = f'stall-text-{self.looks}'
        before = after_text = after_kind = after_name = None
        kind, key, seen, error = 'unreadable', None, False, None
        try:
            before = self.sample(name)
            kind = classify(before)
            if released:
                if kind == 'dos-question' and not self.failed_copy:
                    key = 'r' if self.retries < MAX_RETRIES else 'f'
                elif kind in WINDOWS_MESSAGES:
                    key = 'ret'
            if key is not None:
                self.key(kind, key, lambda screen: read_page(self.port, screen) == before, 'answer stall prompt')
                deadline = time.monotonic() + 3
                for i in range(12):
                    time.sleep(.25)
                    sample_name = f'{name}-after-{i + 1}'
                    after = self.sample(sample_name)
                    after_name = sample_name
                    after_text = after[0] if after is not None else GRAPHICS
                    after_kind = classify(after)
                    seen = delivered(before[0], after_text, key)
                    if seen or (after_kind in WINDOWS_ERRORS and after != before) or time.monotonic() >= deadline:
                        break
                if seen and key == 'r':
                    self.retries += 1
                if seen and key == 'f':
                    self.failed_copy = True
        except KEY_ERRORS as exc:
            error = str(exc)
        image = self.screens / (name + '.png')
        self.evidence('stall-key', serial_index=serial_index, phase='released' if released else 'held',
                      classification=kind, key=key, delivered=seen,
                      before=before[0] if before is not None else GRAPHICS if kind == 'graphics' else None,
                      after=after_text, after_classification=after_kind, error=error,
                      screenshot=f'screens/{image.name}' if image.is_file() else None,
                      after_screenshot=f'screens/{after_name}.png' if after_name else None, unix_s=time.time())
