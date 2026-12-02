"""Match the active Tree dialogs against the guest display."""
import base64
from functools import lru_cache
import hashlib
from pathlib import Path
import re

import qemuguest as q
import keyguard
from run_e0 import screens

HERE = Path(__file__).resolve().parent


@lru_cache(maxsize=None)
def dialog_template(name):
    body = base64.b64decode((HERE / 'fixtures' / 'dialogs' / (name + '.ppm.b64')).read_bytes())
    header, pixels = body.split(b'\n255\n', 1)
    width, height = map(int, header.split()[1:])
    return q.Screen(width, height, pixels)


def template_matches(screen, bar, name):
    template = dialog_template(name)
    y, left, right = bar
    if left + template.w - 1 > right or y + template.h > screen.h:
        return False
    width = template.w * 3
    suffix_starts = range(219 * 3, 231 * 3, 3)
    for row in range(template.h):
        source = ((y + row) * screen.w + left) * 3
        # Compare through the opening parenthesis on the drive-letter line.
        # The proportional letter can also move the trailing punctuation.
        checked = 217 * 3 if name == 'safe-remove' and 32 <= row < 43 else width
        ref = row * width
        if screen.rgb[source:source + checked] != template.rgb[ref:ref + checked]:
            return False
        if checked != width:
            # Keep an exact match for ':)?' at one offset across all rows.
            suffix = template.rgb[ref + 223 * 3:ref + 234 * 3]
            suffix_starts = [
                start for start in suffix_starts
                if screen.rgb[source + start:source + start + len(suffix)] == suffix
            ]
            if not suffix_starts:
                return False
    return True


def crop_matches(screen, template, x, y):
    if x < 0 or y < 0 or x + template.w > screen.w or y + template.h > screen.h:
        return False
    width = template.w * 3
    return all(screen.rgb[((y + row) * screen.w + x) * 3:
                          ((y + row) * screen.w + x) * 3 + width]
               == template.rgb[row * width:(row + 1) * width] for row in range(template.h))


def safe_remove_matches(screen, system, band):
    top, bottom, left, right = band
    title = dialog_template(system + '-safe-title')
    if not crop_matches(screen, title, left, top):
        return False
    # The inventory and drive letter vary with the disk. Match the active
    # caption and the centered, default OK/Cancel controls.
    buttons = dialog_template(system + '-safe-buttons')
    center = (left + right + 1) // 2
    for y in range(bottom + 45, min(screen.h - buttons.h + 1, bottom + 300)):
        for x in range(center - buttons.w // 2 - 2, center - buttons.w // 2 + 3):
            if crop_matches(screen, buttons, x, y):
                return True
    return False


def xp_eject_done(screen, band):
    top, bottom, left, right = band
    return (crop_matches(screen, dialog_template('xp-eject-done-title'), left, top)
            and crop_matches(screen, dialog_template('xp-eject-done-text'), right - 159, bottom + 20)
            and crop_matches(screen, dialog_template('xp-eject-done-ok'),
                             (left + right + 1) // 2 - 38, bottom + 60))


def xp_stop_line(screen):
    """Return the top row of the STOP line on XP's text stop page."""
    if screen is None or (screen.w, screen.h) != (640, 480):
        return None
    if not crop_matches(screen, dialog_template('xp-stop-heading'), 0, 12):
        return None
    prefix = dialog_template('xp-stop-prefix')
    for y in range(100, screen.h - prefix.h + 1):
        if crop_matches(screen, prefix, 0, y):
            return y
    return None


def xp_bugcheck(screen):
    """Match XP's stop page, with its heading and a STOP line, or the Verifier stop page.

    The stop code is named only when all eight of its digits were read by glyph;
    the Verifier error only when every character of it was read by glyph.
    """
    y = xp_stop_line(screen)
    if y is None:
        return xp_verifier_stop(screen)
    cells = stop_cells(screen, y)
    code = cells[12:20] if cells else ''
    return 'Windows XP bugcheck' + (f' STOP 0x{code}' if len(code) == 8 and '?' not in code else '')


def xp_stop_or_blue(screen):
    """True for any stop page and any navy text page: no key may reach either."""
    return bool(xp_bugcheck(screen)) or xp_blue_screen(screen)


# Driver Verifier's I/O stop page (relgates-xpdump-v1, xp-ehci-verifier):
#   IO SYSTEM VERIFICATION ERROR in rdcuehci.sys (WDM DRIVER ERROR 240)
#   [rdcuehci.sys+c5d7 at BADC65D7]
# then the dump progress. It has no STOP line. Its text uses the STOP line's
# 8 x 14 font, two rows higher in the cell, on lines that start at y = 0.
VERIFIER = 'DRIVER VERIFIER: IO SYSTEM VERIFICATION ERROR'
VERIFIER_HEADING = re.compile(r'IO SYSTEM VERIFICATION ERROR in (\S+) \(WDM DRIVER ERROR ([0-9A-Fa-f?]+)\)')
VERIFIER_PLACE = re.compile(r'\[(\S+)\+([0-9A-Fa-f?]+) at ([0-9A-Fa-f?]{8})\]')
VERIFIER_GLYPHS = '()+.02345679:ABCDEFIMNORSTVWY[]acdefghiklmnoprstuy'


def verifier_heading(screen):
    """True when the screen shows the Verifier page's fixed heading at the top left."""
    return (screen is not None and (screen.w, screen.h) == (640, 480)
            and crop_matches(screen, dialog_template('xp-verifier-heading'), 0, 0))


@lru_cache(maxsize=None)
def verifier_glyphs():
    """Glyph cells of the Verifier page: its own capture, plus the STOP line glyphs moved up two rows."""
    strip = dialog_template('xp-verifier-glyphs')
    table = {cell_at(strip, index, 0): char for index, char in enumerate(VERIFIER_GLYPHS)}
    navy = bytes(NAVY) * 8
    for cell, char in stop_glyphs().items():
        if char not in VERIFIER_GLYPHS and cell[:2 * 24] == navy * 2:
            table.setdefault(cell[2 * 24:] + navy * 2, char)
    return table


def verifier_text(screen, y):
    """One text line of the Verifier page by glyph: blank cells read ' ', unknown ones '?'."""
    table = verifier_glyphs()
    blank = bytes(NAVY) * (8 * 14)
    chars = []
    for col in range(screen.w // 8):
        cell = cell_at(screen, col, y)
        chars.append(' ' if cell == blank else table.get(cell, '?'))
    return ''.join(chars).rstrip()


def verifier_lines(screen):
    """The heading and address lines, fully drawn, else None."""
    if not verifier_heading(screen):
        return None
    heading, place = verifier_text(screen, 0), verifier_text(screen, 14)
    # The address line is drawn after the heading and closes with ']'.
    if not heading.endswith(')') or not re.fullmatch(r'\[\S+ at \S+\]', place):
        return None
    return heading, place


def verifier_fields(heading, place):
    """Driver, error number, module and offset, address; '?' marks an unread cell."""
    top, bottom = VERIFIER_HEADING.fullmatch(heading), VERIFIER_PLACE.fullmatch(place)
    if not top or not bottom:
        return None
    return dict(driver=top[1], error=top[2], module=bottom[1], offset=bottom[2], address=bottom[3])


def verifier_message(fields):
    return (f'{VERIFIER} in {fields["driver"]} (WDM DRIVER ERROR {fields["error"]}) '
            f'at {fields["module"]}+{fields["offset"]}')


def xp_verifier_stop(screen):
    """Match the Verifier stop page. It names the error once every character was read by glyph."""
    if not verifier_heading(screen):
        return None
    lines = verifier_lines(screen)
    fields = verifier_fields(*lines) if lines else None
    if fields and not any('?' in value for value in fields.values()):
        return verifier_message(fields)
    return VERIFIER


def ocr_fields(text):
    """The Verifier fields a recogniser read on the heading and address lines, or None."""
    flat = ' '.join(str(text).split())
    top = re.search(r'ERROR in (\S+) \(WDM DRIVER ERROR ([0-9A-Za-z]+)\)', flat)
    bottom = re.search(r'\[(\S+)\+([0-9A-Za-z]+) at ([0-9A-Za-z]{8})\]', flat)
    if not top or not bottom:
        return None
    return dict(driver=top[1], error=top[2], module=bottom[1], offset=bottom[2], address=bottom[3])


def verifier_parameters(screen, read_text):
    """Read the Verifier page. Unread cells come from OCR only where no glyph exists, and are marked."""
    lines = verifier_lines(screen)
    found = dict(layout='verifier', cells=list(lines) if lines else None)
    fields = verifier_fields(*lines) if lines else None
    if fields is None:
        return found
    if any('?' in value for value in fields.values()):
        found['text'] = ocr_line(screen, 0, read_text) + ' ' + ocr_line(screen, 14, read_text)
        read = ocr_fields(found['text']) or {}
        known = set(verifier_glyphs().values())
        marks = {}
        for name, value in fields.items():
            other = read.get(name, '')
            if '?' not in value or len(other) != len(value):
                continue
            chars = list(value)
            for index, char in enumerate(chars):
                # A recognised character that has its own glyph cannot fill a gap.
                if char == '?' and other[index] not in known and other[index] not in '?\\/ ':
                    chars[index] = other[index]
                    marks.setdefault(name, []).append(index + 1)
            fields[name] = ''.join(chars)
        if any('?' in value for value in fields.values()):
            return found
        # Field name -> 1-based positions of the characters that came from OCR.
        found['ocr_chars'] = marks
    found.update(fields)
    return found


def xp_stop_identity(screen):
    """The fully drawn STOP line: its cells and a digest of its pixels, else None.

    Two captures of one stop agree on this while the dump progress below the
    STOP line changes. A line still being drawn has no identity. On the
    Verifier page the heading and address lines take the STOP line's place.
    """
    y = xp_stop_line(screen)
    if y is None:
        lines = verifier_lines(screen)
        if lines is None:
            return None
        rows = b''.join(screen.rgb[row * screen.w * 3:(row + 1) * screen.w * 3] for row in range(28))
        return 'verifier ' + ' | '.join(lines) + ' #' + hashlib.sha256(rows).hexdigest()[:16]
    cells = stop_cells(screen, y)
    if cells is None:
        return None
    width = len(STOP_LAYOUT) * 8 * 3
    line = b''.join(screen.rgb[(y + row) * screen.w * 3:(y + row) * screen.w * 3 + width] for row in range(14))
    return cells + ' #' + hashlib.sha256(line).hexdigest()[:16]


NAVY, WHITE = (0, 0, 128), (255, 255, 255)


def xp_blue_screen(screen):
    """A 640 x 480 navy and white text page, such as a stop page in a layout not yet seen."""
    if screen is None or (screen.w, screen.h) != (640, 480):
        return False
    navy = other = 0
    for y in range(0, 480, 4):
        for x in range(0, 640, 4):
            pixel = screen.px(x, y)
            if pixel == NAVY:
                navy += 1
            elif pixel != WHITE:
                other += 1
    return other == 0 and navy * 10 >= 8 * (160 * 120)


def xp_dump_complete(screen):
    """True when a stop page reports a completed physical memory dump.

    The standard page shows it below the STOP line; the Verifier page and an
    unread navy page anywhere, in the same font, matched on the glyph cell
    (template rows 2-15), since their lines sit two rows higher in the cell.
    """
    y = xp_stop_line(screen)
    if y is not None:
        done = dialog_template('xp-stop-dumpdone')
        return any(crop_matches(screen, done, 0, row) for row in range(y + 14, screen.h - done.h + 1))
    if not xp_blue_screen(screen):
        return False
    done = dump_done_cell()
    top = 28 if verifier_heading(screen) else 0
    return any(crop_matches(screen, done, 0, row) for row in range(top, screen.h - done.h + 1))


@lru_cache(maxsize=None)
def dump_done_cell():
    done = dialog_template('xp-stop-dumpdone')
    return q.Screen(done.w, 14, done.rgb[2 * done.w * 3:16 * done.w * 3])


# XP writes the STOP line in a fixed 8 x 14 cell font from column 0.
STOP_LAYOUT = '*** STOP: 0x######## (0x########,0x########,0x########,0x########)'
GLYPHS = '*STOP:0xA(C,2856)BDEF'
HEX_DIGITS = '0123456789ABCDEF'


def cell_at(screen, col, y):
    return b''.join(screen.rgb[((y + row) * screen.w + col * 8) * 3:((y + row) * screen.w + col * 8 + 8) * 3]
                    for row in range(14))


@lru_cache(maxsize=None)
def stop_glyphs():
    strip = dialog_template('xp-stop-glyphs')
    return {cell_at(strip, index, 0): char for index, char in enumerate(GLYPHS)}


def stop_cells(screen, y):
    """Read the STOP line by its glyphs. Digits without a reference read '?'."""
    table = stop_glyphs()
    blank = screen.rgb[y * screen.w * 3:y * screen.w * 3 + 3] * (8 * 14)
    chars = []
    for col, expected in enumerate(STOP_LAYOUT):
        cell = cell_at(screen, col, y)
        char = ' ' if cell == blank else table.get(cell, '?')
        if char != expected and (expected != '#' or char not in HEX_DIGITS + '?'):
            return None
        chars.append(char)
    return ''.join(chars)


def ocr_hex(text):
    """The 40 hex digits a recogniser read on the STOP line, or None."""
    flat = re.sub(r'\s+', '', str(text)).upper()
    groups = re.findall(r'[0O]X([0-9A-Z]{8})', flat)[:5]
    if len(groups) != 5:
        return None
    return ''.join(groups).translate(str.maketrans('OIL', '011'))


def parse_stop_text(cells, text=''):
    """Complete the digits that have no reference glyph from recognised text."""
    digits = [char for char, slot in zip(cells, STOP_LAYOUT) if slot == '#']
    read = ocr_hex(text) if '?' in digits else None
    from_ocr = []
    for index, char in enumerate(digits):
        # Recognisers confuse 8 with B and 0 with O. Those always have glyphs.
        if char == '?' and read and read[index] in '13479':
            digits[index] = read[index]
            from_ocr.append(index)
    if '?' in digits:
        return None
    value = ''.join(digits)
    found = dict(code='0x' + value[:8], parameters=['0x' + value[i:i + 8] for i in range(8, 40, 8)])
    if from_ocr:
        # Positions 0-39 in the code and four parameters, eight digits each.
        found['ocr_digits'] = from_ocr
    return found


def ocr_line(screen, y, read_text):
    rows = []
    for row in range(y, y + 14):
        line = b''.join((b'\x00' if screen.px(x, row) == (255, 255, 255) else b'\xff') * 9
                        for x in range(screen.w))
        rows.extend([line] * 3)
    return ' '.join(item['text'] for item in read_text(q.Screen(screen.w * 3, 42, b''.join(rows))))


def xp_stop_parameters(screen, read_text):
    """Read the stop code and parameters. The dump header remains authoritative."""
    y = xp_stop_line(screen)
    if y is None:
        return verifier_parameters(screen, read_text) if verifier_heading(screen) else None
    cells = stop_cells(screen, y)
    found = dict(cells=cells)
    if cells is None:
        return found
    if '?' in cells:
        found['text'] = ocr_line(screen, y, read_text)
    stars = [stop_glyphs().get(cell_at(screen, col, y + 14)) for col in range(3)] if y + 28 <= screen.h else []
    if stars == ['*'] * 3:
        # A driver named on the stop page follows on the next line.
        found['module_text'] = ocr_line(screen, y + 14, read_text)
    found.update(parse_stop_text(cells, found.get('text', '')) or {})
    return found


def xp_eject_changed(screen, band=None):
    if screen is None or keyguard.text_mode(screen):
        return False
    band = band or keyguard.xp_caption_band(screen)
    if not band:
        return False
    top, bottom, left, right = band
    return (crop_matches(screen, dialog_template('xp-eject-done-title'), left, top)
            and crop_matches(screen, dialog_template('xp-eject-changed-text'), right - 343, bottom + 20)
            and crop_matches(screen, dialog_template('xp-eject-changed-ok'),
                             (left + right + 1) // 2 - 37, bottom + 62))


def disk_write_error(screen):
    return (screens.blue_message(screen)
            and crop_matches(screen, dialog_template('disk-write-title'), 279, 176)
            and crop_matches(screen, dialog_template('disk-write-text'), 44, 208))


def disk_write_letter(screen, read_text):
    # Enlarge the VGA line and remove its background colour for OCR.
    rows = []
    for y in range(208, 224):
        row = b''.join((b'\xff' if screen.px(x, y) == (0, 0, 168) else b'\x00') * 9
                       for x in range(36, 369))
        rows.extend([row] * 3)
    line = q.Screen(999, 48, b''.join(rows))
    text = ' '.join(item['text'] for item in read_text(line))
    match = re.search(r'\bdisk in drive\s+([a-z]):?\s*$', text, re.I)
    return match[1].upper() if match else None


def match_key_dialog(screen, step):
    if screen is None or (screen.w, screen.h) == (720, 400):
        return None
    bar = screens.titlebar(screen)
    if bar is None:
        return None
    if step == '4' and template_matches(screen, bar, 'safe-remove'):
        return 'safe-remove'
    if step == '6' and template_matches(screen, bar, 'restart-confirm'):
        return 'restart-confirm'
    return None


def xp_restart_confirm(screen, band):
    top, _, left, right = band
    middle = (left + right) // 2
    # The bottom border is 348 rows below the start of the caption band.
    return (right - left == 448 and top + 348 <= screen.h
            and screen.px(middle, top + 345) == (0, 72, 241)
            and screen.px(middle, top + 347) == (0, 19, 140)
            and crop_matches(screen, dialog_template('xp-restart-confirm-heading'), left, top)
            # Match the labels inside the changing focus outlines.
            and crop_matches(screen, dialog_template('xp-restart-confirm-restart'), left + 247, top + 318)
            and crop_matches(screen, dialog_template('xp-restart-confirm-cancel'), left + 376, top + 318))


def identify(qemu, screen, scratch, system, step):
    """Return the confirmed dialog and, for the EHCI refusal, its read message."""
    if screen is None or keyguard.text_mode(screen):
        return None
    eject = step in ('4', '8-eject-UAS') or step.startswith('6-eject-')
    if system == 'xp':
        band = keyguard.xp_caption_band(screen)
    else:
        bar = screens.titlebar(screen)
        band = (bar[0], bar[0] + 18, bar[1], bar[2]) if bar else None
    if eject:
        if band and safe_remove_matches(screen, system, band):
            return 'safe-remove', ''
        if band and system == 'xp':
            if xp_eject_done(screen, band):
                return 'safe-remove-done', ''
            if xp_eject_changed(screen, band):
                return 'safe-remove-changed', 'The device list changed; nothing was stopped'
        return None
    if system == '98se':
        name = match_key_dialog(screen, step)
        return (name, '') if name else None
    if system == 'xp' and step == '6' and band and xp_restart_confirm(screen, band):
        return 'restart-confirm', ''
    from cdm_watch import ocr

    if not band:
        return None
    top, bottom, left, right = band
    if right <= left or screen.h <= bottom:
        return None
    # Read only the active window's horizontal span. The caption and body
    # are read separately so a background window's text cannot match a title.
    width = right - left + 1
    pix = b''.join(screen.rgb[(y * screen.w + left) * 3:(y * screen.w + right + 1) * 3]
                   for y in range(top, screen.h))
    rows = ocr(qemu, qemu.Screen(width, screen.h - top, pix), scratch)
    caption, buttons = [], {}
    for row in rows:
        if not row['words']:
            continue
        if all(word['rect'][1] + word['rect'][3] / 2 < bottom - top + 2 for word in row['words']):
            caption.append(row['text'])
        else:
            for word in row['words']:
                label = word['text'].casefold()
                if label in ('ok', 'cancel', 'restart'):
                    x, y, w, h = word['rect']
                    buttons[label] = (x + w / 2, y + h / 2)
    title = ' '.join(caption).strip().casefold()
    if step == '6' and title == 'rdc usb tree' and 'restart' in buttons and 'cancel' in buttons:
        restart, cancel = buttons['restart'], buttons['cancel']
        if restart[0] < cancel[0] and abs(restart[1] - cancel[1]) <= 5:
            return 'restart-confirm', ''
    return None
